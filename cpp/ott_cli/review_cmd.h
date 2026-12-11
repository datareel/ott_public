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
// `ott review` and `ott replay` (PLAN section 6; docs/review.md): every method scored on what its picks did.
//
//   ott review record FILE|- [--at TIME]          keep the picks of an `ott scan sip|cip|swing|long --json` answer
//   ott review picks [DAY|all] [--days N] [--json] the kept picks with their labels
//   ott review label [DAY|all] [--days N] [--cache-only] [--source NAME] [--json]
//                                                 label each finished pick on its bars (the bar cache, then the
//                                                 sources in order; --cache-only: the cache alone, no request)
//   ott review scoreboard [--days N | --from D --to D] [--json]
//                                                 hit rate, average R and expectancy by method, side and asset; the
//                                                 person's closed trades by tag; the missed wins
//   ott review import-bars FILE                   put an `ott fetch bars --json` answer (ott_bars/1) in the bar cache
//   ott compare [DAY|all] [--days N | --from D --to D] [--period day|week|month|all] [--platform osa,oca,ooa,me]
//               [--mode virtual,paper] [--core LIST] [--osa-data DIR] [--oca-data DIR] [--ooa-data DIR] [--json]
//                                                 the person's closed trades next to OSA's, OCA's and OOA's virtual and
//                                                 paper trade logs (read only), by platform, core, mode, strategy, period
//   ott replay DAY [--rerun] [--json]             the day again: its picks and what they did, the saved scan runs,
//                                                 the journal, the trades and the notes (--rerun: OSA's SIP run again
//                                                 on each saved inputs folder of the day, its picks against the kept)
//
// The store: <data>/review/picks/<day>.jsonl and <data>/review/labels/<day>.jsonl (picks.h).
// ----------------------------------------------------------- //
#ifndef OTT_CLI_REVIEW_CMD_H
#define OTT_CLI_REVIEW_CMD_H

#include <functional>
#include <string>

#include "manager_cmd.h"
#include "nlohmann/json.hpp"

namespace ott {
namespace cli {

// The journal's entries for a day ("" = every day), the notes included, in time order (ott_journal/1 entries); the
// return is the journal's exit code (0, or 2 when it was rebuilt with a warning; else an error already printed)
using JournalFn = std::function<int(const std::string &day, nlohmann::ordered_json &entries)>;

int review_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, JournalFn journal);

// `ott scan ... --record`: keep the picks of a scan answer (quiet: no listing, for --json)
int record_scan(const nlohmann::ordered_json &scan, const std::string &data, bool quiet);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_REVIEW_CMD_H
