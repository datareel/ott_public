// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/18/2026
// Date Last Modified: 12/18/2026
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
// harvest_risk.cpp: P&L by ticker and the tax-loss harvest by risk (weakest EPS first) to a net realized target
// (tax.h). Planning estimates only, not tax advice; every sale is an order the person places by hand.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>

#include "tax.h"

namespace ott {
namespace tax {

namespace {

constexpr double kEps = 1e-9;

std::string num(double v, int dp = 2) {
  if(std::fabs(v) < 0.5 * std::pow(10.0, -dp)) v = 0;
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", dp, v);
  return b;
}
std::string qty_str(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.8f", q);
  std::string s = b;
  while(!s.empty() && s.back() == '0') s.pop_back();
  if(!s.empty() && s.back() == '.') s.pop_back();
  return s;
}
std::string money(double v) { return (v < 0 ? "-$" : "$") + num(std::fabs(v)); }
std::string csv_field(const std::string &s) {
  if(s.find_first_of(",\"\n") == std::string::npos) return s;
  std::string o = "\"";
  for(char c : s) o += c == '"' ? std::string("\"\"") : std::string(1, c);
  return o + "\"";
}

std::string ticker_of(const std::string &symbol, const std::string &underlying) {
  if(!underlying.empty()) return underlying;
  std::string u;
  char r;
  return occ_parts(symbol, u, r) ? u : symbol;
}

double lot_gain(const Lot &l, double px, double q) {
  const double v = px * l.mult * q;
  return l.is_short ? l.basis_ps * q - v : v - l.basis_ps * q;
}

// The lots a sale closes, in the lot method's order
std::vector<const Lot *> method_order(std::vector<const Lot *> v, const std::string &method) {
  std::stable_sort(v.begin(), v.end(), [&](const Lot *x, const Lot *y) {
    if(method == "hifo") return x->is_short ? x->basis_ps < y->basis_ps : x->basis_ps > y->basis_ps;
    if(method == "lofo") return x->is_short ? x->basis_ps > y->basis_ps : x->basis_ps < y->basis_ps;
    if(x->opened != y->opened) return method == "lifo" ? x->opened > y->opened : x->opened < y->opened;
    return method == "lifo" ? x->id > y->id : x->id < y->id;
  });
  return v;
}

int weekday(Day d) { return static_cast<int>(((d % 7) + 11) % 7); }   // 0 Sunday (1970-01-01 was a Thursday)

}  // namespace

Day last_weekday(int year) {
  Day d = days_from_civil(year, 12, 31);
  while(weekday(d) == 0 || weekday(d) == 6) d--;
  return d;
}

// ---- P&L by ticker ----

std::vector<PnlRow> pnl_by_ticker(const Book &b, const std::map<std::string, double> &prices, int year, bool by_account,
                                  bool include_ira) {
  std::map<std::pair<std::string, std::string>, PnlRow> rows;   // (ticker, account)
  // every taxable account together (or one row an account); IRA rows stay apart from the taxable ones
  auto row = [&](const std::string &ticker, const std::string &account, bool ira) -> PnlRow & {
    const std::string a = by_account ? account : ira ? "IRA" : "";
    PnlRow &r = rows[{ticker, a}];
    r.ticker = ticker;
    r.account = a;
    return r;
  };
  for(const Sale &x : b.sales) {
    if(year_of(x.sold) != year || x.superseded || (x.ira && !include_ira)) continue;
    PnlRow &r = row(ticker_of(x.symbol, x.underlying), x.account, x.ira);
    const double g = x.gain();
    if(x.kind == Kind::Sec1256) r.realized_1256 += g;
    else if(x.long_term) r.realized_lt += g;
    else r.realized_st += g;
    r.wash_adj += x.adjustment;
    if(x.kind == Kind::Option || (x.kind == Kind::Sec1256 && !x.underlying.empty())) r.realized_options += g;
    r.sales++;
  }
  for(const Lot &l : b.lots) {
    if(l.qty <= kEps || (l.ira && !include_ira)) continue;
    PnlRow &r = row(ticker_of(l.symbol, l.underlying), l.account, l.ira);
    const double sign = l.is_short ? -1 : 1;
    if(l.kind == Kind::Option || (l.kind == Kind::Sec1256 && !l.underlying.empty())) r.open_contracts += sign * l.qty;
    else r.open_shares += sign * l.qty;
    auto it = prices.find(l.symbol);
    if(it == prices.end()) {
      r.unpriced++;
      continue;
    }
    r.cost += sign * l.basis_ps * l.qty;
    r.value += sign * it->second * l.mult * l.qty;
    r.unrealized += lot_gain(l, it->second, l.qty);
  }
  std::vector<PnlRow> out;
  for(auto &kv : rows) out.push_back(kv.second);
  std::stable_sort(out.begin(), out.end(), [](const PnlRow &x, const PnlRow &y) {
    return x.ticker != y.ticker ? x.ticker < y.ticker : x.account < y.account;
  });
  return out;
}

std::string pnl_csv(const std::vector<PnlRow> &rows, int year) {
  std::ostringstream o;
  o << "ticker,account,realized_" << year << ",short_term,long_term,sec1256,from_options,wash_adj,sales,open_shares,open_contracts,"
    << "cost,value,unrealized,unpriced_lots\n";
  for(const auto &r : rows)
    o << csv_field(r.ticker) << ',' << csv_field(r.account) << ',' << num(r.realized()) << ',' << num(r.realized_st) << ','
      << num(r.realized_lt) << ',' << num(r.realized_1256) << ',' << num(r.realized_options) << ',' << num(r.wash_adj) << ','
      << r.sales << ',' << qty_str(r.open_shares) << ',' << qty_str(r.open_contracts) << ',' << num(r.cost) << ',' << num(r.value)
      << ',' << num(r.unrealized) << ',' << r.unpriced << '\n';
  return o.str();
}

// ---- the harvest by risk ----

RiskPlan harvest_by_risk(const Book &b, const Settings &s, const std::map<std::string, double> &prices, Day today, int year,
                         const RiskOptions &o, const std::map<std::string, std::vector<std::string>> &replacements) {
  RiskPlan plan;
  plan.year = year;
  plan.today = today;
  plan.deadline = last_weekday(year);
  plan.method = s.method;
  plan.target_net = o.target_net;
  Totals tot = year_totals(b, year);
  plan.realized_st = tot.st;
  plan.realized_lt = tot.lt;
  plan.realized_1256 = tot.s1256;
  plan.realized_net = tot.st + tot.lt + tot.s1256;
  plan.need = plan.realized_net - o.target_net;
  if(today > plan.deadline)
    plan.warnings.push_back("today is after " + date_text(plan.deadline) + ", the last trading day of " + std::to_string(year) +
                            ": a sale now counts in " + std::to_string(year + 1));
  if(o.target_net < -3000.005)
    plan.warnings.push_back("a net loss beyond -$3,000 ($1,500 married filing separately) is not deducted this year: the rest "
                            "carries forward");

  // the positions: open taxable lots by (account, symbol, side)
  struct Pos {
    std::string account, symbol, ticker;
    Kind kind = Kind::Stock;
    bool is_short = false;
    std::vector<const Lot *> lots;
    double qty = 0, price = 0, gain = 0, value = 0;
    bool priced = false, has_eps = false;
    double eps = 0;
  };
  std::map<std::tuple<std::string, std::string, bool>, Pos> pos;
  for(const Lot &l : b.lots) {
    if(l.qty <= kEps) continue;
    if(l.ira) continue;   // an IRA sale books nothing
    Pos &p = pos[{l.account, l.symbol, l.is_short}];
    p.account = l.account;
    p.symbol = l.symbol;
    p.ticker = ticker_of(l.symbol, l.underlying);
    p.kind = l.kind;
    p.is_short = l.is_short;
    p.lots.push_back(&l);
    p.qty += l.qty;
  }
  std::vector<Pos> list;
  for(auto &kv : pos) {
    Pos p = kv.second;
    auto e = o.eps.find(p.ticker);
    if(e != o.eps.end()) p.has_eps = true, p.eps = e->second;
    auto px = prices.find(p.symbol);
    if(px != prices.end()) {
      p.priced = true;
      p.price = px->second;
      for(const Lot *l : p.lots) {
        p.gain += lot_gain(*l, p.price, l->qty);
        p.value += p.price * l->mult * l->qty * (l->is_short ? -1 : 1);
      }
    }
    list.push_back(p);
  }
  // highest risk first: the lowest EPS; options before their stock at the same EPS; then the bigger loss
  std::stable_sort(list.begin(), list.end(), [&](const Pos &x, const Pos &y) {
    if(x.has_eps != y.has_eps) return o.missing_first ? !x.has_eps : x.has_eps;
    if(x.has_eps && std::fabs(x.eps - y.eps) > 1e-9) return x.eps < y.eps;
    if(x.ticker != y.ticker) return x.has_eps ? x.ticker < y.ticker : x.gain < y.gain;
    const bool xo = x.kind == Kind::Option, yo = y.kind == Kind::Option;
    if(xo != yo) return xo;
    return x.gain < y.gain;
  });

  auto skip = [&](const Pos &p, const std::string &why, Day free_day = 0) {
    RiskSkip k;
    k.account = p.account;
    k.symbol = p.symbol;
    k.ticker = p.ticker;
    k.why = why;
    k.has_eps = p.has_eps;
    k.eps = p.eps;
    k.gain = p.gain;
    k.value = p.value;
    k.free_day = free_day;
    return k;
  };

  double need = plan.need;
  int rank = 0;
  for(const Pos &p : list) {
    rank++;
    if(p.kind == Kind::Sec1256) {
      plan.skipped.push_back(skip(p, "Section 1256: marked to market on " + date_text(days_from_civil(year, 12, 31)) +
                                         " whether sold or not (60% long / 40% short term)"));
      continue;
    }
    if(!p.priced) {
      plan.skipped.push_back(skip(p, "no price (--prices, --price SYM=P or --fetch; options need --price)"));
      continue;
    }
    const bool at_loss = p.gain < -0.005;
    if(!at_loss && !o.include_gains) {
      plan.skipped.push_back(skip(p, p.gain > 0.005 ? "at a gain: selling adds " + money(p.gain) + " to the year's gains"
                                                    : "flat: no loss to book"));
      continue;
    }
    if(at_loss && need <= 0.005) {
      plan.not_needed.push_back(skip(p, "the target is reached"));
      continue;
    }
    // which lots and how many units: the whole position, or a trim to the loss still needed
    std::vector<const Lot *> order = method_order(p.lots, s.method);
    const bool whole_units = p.kind != Kind::Crypto;
    double q_take = p.qty;
    bool full = true;
    if(at_loss && -p.gain > need + 0.005) {
      double g = 0, q = 0;
      for(const Lot *l : order) {
        const double gu = lot_gain(*l, p.price, 1);
        if(gu < 0 && g + gu * l->qty <= -need) {
          double k = (need + g) / -gu;
          k = whole_units ? std::ceil(k - 1e-9) : std::ceil(k * 1e8) / 1e8;
          q_take = std::min(p.qty, q + std::min(k, l->qty));
          break;
        }
        g += gu * l->qty;
        q += l->qty;
      }
      full = q_take >= p.qty - kEps;
    }
    RiskPick pk;
    pk.rank = rank;
    pk.account = p.account;
    pk.symbol = p.symbol;
    pk.ticker = p.ticker;
    pk.kind = p.kind;
    pk.is_short = p.is_short;
    pk.has_eps = p.has_eps;
    pk.eps = p.eps;
    pk.position_qty = p.qty;
    pk.price = p.price;
    pk.mult = p.lots.front()->mult;
    std::set<int> closing;
    {
      double left = q_take;
      for(const Lot *l : order) {
        if(left <= kEps) break;
        const double q = std::min(left, l->qty);
        pk.lots.push_back({l->id, q});
        closing.insert(l->id);
        const double g = lot_gain(*l, p.price, q);
        if(!l->is_short && is_long_term(l->hold_start, today)) pk.lt += g;
        else pk.st += g;
        pk.gain += g;
        pk.cash += (l->is_short ? -1 : 1) * p.price * l->mult * q;
        left -= q;
      }
    }
    pk.qty = q_take;
    pk.full = full;
    // wash sales: a buy of the same security in the last 30 days that this sale leaves open, or a buy in another
    // account (the IRA) in the last 30 days even when those shares are sold since: the rule looks at the buy
    if(pk.gain < -0.005 && p.kind != Kind::Crypto) {
      const std::string group = wash_group(s, p.symbol);
      const Lot *recent = nullptr;
      for(const Lot &m : b.lots) {
        const bool open_left = m.qty > kEps && !closing.count(m.id);
        const bool sold_elsewhere = m.qty <= kEps && m.orig_qty > kEps && (m.ira || m.account != p.account);
        if((open_left || sold_elsewhere) && m.is_short == p.is_short && wash_group(s, m.symbol) == group && m.opened <= today &&
           m.opened >= today - 30 && (!recent || m.opened > recent->opened))
          recent = &m;
      }
      if(recent) {
        const Day free_day = recent->opened + 31;
        const bool sold = recent->qty <= kEps;
        std::string why = recent->ira ? "IRA buy " : "buy ";
        why += "of " + qty_str(sold ? recent->orig_qty : recent->qty) + " " + recent->symbol + " on " + date_text(recent->opened) +
               (sold ? " (sold since: the buy still counts)" : "") + " in " + recent->account +
               " (lot #" + std::to_string(recent->id) + "): a loss sale before " + date_text(free_day) +
               (recent->ira ? " is a wash sale whose loss is PERMANENTLY disallowed (IRA)" : " is a wash sale (the loss moves into that lot)");
        if(recent->account == p.account && !recent->ira) why += "; selling the whole position avoids it";
        why += free_day <= plan.deadline ? "; it can be sold from " + date_text(free_day) + ", still in " + std::to_string(year)
                                         : "; its window closes after " + date_text(plan.deadline) + ": not before year end";
        // a trim leaves the recent lot: try the whole position when the recent lot is in it
        plan.skipped.push_back(skip(p, why, free_day));
        continue;
      }
      // options on the same stock opened in the last 30 days: possibly substantially identical
      for(const Lot &m : b.lots)
        if(m.qty > kEps && m.kind == Kind::Option && p.kind != Kind::Option && ticker_of(m.symbol, m.underlying) == p.ticker &&
           m.opened >= today - 30 && !m.is_short)
          pk.notes.push_back("CHECK: " + m.symbol + " (an option on " + p.ticker + ") was opened " + date_text(m.opened) + " in " +
                             m.account + (m.ira ? " (IRA)" : "") + ": options can count as a replacement");
      pk.safe_rebuy = today + 31;
      if(p.kind == Kind::Option)
        pk.notes.push_back("do not reopen " + p.symbol + " (or a near-identical " + p.ticker + " option) in ANY account, the IRA included, before " +
                           date_text(pk.safe_rebuy));
      else
        pk.notes.push_back("no buy of " + p.ticker + " (or calls on it) in ANY account, the IRA included, before " +
                           date_text(pk.safe_rebuy) + "; turn off dividend reinvestment for it until then");
      auto r = replacements.find(p.symbol);
      if(p.kind != Kind::Option && r != replacements.end()) pk.replacements = r->second;
    } else if(pk.gain < -0.005) {
      pk.notes.push_back("spot crypto: no wash sale rule under " + std::to_string(year) + " law");
    }
    if(pk.lt < -0.005 && pk.st > 0.005)
      pk.notes.push_back("the lots closed mix gains and losses (" + s.method + "): ask the broker for specific lots to close the loss lots only");
    if(!p.has_eps) pk.notes.push_back("no EPS for " + p.ticker + " (an ETF, a fund or not given: --eps)");
    need += pk.gain;
    plan.booked += pk.gain;
    plan.cash += pk.cash;
    plan.picks.push_back(pk);
  }
  plan.net_after = plan.realized_net + plan.booked;
  if(need > 0.005)
    plan.warnings.push_back("the losses available (priced, not blocked) fall " + money(need) + " short of the target");
  if(!plan.picks.empty())
    plan.warnings.push_back("the trade date counts: place every sale by " + date_text(plan.deadline) +
                            " (settlement may be in " + std::to_string(year + 1) + ")");
  return plan;
}

}  // namespace tax
}  // namespace ott
