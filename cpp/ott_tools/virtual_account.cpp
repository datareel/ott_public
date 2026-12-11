// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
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
// The virtual account (virtual_account.h).
// ----------------------------------------------------------- //
#include "virtual_account.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "json_writer.h"
#include "market_views.h"

namespace ott {

Timestamp OrderLog::last_time() const {
  Timestamp t = INT64_MIN;
  for(const auto &o : orders) t = std::max(t, o.first);
  for(const auto &c : cancels) t = std::max(t, c.first);
  return t;
}

bool load_order_log(const Workspace &ws, OrderLog &out, std::string *error) {
  out = OrderLog();
  if(std::ifstream(ws.orders_csv()).good() && !ooa::load_orders_csv(ws.orders_csv(), out.orders, error)) return false;
  std::ifstream in(ws.cancels_csv());
  std::string line;
  long n = 0;
  while(in && std::getline(in, line)) {
    n++;
    if(line.empty() || line.rfind("time,", 0) == 0 || line[0] == '#') continue;
    auto comma = line.find(',');
    char *end = nullptr;
    long long ts = std::strtoll(line.c_str(), &end, 10);
    unsigned long long id = comma == std::string::npos ? 0 : std::strtoull(line.c_str() + comma + 1, nullptr, 10);
    if(comma == std::string::npos || end != line.c_str() + comma || id == 0) {
      if(error) *error = ws.cancels_csv() + ":" + std::to_string(n) + ": expected time,order_id";
      return false;
    }
    out.cancels.emplace_back(ts, id);
  }
  return true;
}

std::string instrument_of(const std::string &symbol) {
  ooa::OccSymbol occ;
  if(classify(symbol, &occ) == AssetKind::Option) return ooa::Session::option_instrument(occ);
  return ooa::Session::stock_instrument(symbol);
}

std::string to_submit(const Ticket &t, std::int64_t position, ooa::OrderSubmit &out) {
  out = ooa::OrderSubmit();
  if(t.qty <= 0) return "quantity must be a whole number above 0";
  if(t.limit < 0 || t.stop < 0) return "prices must be above 0";
  ooa::OccSymbol occ;
  AssetKind kind = classify(t.symbol, &occ);
  if(t.symbol.empty()) return "no symbol";
  if(kind == AssetKind::Crypto) return t.symbol + " trades in the crypto account (crypto_account.h), not the stock account";
  if(kind == AssetKind::Option) out.contract = occ;
  else out.stock = t.symbol;
  if(t.action == "buy") {
    if(position < 0 && t.qty > -position)
      return "buy " + std::to_string(t.qty) + " is more than the short position of " + std::to_string(-position) +
             ": cover it first, then buy";
    out.intent = position < 0 ? "BTC" : "BTO";
  } else if(t.action == "sell") {
    if(position <= 0) return "no long position to sell (use short to open a short)";
    if(t.qty > position) return "sell " + std::to_string(t.qty) + " is more than the long position of " + std::to_string(position);
    out.intent = "STC";
  } else if(t.action == "short") {
    if(position > 0) return "the position is long: sell it before opening a short";
    out.intent = "STO";
  } else if(t.action == "cover") {
    if(position >= 0) return "no short position to cover";
    if(t.qty > -position) return "cover " + std::to_string(t.qty) + " is more than the short position of " + std::to_string(-position);
    out.intent = "BTC";
  } else {
    return "action must be buy, sell, short or cover";
  }
  out.side = (out.intent == "BTO" || out.intent == "BTC") ? ooa::Side::Buy : ooa::Side::Sell;
  out.quantity = t.qty;
  out.limit = t.limit;
  out.stop = t.stop;
  if(t.stop > 0) {
    if(kind != AssetKind::Option) return "stop orders are for options in this phase (stocks and crypto: market or limit)";
    out.type = t.limit > 0 ? "stop_limit" : "stop";
  } else {
    out.type = t.limit > 0 ? "limit" : "market";
  }
  out.tif = !t.tif.empty() ? t.tif : (kind == AssetKind::Crypto ? "GTC" : "DAY");
  if(out.tif != "DAY" && out.tif != "GTC") return "time in force must be DAY or GTC";
  out.tag = t.tag;
  out.decision.emplace_back("source", "ott");
  out.decision.emplace_back("action", t.action);
  return "";
}

std::string order_row(Timestamp ts, const ooa::OrderSubmit &o) {
  if(!o.legs.empty()) return ooa::orders_csv_row(ts, o);   // a combo: COMBO,BTO:SYM*1|STO:SYM*1
  std::string dec;
  for(const auto &kv : o.decision) dec += (dec.empty() ? "" : ";") + kv.first + "=" + kv.second;
  std::string sym = o.stock.empty() ? o.contract.to_compact() : "S:" + o.stock;
  std::string type = !o.type.empty() ? o.type : (o.limit != 0 ? "limit" : "market");
  return std::to_string(ts) + "," + o.intent + "," + sym + "," + std::to_string(o.quantity) + "," + type + "," +
         (o.limit != 0 ? ooa::money_text(o.limit) : "") + "," + o.tif + "," + o.tag + "," + dec + "," +
         (o.stop > 0 ? ooa::money_text(o.stop) : "");
}

std::string combo_submit(const std::string &legs, std::int64_t qty, Price net, const std::string &tif,
                         const std::string &tag, ooa::OrderSubmit &out) {
  out = ooa::OrderSubmit();
  if(qty <= 0) return "quantity must be a whole number above 0";
  std::size_t p = 0;
  while(p <= legs.size()) {
    std::size_t q = legs.find('|', p);
    std::string l = legs.substr(p, q == std::string::npos ? std::string::npos : q - p);
    std::size_t colon = l.find(':'), star = l.find('*');
    if(colon == std::string::npos) return "combo leg \"" + l + "\": expected INTENT:OCC[*RATIO] (BTO:AAPL270115C00200000*1)";
    ooa::OrderLegSpec leg;
    leg.intent = l.substr(0, colon);
    for(char &ch : leg.intent) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    if(leg.intent != "BTO" && leg.intent != "STO" && leg.intent != "BTC" && leg.intent != "STC")
      return "combo leg \"" + l + "\": the intent must be BTO, STO, BTC or STC";
    std::string sym = l.substr(colon + 1, star == std::string::npos ? std::string::npos : star - colon - 1);
    for(char &ch : sym) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    ooa::OccSymbol occ;
    if(classify(sym, &occ) != AssetKind::Option) return "combo leg \"" + l + "\": " + sym + " is not an OCC option symbol";
    leg.contract = occ;
    if(star != std::string::npos) {
      char *end = nullptr;
      long r = std::strtol(l.c_str() + star + 1, &end, 10);
      if(!end || *end || r <= 0 || r > 100) return "combo leg \"" + l + "\": the ratio must be 1 to 100";
      leg.ratio = static_cast<int>(r);
    }
    out.legs.push_back(leg);
    if(q == std::string::npos) break;
    p = q + 1;
  }
  if(out.legs.size() < 2 || out.legs.size() > 4) return "a combo has 2 to 4 legs";
  out.intent = "COMBO";
  out.contract = out.legs.front().contract;
  out.quantity = qty;
  out.limit = net;
  out.type = net != 0 ? "limit" : "market";
  out.tif = tif.empty() ? "DAY" : tif;
  if(out.tif != "DAY" && out.tif != "GTC") return "time in force must be DAY or GTC";
  out.tag = tag;
  out.decision.emplace_back("source", "ott");
  out.decision.emplace_back("action", "combo");
  return "";
}

namespace {
bool append_line(const std::string &path, const std::string &header, const std::string &row, std::string *error) {
  bool exists = std::ifstream(path).good();
  std::ofstream out(path, std::ios::app);
  if(out && !exists) out << header << "\n";
  if(!(out << row << "\n") || !out.flush()) {
    if(error) *error = "cannot write " + path;
    return false;
  }
  return true;
}
}  // namespace

bool append_order(const Workspace &ws, Timestamp ts, const ooa::OrderSubmit &o, std::string *error) {
  if(o.tag.find(',') != std::string::npos) {
    if(error) *error = "the tag may not hold a comma";
    return false;
  }
  return append_line(ws.orders_csv(), ooa::orders_csv_header(), order_row(ts, o), error);
}

bool append_cancel(const Workspace &ws, Timestamp ts, std::uint64_t order_id, std::string *error) {
  return append_line(ws.cancels_csv(), "time,order_id", std::to_string(ts) + "," + std::to_string(order_id), error);
}

ooa::SessionConfig session_config(const AccountSettings &s) {
  ooa::SessionConfig c;
  c.starting_cash = s.starting_cash;
  c.account_type = s.type;
  c.fees.per_contract = s.per_contract;
  c.fees.per_share = s.per_share;
  c.borrow_default_rate = s.borrow_rate;
  c.borrow_rates = s.borrow_rates;
  return c;
}

bool replay(const std::vector<ooa::MarketRecord> &rows, const OrderLog &log, const AccountSettings &settings,
            Timestamp until, std::ostream &journal, const std::function<void(ooa::Session &)> &after,
            std::string *error) {
  Timestamp start = INT64_MAX;
  if(!rows.empty()) start = rows.front().ts;
  for(const auto &o : log.orders) start = std::min(start, o.first);
  if(start == INT64_MAX) {
    if(error) *error = "no market data and no orders (import quotes with: ott data import --csv FILE)";
    return false;
  }
  ooa::Session s(session_config(settings), journal, start);
  for(const auto &o : log.orders)
    if(o.first <= until) s.schedule_order(o.first, o.second);
  for(const auto &c : log.cancels)
    if(c.first <= until) s.schedule_cancel(c.first, c.second);
  std::vector<ooa::MarketRecord> upto;
  upto.reserve(rows.size());
  for(const auto &r : rows)
    if(r.ts <= until) upto.push_back(r);
  ooa::VectorSource src(std::move(upto));
  s.run(src, until);
  if(after) after(s);
  return true;
}

}  // namespace ott
