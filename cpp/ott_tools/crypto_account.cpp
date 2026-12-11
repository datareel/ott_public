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
// The virtual crypto account (crypto_account.h).
// ----------------------------------------------------------- //
#include "crypto_account.h"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "calendar.h"
#include "market_views.h"

namespace ott {

using ooa::JsonObj;
using ooa::money_text;

// ---- quantities and money ----------------------------------------------------------------------------------------

bool parse_qty(const std::string &text, Qty &out) {
  if(text.empty()) return false;
  std::size_t i = 0;
  Qty whole = 0, frac = 0;
  int digits = 0;
  bool any = false;
  for(; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])); i++) {
    if(whole > (LLONG_MAX / kQtyScale) / 10) return false;
    whole = whole * 10 + (text[i] - '0');
    any = true;
  }
  if(i < text.size() && text[i] == '.') {
    for(i++; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])); i++) {
      if(++digits > 8) return false;
      frac = frac * 10 + (text[i] - '0');
      any = true;
    }
  }
  if(!any || i != text.size()) return false;
  for(int d = digits; d < 8; d++) frac *= 10;
  out = whole * kQtyScale + frac;
  return true;
}

std::string qty_text(Qty q) {
  std::string sign = q < 0 ? "-" : "";
  if(q < 0) q = -q;
  std::string s = std::to_string(q / kQtyScale);
  Qty f = q % kQtyScale;
  if(f) {
    std::string fs = std::to_string(f);
    fs = std::string(8 - fs.size(), '0') + fs;
    while(!fs.empty() && fs.back() == '0') fs.pop_back();
    s += "." + fs;
  }
  return sign + s;
}

Price notional(Qty q, Price px) {
  bool neg = (q < 0) != (px < 0);
  std::int64_t a = q < 0 ? -q : q, b = px < 0 ? -px : px;
  // a x b / 1e8 without overflow: (whole coins x price) + (the fraction x price) / 1e8, rounded half up
  std::int64_t whole = (a / kQtyScale) * b;
  std::int64_t rest = (a % kQtyScale) * b;   // < 1e8 x price: fits for any price under $92 billion
  std::int64_t r = whole + rest / kQtyScale + ((rest % kQtyScale) * 2 >= kQtyScale ? 1 : 0);
  return neg ? -r : r;
}

CryptoKind crypto_kind(const std::string &symbol, ooa::Date *expiry) {
  auto dash = symbol.find('-');
  if(dash == std::string::npos || dash == 0 || dash + 1 >= symbol.size()) return CryptoKind::NotCrypto;
  std::string tail = symbol.substr(dash + 1);
  if(tail == "PERP") return CryptoKind::Perpetual;
  if(tail.size() == 8 && std::all_of(tail.begin(), tail.end(), [](char c) { return std::isdigit(static_cast<unsigned char>(c)); })) {
    ooa::Date d{std::atoi(tail.substr(0, 4).c_str()), std::atoi(tail.substr(4, 2).c_str()), std::atoi(tail.substr(6, 2).c_str())};
    if(!ooa::valid_date(d)) return CryptoKind::NotCrypto;
    if(expiry) *expiry = d;
    return CryptoKind::Dated;
  }
  return CryptoKind::Spot;
}

std::string spot_pair_of(const std::string &symbol) {
  CryptoKind k = crypto_kind(symbol);
  if(k == CryptoKind::Perpetual || k == CryptoKind::Dated) return symbol.substr(0, symbol.find('-')) + "-USD";
  return symbol;
}

namespace {
const char *kind_text(CryptoKind k) {
  switch(k) {
  case CryptoKind::Spot: return "spot";
  case CryptoKind::Perpetual: return "perpetual";
  case CryptoKind::Dated: return "dated";
  default: return "?";
  }
}
Price rate_of(Price n, double rate) { return static_cast<Price>(std::llround(static_cast<double>(n) * rate)); }
const std::int64_t kFundingStep = 8LL * 3600 * 1000000000LL;   // 8 hours in ns
Timestamp expiry_time(const ooa::Date &d) { return ooa::eastern_to_utc(d, 16, 0); }
}  // namespace

// ---- the session -------------------------------------------------------------------------------------------------

CryptoSession::CryptoSession(CryptoConfig cfg, std::ostream &journal) : cfg_(std::move(cfg)), out_(journal) {
  cash_ = cfg_.starting_cash;
}

void CryptoSession::journal(const char *event, const JsonObj &f) {
  JsonObj rec;
  rec.add("time", ooa::eastern_iso(now_)).add("event", event).add("ts", static_cast<std::int64_t>(now_));
  std::string body = f.dump(), line = rec.dump();
  if(body.size() > 2) line = line.substr(0, line.size() - 1) + ", " + body.substr(1);
  out_ << line << '\n';
}

const CryptoOrder *CryptoSession::order(std::uint64_t id) const {
  for(const CryptoOrder &o : orders_)
    if(o.id == id) return &o;
  return nullptr;
}

Qty CryptoSession::spot_qty(const std::string &symbol) const {
  auto it = spot_.find(symbol);
  Qty q = 0;
  if(it != spot_.end())
    for(const CryptoLot &l : it->second) q += l.qty;
  return q;
}

Qty CryptoSession::future_qty(const std::string &symbol) const {
  auto it = futures_.find(symbol);
  return it == futures_.end() ? 0 : it->second.qty;
}

bool CryptoSession::price_for(const std::string &symbol, bool buy, Price &out) const {
  auto it = quotes_.find(symbol);
  if(it == quotes_.end()) it = quotes_.find(spot_pair_of(symbol));
  if(it == quotes_.end()) return false;
  const Quote &q = it->second;
  if(q.bid > 0 && q.ask > 0) {
    out = buy ? q.ask : q.bid;
    return true;
  }
  if(q.last <= 0) return false;
  Price half = std::max<Price>(100, q.last / 2000);   // as OOA's stock fills
  out = buy ? q.last + half : std::max<Price>(q.last - half, 1);
  return true;
}

Price CryptoSession::mark_of(const std::string &symbol) const {
  auto it = quotes_.find(symbol);
  if(it == quotes_.end()) it = quotes_.find(spot_pair_of(symbol));
  if(it == quotes_.end()) return 0;
  const Quote &q = it->second;
  if(q.last > 0) return q.last;
  return q.bid > 0 && q.ask > 0 ? (q.bid + q.ask) / 2 : 0;
}

Price CryptoSession::liquidation_price(const FuturePosition &p) const {
  if(p.qty == 0) return 0;
  const double m = cfg_.maint_fraction / p.leverage;
  const double q = static_cast<double>(p.qty < 0 ? -p.qty : p.qty) / kQtyScale;
  const double entry = static_cast<double>(p.entry), margin = static_cast<double>(p.margin);
  double liq = p.qty > 0 ? (entry * q - margin) / (q * (1 - m)) : (entry * q + margin) / (q * (1 + m));
  return liq <= 0 ? 0 : static_cast<Price>(std::llround(liq));
}

std::string CryptoSession::validate(const CryptoOrder &o, Price px, Price fee) const {
  ooa::Date exp;
  CryptoKind k = crypto_kind(o.symbol, &exp);
  if(k == CryptoKind::NotCrypto) return o.symbol + " is not a crypto pair or future";
  if(o.qty <= 0) return "quantity must be above 0";
  const Price n = notional(o.qty, px);
  if(k == CryptoKind::Spot) {
    if(o.action == "buy") {
      if(cash_ < n + fee) return "insufficient cash (need " + money_text(n + fee) + ", have " + money_text(cash_) + ")";
      return "";
    }
    if(o.action == "sell") {
      Qty have = spot_qty(o.symbol);
      if(have < o.qty) return "not enough " + o.symbol + " to sell (have " + qty_text(have) + ")";
      return "";
    }
    if(o.action == "short" || o.action == "cover")
      return "spot crypto cannot be sold short: trade a future (" + o.symbol.substr(0, o.symbol.find('-')) + "-PERP)";
    return "action must be buy, sell, short or cover";
  }
  if(k == CryptoKind::Dated && now_ >= expiry_time(exp)) return o.symbol + " has expired";
  if(o.leverage < 1 || o.leverage > cfg_.max_leverage)
    return "leverage must be 1 to " + std::to_string(cfg_.max_leverage);
  auto it = futures_.find(o.symbol);
  FuturePosition p = it == futures_.end() ? FuturePosition() : it->second;
  bool opens = false;
  if(o.action == "buy") {
    if(p.qty < 0 && o.qty > -p.qty) return "buy " + qty_text(o.qty) + " is more than the short of " + qty_text(-p.qty) + ": cover it first";
    opens = p.qty >= 0;
  } else if(o.action == "sell") {
    if(p.qty <= 0) return "no long " + o.symbol + " to sell (use short to open a short)";
    if(o.qty > p.qty) return "sell " + qty_text(o.qty) + " is more than the long of " + qty_text(p.qty);
  } else if(o.action == "short") {
    if(p.qty > 0) return "the position is long: sell it before opening a short";
    opens = true;
  } else if(o.action == "cover") {
    if(p.qty >= 0) return "no short " + o.symbol + " to cover";
    if(o.qty > -p.qty) return "cover " + qty_text(o.qty) + " is more than the short of " + qty_text(-p.qty);
  } else {
    return "action must be buy, sell, short or cover";
  }
  if(opens) {
    if(p.qty != 0 && p.leverage != o.leverage)
      return "the position is at " + std::to_string(p.leverage) + "x: add to it at the same leverage";
    Price margin = n / o.leverage;
    if(cash_ < margin + fee)
      return "insufficient cash for the margin (need " + money_text(margin + fee) + ", have " + money_text(cash_) + ")";
  } else if(cash_ + (p.margin) < fee) {
    return "insufficient cash for the fee";
  }
  return "";
}

std::string CryptoSession::preview(const CryptoOrder &o, Price &est_price, Price &est_fee, Price &margin) const {
  est_price = est_fee = margin = 0;
  bool buy = o.action == "buy" || o.action == "cover";
  Price px = 0;
  if(!price_for(o.symbol, buy, px)) return "no price for " + o.symbol;
  if(o.limit > 0 && (buy ? px > o.limit : px < o.limit)) px = o.limit;   // rests: fills at the limit or better
  CryptoKind k = crypto_kind(o.symbol);
  const Price n = notional(o.qty, px);
  bool resting = o.limit > 0 && px == o.limit;
  est_fee = rate_of(n, k == CryptoKind::Spot ? (resting ? cfg_.maker_fee : cfg_.taker_fee) : cfg_.futures_fee);
  est_price = px;
  if(k != CryptoKind::Spot && (o.action == "short" || (o.action == "buy" && future_qty(o.symbol) >= 0)))
    margin = n / std::max(1, o.leverage);
  return validate(o, px, est_fee);
}

void CryptoSession::fill(CryptoOrder &o, Price px, bool taker) {
  CryptoKind k = crypto_kind(o.symbol);
  const Price n = notional(o.qty, px);
  Price fee = rate_of(n, k == CryptoKind::Spot ? (taker ? cfg_.taker_fee : cfg_.maker_fee) : cfg_.futures_fee);
  std::string why = validate(o, px, fee);
  if(!why.empty()) {
    o.state = "rejected";
    o.reason = why;
    journal("rejected", JsonObj().add("order_id", o.id).add("reason", why));
    return;
  }
  if(k == CryptoKind::Spot) fill_spot(o, px, fee);
  else fill_future(o, px, fee);
}

void CryptoSession::fill_spot(CryptoOrder &o, Price px, Price fee) {
  const Price n = notional(o.qty, px);
  Price realized = 0;
  if(o.action == "buy") {
    cash_ -= n + fee;
    spot_[o.symbol].push_back(CryptoLot{o.qty, px, now_});
  } else {
    auto &lots = spot_[o.symbol];
    Qty left = o.qty;
    Price basis = 0;
    while(left > 0 && !lots.empty()) {
      CryptoLot &l = lots.front();
      Qty take = std::min(left, l.qty);
      basis += notional(take, l.price);
      l.qty -= take;
      left -= take;
      if(l.qty == 0) lots.pop_front();   // a part taken: the rest of the lot keeps its price
    }
    if(lots.empty()) spot_.erase(o.symbol);
    cash_ += n - fee;
    realized = n - basis;
    realized_ += realized;
  }
  fees_ += fee;
  o.state = "filled";
  o.filled = o.qty;
  o.avg_price = px;
  o.fee = fee;
  journal("fill", JsonObj()
                      .add("order_id", o.id)
                      .add("symbol", o.symbol)
                      .add("kind", "spot")
                      .add("action", o.action)
                      .add("qty", qty_text(o.qty))
                      .money("price", px)
                      .money("notional", n)
                      .money("fee", fee)
                      .money("realized", realized)
                      .money("cash", cash_)
                      .add("position", qty_text(spot_qty(o.symbol))));
}

void CryptoSession::fill_future(CryptoOrder &o, Price px, Price fee) {
  FuturePosition &p = futures_[o.symbol];
  const bool opens = o.action == "short" || (o.action == "buy" && p.qty >= 0);
  const Qty signed_qty = (o.action == "buy" || o.action == "cover") ? o.qty : -o.qty;
  Price realized = 0;
  if(opens) {
    const Price n = notional(o.qty, px);
    const Price margin = n / o.leverage;
    Qty newq = p.qty + signed_qty;
    double old_n = static_cast<double>(notional(p.qty < 0 ? -p.qty : p.qty, p.entry));
    double avg = (old_n + static_cast<double>(n)) * kQtyScale / static_cast<double>(newq < 0 ? -newq : newq);
    p.entry = static_cast<Price>(std::llround(avg));
    p.qty = newq;
    p.leverage = o.leverage;
    p.margin += margin;
    cash_ -= margin + fee;
  } else {
    const Qty close = o.qty;   // a reduce (validate checked it is not more than the position)
    const Qty absq = p.qty < 0 ? -p.qty : p.qty;
    Price released = close == absq ? p.margin
                                   : static_cast<Price>(std::llround(static_cast<double>(p.margin) * close / absq));
    // P&L: long gains when the price rises, short when it falls
    realized = p.qty > 0 ? notional(close, px) - notional(close, p.entry) : notional(close, p.entry) - notional(close, px);
    p.margin -= released;
    p.qty += signed_qty;
    cash_ += released + realized - fee;
    realized_ += realized;
  }
  fees_ += fee;
  p.liq_price = liquidation_price(p);
  o.state = "filled";
  o.filled = o.qty;
  o.avg_price = px;
  o.fee = fee;
  journal("fill", JsonObj()
                      .add("order_id", o.id)
                      .add("symbol", o.symbol)
                      .add("kind", kind_text(crypto_kind(o.symbol)))
                      .add("action", o.action)
                      .add("qty", qty_text(o.qty))
                      .money("price", px)
                      .add("leverage", p.leverage)
                      .money("fee", fee)
                      .money("realized", realized)
                      .money("margin", p.margin)
                      .money("liquidation_price", p.liq_price)
                      .money("cash", cash_)
                      .add("position", qty_text(p.qty)));
  if(p.qty == 0) futures_.erase(o.symbol);
}

void CryptoSession::on_order(CryptoOrder &o, bool at_entry) {
  const bool buy = o.action == "buy" || o.action == "cover";
  Price px = 0;
  if(at_entry) {
    journal("order", JsonObj()
                         .add("order_id", o.id)
                         .add("symbol", o.symbol)
                         .add("action", o.action)
                         .add("qty", qty_text(o.qty))
                         .raw("limit", o.limit ? money_text(o.limit) : "null")
                         .add("leverage", o.leverage)
                         .add("tif", o.tif)
                         .add("tag", o.tag));
    if(!price_for(o.symbol, buy, px)) {
      o.state = "rejected";
      o.reason = "no price for " + o.symbol;
      journal("rejected", JsonObj().add("order_id", o.id).add("reason", o.reason));
      return;
    }
    // The checks at entry: a resting limit must pass them too (at its limit)
    Price check_px = o.limit > 0 && (buy ? px > o.limit : px < o.limit) ? o.limit : px;
    std::string why = validate(o, check_px, 0);
    if(!why.empty()) {
      o.state = "rejected";
      o.reason = why;
      journal("rejected", JsonObj().add("order_id", o.id).add("reason", why));
      return;
    }
    o.state = "accepted";
    journal("accepted", JsonObj().add("order_id", o.id));
  } else if(!price_for(o.symbol, buy, px)) {
    return;
  }
  if(o.limit > 0 && (buy ? px > o.limit : px < o.limit)) {
    if(at_entry && o.tif == "IOC") {
      o.state = "cancelled";
      o.reason = "IOC: not marketable";
      journal("cancelled", JsonObj().add("order_id", o.id).add("reason", o.reason));
    }
    return;
  }
  fill(o, px, at_entry);
}

void CryptoSession::work_resting() {
  for(CryptoOrder &o : orders_)
    if(o.state == "accepted") on_order(o, false);
}

void CryptoSession::on_print(const MarketRecord &r) {
  Quote &q = quotes_[r.underlying];
  q.bid = r.bid;
  q.ask = r.ask;
  if(r.last > 0) q.last = r.last;
  else if(r.bid > 0 && r.ask > 0) q.last = (r.bid + r.ask) / 2;
}

void CryptoSession::check_liquidations() {
  for(auto it = futures_.begin(); it != futures_.end();) {
    FuturePosition &p = it->second;
    Price mark = mark_of(it->first);
    bool hit = mark > 0 && p.liq_price > 0 && (p.qty > 0 ? mark <= p.liq_price : mark >= p.liq_price);
    if(!hit) {
      ++it;
      continue;
    }
    const Qty absq = p.qty < 0 ? -p.qty : p.qty;
    Price pnl = p.qty > 0 ? notional(absq, p.liq_price) - notional(absq, p.entry) : notional(absq, p.entry) - notional(absq, p.liq_price);
    Price left = p.margin + pnl;   // the maintenance margin left: kept as the liquidation fee
    realized_ += pnl;
    fees_ += left;
    journal("liquidation", JsonObj()
                               .add("symbol", it->first)
                               .add("qty", qty_text(p.qty))
                               .money("entry", p.entry)
                               .money("mark", mark)
                               .money("liquidation_price", p.liq_price)
                               .money("realized", pnl)
                               .money("liquidation_fee", left)
                               .money("margin_lost", p.margin)
                               .money("cash", cash_));
    it = futures_.erase(it);
  }
}

void CryptoSession::funding_until(Timestamp t) {
  if(next_funding_ == 0) next_funding_ = (t / kFundingStep + 1) * kFundingStep;
  while(next_funding_ <= t) {
    Timestamp keep = now_;
    now_ = next_funding_;
    for(auto &kv : futures_) {
      if(crypto_kind(kv.first) != CryptoKind::Perpetual) continue;
      FuturePosition &p = kv.second;
      Price mark = mark_of(kv.first);
      if(mark <= 0) continue;
      auto r = cfg_.funding_rates.find(kv.first);
      double rate = r != cfg_.funding_rates.end() ? r->second : cfg_.funding_rate;
      Price pay = rate_of(notional(p.qty, mark), rate);   // + the long pays, - the long receives
      p.margin -= pay;
      p.funding_paid += pay;
      funding_ += pay;
      p.liq_price = liquidation_price(p);
      journal("funding", JsonObj()
                             .add("symbol", kv.first)
                             .add("qty", qty_text(p.qty))
                             .money("mark", mark)
                             .add("rate", rate)
                             .money("paid", pay)
                             .money("margin", p.margin)
                             .money("liquidation_price", p.liq_price));
    }
    check_liquidations();
    now_ = std::max(keep, now_);
    next_funding_ += kFundingStep;
  }
}

void CryptoSession::settle_dated(Timestamp t) {
  for(auto it = futures_.begin(); it != futures_.end();) {
    ooa::Date exp;
    if(crypto_kind(it->first, &exp) != CryptoKind::Dated || expiry_time(exp) > t) {
      ++it;
      continue;
    }
    FuturePosition &p = it->second;
    Timestamp keep = now_;
    now_ = expiry_time(exp);
    Price mark = mark_of(it->first);
    const Qty absq = p.qty < 0 ? -p.qty : p.qty;
    Price pnl = p.qty > 0 ? notional(absq, mark) - notional(absq, p.entry) : notional(absq, p.entry) - notional(absq, mark);
    cash_ += p.margin + pnl;
    realized_ += pnl;
    journal("settlement", JsonObj()
                              .add("symbol", it->first)
                              .add("qty", qty_text(p.qty))
                              .money("entry", p.entry)
                              .money("settlement_price", mark)
                              .money("realized", pnl)
                              .money("cash", cash_));
    now_ = std::max(keep, now_);
    it = futures_.erase(it);
  }
}

CryptoSummary CryptoSession::summary() const {
  CryptoSummary s;
  s.cash = cash_;
  s.realized = realized_;
  s.fees = fees_;
  s.funding = funding_;
  s.equity = cash_;
  for(const CryptoPositionView &p : positions()) {
    s.equity += p.value;
    s.unrealized += p.unrealized;
    s.margin += p.margin;
  }
  return s;
}

std::vector<CryptoPositionView> CryptoSession::positions() const {
  std::vector<CryptoPositionView> out;
  for(const auto &kv : spot_) {
    CryptoPositionView v;
    v.symbol = kv.first;
    v.kind = "spot";
    Price basis = 0;
    for(const CryptoLot &l : kv.second) {
      v.qty += l.qty;
      basis += notional(l.qty, l.price);
    }
    v.mark = mark_of(kv.first);
    v.avg_price = v.qty ? static_cast<Price>(std::llround(static_cast<double>(basis) * kQtyScale / v.qty)) : 0;
    v.value = notional(v.qty, v.mark);
    v.unrealized = v.value - basis;
    out.push_back(v);
  }
  for(const auto &kv : futures_) {
    const FuturePosition &p = kv.second;
    CryptoPositionView v;
    v.symbol = kv.first;
    v.kind = kind_text(crypto_kind(kv.first));
    v.qty = p.qty;
    v.avg_price = p.entry;
    v.mark = mark_of(kv.first);
    const Qty absq = p.qty < 0 ? -p.qty : p.qty;
    v.unrealized = p.qty > 0 ? notional(absq, v.mark) - notional(absq, p.entry) : notional(absq, p.entry) - notional(absq, v.mark);
    v.value = p.margin + v.unrealized;
    v.leverage = p.leverage;
    v.margin = p.margin;
    v.liq_price = p.liq_price;
    v.funding_paid = p.funding_paid;
    out.push_back(v);
  }
  return out;
}

void CryptoSession::check() {
  Price held = cash_;
  for(const auto &kv : spot_)
    for(const CryptoLot &l : kv.second) held += notional(l.qty, l.price);
  for(const auto &kv : futures_) held += kv.second.margin;
  Price books = cfg_.starting_cash + realized_ - fees_ - funding_;
  // a partial spot sale's basis is the taken part's own rounding: allow a cent of rounding per lot
  Price tol = 0;
  for(const auto &kv : spot_) tol += static_cast<Price>(kv.second.size()) * 100;
  if(held - books > tol || books - held > tol)
    violations_.push_back("crypto books: cash + basis + margin " + money_text(held) + " != starting cash + realized - fees - funding " +
                          money_text(books));
}

void CryptoSession::snapshot(const char *event) {
  CryptoSummary s = summary();
  ooa::JsonArr pos;
  for(const CryptoPositionView &p : positions())
    pos.push(JsonObj()
                 .add("symbol", p.symbol)
                 .add("kind", p.kind)
                 .add("qty", qty_text(p.qty))
                 .money("avg_price", p.avg_price)
                 .money("mark", p.mark)
                 .money("value", p.value)
                 .money("unrealized", p.unrealized)
                 .add("leverage", p.leverage)
                 .money("margin", p.margin)
                 .money("liquidation_price", p.liq_price)
                 .money("funding_paid", p.funding_paid));
  journal(event, JsonObj()
                     .money("cash", s.cash)
                     .money("equity", s.equity)
                     .money("realized", s.realized)
                     .money("unrealized", s.unrealized)
                     .money("fees", s.fees)
                     .money("funding", s.funding)
                     .money("margin", s.margin)
                     .add("positions", pos));
}

void CryptoSession::run(const std::vector<MarketRecord> &rows, std::vector<CryptoOrder> orders,
                        const std::vector<std::pair<Timestamp, std::uint64_t>> &cancels, Timestamp until) {
  orders_ = std::move(orders);
  std::stable_sort(orders_.begin(), orders_.end(), [](const CryptoOrder &a, const CryptoOrder &b) { return a.ts < b.ts; });
  std::size_t i = 0, j = 0, k = 0;
  bool started = false;
  auto start = [&](Timestamp t) {
    if(started) return;
    started = true;
    now_ = t;
    journal("start", JsonObj().money("cash", cfg_.starting_cash).add("taker_fee", cfg_.taker_fee).add("maker_fee", cfg_.maker_fee)
                         .add("futures_fee", cfg_.futures_fee).add("funding_rate", cfg_.funding_rate)
                         .add("max_leverage", cfg_.max_leverage).add("maint_fraction", cfg_.maint_fraction));
  };
  while(true) {
    while(i < rows.size() && crypto_kind(rows[i].underlying) == CryptoKind::NotCrypto) i++;
    if(i < rows.size() && rows[i].kind != MarketRecord::Kind::Underlying) {
      i++;
      continue;
    }
    Timestamp tr = i < rows.size() ? rows[i].ts : INT64_MAX;
    Timestamp tc = k < cancels.size() ? cancels[k].first : INT64_MAX;
    Timestamp to = j < orders_.size() ? orders_[j].ts : INT64_MAX;
    Timestamp t = std::min(tr, std::min(tc, to));
    if(t == INT64_MAX || t > until) break;
    start(t);
    funding_until(t);
    settle_dated(t);
    now_ = std::max(now_, t);
    if(tr == t) {   // market data first, then cancels, then new orders at the same time
      on_print(rows[i++]);
      work_resting();
      check_liquidations();
    } else if(tc == t) {
      std::uint64_t id = cancels[k++].second;
      for(CryptoOrder &o : orders_)
        if(o.id == id && o.state == "accepted") {
          o.state = "cancelled";
          o.reason = "cancel requested";
          journal("cancelled", JsonObj().add("order_id", id).add("reason", o.reason));
        }
    } else {
      on_order(orders_[j++], true);
      check_liquidations();
    }
    check();
  }
  if(started) snapshot("snapshot");
}

// ---- the order log -----------------------------------------------------------------------------------------------

namespace {
const char *kOrdersHeader = "time,id,action,symbol,qty,limit,leverage,tif,tag";
bool append_text(const std::string &path, const char *header, const std::string &row, std::string *error) {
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

bool load_crypto_log(const Workspace &ws, std::vector<CryptoOrder> &orders,
                     std::vector<std::pair<Timestamp, std::uint64_t>> &cancels, std::string *error) {
  orders.clear();
  cancels.clear();
  std::ifstream in(ws.crypto_orders_csv());
  std::string line;
  long n = 0;
  while(in && std::getline(in, line)) {
    n++;
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(line.empty() || line == kOrdersHeader) continue;
    std::vector<std::string> f;
    std::istringstream is(line);
    std::string x;
    while(std::getline(is, x, ',')) f.push_back(x);
    if(!line.empty() && line.back() == ',') f.push_back("");
    CryptoOrder o;
    bool ok = f.size() == 9;
    if(ok) {
      o.ts = std::strtoll(f[0].c_str(), nullptr, 10);
      o.id = std::strtoull(f[1].c_str(), nullptr, 10);
      o.action = f[2];
      o.symbol = f[3];
      o.leverage = std::atoi(f[6].c_str());
      o.tif = f[7];
      o.tag = f[8];
      ok = o.id > 0 && parse_qty(f[4], o.qty) && (f[5].empty() || ooa::parse_money(f[5], o.limit)) && o.leverage >= 1;
    }
    if(!ok) {
      if(error) *error = ws.crypto_orders_csv() + ":" + std::to_string(n) + ": malformed order";
      return false;
    }
    orders.push_back(o);
  }
  std::ifstream cin(ws.crypto_cancels_csv());
  n = 0;
  while(cin && std::getline(cin, line)) {
    n++;
    if(line.empty() || line.rfind("time,", 0) == 0) continue;
    auto comma = line.find(',');
    if(comma == std::string::npos) {
      if(error) *error = ws.crypto_cancels_csv() + ":" + std::to_string(n) + ": expected time,id";
      return false;
    }
    cancels.emplace_back(std::strtoll(line.c_str(), nullptr, 10), std::strtoull(line.c_str() + comma + 1, nullptr, 10));
  }
  return true;
}

bool append_crypto_order(const Workspace &ws, const CryptoOrder &o, std::string *error) {
  if(o.tag.find(',') != std::string::npos) {
    if(error) *error = "the tag may not hold a comma";
    return false;
  }
  return append_text(ws.crypto_orders_csv(), kOrdersHeader,
                     std::to_string(o.ts) + "," + std::to_string(o.id) + "," + o.action + "," + o.symbol + "," + qty_text(o.qty) +
                         "," + (o.limit ? money_text(o.limit) : "") + "," + std::to_string(o.leverage) + "," + o.tif + "," + o.tag,
                     error);
}

bool append_crypto_cancel(const Workspace &ws, Timestamp ts, std::uint64_t id, std::string *error) {
  return append_text(ws.crypto_cancels_csv(), "time,id", std::to_string(ts) + "," + std::to_string(id), error);
}

}  // namespace ott
