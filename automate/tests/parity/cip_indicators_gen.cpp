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
// The CIP indicators' parity fixture, made by oca_prod's own code (cpp/oca_cip/indicators.h, pd.h and
// cpp/oca_common/oca_clock.h, compiled from an oca_prod checkout): synthetic hourly bars (a seeded random walk, no
// market data) from 2026-10-01 over the 2026-11-01 daylight saving change, some with zero volume; then every
// indicator column with intraday VWAP and with the rolling one, the SAR trend, the Eastern day of each bar, and the
// daily bars. cpp/ott_scans/tests/test_scans.cpp recomputes it all with OTT's copy and compares.
//
//   g++ -std=c++17 -O2 -ffp-contract=off -I OCA/cpp/oca_cip -I OCA/cpp/oca_common automate/tests/parity/cip_indicators_gen.cpp \
//       -o /tmp/cip_gen && /tmp/cip_gen > automate/tests/fixtures/cip_indicators.tsv
// -ffp-contract=off as oca_prod's and OTT's builds (RHEL 10's GCC targets x86-64-v3, with FMA, by default).
// ----------------------------------------------------------- //
#include <cstdint>
#include <cstdio>

#include "indicators.h"

using namespace oca::cip;

namespace {
std::uint64_t seed = 20261208;
double rnd() {   // [0, 1), a 64-bit LCG (the same numbers on every compiler)
  seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
  return static_cast<double>(seed >> 11) / 9007199254740992.0;
}
void put(double v) {
  if(v != v) std::printf("\tnan");
  else std::printf("\t%.17g", v);
}
}  // namespace

int main() {
  Frame f;
  const int n = 1500;
  double px = 100;
  for(int i = 0; i < n; i++) {
    f.time.push_back(1790812800LL + i * 3600LL);   // 2026-10-01T00:00:00Z
    double o = px, c = px * (1 + (rnd() - 0.5) * 0.02);
    double h = std::max(o, c) * (1 + rnd() * 0.006), l = std::min(o, c) * (1 - rnd() * 0.006);
    f.open.push_back(o);
    f.high.push_back(h);
    f.low.push_back(l);
    f.close.push_back(c);
    f.volume.push_back(i % 37 == 5 ? 0.0 : std::floor(1000 + rnd() * 50000));
    px = c;
  }
  Frame g = f;
  calculate_indicators(f, true);
  calculate_indicators(g, false);
  std::printf("# oca_prod cpp/oca_cip/indicators.h (oca_prod master) on synthetic hourly bars; columns: time open high low "
              "close volume et_day sma50 sma200 ema9 ema20 vwap psar sar_trend macd macd_signal macd_hist rsi14 adx14 "
              "plus_di minus_di atr14 vwap_rolling\n");
  for(int i = 0; i < n; i++) {
    std::printf("bar\t%lld", static_cast<long long>(f.time[i]));
    for(double v : {f.open[i], f.high[i], f.low[i], f.close[i], f.volume[i]}) put(v);
    std::printf("\t%lld", static_cast<long long>(f.et_day(i)));
    for(double v : {f.sma50[i], f.sma200[i], f.ema9[i], f.ema20[i], f.vwap[i], f.psar[i]}) put(v);
    std::printf("\t%d", f.sar_trend[i]);
    for(double v : {f.macd[i], f.macd_signal[i], f.macd_hist[i], f.rsi14[i], f.adx14[i], f.plus_di[i], f.minus_di[i],
                    f.atr14[i], g.vwap[i]})
      put(v);
    std::printf("\n");
  }
  Daily d = daily_bars(f);
  for(size_t i = 0; i < d.size(); i++) {
    std::printf("day\t%lld", static_cast<long long>(d.day[i]));
    for(double v : {d.open[i], d.high[i], d.low[i], d.close[i], d.volume[i], d.bars[i]}) put(v);
    std::printf("\n");
  }
  return 0;
}
