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
// The manual options plan (options_plan.h).
// ----------------------------------------------------------- //
#include "options_plan.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

#include "bsm.h"
#include "calendar.h"
#include "contract.h"
#include "flow_read.h"
#include "inputs.h"
#include "iv.h"
#include "occ.h"

namespace ott {
namespace scans {

using J = nlohmann::json;

namespace {

double r2(double v) { return std::round(v * 100) / 100; }
std::string f2(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.2f", v);
  return b;
}
std::string f1(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%.1f", v);
  return b;
}
double dollars(ooa::Price p) { return static_cast<double>(p) / ooa::kPriceScale; }
double strike_of(const ooa::QuoteUpdate &q) { return q.contract.strike_milli / 1000.0; }

std::int64_t days_left(const ooa::QuoteUpdate &q, const ooa::Date &today) {
  return ooa::days_from_civil(q.contract.expiry) - ooa::days_from_civil(today);
}

// One leg as OOA fills it: a buy at the ask, a sell at the bid (0: no price on that side)
struct Leg {
  const ooa::QuoteUpdate *q = nullptr;
  bool buy = true;
  double price() const { return q ? dollars(buy ? q->ask : q->bid) : 0; }
};

// OOA's liquidity gate on every leg (RiskLimits min_open_interest, min_volume; unknown refused)
std::string liquidity_why(const std::vector<Leg> &legs, const OptionsPlanSettings &s) {
  for(const Leg &l : legs) {
    const std::string n = l.q->contract.to_compact();
    if(l.q->open_interest < 0 || l.q->volume < 0) return n + ": open interest or volume unknown";
    if(l.q->open_interest < s.min_open_interest) return n + ": open interest " + std::to_string(l.q->open_interest) + " < " + std::to_string(s.min_open_interest);
    if(l.q->volume < s.min_volume) return n + ": volume " + std::to_string(l.q->volume) + " < " + std::to_string(s.min_volume);
  }
  return "";
}

}  // namespace

std::vector<ooa::QuoteUpdate> quotes_from_rows(const std::vector<std::string> &columns,
                                               const std::vector<std::vector<std::string>> &rows) {
  std::map<std::string, std::size_t> col;
  for(std::size_t i = 0; i < columns.size(); i++) col[columns[i]] = i;
  auto cell = [&](const std::vector<std::string> &r, const char *k) -> std::string {
    auto it = col.find(k);
    return it == col.end() || it->second >= r.size() ? std::string() : r[it->second];
  };
  auto price = [](const std::string &v) -> ooa::Price {
    if(v.empty()) return 0;
    double d = std::atof(v.c_str());
    return d > 0 && std::isfinite(d) ? static_cast<ooa::Price>(std::llround(d * ooa::kPriceScale)) : 0;
  };
  auto count = [](const std::string &v) -> std::int64_t {
    if(v.empty()) return -1;
    double d = std::atof(v.c_str());
    return std::isfinite(d) && d >= 0 ? static_cast<std::int64_t>(std::llround(d)) : -1;
  };
  std::vector<ooa::QuoteUpdate> out;
  for(const auto &r : rows) {
    auto occ = ooa::parse_occ(cell(r, "option"));
    if(!occ) continue;
    ooa::QuoteUpdate q;
    q.contract = *occ;
    q.bid = price(cell(r, "bid"));
    q.ask = price(cell(r, "ask"));
    q.last = price(cell(r, "last"));
    q.volume = count(cell(r, "volume"));
    q.open_interest = count(cell(r, "open_interest"));
    out.push_back(q);
  }
  return out;
}

J options_plan(const OptionsPlanInput &in, const OptionsPlanSettings &s) {
  const double spot = in.spot;
  const ooa::Price sp = static_cast<ooa::Price>(std::llround(spot * ooa::kPriceScale));
  const ooa::Date today = ooa::utc_to_eastern_date(in.now);
  J out = {{"schema", "ott_options_plan/1"}, {"symbol", in.symbol}, {"spot", spot}, {"time", ooa::eastern_iso(in.now)}};

  // ---- the reads (OOA's own code) ----
  J hist = ooa::feed_history(in.bars);
  if(!hist.is_null()) hist["source"] = "OTT daily bars";
  J intra = ooa::feed_intraday(in.bars, in.now);
  if(!intra.is_null()) intra["source"] = "OTT 5 minute bars";
  out["history"] = hist;
  out["intraday"] = intra;
  out["short_interest"] = in.short_interest;
  const ooa::OptionsRead r = ooa::options_read(in.quotes, sp, in.now, s.read_days);
  out["read"] = {{"call_volume", r.call_volume}, {"put_volume", r.put_volume}, {"call_put_ratio", r.call_put_ratio}, {"put_share", r.put_share},
                 {"ntm_calls", r.ntm_calls}, {"ntm_puts", r.ntm_puts}, {"tag", r.tag}, {"near_call_volume", r.near_call_volume},
                 {"near_put_volume", r.near_put_volume}, {"near_ratio", r.near_ratio}, {"near_tag", r.near_tag},
                 {"top_call", r.has_top_call ? r.top_call.to_compact() : ""}, {"top_put", r.has_top_put ? r.top_put.to_compact() : ""}};
  const J side = ooa::flow_side(in.quotes);
  out["flow_side"] = side;

  // ---- the near-the-money chain of the first expiries (as build_context writes it) ----
  std::set<std::string> exps;
  for(const auto &q : in.quotes) {
    std::int64_t d = days_left(q, today);
    if(d >= 0 && d <= s.chain_days) exps.insert(ooa::date_text(q.contract.expiry));
  }
  std::vector<std::string> keep(exps.begin(), exps.end());
  if((int)keep.size() > s.chain_expiries) keep.resize(s.chain_expiries);
  std::set<double> strikes;
  for(const auto &q : in.quotes) strikes.insert(strike_of(q));
  std::vector<double> ks(strikes.begin(), strikes.end());
  std::size_t atm = 0;
  for(std::size_t i = 0; i < ks.size(); i++)
    if(std::fabs(ks[i] - spot) < std::fabs(ks[atm] - spot)) atm = i;
  const double lo = ks.empty() ? 0 : ks[atm >= (std::size_t)s.chain_strikes ? atm - s.chain_strikes : 0];
  const double hi = ks.empty() ? 0 : ks[std::min(ks.size() - 1, atm + s.chain_strikes)];
  std::map<std::string, J> greeks;   // compact symbol -> {iv, delta}
  J chain = J::array();
  for(const auto &q : in.quotes) {
    const double k = strike_of(q);
    const std::string e = ooa::date_text(q.contract.expiry);
    J g;
    if(q.bid > 0 && q.ask > 0 && spot > 0) {
      double t = ooa::pricing::years_to_expiry(in.now, ooa::default_contract(q.contract));
      ooa::pricing::IvResult iv = ooa::pricing::bsm_implied_vol((q.bid + q.ask) / 2e4, ooa::pricing::BsmInputs{spot, k, t, s.rate, 0, 0, q.contract.right});
      if(iv.status == ooa::pricing::IvStatus::Ok)
        g = {{"iv", iv.sigma}, {"delta", ooa::pricing::bsm_greeks(ooa::pricing::BsmInputs{spot, k, t, s.rate, 0, iv.sigma, q.contract.right}).delta}};
    }
    if(!g.is_null()) greeks[q.contract.to_compact()] = g;
    if(std::find(keep.begin(), keep.end(), e) == keep.end() || k < lo || k > hi) continue;
    J qj = {{"symbol", q.contract.to_compact()}, {"expiry", e}, {"days", days_left(q, today)},
            {"right", q.contract.right == ooa::OptionRight::Call ? "C" : "P"}, {"strike", k}, {"bid", dollars(q.bid)}, {"ask", dollars(q.ask)},
            {"open_interest", q.open_interest}, {"volume", q.volume}};
    if(!g.is_null()) {
      qj["iv"] = g["iv"];
      qj["delta"] = g["delta"];
    }
    chain.push_back(qj);
  }
  out["chain"] = chain;

  // ---- the lean: every signal's vote (the prompt: read them together; one alone is weak) ----
  int score = 0;
  J votes = J::array();
  auto vote = [&](int v, const std::string &why) {
    score += v;
    votes.push_back({{"vote", v > 0 ? "bull" : "bear"}, {"why", why}});
  };
  if(r.tag == "heavy_calls") vote(1, "the 30 day flow is heavy calls (calls / puts " + f2(r.call_put_ratio) + ")");
  if(r.tag == "heavy_puts") vote(-1, "the 30 day flow is heavy puts (put share " + f1(r.put_share * 100) + "%)");
  if(r.near_tag == "heavy_calls") vote(1, "the near expiry (7 days) flow is heavy calls");
  if(r.near_tag == "heavy_puts") vote(-1, "the near expiry (7 days) flow is heavy puts");
  bool put_buying = false;
  for(const auto &t : side.value("tags", J::array())) {
    const std::string tag = t.get<std::string>();
    if(tag == "call_buying") vote(1, "calls bought at the ask outweigh calls sold at the bid 2 to 1");
    if(tag == "put_buying") {
      put_buying = true;
      vote(-1, "puts bought at the ask outweigh puts sold at the bid 2 to 1");
    }
  }
  const J dtc = in.short_interest.is_object() ? in.short_interest.value("days_to_cover", J()) : J();
  if(dtc.is_number() && dtc.get<double>() >= 5 && (put_buying || r.tag == "heavy_puts"))
    vote(-1, "heavy put buying with a high short interest (" + f1(dtc.get<double>()) + " days to cover)");
  if(hist.is_object() && hist.value("change_20d_pct", J()).is_number()) {
    double c20 = hist["change_20d_pct"].get<double>();
    if(c20 >= 15) vote(-1, "stretched: up " + f1(c20) + "% in 20 days (a fade candidate)");
    if(c20 <= -15) vote(1, "stretched: down " + f1(-c20) + "% in 20 days (a rebound candidate)");
  }
  if(intra.is_object() && intra.value("vs_vwap_pct", J()).is_number()) {
    double v = intra["vs_vwap_pct"].get<double>();
    if(v >= 0.5) vote(1, "trading over today's VWAP");
    if(v <= -0.5) vote(-1, "trading under today's VWAP");
  }
  const std::string lean = score >= 2 ? "bull" : score <= -2 ? "bear" : "neutral";
  out["lean"] = {{"lean", lean}, {"score", score}, {"votes", votes}};

  // ---- OOA's FlowStrategy rule ----
  J flow = J();
  {
    const bool bull = r.tag == "heavy_calls" && r.near_tag == "heavy_calls";
    const bool bear = r.tag == "heavy_puts" && r.near_tag == "heavy_puts";
    if(bull || bear) {
      const ooa::OptionRight want = bull ? ooa::OptionRight::Call : ooa::OptionRight::Put;
      const ooa::QuoteUpdate *best = nullptr;
      for(const auto &q : in.quotes) {
        if(q.contract.right != want || q.bid <= 0 || q.ask <= 0) continue;
        if(days_left(q, today) <= 2) continue;
        if(!best || q.contract.expiry < best->contract.expiry ||
           (q.contract.expiry == best->contract.expiry &&
            std::llabs(q.contract.strike_milli * 10 - sp) < std::llabs(best->contract.strike_milli * 10 - sp)))
          best = &q;
      }
      if(best)
        flow = {{"signal", bull ? "heavy_calls" : "heavy_puts"}, {"buy", best->contract.to_compact()}, {"ask", dollars(best->ask)},
                {"bid", dollars(best->bid)}, {"take_profit_pct", 50}, {"stop_loss_pct", 50},
                {"exit", "sell at +50% or -50% of the entry, or 1 day before expiry"}};
    }
  }
  out["flow_signal"] = flow;

  // ---- the ideas: the prompt's defined risk menu on one expiry ----
  J ideas = J::array();
  std::string ide;
  for(const auto &e : exps) {
    ooa::Date d;
    if(!ooa::parse_date(e, d)) continue;
    std::int64_t n = ooa::days_from_civil(d) - ooa::days_from_civil(today);
    if(n >= s.idea_min_days && n <= s.idea_max_days) {
      ide = e;
      break;
    }
  }
  if(ide.empty())   // none in the window: the nearest past the minimum
    for(const auto &q : in.quotes)
      if(days_left(q, today) >= s.idea_min_days && (ide.empty() || ooa::date_text(q.contract.expiry) < ide)) ide = ooa::date_text(q.contract.expiry);
  if(!ide.empty() && spot > 0) {
    std::map<double, const ooa::QuoteUpdate *> calls, puts;   // strike -> quote, both sides priced
    for(const auto &q : in.quotes) {
      if(ooa::date_text(q.contract.expiry) != ide || q.bid <= 0 || q.ask <= 0) continue;
      (q.contract.right == ooa::OptionRight::Call ? calls : puts)[strike_of(q)] = &q;
    }
    auto nearest = [](const std::map<double, const ooa::QuoteUpdate *> &m, double x) -> const ooa::QuoteUpdate * {
      const ooa::QuoteUpdate *b = nullptr;
      double bd = 0;
      for(const auto &kv : m)
        if(!b || std::fabs(kv.first - x) < bd) {
          b = kv.second;
          bd = std::fabs(kv.first - x);
        }
      return b;
    };
    auto next_out = [](const std::map<double, const ooa::QuoteUpdate *> &m, double k, bool up) -> const ooa::QuoteUpdate * {
      if(up) {
        auto it = m.upper_bound(k);
        return it == m.end() ? nullptr : it->second;
      }
      auto it = m.lower_bound(k);
      return it == m.begin() ? nullptr : std::prev(it)->second;
    };
    const ooa::QuoteUpdate *ac = nearest(calls, spot), *ap = nearest(puts, spot);
    const ooa::QuoteUpdate *oc = nearest(calls, spot * 1.05), *op = nearest(puts, spot * 0.95);
    if(oc && ac && strike_of(*oc) <= strike_of(*ac)) oc = next_out(calls, strike_of(*ac), true);
    if(op && ap && strike_of(*op) >= strike_of(*ap)) op = next_out(puts, strike_of(*ap), false);
    const ooa::QuoteUpdate *wc = oc ? next_out(calls, strike_of(*oc), true) : nullptr;    // the credit spreads' wings
    const ooa::QuoteUpdate *wp = op ? next_out(puts, strike_of(*op), false) : nullptr;
    auto add = [&](const std::string &method, const std::string &side_lean, const std::vector<Leg> &legs, J max_gain, J breakevens) {
      double net = 0;
      J lj = J::array();
      for(const Leg &l : legs) {
        net += l.buy ? l.price() : -l.price();
        J leg = {{"symbol", l.q->contract.to_compact()}, {"intent", l.buy ? "BTO" : "STO"}, {"price", l.price()},
                 {"open_interest", l.q->open_interest}, {"volume", l.q->volume}};
        auto g = greeks.find(l.q->contract.to_compact());
        if(g != greeks.end()) {
          leg["iv"] = g->second["iv"];
          leg["delta"] = g->second["delta"];
        }
        lj.push_back(leg);
      }
      net = r2(net);
      J idea = {{"method", method}, {"lean", side_lean}, {"expiry", ide}, {"legs", lj}, {"net", net},
                {"net_kind", net >= 0 ? "debit" : "credit"}, {"max_gain", max_gain}, {"breakevens", breakevens},
                {"favored", side_lean == lean}, {"take_profit_pct", 50}, {"stop_loss_pct", 50}};
      std::string why = liquidity_why(legs, s);
      idea["liquidity"] = why.empty() ? "ok" : why;
      ideas.push_back(idea);
      return &ideas.back();
    };
    auto set_loss = [](J *idea, double v) { (*idea)["max_loss"] = r2(v); };
    // bull
    if(ac) {
      double K = strike_of(*ac), p = Leg{ac, true}.price();
      set_loss(add("long call", "bull", {{ac, true}}, J("unlimited"), J::array({r2(K + p)})), p * 100);
    }
    if(ac && oc) {
      double K1 = strike_of(*ac), K2 = strike_of(*oc), net = Leg{ac, true}.price() - Leg{oc, false}.price();
      set_loss(add("bull call spread", "bull", {{ac, true}, {oc, false}}, J(r2((K2 - K1 - net) * 100)), J::array({r2(K1 + net)})), net * 100);
    }
    if(op && wp) {
      double Ks = strike_of(*op), Kl = strike_of(*wp), cr = Leg{op, false}.price() - Leg{wp, true}.price();
      set_loss(add("bull put credit spread", "bull", {{op, false}, {wp, true}}, J(r2(cr * 100)), J::array({r2(Ks - cr)})), (Ks - Kl - cr) * 100);
    }
    // bear
    if(ap) {
      double K = strike_of(*ap), p = Leg{ap, true}.price();
      set_loss(add("long put", "bear", {{ap, true}}, J(r2((K - p) * 100)), J::array({r2(K - p)})), p * 100);
    }
    if(ap && op) {
      double K1 = strike_of(*ap), K2 = strike_of(*op), net = Leg{ap, true}.price() - Leg{op, false}.price();
      set_loss(add("bear put spread", "bear", {{ap, true}, {op, false}}, J(r2((K1 - K2 - net) * 100)), J::array({r2(K1 - net)})), net * 100);
    }
    if(oc && wc) {
      double Ks = strike_of(*oc), Kl = strike_of(*wc), cr = Leg{oc, false}.price() - Leg{wc, true}.price();
      set_loss(add("bear call credit spread", "bear", {{oc, false}, {wc, true}}, J(r2(cr * 100)), J::array({r2(Ks + cr)})), (Kl - Ks - cr) * 100);
    }
    // neutral
    if(op && wp && oc && wc) {
      double cr = Leg{op, false}.price() - Leg{wp, true}.price() + Leg{oc, false}.price() - Leg{wc, true}.price();
      double width = std::max(strike_of(*op) - strike_of(*wp), strike_of(*wc) - strike_of(*oc));
      set_loss(add("iron condor", "neutral", {{op, false}, {wp, true}, {oc, false}, {wc, true}}, J(r2(cr * 100)),
                   J::array({r2(strike_of(*op) - cr), r2(strike_of(*oc) + cr)})),
               (width - cr) * 100);
    }
    if(ac && ap && strike_of(*ac) == strike_of(*ap)) {
      double K = strike_of(*ac), p = Leg{ac, true}.price() + Leg{ap, true}.price();
      set_loss(add("long straddle", "neutral", {{ac, true}, {ap, true}}, J("unlimited"), J::array({r2(K - p), r2(K + p)})), p * 100);
    }
  }
  out["ideas"] = ideas;
  out["note"] = "Not financial advice: OOA's reads and its rules' structures on public market data, priced as OOA fills "
                "(buy at the ask, sell at the bid), before fees; per contract (100 shares). Defined risk only.";
  return out;
}

}  // namespace scans
}  // namespace ott
