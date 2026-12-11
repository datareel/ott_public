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
// The pattern detectors' parity fixture, made by osa_prod's own cpp/osa_trader/patterns.h on patterns_case.h's
// made-up bars and folder. osa_prod reads the folder and the general rules switch from the environment: this sets
// OSA_PATTERNS_DIR (a folder that is not there when the case has none, so no real patterns folder is ever read) and
// OSA_PATTERN_GENERAL_RULES. Linux only (setenv).
//
//   O=~/git/osa_prod/cpp; g++ -std=gnu++17 -O2 -ffp-contract=off -I $O/osa_trader -I $O/osa_regression_fit
//       -I $O/3plibs/third_party -I automate/tests/parity automate/tests/parity/patterns_gen.cpp -o SCRATCH/patterns_gen
//       && SCRATCH/patterns_gen > automate/tests/fixtures/patterns.tsv
// ----------------------------------------------------------- //
#include <cstdlib>
#include <iostream>

#include "patterns_case.h"

int main() {
  unsetenv("OSA_DATA");
  setenv("OSA_PATTERNS_DIR", "ott_no_patterns_dir", 1);
  std::cout << parity::patterns_case_run(
      [](const std::string &r) { setenv("OSA_PATTERNS_DIR", r.empty() ? "ott_no_patterns_dir" : r.c_str(), 1); },
      [](bool on) { setenv("OSA_PATTERN_GENERAL_RULES", on ? "on" : "off", 1); });
  return 0;
}
