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
// The CIP signals parity fixture, made by oca_prod's own code: OTT's cip_signals() (the call order of oca_prod's
// analyze_coin) compiled against oca_prod's headers (indicators.h, pd.h, peak.h, signals.h, oca_clock.h,
// model_settings.h, py_json.h, py_fmt.h), on the cases of cip_signals_case.h; one line per case: the coin's row as
// oca_prod's Row::dumps() writes it, and its peak status.
//
//   O=OCA/cpp; g++ -std=c++17 -O2 -ffp-contract=off -I $O/oca_cip -I $O/oca_common -I $O/oca_apis \
//       -I $O/3plibs/third_party -iquote cpp/ott_scans -I automate/tests/parity \
//       automate/tests/parity/cip_signals_gen.cpp -o /tmp/cip_sig && /tmp/cip_sig > automate/tests/fixtures/cip_signals.tsv
// ----------------------------------------------------------- //
#include <cstdio>

#include "cip_signals_case.h"

int main() {
  std::printf("# oca_prod cpp/oca_cip/signals.h + peak.h (cip_run.h analyze_coin order) on synthetic hourly bars: "
              "case, product, now, peak state, the row (Row::dumps)\n");
  oca::cip::Settings st;
  int k = 0;
  for(const auto &cs : parity::cip_cases()) {
    ott::scans::CipCoin c = ott::scans::cip_signals(cs.product, cs.bars, cs.snap, st, cs.now);
    std::printf("%d\t%s\t%lld\t%s\t%s\n", k++, cs.product.c_str(), static_cast<long long>(cs.now), c.status.state.c_str(),
                c.row.dumps().c_str());
  }
  return 0;
}
