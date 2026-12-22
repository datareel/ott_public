// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
/*
Copyright (c) 2022-2026 DataReel Software Development

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version, with the additional terms in the
NOTICE file.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <https://www.gnu.org/licenses/>.

NOT FINANCIAL ADVICE: for data analysis only; see NOTICE.
*/
// SPDX-License-Identifier: GPL-3.0-or-later
// broker.cpp: the registry, the transports, the shared Broker steps, the JSON shapes (broker.h)
// ----------------------------------------------------------- //
#include "gxdlcode.h"

#include "broker.h"

#include <chrono>
#include <fstream>
#include <sstream>
#include <thread>

#include "calendar.h"
#include "clock.h"
#include "crypto.h"
#include "gxshttpc.h"
#include "platform.h"

namespace ott::broker {

using oj = nlohmann::ordered_json;

// the broker files' factories
std::unique_ptr<Broker> make_alpaca(const std::string &mode, KeyReader keys, Transport &t);
std::unique_ptr<Broker> make_schwab(const std::string &mode, KeyReader keys, Transport &t);
std::unique_ptr<Broker> make_webull(const std::string &mode, KeyReader keys, Transport &t);
std::unique_ptr<Broker> make_coinbase(const std::string &mode, KeyReader keys, Transport &t);

const std::vector<BrokerInfo> &brokers() {
  static const std::vector<BrokerInfo> b = {
      {"alpaca", "Alpaca", {"stock", "short", "option"}, true, "alpaca_paper (paper), alpaca_live (live)",
       "Trading API v2 (REST); paper: paper-api.alpaca.markets, live: api.alpaca.markets"},
      {"schwab", "Schwab", {"stock", "short", "option"}, false, "schwab (app key, secret, refresh token)",
       "Trader API (OAuth 2: a refresh token from the person's own login, a 30 minute access token); live only"},
      {"webull", "Webull", {"stock", "short", "option"}, true, "webull_paper (paper), webull_live (live)",
       "OpenAPI (HMAC-SHA256 signed requests); paper: api.sandbox.webull.com, live: api.webull.com"},
      {"coinbase", "Coinbase", {"crypto_spot", "crypto_future"}, false, "coinbase_trade (the key name, its EC private key)",
       "Advanced Trade API (an ES256 JWT a request); live only (Coinbase has no paper account)"},
  };
  return b;
}

const BrokerInfo *broker_info(const std::string &name) {
  for(const auto &b : brokers())
    if(name == b.name) return &b;
  return nullptr;
}

std::unique_ptr<Broker> make_broker(const std::string &name, const std::string &mode, KeyReader keys, Transport &t,
                                    std::string &error) {
  const BrokerInfo *b = broker_info(name);
  if(!b) {
    error = "no broker " + name + " (alpaca, schwab, webull, coinbase)";
    return nullptr;
  }
  if(mode != "paper" && mode != "live") {
    error = "a broker runs in paper or live mode, not " + mode;
    return nullptr;
  }
  if(mode == "paper" && !b->paper) {
    error = std::string(b->title) + " has no paper account: use the virtual account, or live once it is turned on";
    return nullptr;
  }
  if(name == "alpaca") return make_alpaca(mode, std::move(keys), t);
  if(name == "schwab") return make_schwab(mode, std::move(keys), t);
  if(name == "webull") return make_webull(mode, std::move(keys), t);
  return make_coinbase(mode, std::move(keys), t);
}

// ---- transports ----

Response TlsTransport::send(const Request &r) {
  Response out;
  datareel::gxsHTTPClient c;
  c.SetTimeout(30);
  c.SetUserAgent("ott_public/1 (Open Trading Tools)");
  for(const auto &h : r.headers) c.AddHeader(h.first, h.second);
  datareel::gxsHTTPMessage m;
  const std::string where = r.url.substr(0, r.url.find('?'));
  if(c.Request(r.method, r.url, r.body, r.content_type, m) != 0) {
    std::string e = c.Error();
    auto q = e.find('?');
    if(q != std::string::npos) e = e.substr(0, q);
    out.error = r.method + " " + where + ": " + (e.empty() ? "no response" : e);
    return out;
  }
  out.status = m.status;
  out.location = m.Header("Location");
  out.body = std::move(m.body);
  if(!out.ok()) out.error = r.method + " " + where + ": HTTP " + std::to_string(m.status) + " " + m.reason;
  return out;
}

bool RecordedTransport::load(const std::string &path, std::string &error) {
  std::ifstream f(path, std::ios::binary);
  if(!f) {
    error = "cannot read " + path;
    return false;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  auto j = nlohmann::json::parse(ss.str(), nullptr, false);
  if(j.is_discarded()) {
    error = path + ": not JSON";
    return false;
  }
  return load_json(j, error);
}

bool RecordedTransport::load_json(const nlohmann::json &j, std::string &error) {
  if(!j.is_object() || !j.contains("answers") || !j["answers"].is_array()) {
    error = "recorded answers: {\"answers\": [{\"method\", \"path\", \"status\", \"body\"}, ...]}";
    return false;
  }
  for(const auto &a : j["answers"]) {
    Answer x;
    x.method = a.value("method", "GET");
    x.path = a.value("path", "");
    x.status = a.value("status", 200);
    x.location = a.value("location", "");
    if(a.contains("body")) x.body = a["body"].is_string() ? a["body"].get<std::string>() : a["body"].dump();
    answers_.push_back(x);
  }
  return true;
}

Response RecordedTransport::send(const Request &r) {
  Request kept = r;
  for(auto &h : kept.headers) {
    std::string k = h.first;
    for(char &c : k) c = (char)std::tolower((unsigned char)c);
    if(k.find("key") != std::string::npos || k.find("secret") != std::string::npos || k.find("authorization") != std::string::npos ||
       k.find("signature") != std::string::npos || k.find("token") != std::string::npos)
      h.second = "<redacted>";
  }
  sent_.push_back(kept);
  std::string path = r.url;
  auto s = path.find("://");
  if(s != std::string::npos) path = path.substr(path.find('/', s + 3) == std::string::npos ? path.size() : path.find('/', s + 3));
  path = path.substr(0, path.find('?'));
  Answer *last = nullptr;
  for(auto &a : answers_) {
    if(a.method != r.method || a.path != path) continue;
    last = &a;
    if(!a.used) break;
  }
  Response out;
  if(!last) {
    out.error = r.method + " " + path + ": no recorded answer";
    return out;
  }
  last->used = true;
  out.status = last->status;
  out.body = last->body;
  out.location = last->location;
  if(!out.ok()) out.error = r.method + " " + path + ": HTTP " + std::to_string(out.status);
  return out;
}

// ---- Broker ----

bool Broker::key(const std::string &record, const std::string &field, std::string &value) const {
  return keys_ && keys_(record, field, value) && !value.empty();
}

Response Broker::send(Request r, bool read) {
  // A read is tried twice. Each try is signed afresh: a resent copy repeats the signature's nonce and time, and a
  // broker that refuses a repeated nonce (Webull: "the same parameters has already been submitted") refuses it.
  Response out;
  for(int attempt = 0; attempt < (read ? 2 : 1); attempt++) {
    Request q = r;
    Result s = recorded_ ? Result::good() : sign(q);
    if(!s.ok) {
      Response x;
      x.error = s.error;
      return x;
    }
    out = t_.send(q);
    requests_++;
    for(auto &h : q.headers) platform::wipe(h.second);
    const bool repeated = out.status == 403 && out.body.find("same parameters") != std::string::npos;
    if(out.status != 0 && out.status != 429 && out.status < 500 && !repeated) break;
    if(read && attempt == 0) std::this_thread::sleep_for(std::chrono::milliseconds(repeated ? 2000 : 1000));
  }
  return out;
}

Result Broker::refuse_write(const std::string &what) const {
  return Result::fail(what + " refused: the live " + name() +
                          " account is read-only until its live switch is on and the order passed the risk gate (ott broker live)",
                      "refused");
}

Result Broker::from(const Response &r, const std::string &what) const {
  if(r.ok()) return Result::good();
  std::string msg = r.error.empty() ? what + ": HTTP " + std::to_string(r.status) : r.error;
  auto j = nlohmann::json::parse(r.body, nullptr, false);
  if(!j.is_discarded() && j.is_object())
    for(const char *k : {"message", "error", "msg", "error_details", "detail"})
      if(j.contains(k) && j[k].is_string()) {
        msg += ": " + j[k].get<std::string>();
        break;
      }
  const std::string code = r.status == 401 || r.status == 403 ? "auth" : r.status == 429 ? "rate" : r.status == 0 || r.status >= 500 ? "infra" : "reject";
  return Result::fail(what + ": " + msg, code, r.status);
}

std::string new_client_id() {
  std::string t = ooa::eastern_iso(ooa::SimClock::system_wall()), d;
  for(char c : t)
    if(c >= '0' && c <= '9') d += c;
  return "ott-" + d + "-" + hex(random_bytes(3));
}

oj account_json(const Account &a) {
  return {{"id", a.id}, {"type", a.type}, {"currency", a.currency}, {"status", a.status}, {"cash", a.cash}, {"equity", a.equity},
          {"buying_power", a.buying_power}, {"day_pl", a.day_pl}, {"pattern_day_trader", a.pattern_day_trader}, {"day_trades", a.day_trades}};
}
oj position_json(const Position &p) {
  return {{"symbol", p.symbol}, {"asset", p.asset}, {"qty", p.qty}, {"avg_price", p.avg_price}, {"market_value", p.market_value},
          {"unrealized", p.unrealized}};
}
oj order_state_json(const OrderState &o) {
  return {{"id", o.id}, {"client_id", o.client_id}, {"symbol", o.symbol}, {"side", o.side}, {"type", o.type}, {"status", o.status},
          {"qty", o.qty}, {"filled_qty", o.filled_qty}, {"avg_price", o.avg_price}, {"limit", o.limit}, {"stop", o.stop},
          {"submitted", o.submitted}};
}
Result check_order_class(const Order &o) {
  if(o.type == "trailing_stop") {
    if((o.trail_percent > 0) == (o.trail_price > 0)) return Result::fail("a trailing stop needs --trail-percent or --trail-price (one)", "config");
    if(o.trail_percent >= 100) return Result::fail("--trail-percent is under 100", "config");
    if(!o.order_class.empty()) return Result::fail("a trailing stop is a simple order (no --class)", "config");
  } else if(o.trail_percent > 0 || o.trail_price > 0)
    return Result::fail("--trail-percent / --trail-price go with --type trailing_stop", "config");
  if(o.order_class.empty()) {
    if(o.take_profit > 0 || o.stop_loss > 0) return Result::fail("--take-profit / --stop-loss go with --class bracket or oco", "config");
    return Result::good();
  }
  if(o.order_class != "bracket" && o.order_class != "oco") return Result::fail("--class is bracket or oco", "config");
  if(!o.legs.empty()) return Result::fail("a bracket or oco order has one symbol (no --legs)", "config");
  if(o.take_profit <= 0 || o.stop_loss <= 0) return Result::fail("a " + o.order_class + " order needs --take-profit and --stop-loss", "config");
  // the exits' side: a long's exits sell, a short's buy
  const bool long_exit = o.order_class == "bracket" ? o.side == "buy" : o.side == "sell";
  if(long_exit ? o.take_profit <= o.stop_loss : o.take_profit >= o.stop_loss)
    return Result::fail(std::string("the take profit is ") + (long_exit ? "above" : "below") + " the stop loss for a " +
                            (long_exit ? "long" : "short") + " position",
                        "config");
  if(o.order_class == "bracket") {
    if(o.type != "limit" && o.type != "market") return Result::fail("a bracket's entry is a limit or market order", "config");
    if(o.type == "limit" && (long_exit ? (o.take_profit <= o.limit || o.stop_loss >= o.limit) : (o.take_profit >= o.limit || o.stop_loss <= o.limit)))
      return Result::fail("the entry limit is between the stop loss and the take profit", "config");
  } else if(o.intent == "open")
    return Result::fail("an oco order closes a position (its exits); open with --class bracket", "config");
  return Result::good();
}

oj order_json(const Order &o) {
  oj j = {{"client_id", o.client_id}, {"symbol", o.symbol}, {"asset", o.asset}, {"side", o.side}, {"intent", o.intent},
          {"type", o.type}, {"qty", o.qty}, {"limit", o.limit}, {"stop", o.stop}, {"tif", o.tif}, {"extended", o.extended}};
  if(!o.legs.empty()) {
    j["legs"] = oj::array();
    for(const auto &l : o.legs) j["legs"].push_back({{"symbol", l.symbol}, {"side", l.side}, {"intent", l.intent}, {"ratio", l.ratio}});
  }
  if(o.leverage > 0) j["leverage"] = o.leverage;
  if(!o.order_class.empty()) j["class"] = o.order_class, j["take_profit"] = o.take_profit, j["stop_loss"] = o.stop_loss;
  if(o.trail_percent > 0) j["trail_percent"] = o.trail_percent;
  if(o.trail_price > 0) j["trail_price"] = o.trail_price;
  return j;
}
oj request_json(const Request &r) {
  oj h = oj::array();
  for(const auto &x : r.headers) h.push_back(x.first);
  oj j = {{"method", r.method}, {"url", r.url}, {"headers", h}};
  auto b = oj::parse(r.body, nullptr, false);
  j["body"] = r.body.empty() ? oj() : b.is_discarded() ? oj(r.body) : b;
  return j;
}

}  // namespace ott::broker
