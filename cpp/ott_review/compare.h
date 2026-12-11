// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/10/2026
// Date Last Modified: 12/10/2026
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
// compare.h: the person's trades next to the automated platforms' (PLAN section 6, `ott compare`). OSA (stocks),
// OCA (crypto) and OOA (options) keep their virtual and paper trade logs in their own data folders; this reads them
// read only (never a lock, a database or a write), turns them into closed round trips and scores each platform,
// core, mode and strategy per period (day, week, month or all) with the same numbers as `ott trades`: trades, win
// rate, net, average win and loss, profit factor, expectancy and the largest drawdown.
//
// The logs read (each day file in date order, so a position carried overnight closes in a later file):
//   OSA  <osa>/trading/webull/paper/DAY.jsonl                       core "public", mode paper
//        <osa>/cores/CORE/trading/webull/virtual/DAY[_short].jsonl  mode virtual (the long and the short book)
//        "placed" (intent.ticker, side, client_order_id) and "status" (cumulative filled_qty, average filled_price)
//   OCA  <oca>/trading/coinbase/BOOK/DAY.jsonl                      core "public"
//        <oca>/cores/CORE/trading/coinbase/BOOK/DAY.jsonl            BOOK: virtual (spot), virtual_tam, virtual_fam,
//        virtual_futures ("entry_filled" then "closed" with its pnl), virtual_winter ("closed" with its net)
//   OOA  <ooa>/cores/CORE/journal.jsonl                              "fill" (a combo's legs are one trade) and the
//        expiries, exercises and assignments that close a leg; P/L = the journal's realized less every fee
// The person's side: the OTT journal's fills (`ott trades`), strategy = the order's tag.
// Every core is referenced by its code name: "public_name" in <platform>/cores/CORE/core.json (OCA, OOA), else the
// "code_names" map of <platform>/etc/ocacore_site.json (OSA: {"public": ..., CORE: ...}); a row's core is the
// code name when the core has one (the folder name only when it has none; the JSON keeps it in "folder"), and
// --core takes either.
// ----------------------------------------------------------- //
#ifndef OTT_REVIEW_COMPARE_H
#define OTT_REVIEW_COMPARE_H

#include <set>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"
#include "trades.h"

namespace ott::review {

// One closed (or still open) trade from any side
struct CompareTrade {
  std::string platform;   // you, osa, oca, ooa
  std::string core;       // the core (the person's side: "journal")
  std::string mode;       // virtual, paper
  std::string strategy;   // the person's tag; OSA sip / sip short; OCA spot, tam, fam, futures, winter SETUP; OOA method
  RoundTrip trip;
};

struct CompareSource {
  std::string platform, core, mode, path;
  int files = 0, trades = 0, open = 0;
  std::string code_name;   // core.json's public_name ("" = none)
};

struct CompareOptions {
  std::string osa, oca, ooa;          // the data folders ("" = that platform skipped)
  std::string from, to;               // closing days counted, YYYY-MM-DD ("" = no bound)
  std::string period = "week";        // day, week (from its Monday), month, all
  std::set<std::string> platforms;    // empty = every one
  std::set<std::string> modes;        // empty = every one
  std::set<std::string> cores;        // empty = every one (code names or folder names)
};

struct CompareRow {
  std::string period, platform, core, mode, strategy;   // strategy "" in a total row
  std::string code_name;                                // the core's code name ("" = none)
  std::string folder;                                   // the core's folder name (core = the code name when it has one)
  Summary s;
};

struct Comparison {
  CompareOptions opt;
  std::vector<CompareSource> sources;
  std::vector<CompareRow> rows;      // by period, platform, core, mode, strategy
  std::vector<CompareRow> totals;    // the whole range: per platform/core/mode (strategy ""), then per platform
  std::vector<std::string> warnings;
};

// The code name of a core: "public_name" in DIR/cores/CORE/core.json, else DIR/etc/ocacore_site.json "code_names"
// ("" when none), read only
std::string core_code_name(const std::string &platform_dir, const std::string &core);

// The period a closing day falls in: day 2026-12-09, week 2026-12-07 (its Monday), month 2026-12, all "all"
std::string period_key(const std::string &day, const std::string &period);

// The realized gross of each fill by the average cost of its symbol (the logs that carry no realized P/L)
void price_realized(std::vector<Fill> &fills);

// Readers: every trade in the folder's logs up to opt.to (trades closing before opt.from are read, then dropped)
void read_osa(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings);
void read_oca(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings);
void read_ooa(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings);
// The person's journal fills (fills_from_journal)
void add_person(const std::vector<Fill> &fills, std::vector<CompareTrade> &out, std::vector<CompareSource> &src);

// Score: the closed trades in [from, to], grouped
Comparison build_compare(const CompareOptions &opt, std::vector<CompareTrade> trades, std::vector<CompareSource> src,
                         std::vector<std::string> warnings);

// Read every platform the options name, add the person's fills, score
Comparison compare_all(const CompareOptions &opt, const std::vector<Fill> &person);

nlohmann::ordered_json compare_json(const Comparison &c);

}  // namespace ott::review

#endif  // OTT_REVIEW_COMPARE_H
