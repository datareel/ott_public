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
// Coins in play, one coin (docs/PLAN.md section 2.1, the second scan method ported): OCA's CIP signals copied
// unchanged from oca_prod (oca_cip/signals.h, peak.h): the coin's activity and setup measures from its hourly bars,
// the CIP score (activity up to 60, setup in the coin's direction up to 40), the direction, the swing plan and the
// reasons in plain words. cip_signals() makes the calls in the order of oca_prod's cip_run.h analyze_coin (its
// candle fetch, daily profile, block levels and day trade fields are the next methods).
// Parity: test_scans against the fixture oca_prod's own code made (automate/tests/parity/cip_signals_gen.cpp,
// which calls this same function with oca_prod's headers).
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_CIP_SIGNALS_H
#define OTT_SCANS_CIP_SIGNALS_H

#include <cstdint>
#include <string>

#include "daytrade.h"
#include "indicators.h"
#include "peak.h"
#include "signals.h"

namespace ott {
namespace scans {

struct CipCoin {
  oca::py::Row row;              // Product, the measures, Peak_Status (null), the score, the plan, Reasons
  oca::cip::PeakStatus status;   // the coin's peak hours now
};

// h: the coin's hourly bars, oldest first (at least Settings.min_bars); the indicators are added here.
// snap: the market snapshot's fields for the coin (name, symbol, new, volume_change_24h_pct; may be empty).
inline CipCoin cip_signals(const std::string &product, oca::cip::Frame h, const oca::py::Row &snap,
                           const oca::cip::Settings &st, std::int64_t now) {
  using namespace oca::cip;
  calculate_indicators(h, true);
  Daily daily = daily_bars(h);
  Profile profile = build_profile(h);
  auto windows = peak_windows(profile, st.peak_threshold);
  CipCoin c;
  c.status = window_status(windows, now);
  bool forming = h.time.back() + 3600 > now;
  oca::py::Row m = measure(h, daily, snap, st, forming);
  oca::py::Row s = score(m, c.status, st);
  oca::py::Row p = plan(m, s, st);
  oca::py::Row &r = c.row;
  r["Product"] = str(product);
  for(auto &kv : m.kv) r[kv.first] = kv.second;
  r["Peak_Status"] = oca::py::Value::null();
  for(auto &kv : s.kv) r[kv.first] = kv.second;
  for(auto &kv : p.kv) r[kv.first] = kv.second;
  r["Reasons"] = str(reasons(m, s, c.status));
  return c;
}

// The whole analyzed coin, as oca_prod's analyze_coin returns it: cip_signals()'s row, then the daily profile
// (run-ups and dips from the day's open), the peak text, the candles' source, the snapshot's Pre_Score and
// Volume_Rank; the peak windows, the block levels and the last 48 closes beside it (the third scan method)
inline oca::cip::Coin cip_coin(const std::string &product, const oca::cip::Frame &bars, const oca::py::Row &snap,
                               const oca::cip::Settings &st, std::int64_t now, const std::string &source) {
  using namespace oca::cip;
  Frame h = bars;
  calculate_indicators(h, true);
  Daily daily = daily_bars(h);
  Profile profile = build_profile(h);
  auto windows = peak_windows(profile, st.peak_threshold);
  CipCoin c1 = cip_signals(product, bars, snap, st, now);
  Coin c;
  c.r = c1.row;
  c.status = c1.status;
  oca::py::Row dp = daily_profile(daily, st.daytrade_lookback);
  for(auto &kv : dp.kv) c.r[kv.first] = kv.second;
  c.r["Peak_Text"] = str(window_text(c.status));
  c.r["Candles_Source"] = str(source);
  const oca::py::Value *ps = snap.get("Pre_Score"), *vr = snap.get("Volume_Rank");
  c.r["Pre_Score"] = ps ? *ps : num(NaN);
  c.r["Volume_Rank"] = vr ? *vr : num(NaN);
  for(auto &w : windows) c.windows.push_back({w.start_how, w.hours});
  bool weekend = oca::clock::plan_day(now, oca::clock::parse_hhmm(st.flatten_time)).weekend;
  c.blocks = block_levels(h, h.close.back(), weekend, st.daytrade_lookback);
  for(size_t i = h.size() > 48 ? h.size() - 48 : 0; i < h.size(); i++) c.closes.push_back({h.time[i], h.close[i]});
  return c;
}

// The day trade list from analyzed coins (oca_prod's daytrade.build, unchanged): the first score, the order book
// check (book_fn; none = no book), the day trade score and plan, the entry window, the exit rules, the top coins.
// market: BTC_Change_24h
inline oca::cip::DayTradeList cip_day_trades(const std::vector<oca::cip::Coin> &coins, const oca::cip::BookFn &book_fn,
                                             const oca::cip::Settings &st, std::int64_t now, const oca::py::Row &market,
                                             std::vector<std::string> &warnings) {
  return oca::cip::build(coins, book_fn, st, now, market, [&](const std::string &w) { warnings.push_back(w); });
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_CIP_SIGNALS_H
