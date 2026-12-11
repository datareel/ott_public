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
// The CIP day trade parity fixture, made by oca_prod's own code: OTT's cip_coin() and cip_day_trades() (oca_prod's
// analyze_coin order and daytrade.build) compiled against oca_prod's headers (daytrade.h and the CIP signals'),
// on the day trade cases of cip_signals_case.h.
//
//   O=OCA/cpp; g++ -std=c++17 -O2 -ffp-contract=off -I $O/oca_cip -I $O/oca_common -I $O/oca_apis \
//       -I $O/3plibs/third_party -iquote cpp/ott_scans -I automate/tests/parity \
//       automate/tests/parity/cip_daytrade_gen.cpp -o /tmp/cip_dt && /tmp/cip_dt > automate/tests/fixtures/cip_daytrade.tsv
// ----------------------------------------------------------- //
#include <cstdio>

#include "cip_signals_case.h"

int main() {
  std::printf("# oca_prod cpp/oca_cip/daytrade.h (analyze_coin + daytrade.build) on synthetic coins\n");
  std::fputs(parity::cip_daytrade_text().c_str(), stdout);
  return 0;
}
