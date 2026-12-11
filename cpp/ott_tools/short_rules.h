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
// The short sale rules of the virtual trader (docs/PLAN.md section 1), checked before a short stock order:
//
//   borrow / locate   <data>/borrow.csv: symbol,status,annual_rate. status etb (easy to borrow: the general rate),
//                     htb (hard to borrow: its own rate; the order needs --locate, the person's acknowledgement of
//                     the locate and the fee) or none (no shares to borrow: the short is refused). A symbol not in
//                     the file is etb at the account's general rate.
//   borrow fee        charged by the engine at each close on the shares held short over night (Session::
//                     charge_borrow): |shares| x mark x annual rate x days / 360
//   Reg T 150%        the engine's margin account: a short needs the proceeds plus 50% (a cash account refuses it)
//   SSR (rule 201)    when a print is 10% or more below the previous close, the short sale restriction holds for the
//                     rest of that day and all of the next trading day: a short sale must be priced above the bid
//                     (no market short; a short limit at or below the bid is refused)
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_SHORT_RULES_H
#define OTT_TOOLS_SHORT_RULES_H

#include <map>
#include <string>
#include <vector>

#include "market_data.h"

namespace ott {

using ooa::MarketRecord;
using ooa::Price;
using ooa::Timestamp;

struct BorrowEntry {
  std::string symbol;
  std::string status = "etb";   // etb, htb, none
  double annual_rate = 0;       // htb: its own rate; etb: 0 = the account's general rate
};

// Missing file: empty (true)
bool load_borrow(const std::string &path, std::map<std::string, BorrowEntry> &out, std::string *error);
bool save_borrow(const std::string &path, const std::map<std::string, BorrowEntry> &table, std::string *error);

// The borrow status of a symbol (etb when not in the table)
BorrowEntry borrow_of(const std::map<std::string, BorrowEntry> &table, const std::string &symbol);

struct SsrState {
  bool active = false;
  std::string why;   // "triggered 2026-12-08 at 10:31:00 ET: 88.10 is 10.4% below the previous close 98.32"
};

// Rule 201 for a stock at time `at`, from its prints (rows in time order)
SsrState ssr_state(const std::vector<MarketRecord> &rows, const std::string &symbol, Timestamp at);

// "" when a short sale order passes the rules, else why it is refused. limit 0 = market; bid: the current bid (0:
// unknown); locate: the person gave --locate
std::string check_short_sale(const BorrowEntry &borrow, const SsrState &ssr, Price limit, Price bid, bool locate);

}  // namespace ott

#endif  // OTT_TOOLS_SHORT_RULES_H
