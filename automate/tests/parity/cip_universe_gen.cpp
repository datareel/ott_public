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
// The CIP universe parity fixture, made by oca_prod's own universe.h, frame.h, records.h and providers.h on the
// cases of cip_universe_case.h.
//
//   O=OCA/cpp; g++ -std=c++17 -O2 -ffp-contract=off -I $O/oca_cip -I $O/oca_common -I $O/oca_apis \
//       -I $O/3plibs/third_party -I $O/3plibs/datareel/include -I automate/tests/parity \
//       automate/tests/parity/cip_universe_gen.cpp -o /tmp/cip_u && /tmp/cip_u > automate/tests/fixtures/cip_universe.tsv
// ----------------------------------------------------------- //
#include <cstdio>

#include "cip_universe_case.h"

int main() {
  std::printf("# oca_prod cpp/oca_cip/universe.h (snapshot_frame, build_universe, universe_gainers) and records.h UTC text\n");
  std::fputs(parity::cip_universe_text().c_str(), stdout);
  return 0;
}
