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
// FAM, OSA's long hold model (docs/PLAN.md section 2.2, the eighth scan method ported): osa_prod cpp/osa_hold
// fam_model.h at 9e0331a, copied unchanged into osa_tam/ beside TAM (the same plan engine; hold_log.h stands in for
// hold_run.h's log). For each large company: the analysis on its fundamentals (the score 0-100: fundamentals 50,
// value 20, health 30; the rating BUY / ACCUMULATE / WATCH / AVOID; the reasons), and for a BUY or ACCUMULATE the
// plan as OSA's hold engine issues it (the accumulation zone with a buy-by time, two average-down levels, the
// weekly-close stop, three sell points with dates, the reviews, the sell warnings). fam_scan() runs it on the bars
// and the fundamentals the caller gives (the fundamentals cache entries: {"row": {...}}, {"fund": true} for an ETF,
// {"error": "..."}).
// Parity: test_scans runs automate/tests/parity/fam_case.h against the fixture osa_prod's own model wrote.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_FAM_RUN_H
#define OTT_SCANS_FAM_RUN_H

#include <chrono>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "osa_tam/hold_log.h"
#include "tam_run.h"
#include "fam_model.h"
#include "osa_tam/fam_fund.h"

namespace ott {
namespace scans {

// daily(ticker, history_days) as tam_scan; funds: ticker -> the fundamentals cache entry; snaps: ticker -> the pool
// row (Market_Cap, Name, Sector, Pool_Rank; may be empty)
inline TamScanResult fam_scan(const std::vector<std::string> &tickers, const hold::Model::DailyFn &daily, hold::Ts now,
                              const std::map<std::string, hold::J> &funds, const std::map<std::string, hold::J> &snaps = {}) {
  using namespace hold;
  TamScanResult res;
  FamModel m;
  m.root = fs::path("ott_no_osa_data");
  for(const auto &kv : funds) m.funds[kv.first] = kv.second;
  res.context = m.context(daily);
  for(const auto &t : tickers) {
    TamPick p;
    p.ticker = t;
    try {
      auto dp = daily(t, m.history_days);
      if((int)dp.first.size() < m.min_bars) throw DataError("only " + std::to_string(dp.first.size()) + " daily bars (FAM needs " + std::to_string(m.min_bars) + ")");
      auto sn = snaps.find(t);
      J snap = sn != snaps.end() && sn->second.is_object() ? sn->second : J::object();
      if(!snap.contains("Dollar_Volume")) snap["Dollar_Volume"] = dp.first.c.back() * dp.first.v.back();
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

// The company fundamentals of these tickers as fam_scan takes them: a cache entry (cache_dir/<TICKER>.json) newer than
// max_age_hours, else read by the reader (Finviz Elite when a token is given, the Yahoo profile, splits and statements,
// the Nasdaq split calendar), which writes the cache. ETFs come back {"fund": true}, failures {"error": "..."}.
inline std::map<std::string, hold::J> fam_fundamentals(const std::vector<std::string> &tickers, hold::famfund::Reader &reader,
                                                       const std::filesystem::path &cache_dir, double max_age_hours, hold::famfund::Day today,
                                                       const std::string &generated, int *read_count = nullptr) {
  using namespace hold;
  std::map<std::string, J> out;
  std::vector<std::string> missing;
  const double now = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  auto file_of = [&](std::string t) {
    for(size_t p; (p = t.find('^')) != std::string::npos;) t.replace(p, 1, "IDX_");
    return cache_dir / (t + ".json");
  };
  for(const auto &t : tickers) {
    std::string text;
    if(read_file(file_of(t).string(), text)) {
      try {
        J got = loads(text);
        double epoch = got.is_object() && got.contains("epoch") && got["epoch"].is_number() ? got["epoch"].get<double>() : 0.0;
        if(got.is_object() && now - epoch <= max_age_hours * 3600) {
          out[t] = got;
          continue;
        }
      } catch(const std::exception &) {
      }
    }
    missing.push_back(t);
  }
  if(read_count) *read_count = (int)missing.size();
  if(missing.empty()) return out;
  J failed = reader.fetch(missing, cache_dir, today, generated);
  for(const auto &t : missing) {
    if(failed.is_object() && failed.contains(t)) {
      out[t] = failed[t];
      continue;
    }
    std::string text;
    try {
      if(read_file(file_of(t).string(), text)) {
        out[t] = loads(text);
        continue;
      }
    } catch(const std::exception &) {
    }
    out[t] = J{{"error", "the fundamentals reader wrote no cache entry"}};
  }
  return out;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_FAM_RUN_H
