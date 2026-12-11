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
// FAM (OSA's long hold model) parity case: made-up daily bars for SPY and fourteen large companies over 1,300
// trading days (a steady compounder, a dip buy, an overheated run, a downtrend, a short history, ...) and made-up
// company fundamentals rows as the fundamentals cache holds them (score, rating, coverage, forward P/E, analyst
// target, toxic status; one ETF, one with none). The run's time 2026-12-08 16:30 ET. fam_case_run() runs the FAM
// model the way osa_prod's hold_run.h does: context (SPY), analyze, and for a BUY / ACCUMULATE the levels, the new
// plan and its warnings. One line a stock in hold's Python JSON. Compiled twice: against osa_prod cpp/osa_hold
// (fam_gen.cpp -> fixtures/fam.tsv) and against OTT's copy (test_scans). Uses tam_case.h's bar maker.
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_FAM_CASE_H
#define OTT_PARITY_FAM_CASE_H

#include <map>
#include <string>
#include <vector>

#include "tam_case.h"

// fam_model.h logs through hold_run.h's LOG(): OTT's build has its stand-in (osa_tam/hold_log.h); the osa_prod build
// of the fixture (fam_gen.cpp, without hold_run.h) gets a silent one
#ifndef OTT_HOLD_LOG_DEFINED
namespace hold {
struct ParityLog {
  void out(const std::string &, const std::string &, const std::string &) {}
};
inline ParityLog &LOG() {
  static ParityLog l;
  return l;
}
}  // namespace hold
#endif

#include "fam_model.h"

namespace parity {

struct FamFund {
  const char *ticker;
  double score;          // FAM_Score (NaN: none)
  const char *rating;    // FAM_Rating
  double coverage, forward_pe, target_mult, market_cap;
  const char *toxic;     // Toxic_Status ("" none)
  const char *toxic_reasons;
};

inline const std::vector<TamSpec> &fam_specs() {
  static const std::vector<TamSpec> s = {
      {"SPY", 300, 0.0005, 0.008, 8e7, 1300, 0.0},      {"CMPD", 60, 0.0009, 0.010, 6e6, 1300, -0.003},
      {"DIPS", 120, 0.0008, 0.011, 5e6, 1300, -0.012},  {"HOTX", 40, 0.0022, 0.015, 9e6, 1300, 0.010},
      {"FALL", 200, -0.0006, 0.012, 4e6, 1300, -0.003}, {"FLTX", 80, 0.0, 0.007, 3e6, 1300, 0.0},
      {"SHRT", 50, 0.0010, 0.012, 3e6, 280, 0.0},       {"WEAK", 70, 0.0007, 0.010, 4e6, 1300, -0.002},
      {"TOXC", 15, -0.0010, 0.030, 2e7, 1300, -0.010},  {"LMTD", 90, 0.0008, 0.009, 3e6, 1300, -0.002},
      {"ETFX", 400, 0.0005, 0.007, 9e6, 1300, 0.0},     {"NONE", 30, 0.0008, 0.010, 3e6, 1300, 0.0},
      {"STEP", 150, 0.0007, 0.008, 5e6, 1300, -0.004},  {"QUAL", 250, 0.0010, 0.009, 4e6, 1300, -0.006},
      {"CYCL", 35, 0.0006, 0.018, 8e6, 1300, -0.008},  {"ACCU", 45, 0.0011, 0.016, 6e6, 1300, 0.0035},
      {"ACC2", 90, 0.0013, 0.020, 7e6, 1300, 0.002}};
  return s;
}

inline const std::vector<FamFund> &fam_funds() {
  static const std::vector<FamFund> f = {
      {"CMPD", 78, "Strong", 0.9, 24.5, 1.18, 85e9, "", ""},
      {"DIPS", 71, "Good", 0.85, 17.2, 1.3, 140e9, "Watch", "high debt"},
      {"HOTX", 82, "Strong", 0.95, 48.0, 0.95, 300e9, "", ""},
      {"FALL", 55, "Fair", 0.8, 12.0, 1.1, 40e9, "", ""},
      {"FLTX", 64, "Good", 0.7, 15.0, 1.05, 22e9, "", ""},
      {"SHRT", 70, "Good", 0.8, 20.0, 1.2, 15e9, "", ""},
      {"WEAK", 35, "Weak", 0.75, 9.0, 1.0, 30e9, "", ""},
      {"TOXC", 30, "Toxic", 0.6, -1.0, 2.0, 11e9, "Toxic", "1-for-20 reverse split; going concern"},
      {"LMTD", 66, "Limited data", 0.3, 0.0, 0.0, 18e9, "", ""},
      {"STEP", 69, "Good", 0.9, 19.0, 1.25, 60e9, "", ""},
      {"QUAL", 88, "Strong", 1.0, 27.0, 1.15, 900e9, "", ""},
      {"CYCL", 61, "Good", 0.8, 8.0, 1.4, 12e9, "", ""},
      {"ACCU", 80, "Strong", 0.9, 30.0, 1.1, 70e9, "", ""},
      {"ACC2", 75, "Strong", 0.9, 28.0, 1.05, 45e9, "", ""}};
  return f;
}

// The fundamentals cache entry's row as the model reads it ({"row": {...}})
inline hold::J fam_fund_entry(const FamFund &f, double last_close) {
  using hold::J;
  J row = J::object();
  row["Ticker"] = f.ticker;
  row["FAM_Score"] = f.score;
  row["FAM_Rating"] = f.rating;
  row["Coverage"] = f.coverage;
  row["Company"] = std::string(f.ticker) + " Corp";
  row["Sector"] = "Made Up";
  row["Market_Cap"] = f.market_cap;
  if(f.forward_pe) row["Forward_PE"] = f.forward_pe;
  if(f.target_mult) row["Target_Mean"] = last_close * f.target_mult;
  row["Toxic_Status"] = f.toxic;
  row["Toxic_Reasons"] = f.toxic_reasons;
  return J{{"row", row}};
}

// The run: one line a stock (ticker TAB the row TAB the plan or the warnings), the context first
inline std::string fam_case_run() {
  using namespace hold;
  std::map<std::string, DailyBars> bars;
  for(const auto &sp : fam_specs()) bars[sp.ticker] = tam_bars(sp);
  FamModel m;
  m.root = "ott_parity_no_such_dir";
  for(const auto &f : fam_funds()) m.funds[f.ticker] = fam_fund_entry(f, bars[f.ticker].c.back());
  m.funds["ETFX"] = J{{"fund", true}};
  Model::DailyFn daily = [&](const std::string &t, int) -> std::pair<DailyBars, double> {
    auto it = bars.find(t);
    if(it == bars.end()) throw DataError("no bars");
    return {it->second, it->second.c.back()};
  };
  const Ts now = from_wall(days_from_civil(2026, 12, 8), 16, 30);
  J ctx = m.context(daily);
  std::string out = "context\t" + dumps(ctx) + "\n";
  for(const auto &sp : fam_specs()) {
    if(std::string(sp.ticker) == "SPY") continue;
    const DailyBars &b = bars[sp.ticker];
    J snap = J::object();
    snap["Pool_Rank"] = 1;
    snap["Dollar_Volume"] = b.c.back() * b.v.back();
    snap["Market_Cap"] = 50e9;
    snap["Name"] = std::string(sp.ticker) + " Inc";
    snap["Sector"] = "Snapshot Sector";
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

#endif  // OTT_PARITY_FAM_CASE_H
