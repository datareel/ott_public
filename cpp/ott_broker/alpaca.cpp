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
// alpaca.cpp: Alpaca's Trading API v2 (stocks, short sales, options; from OSA's broker_alpaca.h). Paper:
// https://paper-api.alpaca.markets with the alpaca_paper key; live: https://api.alpaca.markets with alpaca_live. The key
// id and secret go as the APCA-API-KEY-ID / APCA-API-SECRET-KEY headers. A short sale is a sell with no shares held
// (Alpaca borrows); an option order is a single OCC symbol or a multi-leg (order_class mleg) order.
// ----------------------------------------------------------- //
#include <cmath>
#include <cstdio>

#include "broker.h"

namespace ott::broker {

namespace {

using J = nlohmann::json;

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
std::string qty_text(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.9g", q);
  return b;
}
std::string price_text(double p) {
  char b[64];
  std::snprintf(b, sizeof b, p >= 1 ? "%.2f" : "%.4f", p);
  return b;
}

OrderState state_of(const J &o) {
  OrderState s;
  s.id = str(o, "id");
  s.client_id = str(o, "client_order_id");
  s.symbol = str(o, "symbol");
  if(s.symbol.empty() && o.contains("legs") && o["legs"].is_array() && !o["legs"].empty()) s.symbol = "combo";
  s.side = str(o, "side");
  s.type = str(o, "type");
  s.status = str(o, "status");
  s.submitted = str(o, "submitted_at");
  s.qty = num(o, "qty");
  s.filled_qty = num(o, "filled_qty");
  s.avg_price = num(o, "filled_avg_price");
  s.limit = num(o, "limit_price");
  s.stop = num(o, "stop_price");
  return s;
}

class Alpaca : public Broker {
public:
  Alpaca(const std::string &mode, KeyReader keys, Transport &t) : Broker(mode, std::move(keys), t) {
    host_ = mode == "live" ? "https://api.alpaca.markets" : "https://paper-api.alpaca.markets";
  }
  std::string name() const override { return "alpaca"; }

  Result account(Account &a) override {
    J j;
    Result r = get("/v2/account", j, "account");
    if(!r.ok) return r;
    a.id = str(j, "account_number").empty() ? str(j, "id") : str(j, "account_number");
    a.status = str(j, "status");
    a.currency = str(j, "currency").empty() ? "USD" : str(j, "currency");
    a.cash = num(j, "cash");
    a.equity = j.contains("equity") ? num(j, "equity") : num(j, "portfolio_value");
    a.buying_power = num(j, "buying_power");
    if(j.contains("last_equity")) a.day_pl = a.equity - num(j, "last_equity");
    a.type = num(j, "multiplier") > 1 ? "margin" : "cash";
    a.pattern_day_trader = j.value("pattern_day_trader", false);
    a.day_trades = (int)num(j, "daytrade_count");
    return r;
  }

  Result positions(std::vector<Position> &out) override {
    J j;
    Result r = get("/v2/positions", j, "positions");
    if(!r.ok) return r;
    if(!j.is_array()) return Result::fail("positions: not a list", "infra");
    for(const auto &p : j) {
      Position x;
      x.symbol = str(p, "symbol");
      x.asset = str(p, "asset_class") == "us_option" ? "option" : "stock";
      x.qty = num(p, "qty");
      if(str(p, "side") == "short" && x.qty > 0) x.qty = -x.qty;
      x.avg_price = num(p, "avg_entry_price");
      x.market_value = num(p, "market_value");
      x.unrealized = num(p, "unrealized_pl");
      out.push_back(x);
    }
    return r;
  }

  Result orders(std::vector<OrderState> &out, bool open_only) override {
    J j;
    Result r = get(std::string("/v2/orders?status=") + (open_only ? "open" : "all") + "&limit=200&nested=true", j, "orders");
    if(!r.ok) return r;
    if(!j.is_array()) return Result::fail("orders: not a list", "infra");
    for(const auto &o : j) out.push_back(state_of(o));
    return r;
  }

  Result place_request(const Order &o, Request &out) override {
    if(o.asset != "stock" && o.asset != "option") return Result::fail("Alpaca trades stocks and options, not " + o.asset, "config");
    if(o.qty <= 0) return Result::fail("the quantity must be above 0", "config");
    if(o.legs.empty() && (o.side != "buy" && o.side != "sell")) return Result::fail("the side is buy or sell", "config");
    if(o.order_class != "oco" && (o.type == "limit" || o.type == "stop_limit") && o.limit <= 0) return Result::fail("a limit order needs --limit", "config");
    if((o.type == "stop" || o.type == "stop_limit") && o.stop <= 0) return Result::fail("a stop order needs --stop", "config");
    if(o.type != "market" && o.type != "limit" && o.type != "stop" && o.type != "stop_limit" && o.type != "trailing_stop")
      return Result::fail("the order type is market, limit, stop, stop_limit or trailing_stop", "config");
    if(Result c = check_order_class(o); !c.ok) return c;
    if((!o.order_class.empty() || o.type == "trailing_stop") && o.asset != "stock")
      return Result::fail("Alpaca takes bracket, oco and trailing stop orders for stocks only", "config");
    if(o.extended && (o.type != "limit" || o.tif != "day")) return Result::fail("extended hours take a day limit order only", "config");
    if(o.asset == "option" && std::floor(o.qty) != o.qty) return Result::fail("options trade in whole contracts", "config");
    J b = {{"type", o.type}, {"time_in_force", o.tif}, {"qty", qty_text(o.qty)}};
    if(!o.client_id.empty()) b["client_order_id"] = o.client_id;
    if(o.limit > 0 && o.type != "market" && o.type != "stop") b["limit_price"] = price_text(o.limit);
    if(o.stop > 0 && (o.type == "stop" || o.type == "stop_limit")) b["stop_price"] = price_text(o.stop);
    if(o.extended) b["extended_hours"] = true;
    if(o.type == "trailing_stop") {
      if(o.trail_percent > 0) b["trail_percent"] = qty_text(o.trail_percent);
      else b["trail_price"] = price_text(o.trail_price);
    }
    if(!o.order_class.empty()) {   // Alpaca: an oco is a limit order at the take profit with its stop
      if(o.extended) return Result::fail("bracket and oco orders trade 9:30-16:00 only", "config");
      if(o.tif != "day" && o.tif != "gtc") return Result::fail("bracket and oco orders are day or gtc", "config");
      b["order_class"] = o.order_class;
      b["take_profit"] = {{"limit_price", price_text(o.take_profit)}};
      b["stop_loss"] = {{"stop_price", price_text(o.stop_loss)}};
      if(o.order_class == "oco") {
        b["type"] = "limit";
        b["limit_price"] = price_text(o.take_profit);
      }
    }
    if(!o.legs.empty()) {   // a multi-leg option order
      if(o.legs.size() < 2 || o.legs.size() > 4) return Result::fail("a multi-leg order has 2 to 4 legs", "config");
      b["order_class"] = "mleg";
      b["legs"] = J::array();
      for(const auto &l : o.legs) {
        if(l.side != "buy" && l.side != "sell") return Result::fail("each leg's side is buy or sell", "config");
        J x = {{"symbol", l.symbol}, {"ratio_qty", std::to_string(l.ratio)}, {"side", l.side}};
        if(!l.intent.empty()) x["position_intent"] = l.side + "_to_" + l.intent;
        b["legs"].push_back(x);
      }
    } else {
      b["symbol"] = o.symbol;
      b["side"] = o.side;
      if(o.asset == "option" && !o.intent.empty()) b["position_intent"] = o.side + "_to_" + o.intent;
    }
    out = Request();
    out.method = "POST";
    out.url = host_ + "/v2/orders";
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
    out = state_of(j);
    return r;
  }

  Result cancel(const std::string &id) override {
    if(!writable()) return refuse_write("cancel");
    Request q;
    q.method = "DELETE";
    q.url = host_ + "/v2/orders/" + id;
    return from(send(q, false), "cancel " + id);
  }

  Result replace(const std::string &id, double qty, double limit, double stop, OrderState &out) override {
    if(!writable()) return refuse_write("replace");
    J b = J::object();
    if(qty > 0) b["qty"] = qty_text(qty);
    if(limit > 0) b["limit_price"] = price_text(limit);
    if(stop > 0) b["stop_price"] = price_text(stop);
    if(b.empty()) return Result::fail("replace: nothing to change (--qty, --limit, --stop)", "config");
    Request q;
    q.method = "PATCH";
    q.url = host_ + "/v2/orders/" + id;
    q.body = b.dump();
    q.content_type = "application/json";
    Response x = send(q, false);
    Result r = from(x, "replace " + id);
    if(!r.ok) return r;
    auto j = J::parse(x.body, nullptr, false);
    if(!j.is_discarded()) out = state_of(j);
    return r;
  }

protected:
  Result sign(Request &r) override {
    const std::string rec = mode_ == "live" ? "alpaca_live" : "alpaca_paper";
    std::string id, secret;
    if(!key(rec, "username", id) || !key(rec, "password", secret))
      return Result::fail("no key " + rec + " (ott keys set " + rec + ": the key id as the username, the secret as the password)", "auth");
    r.headers.push_back({"APCA-API-KEY-ID", id});
    r.headers.push_back({"APCA-API-SECRET-KEY", secret});
    platform_wipe(id);
    platform_wipe(secret);
    return Result::good();
  }

private:
  static void platform_wipe(std::string &s) {
    for(char &c : s) c = 0;
    s.clear();
  }
  Result get(const std::string &path, J &out, const std::string &what) {
    Request q;
    q.url = host_ + path;
    Response x = send(q, true);
    Result r = from(x, what);
    if(!r.ok) return r;
    out = J::parse(x.body, nullptr, false);
    if(out.is_discarded()) return Result::fail(what + ": not JSON", "infra");
    return r;
  }
  std::string host_;
};

}  // namespace

std::unique_ptr<Broker> make_alpaca(const std::string &mode, KeyReader keys, Transport &t) {
  return std::make_unique<Alpaca>(mode, std::move(keys), t);
}

}  // namespace ott::broker
