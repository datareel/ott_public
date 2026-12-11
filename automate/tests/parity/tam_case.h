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
// TAM (OSA's swing trade model) parity case: made-up daily bars for SPY and twelve stocks (uptrends, a pullback, a
// breakout, a hot run, a downtrend, flat, a short history), the run's time 2026-12-08 16:30 ET. tam_case_run() runs
// the TAM model the way osa_prod's hold_run.h does for each stock: context (SPY), analyze, and for a BUY / PULLBACK
// the levels, the new plan and its warnings. One line a stock in hold's Python JSON (hold::dumps). Compiled twice:
// against osa_prod cpp/osa_hold (tam_gen.cpp -> fixtures/tam.tsv) and against OTT's copy (test_scans).
// The includer defines sipinputs::py_float_repr (Python's float repr) before including tam_model.h.
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_TAM_CASE_H
#define OTT_PARITY_TAM_CASE_H

#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "tam_model.h"

namespace parity {

struct TamSpec {
  const char *ticker;
  double start, drift, wiggle, vol;
  int days;          // trading days of history
  double last_move;  // the last 25 days' extra drift a day (a pullback below 0, a run above 0)
};

inline const std::vector<TamSpec> &tam_specs() {
  static const std::vector<TamSpec> s = {
      {"SPY", 400, 0.0006, 0.008, 8e7, 520, 0.0},     {"TRND", 50, 0.0015, 0.012, 6e6, 520, 0.0},
      {"PULL", 80, 0.0018, 0.010, 4e6, 520, -0.006},  {"BRKO", 30, 0.0004, 0.015, 9e6, 520, 0.008},
      {"HOTR", 20, 0.0020, 0.020, 2e7, 520, 0.020},   {"DOWN", 120, -0.0012, 0.012, 5e6, 520, -0.002},
      {"FLAT", 45, 0.0, 0.006, 3e6, 520, 0.0},        {"YUNG", 25, 0.002, 0.015, 3e6, 150, 0.0},
      {"STDY", 210, 0.0009, 0.007, 2e6, 520, 0.001},  {"VOLT", 15, 0.0010, 0.035, 3e7, 520, -0.004},
      {"DIPB", 65, 0.0013, 0.011, 7e6, 520, -0.010},  {"RUNR", 35, 0.0025, 0.014, 1e7, 520, 0.004},
      {"MIDL", 95, 0.0007, 0.009, 4e6, 520, 0.002},  {"UPPB", 60, 0.0016, 0.008, 6e6, 520, -0.0025},
      {"UPP2", 100, 0.0012, 0.007, 5e6, 520, -0.0018}, {"UPP3", 40, 0.0020, 0.009, 8e6, 520, -0.0030},
      {"UPP4", 150, 0.0010, 0.006, 3e6, 520, -0.0010}, {"UPP5", 70, 0.0014, 0.010, 6e6, 520, -0.0040},
      {"UPP6", 55, 0.0018, 0.008, 9e6, 520, -0.0015}, {"UPP7", 33, 0.0011, 0.009, 4e6, 520, -0.0022}};
  return s;
}

// a deterministic wobble in [-1, 1)
inline double tam_noise(std::uint64_t &st) {
  st = st * 6364136223846793005ULL + 1442695040888963407ULL;
  return ((double)(st >> 11) / 9007199254740992.0) * 2 - 1;
}

// The bars: trading days (Monday to Friday, hold's NYSE holidays skipped) ending 2026-12-08
inline hold::DailyBars tam_bars(const TamSpec &sp) {
  std::vector<std::int64_t> days;
  std::int64_t d = hold::days_from_civil(2026, 12, 8);
  while((int)days.size() < sp.days) {
    if(hold::is_trading_day(d)) days.insert(days.begin(), d);
    d--;
  }
  std::uint64_t st = 0x9e3779b97f4a7c15ULL;
  for(const char *p = sp.ticker; *p; p++) st = st * 131 + (unsigned char)*p;
  hold::DailyBars b;
  double c = sp.start;
  for(std::size_t i = 0; i < days.size(); i++) {
    double drift = sp.drift + (i + 25 >= days.size() ? sp.last_move : 0.0);
    double o = c * (1 + tam_noise(st) * sp.wiggle * 0.3);
    double nc = o * (1 + drift + tam_noise(st) * sp.wiggle);
    double hi = std::max(o, nc) * (1 + std::fabs(tam_noise(st)) * sp.wiggle * 0.6);
    double lo = std::min(o, nc) * (1 - std::fabs(tam_noise(st)) * sp.wiggle * 0.6);
    double v = std::floor(sp.vol * (1 + tam_noise(st) * 0.4));
    b.day.push_back(days[i]);
    b.o.push_back(o);
    b.h.push_back(hi);
    b.l.push_back(lo);
    b.c.push_back(nc);
    b.v.push_back(v);
    c = nc;
  }
  return b;
}

// The run: one line a stock (ticker TAB the row TAB the plan or "null"), the context first
inline std::string tam_case_run() {
  using namespace hold;
  std::map<std::string, DailyBars> bars;
  for(const auto &sp : tam_specs()) bars[sp.ticker] = tam_bars(sp);
  TamModel m;
  m.root = "ott_parity_no_such_dir";
  Model::DailyFn daily = [&](const std::string &t, int) -> std::pair<DailyBars, double> {
    auto it = bars.find(t);
    if(it == bars.end()) throw DataError("no bars");
    return {it->second, it->second.c.back()};
  };
  const Ts now = from_wall(days_from_civil(2026, 12, 8), 16, 30);
  J ctx = m.context(daily);
  std::string out = "context\t" + dumps(ctx) + "\n";
  for(const auto &sp : tam_specs()) {
    if(std::string(sp.ticker) == "SPY") continue;
    const DailyBars &b = bars[sp.ticker];
    J snap = J::object();
    snap["Dollar_Volume"] = b.c.back() * b.v.back();
    snap["Name"] = std::string(sp.ticker) + " Inc";
    snap["Sector"] = "Made Up";
    out += sp.ticker;
    try {
      J row = m.analyze(sp.ticker, b, b.c.back(), snap, ctx, now);
      out += "\t" + dumps(row);
      if(m.rates_plan(row)) {
        Levels lv = m.levels(row, now);
        if(lv.ok) {
          J plan = new_plan(m.key, sp.ticker, now, row["Price"].get<double>(), row, lv);
          apply_warnings(plan, m.warnings(row, &plan, ctx, now), now, row["Price"].get<double>());
          out += "\t" + dumps(plan);
        } else {
          out += "\tlevels not ok";
        }
      } else {
        auto w = m.warnings(row, nullptr, ctx, now);
        out += "\twarnings";
        for(const auto &x : w) out += " " + x.code + ":" + x.level;
      }
    } catch(const DataError &e) {
      out += std::string("\tDataError: ") + e.what();
    }
    out += "\n";
  }
  return out;
}

}  // namespace parity

#endif  // OTT_PARITY_TAM_CASE_H
