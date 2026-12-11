// ----------------------------------------------------------- //
// C++ Header File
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
// OOA's options flow reads parity case: made-up option quote sets of four underlyings (call heavy, put heavy,
// balanced, thin) with bids, asks, last prices on the ask, on the bid, between and missing, and made-up OSA feed
// bars (220 daily bars, a morning of 1 minute bars, a down day too). options_case_run() runs ooa_prod's
// options_read and read_tag (cpp/src/trading/strategy.h) and flow_side, short_interest, feed_history and
// feed_intraday (cpp/src/agents/osa_signals.h) on them. One line a result, nlohmann's dump.
// Compiled twice: against ooa_prod's sources (options_gen.cpp -> fixtures/options.tsv) and against OTT's copy
// (cpp/ott_scans/ooa_options, test_scans).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_OPTIONS_CASE_H
#define OTT_PARITY_OPTIONS_CASE_H

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"
#include "osa_signals.h"
#ifdef OTT_OPTIONS_CASE_OOA_PROD
#include "strategy.h"   // ooa_prod: options_read lives in strategy.h
#else
#include "flow_read.h"  // OTT: the same code, without the Strategy hook
#endif

namespace parity {

namespace options_case {

// a small fixed generator (no <random>: the same numbers on every compiler)
struct Lcg {
  std::uint64_t s;
  explicit Lcg(std::uint64_t seed) : s(seed) {}
  std::uint64_t next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return s >> 33;
  }
  int range(int lo, int hi) { return lo + static_cast<int>(next() % static_cast<std::uint64_t>(hi - lo + 1)); }
};

inline ooa::Date plus_days(ooa::Date d, int n) {
  static const int mdays[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  for(int i = 0; i < n; i++) {
    int md = mdays[d.month - 1] + (d.month == 2 && d.year % 4 == 0 ? 1 : 0);
    if(++d.day > md) {
      d.day = 1;
      if(++d.month > 12) {
        d.month = 1;
        d.year++;
      }
    }
  }
  return d;
}

// call_weight / put_weight: volume scale per side; side_mode 0 ask, 1 bid, 2 mixed
inline std::vector<ooa::QuoteUpdate> chain(const std::string &root, double spot, int call_weight, int put_weight,
                                           int side_mode, std::uint64_t seed) {
  Lcg g(seed);
  std::vector<ooa::QuoteUpdate> out;
  ooa::Date base{2026, 12, 8};
  for(int dte : {3, 10, 17, 31, 45, 80}) {
    ooa::Date ex = plus_days(base, dte);
    for(int k = -6; k <= 6; k++) {
      double strike = spot * (1.0 + 0.025 * k);
      std::int64_t sm = static_cast<std::int64_t>(strike) * 1000 + (k % 2 == 0 ? 0 : 500);
      for(int right = 0; right < 2; right++) {
        ooa::QuoteUpdate q;
        q.contract.root = root;
        q.contract.expiry = ex;
        q.contract.right = right == 0 ? ooa::OptionRight::Call : ooa::OptionRight::Put;
        q.contract.strike_milli = sm;
        double intrinsic = right == 0 ? spot - sm / 1000.0 : sm / 1000.0 - spot;
        double mid = (intrinsic > 0 ? intrinsic : 0) + 0.4 + 0.05 * dte + g.range(0, 40) / 100.0;
        q.bid = static_cast<ooa::Price>(mid * 100 - 5) * 100;
        q.ask = static_cast<ooa::Price>(mid * 100 + 5) * 100;
        q.bid_size = g.range(1, 50);
        q.ask_size = g.range(1, 50);
        int w = right == 0 ? call_weight : put_weight;
        int near = 7 - (k < 0 ? -k : k);
        q.volume = w == 0 ? 0 : static_cast<std::int64_t>(w) * near * g.range(1, 9);
        q.open_interest = g.range(0, 3000);
        int pick = side_mode == 2 ? g.range(0, 3) : side_mode;
        if(pick == 0) q.last = q.ask;
        else if(pick == 1) q.last = q.bid;
        else if(pick == 2) q.last = (q.bid + q.ask) / 2;
        else q.last = 0;
        if(g.range(0, 19) == 0) q.volume = -1;   // a quote without volume
        out.push_back(q);
      }
    }
  }
  return out;
}

inline ooa::OsaFeedSymbol feed(double start, double drift, bool down_day, std::uint64_t seed) {
  Lcg g(seed);
  ooa::OsaFeedSymbol s;
  ooa::Date d{2026, 1, 20};
  double c = start;
  int made = 0;
  while(made < 220) {
    d = plus_days(d, 1);
    // skip made-up weekends by day number (good enough for a date key)
    if(((d.day + d.month * 3) % 7) >= 5) continue;
    double o = c;
    c = c * (1.0 + drift + (g.range(-150, 150) / 10000.0));
    double h = (o > c ? o : c) * (1.0 + g.range(0, 80) / 10000.0);
    double l = (o < c ? o : c) * (1.0 - g.range(0, 80) / 10000.0);
    char key[16];
    std::snprintf(key, sizeof key, "%04d-%02d-%02d", d.year, d.month, d.day);
    s.daily[key] = {o, h, l, c, static_cast<double>(g.range(500000, 4000000))};
    made++;
  }
  // 2026-12-08 9:30 ET = 14:30 UTC; 120 one minute bars
  std::int64_t t0 = 1796740200;
  double p = c * (down_day ? 0.985 : 1.01);
  for(int i = 0; i < 120; i++) {
    double o = p;
    p = p * (1.0 + (down_day ? -0.0004 : 0.0003) + g.range(-30, 30) / 10000.0);
    double h = (o > p ? o : p) + 0.02, l = (o < p ? o : p) - 0.02;
    s.minutes[t0 + 60 * i] = {o, h, l, p, static_cast<double>(g.range(2000, 40000))};
  }
  return s;
}

inline std::string run() {
  using J = nlohmann::json;
  std::string out;
  auto line = [&](const std::string &tag, const J &j) { out += tag + "\t" + j.dump() + "\n"; };
  const ooa::Timestamp now = 1796747400LL * ooa::kNsPerSecond;   // 2026-12-08 11:30 ET
  struct U {
    const char *root;
    double spot;
    int cw, pw, side;
  };
  const U us[] = {{"AAA", 101.37, 9, 2, 0}, {"BBB", 47.2, 2, 8, 1}, {"CCC", 312.9, 5, 5, 2}, {"DDD", 12.4, 1, 0, 2}};
  std::uint64_t seed = 11;
  for(const U &u : us) {
    std::vector<ooa::QuoteUpdate> qs = chain(u.root, u.spot, u.cw, u.pw, u.side, seed++);
    if(std::string(u.root) == "DDD") qs.resize(30);   // thin
    ooa::Price spot = static_cast<ooa::Price>(u.spot * ooa::kPriceScale + 0.5);
    for(int days : {30, 7, 60}) {
      ooa::OptionsRead r = ooa::options_read(qs, spot, now, days);
      J j = {{"call_volume", r.call_volume}, {"put_volume", r.put_volume}, {"call_put_ratio", r.call_put_ratio},
             {"put_share", r.put_share}, {"ntm_calls", r.ntm_calls}, {"ntm_puts", r.ntm_puts}, {"tag", r.tag},
             {"near_call_volume", r.near_call_volume}, {"near_put_volume", r.near_put_volume},
             {"near_ratio", r.near_ratio}, {"near_tag", r.near_tag},
             {"top_call", r.has_top_call ? r.top_call.to_compact() : ""},
             {"top_put", r.has_top_put ? r.top_put.to_compact() : ""},
             {"near_top", r.has_near_top ? r.near_top.to_compact() : ""},
             {"near_top_distance_pct", r.near_top_distance_pct}};
      line(std::string("read\t") + u.root + "\t" + std::to_string(days), j);
    }
    line(std::string("flow_side\t") + u.root, ooa::flow_side(qs));
  }
  for(auto cp : {std::pair<long, long>{0, 0}, {0, 500}, {499, 0}, {300, 100}, {100, 300}, {1500, 499}, {501, 1500},
                 {1000, 1000}, {2999, 1000}, {3000, 1000}})
    line("read_tag\t" + std::to_string(cp.first) + "\t" + std::to_string(cp.second), J(ooa::read_tag(cp.first, cp.second)));
  J inputs = {{"updated", "2026-12-05T20:00:00"},
              {"symbols",
               {{"AAA", {{"shortPercentOfFloat", 0.0412}, {"shortRatio", 1.87}, {"floatShares", 152000000.4}}},
                {"BBB", {{"shortPercentOfFloat", 0.2391}, {"shortRatio", 6.3}}},
                {"CCC", {{"shortRatio", 2.04}}},
                {"DDD", {{"name", "no numbers"}}},
                {"EEE", "not an object"}}}};
  for(const char *s : {"AAA", "BBB", "CCC", "DDD", "EEE", "ZZZ"}) line(std::string("short_interest\t") + s, ooa::short_interest(inputs, s));
  line("short_interest\tbad_inputs", ooa::short_interest(J::array(), "AAA"));
  struct F {
    const char *name;
    double start, drift;
    bool down;
  };
  const F fs[] = {{"up", 50.0, 0.004, false}, {"down", 220.0, -0.003, true}, {"flat", 18.0, 0.0, false}};
  for(const F &f : fs) {
    ooa::OsaFeedSymbol s = feed(f.start, f.drift, f.down, seed++);
    line(std::string("history\t") + f.name, ooa::feed_history(s));
    line(std::string("intraday\t") + f.name, ooa::feed_intraday(s, now));
    ooa::OsaFeedSymbol few;
    int n = 0;
    for(auto &kv : s.daily) {
      if(n++ >= 12) break;
      few.daily.insert(kv);
    }
    line(std::string("history_short\t") + f.name, ooa::feed_history(few));
    line(std::string("intraday_empty\t") + f.name, ooa::feed_intraday(few, now));
  }
  return out;
}

}  // namespace options_case

inline std::string options_case_run() { return options_case::run(); }

}  // namespace parity

#endif  // OTT_PARITY_OPTIONS_CASE_H
