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
// scoreboard.h: each method's score from its labelled picks (OSA's osa_core_scoreboard, OOA's scoreboard): the hit
// rate, the average R and the expectancy, by method, side and asset (each method has its horizon: sip and cip are
// day trades, swing weeks, long months); the person's own closed trades by tag beside them; and the missed wins,
// the picks that reached a target while no trade in that symbol was opened that day.
// ----------------------------------------------------------- //
#ifndef OTT_REVIEW_SCOREBOARD_H
#define OTT_REVIEW_SCOREBOARD_H

#include <map>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"
#include "picks.h"
#include "trades.h"

namespace ott::review {

struct Score {
  std::string method, side, asset;   // "all" in a total row
  int picks = 0, labeled = 0, no_fill = 0, filled = 0, t1 = 0, t2 = 0, stop = 0, open = 0;
  double sum_r = 0, sum_mfe = 0, sum_mae = 0, best = 0, worst = 0;
  double hit_rate() const { return filled ? 100.0 * (t1 + t2) / filled : 0; }
  double avg_r() const { return filled ? sum_r / filled : 0; }
  double fill_rate() const { return labeled ? 100.0 * filled / labeled : 0; }
};

struct Scoreboard {
  std::string from, to;              // the pick days counted ("" = every day)
  std::vector<Score> rows;           // by method / side / asset, then a total per method, then the grand total
  std::vector<std::pair<Pick, Outcome>> labeled;   // newest first
  std::vector<Pick> pending;         // picks with no label yet
  std::vector<std::pair<Pick, Outcome>> missed;    // reached a target, not traded that day
  std::vector<RoundTrip> trips;      // the person's closed round trips over the same days (by the day they closed)
  std::vector<Bucket> by_tag;        // and their net by tag ("untagged" when none)
};

// picks and labels as read from the store (labels by pick id); fills from the journal
Scoreboard build_scoreboard(const std::vector<Pick> &picks, const std::map<std::string, Outcome> &labels,
                            const std::vector<Fill> &fills, const std::string &from, const std::string &to);

// ott_scoreboard/1
nlohmann::ordered_json scoreboard_json(const Scoreboard &s);

}  // namespace ott::review

#endif  // OTT_REVIEW_SCOREBOARD_H
