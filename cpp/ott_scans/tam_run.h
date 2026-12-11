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
// TAM, OSA's swing trade model (docs/PLAN.md section 2.2, the seventh scan method ported): osa_prod cpp/osa_hold
// tam_model.h and its plan engine (hold_*.h) at 9e0331a, copied into osa_tam/ (stand-ins: hold_fmt.h's file writer,
// hold_time.h's US Eastern time). For each stock: the daily analysis (score 0-100: trend, momentum against SPY, setup,
// room to the 52 week high; the rating BUY / PULLBACK / WATCH / AVOID; the reasons), and for a BUY or PULLBACK the
// plan as OSA's hold engine issues it (the entry range with a buy-by time, the average-down levels, the stop, the
// sell points with dates, the sell warnings). tam_scan() runs it on bars the caller gives.
// Parity: test_scans runs automate/tests/parity/tam_case.h against the fixture osa_prod's own model wrote.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_TAM_RUN_H
#define OTT_SCANS_TAM_RUN_H

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "sip_run_csv.h"
#include "osa_tam/py_json.h"

// Python's float repr for hold's JSON (osa_prod defines it in osa_tam_swing.cpp; the same as siprun::py_repr)
namespace sipinputs {
inline std::string py_float_repr(double x) { return siprun::py_repr(x); }
}  // namespace sipinputs

#include "tam_model.h"

namespace ott {
namespace scans {

struct TamPick {
  std::string ticker;
  hold::J row;     // the analysis (Score, Rating, Reasons, Price, ...)
  hold::J plan;    // the plan (BUY / PULLBACK with levels), else null
  std::vector<hold::Warning> warnings;
  std::string error;   // the stock could not be analyzed (too little history, no bars)
};

struct TamScanResult {
  hold::J context;              // SPY's trend and returns
  std::vector<TamPick> picks;   // best score first; errors last
};

// daily(ticker, history_days) -> (closed daily bars oldest first, the last price); throws hold::DataError
inline TamScanResult tam_scan(const std::vector<std::string> &tickers, const hold::Model::DailyFn &daily, hold::Ts now,
                              const std::string &root = "") {
  using namespace hold;
  TamScanResult res;
  TamModel m;
  m.root = root.empty() ? fs::path("ott_no_osa_data") : fs::path(root);
  res.context = m.context(daily);
  for(const auto &t : tickers) {
    TamPick p;
    p.ticker = t;
    try {
      auto dp = daily(t, m.history_days);
      if((int)dp.first.size() < m.min_bars) throw DataError("only " + std::to_string(dp.first.size()) + " daily bars (TAM needs " + std::to_string(m.min_bars) + ")");
      J snap = J::object();
      snap["Dollar_Volume"] = dp.first.c.back() * dp.first.v.back();
      p.row = m.analyze(t, dp.first, dp.second, snap, res.context, now);
      p.plan = nullptr;
      if(m.rates_plan(p.row)) {
        Levels lv = m.levels(p.row, now);
        if(lv.ok) {
          double price = p.row["Price"].get<double>();
          p.plan = new_plan(m.key, t, now, price, p.row, lv);
          p.warnings = m.warnings(p.row, &p.plan, res.context, now);
          apply_warnings(p.plan, p.warnings, now, price);
        }
      } else {
        p.warnings = m.warnings(p.row, nullptr, res.context, now);
      }
    } catch(const std::exception &e) {
      p.error = e.what();
    }
    res.picks.push_back(p);
  }
  std::stable_sort(res.picks.begin(), res.picks.end(), [](const TamPick &a, const TamPick &b) {
    if(a.error.empty() != b.error.empty()) return a.error.empty();
    double x = a.row.is_object() && a.row.contains("Score") && a.row["Score"].is_number() ? a.row["Score"].get<double>() : -1;
    double y = b.row.is_object() && b.row.contains("Score") && b.row["Score"].is_number() ? b.row["Score"].get<double>() : -1;
    return x > y;
  });
  return res;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_TAM_RUN_H
