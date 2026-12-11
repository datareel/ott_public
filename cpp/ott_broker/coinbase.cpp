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
// ----------------------------------------------------------- //
// coinbase.cpp: Coinbase Advanced Trade (spot, and US futures through the CFM endpoints), as OCA's coinbase_api /
// cdp_auth. Coinbase has no paper account: this broker is live only, and so stays off until the owner turns Coinbase on
// (brokers.json, risk.json). Key: coinbase_trade (the CDP key name as the username, its PEM EC private key as the
// password); every request carries a fresh ES256 token (120 s) for "METHOD api.coinbase.com/path".
// ----------------------------------------------------------- //
#include <cctype>
#include <cmath>
#include <cstdio>

#include "broker.h"
#include "calendar.h"
#include "clock.h"
#include "crypto.h"
#include "sign.h"

namespace ott::broker {

namespace {

using J = nlohmann::json;
using OJ = nlohmann::ordered_json;

double num(const J &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return 0;
  if(j[k].is_number()) return j[k].get<double>();
  if(j[k].is_string()) return std::atof(j[k].get<std::string>().c_str());
  if(j[k].is_object() && j[k].contains("value")) return num(j[k], "value");
  return 0;
}
std::string str(const J &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return "";
  return j[k].is_string() ? j[k].get<std::string>() : j[k].dump();
}
std::string dec(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v);
  return b;
}
std::string lower(std::string s) {
  for(char &c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

OrderState state_of(const J &o) {
  OrderState s;
  s.id = str(o, "order_id");
  s.client_id = str(o, "client_order_id");
  s.symbol = str(o, "product_id");
  s.side = lower(str(o, "side"));
  s.status = str(o, "status");
  s.submitted = str(o, "created_time");
  s.filled_qty = num(o, "filled_size");
  s.avg_price = num(o, "average_filled_price");
  if(o.contains("order_configuration") && o["order_configuration"].is_object())
    for(auto it = o["order_configuration"].begin(); it != o["order_configuration"].end(); ++it) {
      const std::string k = it.key();
      s.type = k.rfind("market", 0) == 0 ? "market" : k.rfind("stop_limit", 0) == 0 ? "stop_limit" : "limit";
      s.qty = num(*it, "base_size");
      s.limit = num(*it, "limit_price");
      s.stop = num(*it, "stop_price");
    }
  return s;
}

class Coinbase : public Broker {
public:
  Coinbase(const std::string &mode, KeyReader keys, Transport &t) : Broker(mode, std::move(keys), t) {}
  std::string name() const override { return "coinbase"; }

  Result account(Account &a) override {
    J j;
    Result r = get("/api/v3/brokerage/accounts?limit=250", j, "accounts");
    if(!r.ok) return r;
    a.id = "coinbase";
    a.type = "cash";
    a.status = "ACTIVE";
    if(j.contains("accounts") && j["accounts"].is_array())
      for(const auto &x : j["accounts"]) {
        const std::string c = str(x, "currency");
        if(c == "USD" || c == "USDC") a.cash += num(x, "available_balance");
      }
    a.buying_power = a.cash;
    a.equity = a.cash;
    J f;   // futures (CFM): no futures account answers 4xx; that is no error here
    if(get("/api/v3/brokerage/cfm/balance_summary", f, "futures balance").ok && f.contains("balance_summary")) {
      const J &b = f["balance_summary"];
      a.equity += num(b, "cfm_usd_balance");
      a.buying_power += num(b, "futures_buying_power");
      a.type = "futures";
    }
    return r;
  }

  Result positions(std::vector<Position> &out) override {
    J j;
    Result r = get("/api/v3/brokerage/accounts?limit=250", j, "accounts");
    if(!r.ok) return r;
    if(j.contains("accounts") && j["accounts"].is_array())
      for(const auto &x : j["accounts"]) {
        const std::string c = str(x, "currency");
        const double q = num(x, "available_balance") + num(x, "hold");
        if(c == "USD" || c == "USDC" || q <= 0) continue;
        Position p;
        p.symbol = c + "-USD";
        p.asset = "crypto_spot";
        p.qty = q;
        out.push_back(p);
      }
    J f;
    if(get("/api/v3/brokerage/cfm/positions", f, "futures positions").ok && f.contains("positions") && f["positions"].is_array())
      for(const auto &x : f["positions"]) {
        Position p;
        p.symbol = str(x, "product_id");
        p.asset = "crypto_future";
        p.qty = num(x, "number_of_contracts") * (str(x, "side") == "SHORT" ? -1 : 1);
        p.avg_price = num(x, "avg_entry_price");
        p.unrealized = num(x, "unrealized_pnl");
        out.push_back(p);
      }
    return r;
  }

  Result orders(std::vector<OrderState> &out, bool open_only) override {
    J j;
    Result r = get(std::string("/api/v3/brokerage/orders/historical/batch?limit=100") + (open_only ? "&order_status=OPEN" : ""), j, "orders");
    if(!r.ok) return r;
    if(j.contains("orders") && j["orders"].is_array())
      for(const auto &o : j["orders"]) out.push_back(state_of(o));
    return r;
  }

  Result place_request(const Order &o, Request &out) override {
    if(o.asset != "crypto_spot" && o.asset != "crypto_future") return Result::fail("Coinbase trades crypto_spot and crypto_future", "config");
    if(!o.legs.empty()) return Result::fail("Coinbase: no multi-leg orders", "config");
    if(o.qty <= 0) return Result::fail("the size must be above 0", "config");
    if(o.side != "buy" && o.side != "sell") return Result::fail("the side is buy or sell", "config");
    if(o.asset == "crypto_spot" && o.side == "sell" && o.intent == "open") return Result::fail("Coinbase spot cannot sell short (use a future)", "config");
    if(o.asset == "crypto_future" && std::floor(o.qty) != o.qty) return Result::fail("futures trade whole contracts", "config");
    if(Result c = check_order_class(o); !c.ok) return c;
    if(o.type == "trailing_stop") return Result::fail("Coinbase has no trailing stop order", "config");
    OJ cfg;
    if(o.order_class == "oco") {   // an exit pair: limit at the take profit, stop trigger at the stop loss
      cfg["trigger_bracket_gtc"] = {{"base_size", dec(o.qty)}, {"limit_price", dec(o.take_profit)}, {"stop_trigger_price", dec(o.stop_loss)}};
    } else if(o.order_class == "bracket" && o.type != "limit") {
      return Result::fail("Coinbase: a bracket entry is a limit order", "config");
    } else if(o.type == "market") cfg["market_market_ioc"] = {{"base_size", dec(o.qty)}};
    else if(o.type == "limit") {
      if(o.limit <= 0) return Result::fail("a limit order needs --limit", "config");
      const char *k = o.tif == "gtc" ? "limit_limit_gtc" : o.tif == "fok" ? "limit_limit_fok" : "sor_limit_ioc";
      if(o.tif == "day") k = "limit_limit_gtd";
      OJ c = {{"base_size", dec(o.qty)}, {"limit_price", dec(o.limit)}};
      if(o.tif == "day") {   // good until 23:59 UTC today
        const std::int64_t s = ooa::SimClock::system_wall() / 1000000000LL;
        c["end_time"] = ooa::date_text(ooa::civil_from_days(s / 86400)) + "T23:59:59Z";
      } else if(o.tif == "gtc") c["post_only"] = false;
      cfg[k] = c;
    } else if(o.type == "stop_limit") {
      if(o.limit <= 0 || o.stop <= 0) return Result::fail("a stop limit order needs --limit and --stop", "config");
      cfg["stop_limit_stop_limit_gtc"] = {{"base_size", dec(o.qty)}, {"limit_price", dec(o.limit)}, {"stop_price", dec(o.stop)},
                                          {"stop_direction", o.side == "sell" ? "STOP_DIRECTION_STOP_DOWN" : "STOP_DIRECTION_STOP_UP"}};
    } else return Result::fail("Coinbase order types: market, limit, stop_limit", "config");
    OJ b = {{"client_order_id", o.client_id.empty() ? new_client_id() : o.client_id}, {"product_id", o.symbol},
            {"side", o.side == "buy" ? "BUY" : "SELL"}, {"order_configuration", cfg}};
    if(o.order_class == "bracket")   // the exits attach to the entry and start when it fills
      b["attached_order_configuration"] = {{"trigger_bracket_gtc", {{"limit_price", dec(o.take_profit)}, {"stop_trigger_price", dec(o.stop_loss)}}}};
    if(o.asset == "crypto_future" && o.leverage > 0) {
      b["leverage"] = dec(o.leverage);
      b["margin_type"] = "CROSS";
    }
    out = Request();
    out.method = "POST";
    out.url = std::string(kHost) + "/api/v3/brokerage/orders";
    out.body = b.dump();
    out.content_type = "application/json";
    return Result::good();
  }

  Result place(const Order &o, OrderState &out) override {
    if(!writable()) return refuse_write("place");
    Request q;
    Result r = place_request(o, q);
    if(!r.ok) return r;
    Response x = send(q, false);
    if(!(r = from(x, "place")).ok) return r;
    auto j = J::parse(x.body, nullptr, false);
    if(j.is_discarded()) return Result::fail("place: not JSON", "infra");
    if(j.contains("success") && j["success"].is_boolean() && !j["success"].get<bool>()) {
      std::string why = j.contains("error_response") ? str(j["error_response"], "message") : "";
      if(why.empty() && j.contains("error_response")) why = str(j["error_response"], "error");
      return Result::fail("place: Coinbase refused the order: " + why, "reject", x.status);
    }
    out = OrderState();
    out.id = j.contains("success_response") ? str(j["success_response"], "order_id") : str(j, "order_id");
    out.client_id = J::parse(q.body)["client_order_id"].get<std::string>();
    out.symbol = o.symbol;
    out.side = o.side;
    out.type = o.type;
    out.status = "submitted";
    out.qty = o.qty;
    out.limit = o.limit;
    out.stop = o.stop;
    return r;
  }

  Result cancel(const std::string &id) override {
    if(!writable()) return refuse_write("cancel");
    Request q;
    q.method = "POST";
    q.url = std::string(kHost) + "/api/v3/brokerage/orders/batch_cancel";
    q.body = OJ({{"order_ids", {id}}}).dump();
    q.content_type = "application/json";
    Response x = send(q, false);
    Result r = from(x, "cancel " + id);
    if(!r.ok) return r;
    auto j = J::parse(x.body, nullptr, false);
    if(!j.is_discarded() && j.contains("results") && j["results"].is_array() && !j["results"].empty() &&
       j["results"][0].contains("success") && !j["results"][0]["success"].get<bool>())
      return Result::fail("cancel " + id + ": " + str(j["results"][0], "failure_reason"), "reject", x.status);
    return r;
  }

  Result replace(const std::string &id, double qty, double limit, double stop, OrderState &out) override {
    if(!writable()) return refuse_write("replace");
    if(stop > 0) return Result::fail("Coinbase edits the size and the limit only", "config");
    if(qty <= 0 && limit <= 0) return Result::fail("replace: nothing to change (--qty, --limit)", "config");
    OJ b = {{"order_id", id}};
    if(limit > 0) b["price"] = dec(limit);
    if(qty > 0) b["size"] = dec(qty);
    Request q;
    q.method = "POST";
    q.url = std::string(kHost) + "/api/v3/brokerage/orders/edit";
    q.body = b.dump();
    q.content_type = "application/json";
    Result r = from(send(q, false), "replace " + id);
    if(!r.ok) return r;
    out = OrderState();
    out.id = id;
    out.status = "replaced";
    out.qty = qty;
    out.limit = limit;
    return r;
  }

protected:
  Result sign(Request &r) override {
    std::string name, pem;
    if(!key("coinbase_trade", "username", name) || !key("coinbase_trade", "password", pem))
      return Result::fail("no key coinbase_trade (ott keys set coinbase_trade: the CDP key name as the username, its PEM private key as "
                          "the password)", "auth");
    std::string path = r.url.substr(std::string(kHost).size());
    path = path.substr(0, path.find('?'));
    const std::int64_t now = ooa::SimClock::system_wall() / 1000000000LL;
    OJ h = {{"alg", "ES256"}, {"kid", name}, {"nonce", hex(random_bytes(16))}, {"typ", "JWT"}};
    OJ c = {{"sub", name}, {"iss", "cdp"}, {"nbf", now}, {"exp", now + 120}, {"uri", r.method + " api.coinbase.com" + path}};
    std::string sig, alg, err;
    // An Ed25519 key says EdDSA: sign a header that names its own algorithm
    std::string input = base64url(h.dump()) + "." + base64url(c.dump());
    bool ok = ott::platform::sign_jwt(pem, input, sig, alg, &err);
    if(ok && alg != "ES256") {
      h["alg"] = alg;
      input = base64url(h.dump()) + "." + base64url(c.dump());
      ok = ott::platform::sign_jwt(pem, input, sig, alg, &err);
    }
    for(char &ch : pem) ch = 0;
    if(!ok) return Result::fail("coinbase_trade: " + err, "auth");
    r.headers.push_back({"Authorization", "Bearer " + input + "." + base64url(sig)});
    return Result::good();
  }

private:
  static constexpr const char *kHost = "https://api.coinbase.com";
  Result get(const std::string &path, J &out, const std::string &what) {
    Request q;
    q.url = std::string(kHost) + path;
    Response x = send(q, true);
    Result r = from(x, what);
    if(!r.ok) return r;
    out = J::parse(x.body, nullptr, false);
    if(out.is_discarded()) return Result::fail(what + ": not JSON", "infra");
    return r;
  }
};

}  // namespace

std::unique_ptr<Broker> make_coinbase(const std::string &mode, KeyReader keys, Transport &t) {
  return std::make_unique<Coinbase>(mode, std::move(keys), t);
}

}  // namespace ott::broker
