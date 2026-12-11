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
// The standalone utilities (docs/PLAN.md section 8): calculators that need no account, no data feed and no
// database. `ott util <name>` and the separate `ott-utils` program both run them through run_command().
//
// The four OSA site calculators (average_down, price_targets, day_trade_targets, percent_change, pl_return) give
// the same rows, labels and text as the site's osa_utils.js (js_format.h does the number text), proven by
// automate/tests/run_utils_parity.sh against a copy of that file. The others are OTT's own.
//
// Output: the inputs, the result rows (or table), a note and the formula; --tsv prints only the result as
// tab-separated lines (label TAB value, table rows, "note TAB ...", "extra TAB ..." for rows the site does not
// have), or "none" when the inputs give no result (as the site shows its hint).
//
// Only the C++ standard library and OOA's pricing code (ooa_pricing, ooa_core): no DataReel.
// ----------------------------------------------------------- //
#ifndef OTT_UTILS_UTILS_H
#define OTT_UTILS_UTILS_H

#include <functional>
#include <map>
#include <ostream>
#include <istream>
#include <string>
#include <vector>

namespace ott {
namespace utils {

using Values = std::map<std::string, std::string>;

struct Input {
  std::string name;    // --name
  std::string help;    // what it is
  std::string def;     // the default ("" = none)
};

struct Result {
  bool ok = false;
  std::string error;                              // why there is no result
  std::vector<std::pair<std::string, std::string>> rows;
  std::vector<std::string> head;                  // a table (price targets, payoff)
  std::vector<std::vector<std::string>> table;
  std::string note;
  std::vector<std::pair<std::string, std::string>> extra;   // rows OTT adds to a site calculator
  std::vector<std::string> formula;
};

struct Utility {
  std::string name;
  std::string title;
  std::string from;    // "OSA site average_down.php", "new", ...
  std::vector<Input> inputs;
  std::function<Result(const Values &)> run;
};

const std::vector<Utility> &all();
const Utility *find(const std::string &name);

// args: "--list" | "<name> [--input value ...] [--tsv]" | "<name> --help". Returns the exit code (0 ok, 1 no
// result or bad input, 2 usage).
int run_command(const std::vector<std::string> &args, std::ostream &out, std::ostream &err, const std::string &prog);
// Interactive: a menu (name empty) or one utility; each input asked on out and read from in (Enter: the default).
// "-i" / "--interactive" in run_command's args lands here with std::cin.
int run_interactive(const std::string &name, std::istream &in, std::ostream &out, std::ostream &err, const std::string &prog);

}  // namespace utils
}  // namespace ott

#endif  // OTT_UTILS_UTILS_H
