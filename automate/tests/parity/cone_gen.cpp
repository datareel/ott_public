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
// The SIP forecast cone parity fixture, made by osa_prod's own cone_model.h (cpp/osa_sip_cone) on the made-up bars,
// rows and models of cone_case.h.
//
//   O=~/git/osa_prod/cpp; g++ -std=gnu++17 -O2 -ffp-contract=off -I $O/osa_sip_cone -I $O/3plibs/third_party \
//       -I automate/tests/parity automate/tests/parity/cone_gen.cpp -o SCRATCH/cone_gen \
//       && SCRATCH/cone_gen > automate/tests/fixtures/cone.tsv
// ----------------------------------------------------------- //
#include <iostream>

#include "cone_case.h"

int main() {
  std::cout << parity::cone_case_run();
  return 0;
}
