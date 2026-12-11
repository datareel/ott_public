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
// schwab.cpp: Schwab's Trader API (stocks, short sales, options; from OSA's broker_schwab.h). Live only (Schwab has
// no paper account). OAuth 2: the `ott keys` record schwab holds the app key (username), the app secret (password)
// and the refresh token from the person's own login (notes; good for 7 days); each run trades it for a 30 minute
// access token, kept in memory only. Orders go to the account's hash (accountNumbers); a new order's id comes back in
// the Location header. Option symbols go as Schwab's padded OCC form (the root in 6 characters).
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "broker.h"
#include "calendar.h"
#include "clock.h"
#include "crypto.h"

namespace ott::broker {

namespace {

using J = nlohmann::json;
const char *HOST = "https://api.schwabapi.com";

double num(const J &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return 0;
  if(j[k].is_number()) return j[k].get<double>();
  if(j[k].is_string()) return std::atof(j[k].get<std::string>().c_str());
  return 0;
}
std::string str(const J &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return "";
  return j[k].is_string() ? j[k].get<std::string>() : j[k].dump();
}
std::string price_text(double p) {
  char b[64];
  std::snprintf(b, sizeof b, p >= 1 ? "%.2f" : "%.4f", p);
  return b;
}
std::string upper(std::string s) {
  for(char &c : s) c = (char)std::toupper((unsigned char)c);
  return s;
}
std::string form(const std::string &s) {   // x-www-form-urlencoded value
  static const char *h = "0123456789ABCDEF";
  std::string o;
  for(unsigned char c : s) {
    if(std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else {
      o += '%';
      o += h[c >> 4];
      o += h[c & 15];
    }
  }
  return o;
}

}  // namespace

// AAPL260116C00200000 -> "AAPL  260116C00200000" (the root padded to 6); a stock symbol as is
std::string schwab_symbol(const std::string &occ) {
  if(occ.size() < 16) return occ;
  const std::string tail = occ.substr(occ.size() - 15), root = occ.substr(0, occ.size() - 15);
  if(root.empty() || root.size() > 6 || (tail[6] != 'C' && tail[6] != 'P')) return occ;
  return root + std::string(6 - root.size(), ' ') + tail;
}

namespace {

class Schwab : public Broker {
public:
  Schwab(const std::string &mode, KeyReader keys, Transport &t) : Broker(mode, std::move(keys), t) {}
  std::string name() const override { return "schwab"; }

  Result account(Account &a) override {
    J j;
    Result r = acct(false, j);
    if(!r.ok) return r;
    const J &s = j.contains("securitiesAccount") ? j["securitiesAccount"] : j;
    const J &b = s.contains("currentBalances") ? s["currentBalances"] : J::object();
    a.id = mask(str(s, "accountNumber"));
    a.type = upper(str(s, "type")) == "MARGIN" ? "margin" : "cash";
    a.cash = b.contains("cashBalance") ? num(b, "cashBalance") : num(b, "cashAvailableForTrading");
    a.equity = num(b, "liquidationValue");
    a.buying_power = b.contains("buyingPower") ? num(b, "buyingPower") : num(b, "cashAvailableForTrading");
    a.pattern_day_trader = s.value("isDayTrader", false);
    a.day_trades = (int)num(s, "roundTrips");
    a.status = "ACTIVE";
    return r;
  }

  Result positions(std::vector<Position> &out) override {
    J j;
    Result r = acct(true, j);
    if(!r.ok) return r;
    const J &s = j.contains("securitiesAccount") ? j["securitiesAccount"] : j;
    if(!s.contains("positions") || !s["positions"].is_array()) return r;
    for(const auto &p : s["positions"]) {
      Position x;
      const J &in = p.contains("instrument") ? p["instrument"] : J::object();
      x.symbol = str(in, "symbol");
      x.symbol.erase(std::remove(x.symbol.begin(), x.symbol.end(), ' '), x.symbol.end());
      x.asset = upper(str(in, "assetType")) == "OPTION" ? "option" : "stock";
      x.qty = num(p, "longQuantity") - num(p, "shortQuantity");
      x.avg_price = num(p, "averagePrice");
      x.market_value = num(p, "marketValue");
      x.unrealized = p.contains("longOpenProfitLoss") ? num(p, "longOpenProfitLoss") + num(p, "shortOpenProfitLoss") : num(p, "currentDayProfitLoss");
      out.push_back(x);
    }
    return r;
  }

  Result orders(std::vector<OrderState> &out, bool open_only) override {
    Result r = need_hash();
    if(!r.ok) return r;
    const ooa::Timestamp now = ooa::SimClock::system_wall();
    auto iso = [](ooa::Timestamp t) { return ooa::date_text(ooa::utc_to_eastern_date(t)) + "T00:00:00.000Z"; };
    std::string path = "/trader/v1/accounts/" + hash_ + "/orders?fromEnteredTime=" + iso(now - 59LL * 86400 * 1000000000LL) +
                       "&toEnteredTime=" + iso(now + 86400LL * 1000000000LL) + "&maxResults=200";
    if(open_only) path += "&status=WORKING";
    J j;
    if(!(r = get(path, j, "orders")).ok) return r;
    if(!j.is_array()) return Result::fail("orders: not a list", "infra");
    for(const auto &o : j) out.push_back(state_of(o));
    return r;
  }

  Result place_request(const Order &o, Request &out) override {
    if(o.asset != "stock" && o.asset != "option") return Result::fail("Schwab trades stocks and options here, not " + o.asset, "config");
    if(o.qty <= 0 || std::floor(o.qty) != o.qty) return Result::fail("Schwab takes whole shares and contracts", "config");
    if(o.order_class != "oco" && (o.type == "limit" || o.type == "stop_limit") && o.limit <= 0) return Result::fail("a limit order needs --limit", "config");
    if((o.type == "stop" || o.type == "stop_limit") && o.stop <= 0) return Result::fail("a stop order needs --stop", "config");
    if(Result c = check_order_class(o); !c.ok) return c;
    J b;
    b["session"] = o.extended ? "SEAMLESS" : "NORMAL";
    b["duration"] = o.tif == "gtc" ? "GOOD_TILL_CANCEL" : o.tif == "fok" ? "FILL_OR_KILL" : o.tif == "ioc" ? "IMMEDIATE_OR_CANCEL" : "DAY";
    b["orderStrategyType"] = "SINGLE";
    b["orderLegCollection"] = J::array();
    auto instruction = [&](const std::string &side, const std::string &intent, bool option) {
      if(option) return upper(side) + "_TO_" + (intent == "close" ? "CLOSE" : "OPEN");
      if(side == "sell" && intent == "open") return std::string("SELL_SHORT");
      if(side == "buy" && intent == "close") return std::string("BUY_TO_COVER");
      return upper(side);
    };
    if(!o.legs.empty()) {
      if(o.legs.size() < 2 || o.legs.size() > 4) return Result::fail("a multi-leg order has 2 to 4 legs", "config");
      if(o.limit <= 0) return Result::fail("a multi-leg order needs --limit (the net price) and --side buy (debit) or sell (credit)", "config");
      b["orderType"] = o.side == "sell" ? "NET_CREDIT" : "NET_DEBIT";
      b["complexOrderStrategyType"] = "CUSTOM";
      b["price"] = price_text(o.limit);
      for(const auto &l : o.legs)
        b["orderLegCollection"].push_back({{"instruction", instruction(l.side, l.intent.empty() ? "open" : l.intent, true)},
                                           {"quantity", o.qty * l.ratio},
                                           {"instrument", {{"symbol", schwab_symbol(l.symbol)}, {"assetType", "OPTION"}}}});
    } else {
      if(o.side != "buy" && o.side != "sell") return Result::fail("the side is buy or sell", "config");
      b["orderType"] = o.type == "market" ? "MARKET" : o.type == "stop" ? "STOP" : o.type == "stop_limit" ? "STOP_LIMIT" :
                       o.type == "trailing_stop" ? "TRAILING_STOP" : "LIMIT";
      if(o.type == "limit" || o.type == "stop_limit") b["price"] = price_text(o.limit);
      if(o.type == "stop" || o.type == "stop_limit") b["stopPrice"] = price_text(o.stop);
      if(o.type == "trailing_stop") {
        b["stopPriceLinkBasis"] = "MARK";
        b["stopPriceLinkType"] = o.trail_percent > 0 ? "PERCENT" : "VALUE";
        b["stopPriceOffset"] = o.trail_percent > 0 ? o.trail_percent : o.trail_price;
      }
      const bool opt = o.asset == "option";
      const J instrument = {{"symbol", opt ? schwab_symbol(o.symbol) : o.symbol}, {"assetType", opt ? "OPTION" : "EQUITY"}};
      // the exit pair of a bracket or an oco: a limit at the take profit, a stop at the stop loss, one cancels the other
      auto exits = [&](const std::string &side) {
        const std::string ins = instruction(side, "close", opt);
        J tp = {{"orderType", "LIMIT"}, {"session", "NORMAL"}, {"duration", b["duration"]}, {"orderStrategyType", "SINGLE"},
                {"price", price_text(o.take_profit)},
                {"orderLegCollection", J::array({{{"instruction", ins}, {"quantity", o.qty}, {"instrument", instrument}}})}};
        J sl = {{"orderType", "STOP"}, {"session", "NORMAL"}, {"duration", b["duration"]}, {"orderStrategyType", "SINGLE"},
                {"stopPrice", price_text(o.stop_loss)},
                {"orderLegCollection", J::array({{{"instruction", ins}, {"quantity", o.qty}, {"instrument", instrument}}})}};
        return J{{"orderStrategyType", "OCO"}, {"childOrderStrategies", J::array({tp, sl})}};
      };
      if(o.order_class == "oco") {
        b = exits(o.side);
      } else {
        b["orderLegCollection"].push_back({{"instruction", instruction(o.side, o.intent, opt)}, {"quantity", o.qty}, {"instrument", instrument}});
        if(o.order_class == "bracket") {   // the entry triggers its exit pair
          b["orderStrategyType"] = "TRIGGER";
          b["childOrderStrategies"] = J::array({exits(o.side == "buy" ? "sell" : "buy")});
        }
      }
    }
    out = Request();
    out.method = "POST";
    out.url = std::string(HOST) + "/trader/v1/accounts/" + (hash_.empty() ? "{account}" : hash_) + "/orders";
    out.body = b.dump();
    out.content_type = "application/json";
    return Result::good();
  }

  Result place(const Order &o, OrderState &out) override {
    if(!writable()) return refuse_write("place");
    Result r = need_hash();
    if(!r.ok) return r;
    Request q;
    if(!(r = place_request(o, q)).ok) return r;
    Response x = send(q, false);
    if(!(r = from(x, "place")).ok) return r;
    out = OrderState();
    out.id = x.location.substr(x.location.rfind('/') + 1);
    out.client_id = o.client_id;
    out.symbol = o.symbol;
    out.side = o.side;
    out.type = o.type;
    out.status = "accepted";
    out.qty = o.qty;
    out.limit = o.limit;
    out.stop = o.stop;
    return r;
  }

  Result cancel(const std::string &id) override {
    if(!writable()) return refuse_write("cancel");
    Result r = need_hash();
    if(!r.ok) return r;
    Request q;
    q.method = "DELETE";
    q.url = std::string(HOST) + "/trader/v1/accounts/" + hash_ + "/orders/" + id;
    return from(send(q, false), "cancel " + id);
  }

  Result replace(const std::string &id, double qty, double limit, double stop, OrderState &out) override {
    if(!writable()) return refuse_write("replace");
    Result r = need_hash();
    if(!r.ok) return r;
    J o;   // Schwab replaces a whole order: read it, change it, put it back
    if(!(r = get("/trader/v1/accounts/" + hash_ + "/orders/" + id, o, "order " + id)).ok) return r;
    J b = {{"session", o.value("session", "NORMAL")}, {"duration", o.value("duration", "DAY")}, {"orderType", o.value("orderType", "LIMIT")},
           {"orderStrategyType", "SINGLE"}, {"orderLegCollection", J::array()}};
    if(o.contains("price")) b["price"] = o["price"];
    if(o.contains("stopPrice")) b["stopPrice"] = o["stopPrice"];
    if(limit > 0) b["price"] = price_text(limit);
    if(stop > 0) b["stopPrice"] = price_text(stop);
    if(o.contains("orderLegCollection"))
      for(const auto &l : o["orderLegCollection"]) {
        J x = {{"instruction", l.value("instruction", "BUY")}, {"quantity", qty > 0 ? qty : num(l, "quantity")},
               {"instrument", {{"symbol", l.contains("instrument") ? str(l["instrument"], "symbol") : ""},
                               {"assetType", l.contains("instrument") ? str(l["instrument"], "assetType") : "EQUITY"}}}};
        b["orderLegCollection"].push_back(x);
      }
    Request q;
    q.method = "PUT";
    q.url = std::string(HOST) + "/trader/v1/accounts/" + hash_ + "/orders/" + id;
    q.body = b.dump();
    q.content_type = "application/json";
    Response x = send(q, false);
    if(!(r = from(x, "replace " + id)).ok) return r;
    out = state_of(o);
    out.id = x.location.empty() ? id : x.location.substr(x.location.rfind('/') + 1);
    if(qty > 0) out.qty = qty;
    if(limit > 0) out.limit = limit;
    if(stop > 0) out.stop = stop;
    out.status = "replaced";
    return r;
  }

protected:
  Result sign(Request &r) override {
    if(token_.empty()) {   // a fresh access token from the refresh token
      std::string id, secret, refresh;
      if(!key("schwab", "username", id) || !key("schwab", "password", secret) || !key("schwab", "notes", refresh))
        return Result::fail("no key schwab (ott keys set schwab: the app key as the username, the app secret as the password, the "
                            "refresh token from your login as the notes)", "auth");
      Request t;
      t.method = "POST";
      t.url = std::string(HOST) + "/v1/oauth/token";
      t.content_type = "application/x-www-form-urlencoded";
      t.body = "grant_type=refresh_token&refresh_token=" + form(refresh);
      t.headers.push_back({"Authorization", "Basic " + base64(id + ":" + secret)});
      Response x = t_.send(t);
      requests_++;
      for(std::string *s : {&id, &secret, &refresh, &t.body, &t.headers[0].second})
        for(char &c : *s) c = 0;
      if(!x.ok()) return Result::fail("Schwab login: HTTP " + std::to_string(x.status) + " (renew the refresh token: log in again)", "auth", x.status);
      auto j = J::parse(x.body, nullptr, false);
      if(j.is_discarded() || !j.contains("access_token")) return Result::fail("Schwab login: no access token", "auth");
      token_ = j["access_token"].get<std::string>();
    }
    r.headers.push_back({"Authorization", "Bearer " + token_});
    r.headers.push_back({"Accept", "application/json"});
    return Result::good();
  }

private:
  static std::string mask(const std::string &n) { return n.size() > 4 ? std::string(n.size() - 4, '*') + n.substr(n.size() - 4) : n; }
  static OrderState state_of(const J &o) {
    OrderState s;
    s.id = str(o, "orderId");
    s.status = str(o, "status");
    s.type = str(o, "orderType");
    s.submitted = str(o, "enteredTime");
    s.qty = num(o, "quantity");
    s.filled_qty = num(o, "filledQuantity");
    s.limit = num(o, "price");
    s.stop = num(o, "stopPrice");
    if(o.contains("orderLegCollection") && o["orderLegCollection"].is_array() && !o["orderLegCollection"].empty()) {
      const J &l = o["orderLegCollection"][0];
      s.side = str(l, "instruction");
      if(l.contains("instrument")) s.symbol = str(l["instrument"], "symbol");
      if(o["orderLegCollection"].size() > 1) s.symbol = "combo";
    }
    return s;
  }
  Result get(const std::string &path, J &out, const std::string &what) {
    Request q;
    q.url = std::string(HOST) + path;
    Response x = send(q, true);
    Result r = from(x, what);
    if(!r.ok) return r;
    out = J::parse(x.body, nullptr, false);
    if(out.is_discarded()) return Result::fail(what + ": not JSON", "infra");
    return r;
  }
  Result need_hash() {
    if(!hash_.empty()) return Result::good();
    J j;
    Result r = get("/trader/v1/accounts/accountNumbers", j, "account numbers");
    if(!r.ok) return r;
    if(!j.is_array() || j.empty()) return Result::fail("no Schwab account for this login", "config");
    hash_ = str(j[0], "hashValue");
    return hash_.empty() ? Result::fail("no account hash", "infra") : r;
  }
  Result acct(bool positions, J &out) {
    Result r = need_hash();
    if(!r.ok) return r;
    return get("/trader/v1/accounts/" + hash_ + (positions ? "?fields=positions" : ""), out, "account");
  }
  std::string token_, hash_;
};

}  // namespace

std::unique_ptr<Broker> make_schwab(const std::string &mode, KeyReader keys, Transport &t) {
  return std::make_unique<Schwab>(mode, std::move(keys), t);
}

}  // namespace ott::broker
