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
// OSA's SIP forecast cone (docs/PLAN.md section 2.2): osa_prod cpp/osa_sip_cone/cone_model.h at 9e0331a, copied
// unchanged into osa_cone/. From the last closed 5 minute bar of the session, the price quantiles (10, 25, 50, 75,
// 90%) 5, 15, 30 and 60 minutes out, the odds the price is higher in an hour, the worst dip to expect, and with a
// fitted model (osa_prod's forecast_model.json + calibration.json, `--model`) the odds Sell 1 comes before the stop
// and of a new high. Without a model (or one over 7 days old) the cone is OSA's baseline: the normal quantiles of
// the stock's own 5 minute volatility (realized over the last hour, blended with the ATR).
// cone_bars() turns OTT's bars (UTC start seconds) into the cone's (US Eastern date and start minute; final when
// ended by now); cone_run() evaluates each row the way osa_sip_cone.cpp's loop does.
// Not here: the SIP spike class cone (cone_spike.h: it needs OSA's fitted spike model and its Level 2, options and
// news files), the charts, the forecast database.
// Parity: test_scans runs automate/tests/parity/cone_case.h against the fixture osa_prod's own header wrote.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_CONE_RUN_H
#define OTT_SCANS_CONE_RUN_H

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "cone_model.h"
#include "hold_time.h"

namespace ott {
namespace scans {

struct ConeInBar {
  std::int64_t t = 0;   // the bar's start, UTC seconds
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

// OTT's 5 minute bars -> the cone's (date and start minute, US Eastern); a bar not yet ended at now_s is not final
inline std::vector<cone::Bar> cone_bars(const std::vector<ConeInBar> &in, std::int64_t now_s) {
  std::vector<cone::Bar> out;
  for(const auto &x : in) {
    hold::Wall w = hold::wall((hold::Ts)x.t * hold::US);
    cone::Bar b;
    b.date = hold::day_iso(w.day);
    b.start = w.H * 60 + w.M;
    b.end = b.start + cone::BAR_MIN;
    b.o = x.o;
    b.h = x.h;
    b.l = x.l;
    b.c = x.c;
    b.v = x.v;
    b.final_ = x.t + cone::BAR_MIN * 60 <= now_s;
    if(!(b.o > 0 && b.h > 0 && b.l > 0 && b.c > 0)) continue;
    out.push_back(b);
  }
  return out;
}

// The session a wall minute is in (OSA's phases): pre 4:00-9:30, regular 9:30-16:00, post 16:00-20:00
inline std::string cone_session(int minute) { return minute < 570 ? "pre" : minute < 960 ? "regular" : "post"; }

struct ConeRun {
  std::string day, session, version;
  int now_min = 0;
  bool baseline = true;
  std::vector<cone::Forecast> forecasts;
  std::vector<std::pair<std::string, std::string>> skipped;   // ticker, why
};

// The cone of each row (osa_sip_cone.cpp: the bars model; SPY's bars for the market feature)
inline ConeRun cone_run(const std::vector<cone::Row> &rows, const cone::BarMap &bars, const cone::Model &model,
                        const std::string &day, int now_min, const std::string &session) {
  ConeRun r;
  r.day = day;
  r.now_min = now_min;
  r.session = session;
  r.version = model.ok ? model.version : std::string("baseline");
  static const std::vector<cone::Bar> none;
  auto si = bars.find("SPY");
  const std::vector<cone::Bar> &spy = si != bars.end() ? si->second : none;
  bool fitted = false;
  for(const auto &row : rows) {
    auto ti = row.find("Ticker");
    const std::string t = ti != row.end() ? ti->second : "";
    auto it = bars.find(t);
    if(it == bars.end()) {
      r.skipped.push_back({t, "no 5 minute bars"});
      continue;
    }
    cone::Forecast f;
    if(!cone::evaluate(model, row, session, it->second, spy, day, now_min, f)) {
      r.skipped.push_back({t, "no closed 5 minute bar of " + day + " by " + cone::hhmm(now_min) + " ET"});
      continue;
    }
    fitted = fitted || !f.baseline;
    r.forecasts.push_back(f);
  }
  r.baseline = !fitted;
  return r;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_CONE_RUN_H
