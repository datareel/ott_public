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
// The technical checks (docs/PLAN.md section 2.1, the first scan method ported): OCA's CIP indicators, copied
// unchanged from oca_prod (oca_cip/indicators.h, oca_cip/pd.h: SMA 50 / 200, EMA 9 / 20, VWAP, MACD 12 26 9,
// RSI 14, ADX / +DI / -DI / ATR 14, Parabolic SAR, the Eastern day bars), run on bars from the data sources.
// Parity: cpp/ott_scans/tests/test_scans.cpp against the fixture oca_prod's own code made.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_TECHNICALS_H
#define OTT_SCANS_TECHNICALS_H

#include <vector>

#include "oca_cip/indicators.h"
#include "sources.h"

namespace ott {
namespace scans {

// The indicator frame of bars (oldest first). intraday: VWAP by Eastern day (else the rolling 20 bar VWAP)
inline oca::cip::Frame technicals(const std::vector<data::Bar> &bars, bool intraday) {
  oca::cip::Frame f;
  for(const auto &b : bars) {
    f.time.push_back(b.t);
    f.open.push_back(b.o);
    f.high.push_back(b.h);
    f.low.push_back(b.l);
    f.close.push_back(b.c);
    f.volume.push_back(b.v);
  }
  oca::cip::calculate_indicators(f, intraday);
  return f;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_TECHNICALS_H
