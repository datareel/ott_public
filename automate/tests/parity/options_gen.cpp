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
// OOA's options flow reads parity fixture, made by ooa_prod's own strategy.cpp (options_read, read_tag) and
// agents/osa_signals.cpp (flow_side, short_interest, feed_history, feed_intraday) on options_case.h's made-up
// quotes and bars. Nothing is read from osa_data: only the pure functions are called.
//
//   P=~/git/ooa_prod/cpp; g++ -std=gnu++17 -O2 -ffp-contract=off -DOTT_OPTIONS_CASE_OOA_PROD
//       -I $P/src/core -I $P/src/pricing -I $P/src/trading -I $P/src/agents -I $P/src/marketdata
//       -I $P/3plibs/third_party -I automate/tests/parity automate/tests/parity/options_gen.cpp
//       $P/src/trading/strategy.cpp $P/src/agents/osa_signals.cpp $P/build/libooa_pricing.a $P/build/libooa_core.a
//       -o SCRATCH/options_gen && SCRATCH/options_gen > automate/tests/fixtures/options.tsv
// ----------------------------------------------------------- //
#include <iostream>

#include "options_case.h"

int main() {
  std::cout << parity::options_case_run();
  return 0;
}
