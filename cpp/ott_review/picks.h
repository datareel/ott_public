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
// picks.h: the scan picks OTT keeps so every method can be scored (PLAN section 6, docs/review.md), and their
// outcome labels (OSA's osa_outcome_labels): what each pick did afterwards on the bars.
//
// A pick is one candidate of a scan with a plan: the method (sip, cip, swing, long), the symbol, the side, the entry
// (a price, or a zone for the hold plans), the stop, the targets, and its window: the fill must come by fill_by and
// the trade is over at end. Picks are kept in <data>/review/picks/<day>.jsonl, their labels in
// <data>/review/labels/<day>.jsonl (the pick's day; append only, a pick is labelled once).
//
// The label (label_pick): the entry fills when a bar trades through it (a long: the low at or under the entry, at
// the entry or the bar's open when it opens under it; a short: the mirror). From the fill bar on, the stop is
// checked first (a bar that touches the stop and a target counts as the stop), the stop is the low (or the close
// for the hold plans' closing stops). Target 1 reached moves the stop to the fill (break-even); the trade ends at
// target 2, at the break-even stop (result t1, exit at target 1), at the stop, or at the window's end (result open,
// marked at the last close). R is the move from the fill over the planned risk |entry - stop|; MFE and MAE are
// the best and worst moves in R while it was open.
// ----------------------------------------------------------- //
#ifndef OTT_REVIEW_PICKS_H
#define OTT_REVIEW_PICKS_H

#include <cstdint>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace ott::review {

struct Pick {
  std::string id;               // method|day|symbol|side
  std::string day;              // the Eastern day it was picked
  std::string at;               // when (Eastern, 2026-12-09T09:30:00)
  std::int64_t t = 0;           // when (UTC epoch seconds)
  std::string method;           // sip, cip, swing, long
  std::string asset;            // stock, crypto
  std::string symbol, side;     // side: long, short
  std::string action;           // the scan's action (BUY_PULLBACK, ACCUMULATE, SHORT ...)
  double score = 0;
  double entry = 0;             // the entry; a zone's top for a long (its bottom for a short)
  double entry_low = 0;         // a zone's bottom (0: a single price)
  double stop = 0, target_1 = 0, target_2 = 0;
  bool stop_on_close = false;   // the hold plans' stop is a close under it
  std::string interval;         // the bars it is labelled on: 5m, 1d
  std::int64_t fill_by = 0, end = 0;   // UTC epoch seconds
};

struct Bar5 {   // a bar (UTC epoch seconds of its start)
  std::int64_t t = 0;
  double o = 0, h = 0, l = 0, c = 0;
};

struct Outcome {
  std::string id;
  std::string result;           // t2, t1, stop, open, no_fill
  std::string filled_at, exit_at;   // Eastern
  double fill = 0, exit = 0;
  double r = 0, mfe = 0, mae = 0;   // in R (mae <= 0)
  double minutes = 0;           // fill -> exit
  int bars = 0;                 // bars looked at
  std::string labeled;          // when it was labelled (Eastern)
};

// The picks of an `ott scan ... --json` answer (ott_scan_sip/1, ott_scan_cip/1, ott_scan_swing/1, ott_scan_long/1).
// now: the record time (UTC seconds; the swing and long answers carry none). False + error for another schema.
bool picks_from_scan(const nlohmann::ordered_json &scan, std::int64_t now, std::vector<Pick> &out, std::string &error);

nlohmann::ordered_json pick_json(const Pick &p);
bool pick_from_json(const nlohmann::json &j, Pick &p);
nlohmann::ordered_json outcome_json(const Outcome &o);
bool outcome_from_json(const nlohmann::json &j, Outcome &o);

// The label of a pick on its bars (any order; only those inside the window count). now: UTC seconds. False while
// the window is not over (or the fill window, with no fill yet), or when there are no bars to judge it on.
bool label_pick(const Pick &p, std::vector<Bar5> bars, std::int64_t now, Outcome &out);

// "YYYY-MM-DDTHH:MM:SS" Eastern of UTC seconds, and back (false when malformed)
std::string eastern_text(std::int64_t t);
bool eastern_seconds(const std::string &text, std::int64_t &t);

// The store: <dir>/<day>.jsonl, one JSON object a line
std::vector<nlohmann::json> read_jsonl(const std::string &path);
bool append_jsonl(const std::string &path, const std::vector<nlohmann::ordered_json> &rows, std::string &error);

}  // namespace ott::review

#endif  // OTT_REVIEW_PICKS_H
