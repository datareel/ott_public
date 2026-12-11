// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// Portfolio margin (portfolio_margin.h): OTT's own tests (the engine's tests beside it are OOA's).
// ----------------------------------------------------------- //
#include <cmath>

#include "calendar.h"
#include "portfolio_margin.h"
#include "scenario.h"
#include "test_main.h"

using namespace ooa;
using namespace scen;

namespace {
const std::int64_t kToday = days_from_civil(Date{2026, 12, 9});
MarginPosition pos(const char *occ, std::int64_t qty, const char *mark) { return MarginPosition{*parse_occ(occ), qty, 100, usd(mark)}; }
MarginInputs at(std::vector<MarginPosition> p, const char *spot, std::int64_t shares = 0) {
  MarginInputs in;
  in.options = std::move(p);
  in.spots["XYZ"] = usd(spot);
  if(shares) in.shares["XYZ"] = shares;
  return in;
}
double req(const MarginInputs &in) { return (double)compute_portfolio_margin(in, kToday, 0.04).initial() / kPriceScale; }
}  // namespace

TEST(the_moves) {
  CHECK_EQ(portfolio_moves("XYZ").size(), 11u);   // -15% to +15% by 3%
  CHECK_EQ(portfolio_moves("SPX").size(), 8u);    // -8% to +6% by 2%
}

TEST(stock_alone_is_fifteen_percent) {
  CHECK(std::fabs(req(at({}, "100", 100)) - 1500) < 0.01);    // long: the -15% move
  CHECK(std::fabs(req(at({}, "100", -100)) - 1500) < 0.01);   // short: the +15% move
  MarginResult m = compute_portfolio_margin(at({}, "100", 100), kToday, 0.04);
  CHECK(m.lines.size() == 1 && m.lines[0].kind == "portfolio" && m.lines[0].detail.find("-15%") != std::string::npos);
}

TEST(a_protective_put_caps_the_loss) {
  // 100 shares at 100 and a long 95 put (a month out): the loss stops near the strike
  const double r = req(at({pos("XYZ270108P00095000", 1, "1.50")}, "100", 100));
  CHECK(r < 1500 && r > 37.5);
  CHECK(r < 700);   // about $500 to the strike and the put's time value
}

TEST(a_put_spread_loses_at_most_its_width) {
  // short 100 put, long 95 put, tomorrow: at -15% both are deep in the money; the loss is the width less the credit's mark
  const double r = req(at({pos("XYZ261210P00100000", -1, "2.00"), pos("XYZ261210P00095000", 1, "0.40")}, "100"));
  CHECK(r <= 500.0 + 1e-6 && r > 300);
}

TEST(the_minimum_per_contract) {
  // a far out of the money short put: tiny moves, but $37.50 a contract at least
  const double r = req(at({pos("XYZ261218P00050000", -2, "0.01")}, "100"));
  CHECK(std::fabs(r - 75) < 0.01);
}

TEST(a_naked_call_is_the_up_move) {
  // short 105 call a week out at 100: the +15% move costs about 115 - 105 - the premium, x 100
  const double r = req(at({pos("XYZ261216C00105000", -1, "0.80")}, "100"));
  CHECK(r > 850 && r < 1100);
}

int main() { return ooa_test::run_all(); }
