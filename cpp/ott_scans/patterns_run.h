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
// OSA's candlestick and chart pattern detectors (docs/PLAN.md section 2.2): osa_prod cpp/osa_trader/patterns.h and
// the headers it needs (pandas_lite.h, patterns_catalog.h, pyjson.h, trader_py.h, reg_py.h) at 9e0331a, copied into
// osa_patterns/. Two stand-ins: patterns.h takes its patterns folder and the general rules switch from the program
// (patterns_root_ref(), general_rules_ref()) instead of OSA_DATA / OSA_PATTERNS_DIR / OSA_PATTERN_GENERAL_RULES;
// reg_py.h leaves out stamp() and epoch_of() (localtime_r / timegm, which nothing here calls).
//
// What it finds: every pattern of OSA's catalog on 1, 5 and 15 minute bars of the day (resampled from 1 minute) and
// on daily bars, each with its direction, level, the pattern's own stop and target, the strength, the session
// phase, and the verdict from OSA's back tests (a patterns folder: edge_patterns.json, edges.json, book_refs.json):
// EDGE (a tested edge), NEUTRAL (tested, no edge) or UNTESTED; with the book's rules (and the general rules, when
// on) the entry, stop and target they give. candle_checks(): OSA's candle checks of the last bars (close over VWAP,
// holding the first low, the last bar's relative volume, higher lows).
// patterns_frame() / patterns_daily() turn OTT's bars (UTC start seconds) into the detectors' (naive US Eastern).
// Parity: test_scans runs automate/tests/parity/patterns_case.h against the fixture osa_prod's own header wrote.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_PATTERNS_RUN_H
#define OTT_SCANS_PATTERNS_RUN_H

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "hold_time.h"
#include "patterns.h"

namespace ott {
namespace scans {

struct PatInBar {
  std::int64_t t = 0;   // the bar's start, UTC seconds
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

// "YYYY-MM-DDTHH:MM:SS", US Eastern wall time
inline std::string et_iso(std::int64_t t) {
  hold::Wall w = hold::wall((hold::Ts)t * hold::US);
  char b[32];
  std::snprintf(b, sizeof b, "%sT%02d:%02d:%02d", hold::day_iso(w.day).c_str(), w.H, w.M, w.S);
  return b;
}

// 1 minute bars -> the detectors' frame (naive ET times), only bars started by now_s
inline otr::Frame patterns_frame(const std::vector<PatInBar> &in, std::int64_t now_s) {
  otr::Frame f;
  for(const auto &x : in) {
    if(x.t > now_s || !(x.o > 0 && x.h > 0 && x.l > 0 && x.c > 0)) continue;
    f.push(et_iso(x.t), x.o, x.h, x.l, x.c, x.v);
  }
  return f;
}

// Daily bars -> the detectors' daily Bars (midnight ET times), up to and including day (ET day number)
inline otr::patterns::Bars patterns_daily(const std::vector<PatInBar> &in, std::int64_t day) {
  otr::patterns::Bars b;
  for(const auto &x : in) {
    hold::Wall w = hold::wall((hold::Ts)(x.t + 6 * 3600) * hold::US);   // a daily bar's date (midnight UTC or ET)
    if(w.day > day || !(x.o > 0 && x.h > 0 && x.l > 0 && x.c > 0)) continue;
    b.t.push_back(otr::iso_secs(hold::day_iso(w.day) + "T00:00:00"));
    b.o.push_back(x.o);
    b.h.push_back(x.h);
    b.l.push_back(x.l);
    b.c.push_back(x.c);
    b.v.push_back(x.v);
  }
  return b;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_PATTERNS_RUN_H
