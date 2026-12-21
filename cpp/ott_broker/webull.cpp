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
// webull.cpp: Webull's OpenAPI (stocks; from OSA's broker_webull.h and webull_sign.h, the wire format of Webull's
// Python SDK 3.0.4). Paper: api.sandbox.webull.com with webull_paper; live: api.webull.com with webull_live (the app
// key as the username, the app secret as the password, the 2FA access token, when the account has one, as the notes).
//
// A request is signed: the sign params are x-app-key, x-timestamp (UTC), x-signature-version 1.0,
// x-signature-algorithm HMAC-SHA256, x-signature-nonce (a random UUID) and host, plus the query values; the string to
// sign is path & key=value ... (sorted by key) [& SHA256(body) upper hex], %-quoted; the signature is
// base64(HMAC-SHA256("<secret>&", that)).
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <set>
#include <thread>

#include "broker.h"
#include "calendar.h"
#include "clock.h"
#include "crypto.h"

namespace ott::broker {

using Pairs = std::vector<std::pair<std::string, std::string>>;

// urllib.parse.quote(s, safe=''): every byte but A-Z a-z 0-9 - . _ ~ as %XX
std::string webull_quote(const std::string &s) {
  static const char *h = "0123456789ABCDEF";
  std::string o;
  for(unsigned char c : s) {
    if(std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') o += (char)c;
    else {
      o += '%';
      o += h[c >> 4];
      o += h[c & 15];
    }
  }
  return o;
}

// The signature of a request (the SDK's _build_sign_string + _gen_signature); string_to_sign for the tests
std::string webull_signature(const std::string &path, Pairs sign, const std::string &body, const std::string &secret,
                             std::string *string_to_sign) {
  std::stable_sort(sign.begin(), sign.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
  std::string joined;
  for(std::size_t i = 0; i < sign.size(); i++) joined += (i ? "&" : "") + sign[i].first + "=" + sign[i].second;
  std::string s = path.empty() ? joined : path + "&" + joined;
  if(!body.empty()) s += "&" + hex(sha256(body), true);
  const std::string q = webull_quote(s);
  if(string_to_sign) *string_to_sign = q;
  return base64(hmac_sha256(secret + "&", q));
}

// An OCC symbol (AAPL261218C00200000) as Webull's leg fields: the underlying, the expiry date, CALL / PUT, the strike
bool webull_option_leg(const std::string &occ, WebullLeg &out) {
  if(occ.size() < 16) return false;
  const std::string root = occ.substr(0, occ.size() - 15), t = occ.substr(occ.size() - 15);
  if(root.empty() || root.size() > 6 || (t[6] != 'C' && t[6] != 'P')) return false;
  for(std::size_t i = 0; i < 15; i++)
    if(i != 6 && !std::isdigit((unsigned char)t[i])) return false;
  out.underlying = root;
  out.expiry = "20" + t.substr(0, 2) + "-" + t.substr(2, 2) + "-" + t.substr(4, 2);
  out.call = t[6] == 'C';
  const long long milli = std::stoll(t.substr(7));
  char b[32];
  std::snprintf(b, sizeof b, "%lld.%02lld", milli / 1000, (milli % 1000) / 10);
  out.strike = b;
  out.strike_value = milli / 1000.0;
  return true;
}

// Webull's option_strategy for the legs ("" when Webull has none for them)
std::string webull_strategy(const std::vector<WebullLeg> &l) {
  const std::size_t n = l.size();
  if(n == 1) return "SINGLE";
  bool same_exp = true, same_type = true;
  for(const auto &x : l) same_exp = same_exp && x.expiry == l[0].expiry, same_type = same_type && x.call == l[0].call;
  if(n == 2) {
    const bool same_strike = l[0].strike == l[1].strike, opposite = l[0].side != l[1].side;
    if(same_type && same_exp && !same_strike && opposite) return "VERTICAL";
    if(same_type && !same_exp && opposite) return same_strike ? "CALENDAR" : "DIAGONAL";
    if(!same_type && same_exp && !opposite) return same_strike ? "STRADDLE" : "STRANGLE";
    return "";
  }
  if(!same_exp) return "";
  std::vector<WebullLeg> s = l;
  std::sort(s.begin(), s.end(), [](const WebullLeg &a, const WebullLeg &b) { return a.strike_value < b.strike_value; });
  if(n == 4) {
    if(same_type) {   // condor: buy, sell, sell, buy (or the reverse) at four strikes
      const bool outer = s[0].side == s[3].side, inner = s[1].side == s[2].side && s[1].side != s[0].side;
      if(outer && inner) return s[1].strike == s[2].strike ? "BUTTERFLY" : "CONDOR";
      return "";
    }
    // iron condor / butterfly: the two puts below, the two calls above; the inner pair sold (or bought)
    if(!s[0].call && !s[1].call && s[2].call && s[3].call && s[0].side == s[3].side && s[1].side == s[2].side && s[0].side != s[1].side)
      return s[1].strike == s[2].strike ? "IRON_BUTTERFLY" : "IRON_CONDOR";
  }
  return "";
}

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
const J &items(const J &d) {
  static const J none = J::array();
  if(d.is_array()) return d;
  if(d.is_object())
    for(const char *k : {"data", "items", "list", "positions", "accounts", "orders"})
      if(d.contains(k) && d[k].is_array()) return d[k];
  return none;
}
std::string dec(double v) {   // a plain decimal: 0.02, 1.5
  char b[40];
  std::snprintf(b, sizeof b, "%.6f", v);
  std::string t = b;
  while(!t.empty() && t.back() == '0') t.pop_back();
  if(!t.empty() && t.back() == '.') t.pop_back();
  return t;
}

std::string price_text(double p) {
  char b[64];
  std::snprintf(b, sizeof b, p >= 1 ? "%.2f" : "%.4f", p);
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
  s.symbol = str(o, "symbol");
  s.side = lower(str(o, "side"));
  s.type = lower(str(o, "order_type"));
  s.status = str(o, "status");
  s.submitted = str(o, "place_time");
  s.qty = num(o, "quantity") ? num(o, "quantity") : num(o, "total_quantity");
  s.filled_qty = num(o, "filled_quantity");
  s.avg_price = num(o, "filled_price");
  s.limit = num(o, "limit_price");
  s.stop = num(o, "stop_price");
  return s;
}

class Webull : public Broker {
public:
  Webull(const std::string &mode, KeyReader keys, Transport &t) : Broker(mode, std::move(keys), t) {
    host_ = mode == "live" ? "api.webull.com" : "api.sandbox.webull.com";
  }
  std::string name() const override { return "webull"; }

  Result account(Account &a) override {
    Result r = need_account();
    if(!r.ok) return r;
    J b;
    if(!(r = get("/trading/assets/balances/get", {{"account_id", account_}}, b, "balance")).ok) return r;
    a.id = mask(account_);
    a.type = type_;
    a.status = "ACTIVE";
    a.equity = num(b, "total_net_liquidation_value") ? num(b, "total_net_liquidation_value") : num(b, "net_liquidation_value");
    a.buying_power = num(b, "total_buying_power") ? num(b, "total_buying_power") : num(b, "buying_power");
    a.cash = num(b, "total_cash_balance");
    if(b.contains("account_currency_assets") && b["account_currency_assets"].is_array())
      for(const auto &c : b["account_currency_assets"])
        if(str(c, "currency").empty() || str(c, "currency") == "USD") {
          if(!a.cash) a.cash = num(c, "cash_balance");
          if(!a.buying_power) a.buying_power = num(c, "buying_power");
          if(!a.equity) a.equity = num(c, "net_liquidation_value");
        }
    return r;
  }

  Result positions(std::vector<Position> &out) override {
    Result r = need_account();
    if(!r.ok) return r;
    J j;
    if(!(r = get("/trading/assets/positions/list", {{"account_id", account_}}, j, "positions")).ok) return r;
    for(const auto &p : items(j)) {
      Position x;
      x.symbol = str(p, "symbol");
      x.asset = str(p, "instrument_type") == "OPTION" ? "option" : "stock";
      x.qty = num(p, "quantity");
      x.avg_price = num(p, "cost_price") ? num(p, "cost_price") : num(p, "average_cost");
      x.market_value = num(p, "market_value");
      x.unrealized = num(p, "unrealized_profit_loss");
      out.push_back(x);
    }
    return r;
  }

  Result orders(std::vector<OrderState> &out, bool open_only) override {
    Result r = need_account();
    if(!r.ok) return r;
    J j;
    if(open_only) r = get("/trading/orders/open-orders/list", {{"account_id", account_}}, j, "open orders", "v2");
    else r = get("/trading/orders/history/list", {{"account_id", account_}}, j, "orders");
    if(!r.ok) return r;
    for(const auto &o : items(j)) out.push_back(state_of(o));
    return r;
  }

  // The request body's new_orders: stocks (simple, trailing stop, OCO, bracket as OTOCO) and options (one leg, or a
  // strategy of 2 to 4 legs), in the shape of Webull's OpenAPI guide (developer.webull.com: Stock Trading, Options
  // Trading). Nothing is sent here.
  Result place_request(const Order &o, Request &out) override {
    if(o.asset != "stock" && o.asset != "option") return Result::fail("OTT's Webull broker trades stocks and options", "config");
    if(o.qty <= 0 || std::floor(o.qty) != o.qty) return Result::fail("Webull takes whole shares and contracts", "config");
    if(o.side != "buy" && o.side != "sell") return Result::fail("the side is buy or sell", "config");
    if(o.order_class != "oco" && (o.type == "limit" || o.type == "stop_limit") && o.limit <= 0) return Result::fail("a limit order needs --limit", "config");
    if((o.type == "stop" || o.type == "stop_limit") && o.stop <= 0) return Result::fail("a stop order needs --stop", "config");
    if(o.type != "market" && o.type != "limit" && o.type != "stop" && o.type != "stop_limit" && o.type != "trailing_stop")
      return Result::fail("the order type is market, limit, stop, stop_limit or trailing_stop", "config");
    if(Result c = check_order_class(o); !c.ok) return c;
    if(o.tif != "day" && o.tif != "gtc") return Result::fail("Webull orders are day or gtc", "config");
    const std::string base = o.client_id.empty() ? new_client_id() : o.client_id;
    const std::string qty = std::to_string((long long)o.qty), tif = o.tif == "gtc" ? "GTC" : "DAY";
    auto order_type = [](const std::string &t) {
      return t == "market" ? "MARKET" : t == "stop" ? "STOP_LOSS" : t == "stop_limit" ? "STOP_LOSS_LIMIT" : t == "trailing_stop" ? "TRAILING_STOP_LOSS" : "LIMIT";
    };
    J orders = J::array();
    std::string category = "US_EQUITY";
    bool combo = false;
    if(o.asset == "option") {
      if(!o.order_class.empty() || o.type == "trailing_stop")
        return Result::fail("Webull: no bracket, oco or trailing stop for options (Webull's guide: equities only)", "config");
      if(o.extended) return Result::fail("options trade in the regular session only", "config");
      std::vector<Leg> legs = o.legs;
      if(legs.empty()) legs.push_back({o.symbol, o.side, o.intent, 1});
      if(legs.size() > 4) return Result::fail("a Webull option order has 1 to 4 legs", "config");
      J lj = J::array();
      std::vector<WebullLeg> parsed;
      std::string under;
      for(const auto &l : legs) {
        WebullLeg w;
        if(!webull_option_leg(l.symbol, w)) return Result::fail("not an OCC option symbol: " + l.symbol, "config");
        if(l.side != "buy" && l.side != "sell") return Result::fail("each leg's side is buy or sell", "config");
        if(l.ratio != 1) return Result::fail("Webull: each leg is 1 contract per combo (ratio 1)", "config");
        if(!under.empty() && w.underlying != under) return Result::fail("every leg has the same underlying", "config");
        under = w.underlying;
        w.side = l.side;
        parsed.push_back(w);
        lj.push_back({{"side", l.side == "buy" ? "BUY" : "SELL"}, {"quantity", qty}, {"symbol", w.underlying}, {"strike_price", w.strike},
                      {"option_expire_date", w.expiry}, {"instrument_type", "OPTION"}, {"option_type", w.call ? "CALL" : "PUT"},
                      {"market", "US"}});
      }
      const std::string strategy = webull_strategy(parsed);
      if(strategy.empty())
        return Result::fail("Webull takes these option strategies: single, vertical, straddle, strangle, calendar, diagonal, butterfly, "
                            "condor, iron butterfly, iron condor", "config");
      if(legs.size() > 1 && o.type != "limit" && o.type != "market") return Result::fail("a multi-leg order is limit or market", "config");
      J n = {{"client_order_id", base}, {"combo_type", "NORMAL"}, {"option_strategy", strategy}, {"symbol", under},
             {"instrument_type", "OPTION"}, {"market", "US"}, {"order_type", order_type(o.type)}, {"side", o.side == "buy" ? "BUY" : "SELL"},
             {"quantity", qty}, {"entrust_type", "QTY"}, {"time_in_force", tif}, {"legs", lj}};
      if(legs.size() == 1 && !legs[0].intent.empty())
        n["position_intent"] = std::string(legs[0].side == "buy" ? "BUY_TO_" : "SELL_TO_") + (legs[0].intent == "close" ? "CLOSE" : "OPEN");
      if(o.type == "limit" || o.type == "stop_limit") n["limit_price"] = price_text(o.limit);
      if(o.type == "stop" || o.type == "stop_limit") n["stop_price"] = price_text(o.stop);
      orders.push_back(n);
      category = "US_OPTION";
    } else {
      if(!o.legs.empty()) return Result::fail("Webull: stock orders have no legs", "config");
      auto stock = [&](const std::string &id, const std::string &combo_type, const std::string &type, const std::string &side) {
        return J{{"client_order_id", id}, {"combo_type", combo_type}, {"symbol", o.symbol}, {"instrument_type", "EQUITY"}, {"market", "US"},
                 {"order_type", order_type(type)}, {"side", side}, {"quantity", qty}, {"entrust_type", "QTY"}, {"time_in_force", tif},
                 {"support_trading_session", o.extended ? "ALL" : "CORE"}};
      };
      const std::string side = o.side == "buy" ? "BUY" : (o.intent == "open" ? "SHORT" : "SELL");
      // the exit pair (oco, or a bracket's OTOCO children): a limit at the take profit, a stop at the stop loss
      auto exits = [&](const std::string &combo_type, const std::string &exit_side) {
        J tp = stock(base + "t", combo_type, "limit", exit_side);
        tp["limit_price"] = price_text(o.take_profit);
        J sl = stock(base + "s", combo_type, "stop", exit_side);
        sl["stop_price"] = price_text(o.stop_loss);
        orders.push_back(tp);
        orders.push_back(sl);
      };
      if(o.order_class == "oco") {
        if(o.extended) return Result::fail("Webull: an oco trades in the regular session", "config");
        exits("OCO", o.side == "buy" ? "BUY" : "SELL");
        combo = true;
      } else {
        J n = stock(o.order_class == "bracket" ? base + "m" : base, o.order_class == "bracket" ? "MASTER" : "NORMAL", o.type, side);
        if(o.type == "limit" || o.type == "stop_limit") n["limit_price"] = price_text(o.limit);
        if(o.type == "stop" || o.type == "stop_limit") n["stop_price"] = price_text(o.stop);
        if(o.type == "trailing_stop") {   // Webull: a trailing stop is a day order; a percent is a fraction (0.02 = 2%)
          if(o.tif != "day") return Result::fail("Webull: a trailing stop is a day order", "config");
          n["trailing_type"] = o.trail_percent > 0 ? "PERCENTAGE" : "AMOUNT";
          n["trailing_stop_step"] = o.trail_percent > 0 ? dec(o.trail_percent / 100.0) : price_text(o.trail_price);
        }
        orders.push_back(n);
        if(o.order_class == "bracket") {   // the OTOCO: the entry (MASTER), then its exit pair
          if(o.extended) return Result::fail("Webull: a bracket trades in the regular session", "config");
          exits("OTOCO", o.side == "buy" ? "SELL" : "BUY");
          combo = true;
        }
      }
    }
    J b = {{"account_id", account_.empty() ? "{account}" : account_}, {"new_orders", orders}};
    if(combo) b["client_combo_order_id"] = base;
    out = Request();
    out.method = "POST";
    out.url = "https://" + host_ + "/trading/orders/place";
    out.body = b.dump();
    out.content_type = "application/json";
    out.headers.push_back({"category", category});
    return Result::good();
  }

  Result place(const Order &o, OrderState &out) override {
    if(!writable()) return refuse_write("place");
    Result r = need_account();
    if(!r.ok) return r;
    Request q;
    if(!(r = place_request(o, q)).ok) return r;
    Response x = send(q, false);
    if(!(r = from(x, "place")).ok) return r;
    auto j = J::parse(x.body, nullptr, false);
    out = OrderState();
    out.client_id = J::parse(q.body)["new_orders"][0]["client_order_id"].get<std::string>();
    out.id = j.is_discarded() ? "" : str(j, "order_id");
    out.symbol = o.symbol;
    out.side = o.side;
    out.type = o.type;
    out.status = "submitted";
    out.qty = o.qty;
    out.limit = o.limit;
    out.stop = o.stop;
    return r;
  }

  // Webull's orders are named by our client order id
  Result cancel(const std::string &client_id) override {
    if(!writable()) return refuse_write("cancel");
    Result r = need_account();
    if(!r.ok) return r;
    return post("/trading/orders/cancel", {{"account_id", account_}, {"client_order_id", client_id}}, "cancel " + client_id);
  }

  Result replace(const std::string &client_id, double qty, double limit, double stop, OrderState &out) override {
    if(!writable()) return refuse_write("replace");
    Result r = need_account();
    if(!r.ok) return r;
    J c = {{"client_order_id", client_id}};
    if(qty > 0) c["quantity"] = std::to_string((long long)qty);
    if(limit > 0) c["limit_price"] = price_text(limit);
    if(stop > 0) c["stop_price"] = price_text(stop);
    if(c.size() == 1) return Result::fail("replace: nothing to change (--qty, --limit, --stop)", "config");
    if(!(r = post("/trading/orders/replace", {{"account_id", account_}, {"modify_orders", J::array({c})}}, "replace " + client_id)).ok) return r;
    out = OrderState();
    out.client_id = client_id;
    out.status = "replaced";
    out.qty = qty;
    out.limit = limit;
    out.stop = stop;
    return r;
  }

  // The order history (GET /trading/orders/historical-orders/list, developer.webull.com: List Order History): asked a
  // week at a time (the list's default span) and paged by pagination_key; filled and partly filled orders become fills
  Result fills(const std::string &from_utc, const std::string &to_utc, std::vector<Fill> &out, std::vector<std::string> &notes) override {
    Result r = need_account();
    if(!r.ok) return r;
    ooa::Date fd, td;
    if(!ooa::parse_date(from_utc.substr(0, 10), fd) || !ooa::parse_date(to_utc.substr(0, 10), td))
      return Result::fail("fills: the dates are YYYY-MM-DD", "config");
    std::int64_t day = ooa::days_from_civil(fd), last = ooa::days_from_civil(td);
    std::set<std::string> seen;
    while(day <= last) {
      const std::int64_t end = std::min(day + 7, last + 1);
      const std::string a = ooa::date_text(ooa::civil_from_days(day)) + "T00:00:00.000Z";
      const std::string b = ooa::date_text(ooa::civil_from_days(end)) + "T00:00:00.000Z";
      std::string key, prev;
      for(int page = 0; page < 100; page++) {
        Pairs q = {{"account_id", account_}, {"start_time", a}, {"end_time", b}};
        if(!key.empty()) q.push_back({"pagination_key", key});
        J j;
        if(!recorded_ && requests_ > 0) std::this_thread::sleep_for(std::chrono::milliseconds(550));   // 2 calls a second
        if(!(r = get("/trading/orders/historical-orders/list", q, j, "order history")).ok) return r;
        const J &groups = items(j);
        for(const auto &g : groups) {
          const J &orders = g.is_object() && g.contains("orders") && g["orders"].is_array() ? g["orders"] : J::array({g});
          for(const auto &o : orders) {
            const double fq = num(o, "filled_quantity");
            if(fq <= 0) continue;
            const std::string id = str(o, "order_id").empty() ? str(o, "client_order_id") : str(o, "order_id");
            if(!id.empty() && !seen.insert(id).second) continue;   // a week's edge: the same order twice
            Fill f;
            f.order_id = id;
            f.time = str(o, "filled_time_at").empty() ? str(o, "place_time_at") : str(o, "filled_time_at");
            f.side = lower(str(o, "side"));
            f.intent = str(o, "position_intent");
            f.qty = fq;
            f.price = num(o, "filled_price");
            const J legs = o.contains("legs") && o["legs"].is_array() ? o["legs"] : J::array();
            const bool option = str(o, "instrument_type") == "OPTION" || !legs.empty();
            if(option) {
              if(legs.size() != 1) {
                notes.push_back(f.time.substr(0, 10) + " " + str(o, "symbol") + ": a " + std::to_string(legs.size()) +
                                "-leg option order filled at a net " + dec(f.price) + " (order " + id +
                                "): Webull's history has no price per leg; enter the legs by hand");
                continue;
              }
              const J &l = legs[0];
              const std::string under = str(l, "symbol").empty() ? str(o, "symbol") : str(l, "symbol");
              const std::string exp = str(l, "option_expire_date");
              const double strike = num(l, "strike_price");
              ooa::Date ed;
              if(under.empty() || !ooa::parse_date(exp.substr(0, 10), ed) || strike <= 0) {
                notes.push_back(f.time.substr(0, 10) + " " + under + ": an option fill with no expiry or strike (order " + id + "); enter it by hand");
                continue;
              }
              char occ[64];
              std::snprintf(occ, sizeof occ, "%02d%02d%02d%c%08lld", ed.year % 100, ed.month, ed.day, str(l, "option_type") == "PUT" ? 'P' : 'C',
                            static_cast<long long>(std::llround(strike * 1000)));
              f.asset = "option";
              f.underlying = under;
              f.symbol = under + occ;
              f.multiplier = num(l, "option_contract_multiplier") > 0 ? num(l, "option_contract_multiplier") : 100;
              if(!str(l, "side").empty()) f.side = lower(str(l, "side"));
            } else {
              f.symbol = str(o, "symbol");
            }
            out.push_back(f);
          }
        }
        prev = key;
        key = str(j, "pagination_key");
        if(groups.empty() || key.empty() || key == prev) break;
      }
      day = end;
    }
    std::stable_sort(out.begin(), out.end(), [](const Fill &x, const Fill &y) { return x.time < y.time; });
    return Result::good();
  }

  // Webull's market-data watch lists (GET /market-data/watchlists/list, POST .../create {name} -> watchlist_id,
  // POST .../instruments/add {watchlist_id, instruments [{symbol, category US_STOCK}]}): up to 20 lists and 1,000
  // symbols in all; no options
  Result watchlist(const std::string &name, const std::vector<std::string> &symbols, std::string &id, bool &made) override {
    id.clear();
    made = false;
    if(!writable()) return refuse_write("a watch list");
    if(name.empty() || name.size() > 64) return Result::fail("a watch list name is 1 to 64 characters", "config");
    if(symbols.empty()) return Result::fail("no symbols for the watch list", "config");
    J lists;
    Result r = get("/market-data/watchlists/list", {}, lists, "watch lists");
    if(!r.ok) return r;
    for(const auto &w : items(lists))
      if(str(w, "name") == name) id = str(w, "watchlist_id");
    if(id.empty()) {
      J out;
      if(!(r = post_json("/market-data/watchlists/create", J{{"name", name}}, out, "watch list create")).ok) return r;
      id = str(out, "watchlist_id");
      if(id.empty() && out.contains("data") && out["data"].is_object()) id = str(out["data"], "watchlist_id");
      if(id.empty()) return Result::fail("watch list create: no watchlist_id in the answer", "infra");
      made = true;
    }
    J ins = J::array();
    for(const auto &sym : symbols) ins.push_back({{"symbol", sym}, {"category", "US_STOCK"}});
    J out;
    return post_json("/market-data/watchlists/instruments/add", J{{"watchlist_id", id}, {"instruments", ins}}, out, "watch list add");
  }

protected:
  Result sign(Request &r) override {
    const std::string rec = mode_ == "live" ? "webull_live" : "webull_paper";
    std::string app, secret, token;
    if(!key(rec, "username", app) || !key(rec, "password", secret))
      return Result::fail("no key " + rec + " (ott keys set " + rec + ": the app key as the username, the app secret as the password)", "auth");
    key(rec, "notes", token);
    const std::string path = path_of(r.url);
    Pairs query = query_of(r.url);
    Pairs extra;
    for(auto it = r.headers.begin(); it != r.headers.end();) {   // a place's category goes in the signed headers
      extra.push_back(*it);
      it = r.headers.erase(it);
    }
    const std::string ts = ooa::date_text(ooa::civil_from_days(now_s() / 86400)) + "T" + hms(now_s() % 86400) + "Z";
    const std::string nonce = uuid4();
    Pairs sign = {{"x-app-key", app}, {"x-timestamp", ts}, {"x-signature-version", "1.0"}, {"x-signature-algorithm", "HMAC-SHA256"},
                  {"x-signature-nonce", nonce}, {"host", host_}};
    for(const auto &q : query) {
      auto it = std::find_if(sign.begin(), sign.end(), [&](const auto &p) { return p.first == q.first; });
      if(it != sign.end()) it->second += "&" + q.second;
      else sign.push_back(q);
    }
    const std::string sig = webull_signature(path, sign, r.body, secret, nullptr);
    r.headers.push_back({"Accept", "*/*"});
    r.headers.push_back({"x-version", version_});
    for(const auto &e : extra) r.headers.push_back(e);
    r.headers.push_back({"x-app-key", app});
    r.headers.push_back({"x-timestamp", ts});
    r.headers.push_back({"x-signature-version", "1.0"});
    r.headers.push_back({"x-signature-algorithm", "HMAC-SHA256"});
    r.headers.push_back({"x-signature-nonce", nonce});
    r.headers.push_back({"x-signature", sig});
    if(!token.empty()) r.headers.push_back({"x-access-token", token});
    r.headers.push_back({"x-webull-client-source", "sdk"});
    for(std::string *s : {&app, &secret, &token})
      for(char &c : *s) c = 0;
    return Result::good();
  }

private:
  static std::int64_t now_s() { return ooa::SimClock::system_wall() / 1000000000LL; }
  static std::string hms(std::int64_t s) {
    char b[16];
    std::snprintf(b, sizeof b, "%02d:%02d:%02d", (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
    return b;
  }
  static std::string path_of(const std::string &url) {
    auto s = url.find("://");
    std::string p = s == std::string::npos ? url : url.substr(url.find('/', s + 3));
    return p.substr(0, p.find('?'));
  }
  static std::string unquote(const std::string &v) {   // %XX back to the byte (get() quotes each value)
    std::string o;
    for(std::size_t i = 0; i < v.size(); i++)
      if(v[i] == '%' && i + 2 < v.size() && std::isxdigit(static_cast<unsigned char>(v[i + 1])) && std::isxdigit(static_cast<unsigned char>(v[i + 2]))) {
        o += static_cast<char>(std::stoi(v.substr(i + 1, 2), nullptr, 16));
        i += 2;
      } else {
        o += v[i];
      }
    return o;
  }
  static Pairs query_of(const std::string &url) {   // our own queries: the values as given to get()
    Pairs out;
    auto q = url.find('?');
    if(q == std::string::npos) return out;
    std::string rest = url.substr(q + 1);
    std::size_t at = 0;
    while(at <= rest.size()) {
      std::size_t amp = rest.find('&', at);
      std::string kv = rest.substr(at, amp == std::string::npos ? std::string::npos : amp - at);
      auto eq = kv.find('=');
      if(!kv.empty()) out.push_back({kv.substr(0, eq), eq == std::string::npos ? "" : unquote(kv.substr(eq + 1))});
      if(amp == std::string::npos) break;
      at = amp + 1;
    }
    return out;
  }
  static std::string mask(const std::string &n) { return n.size() > 4 ? std::string(n.size() - 4, '*') + n.substr(n.size() - 4) : n; }
  Result get(const std::string &path, const Pairs &query, J &out, const std::string &what, const std::string &version = "v3") {
    Request q;
    q.url = "https://" + host_ + path;
    for(std::size_t i = 0; i < query.size(); i++) q.url += (i ? "&" : "?") + query[i].first + "=" + webull_quote(query[i].second);
    version_ = version;
    Response x = send(q, true);
    version_ = "v3";
    Result r = from(x, what);
    if(!r.ok) return r;
    out = J::parse(x.body, nullptr, false);
    if(out.is_discarded()) return Result::fail(what + ": not JSON", "infra");
    return r;
  }
  Result post(const std::string &path, const J &body, const std::string &what) {
    Request q;
    q.method = "POST";
    q.url = "https://" + host_ + path;
    q.body = body.dump();
    q.content_type = "application/json";
    return from(send(q, false), what);
  }
  Result post_json(const std::string &path, const J &body, J &out, const std::string &what) {
    Request q;
    q.method = "POST";
    q.url = "https://" + host_ + path;
    q.body = body.dump();
    q.content_type = "application/json";
    Response x = send(q, false);
    Result r = from(x, what);
    if(!r.ok) return r;
    out = J::parse(x.body, nullptr, false);
    if(out.is_discarded()) out = J::object();
    return r;
  }
  Result need_account() {
    if(!account_.empty()) return Result::good();
    J j;
    Result r = get("/trading/accounts/list", {}, j, "account list");
    if(!r.ok) return r;
    const J &a = items(j);
    if(a.empty()) return Result::fail("account list: no accounts for this app key", "config");
    account_ = str(a[0], "account_id");
    std::string t;
    for(const char *k : {"account_type", "account_class", "account_category", "type"}) t += str(a[0], k);
    for(char &c : t) c = (char)std::toupper((unsigned char)c);
    type_ = t.find("MARGIN") != std::string::npos ? "margin" : "cash";
    return r;
  }

  std::string host_, account_, type_ = "cash", version_ = "v3";

};

}  // namespace

std::unique_ptr<Broker> make_webull(const std::string &mode, KeyReader keys, Transport &t) {
  return std::make_unique<Webull>(mode, std::move(keys), t);
}

}  // namespace ott::broker
