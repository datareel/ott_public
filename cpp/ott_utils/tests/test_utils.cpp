// ----------------------------------------------------------- //
// C++ Source Code File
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
// The standalone utilities: the JavaScript number text (each expected string is what node 22 prints for the same
// value), the OSA site calculators on the site's own example, and OTT's own calculators with hand-worked numbers.
// The full site parity (2,000+ cases against the site's code) is automate/tests/utils_parity.js.
// ----------------------------------------------------------- //
#include <cmath>
#include <sstream>

#include "test_main.h"
#include "js_format.h"
#include "utils.h"

using namespace ott::utils;

namespace {
std::string tsv(const std::vector<std::string> &args, int *rc = nullptr) {
  std::ostringstream out, err;
  std::vector<std::string> a = args;
  a.push_back("--tsv");
  int r = run_command(a, out, err, "ott-utils");
  if(rc) *rc = r;
  return out.str();
}
bool has(const std::string &text, const std::string &part) { return text.find(part) != std::string::npos; }
}  // namespace

TEST(js_number_text) {
  // (v).toLocaleString('en-US', {2 decimals}): the shortest decimal, half away from zero
  CHECK_EQ(js_locale2(1.005), std::string("1.01"));
  CHECK_EQ(js_locale2(-1.005), std::string("-1.01"));
  CHECK_EQ(js_locale2(2.675), std::string("2.68"));
  CHECK_EQ(js_locale2(0.615), std::string("0.62"));
  CHECK_EQ(js_locale2(-0.001), std::string("-0.00"));
  CHECK_EQ(js_locale2(-0.0), std::string("-0.00"));
  CHECK_EQ(js_locale2(1234567.891), std::string("1,234,567.89"));
  CHECK_EQ(js_locale2(999.995), std::string("1,000.00"));
  CHECK_EQ(js_locale2(1e21), std::string("1,000,000,000,000,000,000,000.00"));
  // (v).toFixed(2): the exact binary value, ties away from zero
  CHECK_EQ(js_fixed(1.005, 2), std::string("1.00"));
  CHECK_EQ(js_fixed(2.675, 2), std::string("2.67"));
  CHECK_EQ(js_fixed(0.615, 2), std::string("0.61"));
  CHECK_EQ(js_fixed(0.125, 2), std::string("0.13"));
  CHECK_EQ(js_fixed(-0.125, 2), std::string("-0.13"));
  CHECK_EQ(js_fixed(-0.001, 2), std::string("-0.00"));
  CHECK_EQ(js_fixed(-0.0, 2), std::string("0.00"));
  CHECK_EQ(js_fixed(8.345, 2), std::string("8.35"));
  CHECK_EQ(js_fixed(1e21, 2), std::string("1e+21"));
  // String(v)
  CHECK_EQ(js_number(0.1 + 0.2), std::string("0.30000000000000004"));
  CHECK_EQ(js_number(1e-7), std::string("1e-7"));
  CHECK_EQ(js_number(1.5e-6), std::string("0.0000015"));
  CHECK_EQ(js_number(123e20), std::string("1.23e+22"));
  CHECK_EQ(js_number(2.5), std::string("2.5"));
  CHECK_EQ(js_number(-3), std::string("-3"));
  CHECK_EQ(js_number(1e21), std::string("1e+21"));
  CHECK_EQ(js_number(1e20), std::string("100000000000000000000"));
  // the site's money(), pct()
  CHECK_EQ(js_money(-3.2), std::string("-$3.20"));
  CHECK_EQ(js_money(-0.0), std::string("$0.00"));
  CHECK_EQ(js_money(-0.001), std::string("-$0.00"));
  CHECK_EQ(js_money(NAN), std::string("--"));
  CHECK_EQ(js_pct(0.0), std::string("+0.00%"));
  CHECK_EQ(js_pct(-0.0), std::string("+0.00%"));
  CHECK_EQ(js_pct(-2.125), std::string("-2.13%"));
}

TEST(js_parse_float) {
  CHECK(js_num("12abc") == 12);
  CHECK(js_num("$1,234.50") == 1234.5);
  CHECK(js_num(" 15% ") == 15);
  CHECK(js_num("1e3") == 1000);
  CHECK(js_num("1e") == 1);
  CHECK(js_num(".5") == 0.5);
  CHECK(js_num("-.5") == -0.5);
  CHECK(js_num("1.") == 1);
  CHECK(std::isnan(js_num("")));
  CHECK(std::isnan(js_num("abc")));
  CHECK(std::isnan(js_num(".")));
  CHECK(js_num("0x10") == 0);   // parseFloat reads the 0
  CHECK(std::isinf(js_num("Infinity")));
  auto l = js_list("2.5, 0.1 abc 3");
  CHECK_EQ(l.size(), 3u);
  CHECK(l[2] == 3);
}

TEST(site_calculators) {
  std::string a = tsv({"average_down", "--held", "100", "--avg", "20", "--add", "100", "--price", "14", "--target", "22"});
  CHECK(has(a, "New average cost\t$17.00 / share\n"));
  CHECK(has(a, "Move to break even - before\t+42.86%\n"));
  CHECK(has(a, "At target $22.00 - P/L after\t$1,000.00 (+29.41%)\n"));
  std::string d = tsv({"day_trade_targets", "--price", "25"});
  CHECK_EQ(d, std::string("Current price\t$25.00\nTake profit (+10%)\t$27.50\nStop loss (-7%)\t$23.25\n"
                          "note\tThe OSA day trade defaults: take profit at +10%, stop out at -7%.\n"));
  std::string p = tsv({"percent_change", "--start", "100", "--end", "50"});
  CHECK(has(p, "Percent change\t-50.00%\n"));
  CHECK(has(p, "extra\tMove to get back to the start\t+100.00%\n"));   // a 50% loss needs +100%
  std::string r = tsv({"pl_return", "--buy", "20", "--shares", "100", "--sell", "23.5"});
  CHECK(has(r, "Profit / loss total\t$350.00\n"));
  CHECK(has(r, "Return\t+17.50%\n"));
  int rc = 0;
  CHECK_EQ(tsv({"pl_return", "--buy", "0", "--shares", "100", "--sell", "1"}, &rc), std::string("none\n"));
  CHECK_EQ(rc, 1);
}

TEST(ott_calculators) {
  // 1% of 50,000 = 500 at risk; 2.00 a share to the stop: 250 shares, 25,000 (50% of the account)
  std::string s = tsv({"position_size", "--account", "50000", "--entry", "100", "--stop", "98"});
  CHECK(has(s, "Size\t250 shares\n"));
  CHECK(has(s, "Percent of the account\t50.00%\n"));
  // crypto: 8 decimals
  s = tsv({"position_size", "--account", "10000", "--risk", "2", "--entry", "90000", "--stop", "87000", "--decimals", "8"});
  CHECK(has(s, "Size\t0.06666666 coins\n"));
  // R: risk 2, target 106 -> 3R, break-even win rate 25%
  s = tsv({"reward_risk", "--entry", "100", "--stop", "98", "--targets", "106 99"});
  CHECK(has(s, "$106.00\t$6.00\t3.00R\t25.00%\n"));
  CHECK(has(s, "$99.00\t-$1.00\t-0.50R\tnever (no reward)\n"));
  // short 100 at 50, cover at 45, 36% a year for 10 days: borrow 100 x 50 x 0.36 x 10 / 360 = 50; net 450
  s = tsv({"short_pl", "--short", "50", "--cover", "45", "--shares", "100", "--rate", "36", "--days", "10"});
  CHECK(has(s, "Borrow fee\t$50.00"));
  CHECK(has(s, "Net P/L\t$450.00\n"));
  CHECK(has(s, "Return on the margin (Reg T 50%)\t+18.00%\n"));
  // fees: 1.00 each way on 100 shares at 10: break-even (1000 + 2) / 100 = 10.02
  s = tsv({"fees", "--price", "10", "--shares", "100", "--commission", "1"});
  CHECK(has(s, "Break-even sale price\t$10.02\n"));
  // crypto 0.6% each side: (100 x 1.006) / (1 - 0.006) = 101.2072...
  s = tsv({"fees", "--price", "100", "--shares", "1", "--fee-pct", "0.6"});
  CHECK(has(s, "Break-even sale price\t$101.21\n"));
  // payoff: a 100/110 call debit spread for 1.50: max profit 850, max loss 150, break-even 101.50
  s = tsv({"payoff", "--legs", "buy call 100 2.50, sell call 110 1.00"});
  CHECK(has(s, "Max profit\t$850.00\n"));
  CHECK(has(s, "Max loss\t-$150.00\n"));
  CHECK(has(s, "Break-even\t$101.50\n"));
  s = tsv({"payoff", "--legs", "sell call 100 3"});
  CHECK(has(s, "Max loss\tunlimited"));
  CHECK(has(s, "Break-even\t$103.00\n"));
  s = tsv({"payoff", "--legs", "buy 2 put 50 1"});
  CHECK(has(s, "Max profit\t$9,800.00\n"));   // at 0: 2 x 100 x (50 - 1)
  // expected move: 100 x 0.365 x sqrt(1/365) x ... use 365 days: one sd = price x iv
  s = tsv({"expected_move", "--price", "100", "--iv", "20", "--days", "365"});
  CHECK(has(s, "One standard deviation move\t$20.00 (20.00%)\n"));
  // Reg T long: 100 at 50: loan 2500, call at 2500 / (100 x 0.75) = 33.33
  s = tsv({"margin", "--price", "50", "--shares", "100"});
  CHECK(has(s, "Maintenance call price\t$33.33"));
  // short: 7500 / (100 x 1.3) = 57.69
  s = tsv({"margin", "--price", "50", "--shares", "100", "--side", "short"});
  CHECK(has(s, "Maintenance call price\t$57.69"));
  // futures: the crypto account's numbers (test_trade_types: 0.5 BTC short at 91490, 5x)
  s = tsv({"futures", "--entry", "91490", "--leverage", "5", "--qty", "0.5", "--side", "short"});
  CHECK(has(s, "Liquidation price\t$99,807.27"));
  CHECK(has(s, "Initial margin\t$9,149.00 (5x)\n"));
  // compound: 1000 at 10% for 2 periods, adding 100: 1210 + 210 = 1420
  s = tsv({"compound", "--start", "1000", "--rate", "10", "--periods", "2", "--add", "100"});
  CHECK(has(s, "Ending value\t$1,420.00\n"));
  // dca: 1000 at 50 and 1000 at 40 = 45 units, average 44.44
  s = tsv({"dca", "--buys", "50:1000 40:1000", "--price", "45"});
  CHECK(has(s, "Average cost\t$44.44\n"));
  CHECK(has(s, "Return\t$25.00 (+1.25%)\n"));
  s = tsv({"wash_sale", "--date", "2026-12-15"});
  CHECK(has(s, "Window starts\t2026-11-15\n"));
  CHECK(has(s, "First buy that keeps the loss\t2027-01-15\n"));
  s = tsv({"option", "--spot", "100", "--strike", "100", "--days", "365", "--vol", "20", "--rate", "0"});
  CHECK(has(s, "Black-Scholes (European)\t7.9656\n"));   // ATM, r = 0: S x (2N(0.1) - 1) = 7.9656
}

TEST(command_line) {
  std::ostringstream out, err;
  CHECK_EQ(run_command({"--list"}, out, err, "ott-utils"), 0);
  CHECK(has(out.str(), "average_down"));
  CHECK(has(out.str(), "wash_sale"));
  CHECK_EQ(run_command({"nope"}, out, err, "ott-utils"), 2);
  CHECK_EQ(run_command({"average_down", "--bogus", "1"}, out, err, "ott-utils"), 2);
  CHECK_EQ(run_command({"average_down", "--held"}, out, err, "ott-utils"), 2);
  CHECK(find("average-down") != nullptr);
  std::ostringstream o2;
  CHECK_EQ(run_command({"pl_return", "--buy=20", "--shares=100", "--sell=21"}, o2, err, "ott-utils"), 0);
  CHECK(has(o2.str(), "formula: P/L = (sale - purchase) x shares"));
}

TEST(interactive) {
  // the menu by number, the inputs one by one (Enter leaves the optional target out), then quit
  std::istringstream in("1\n100\n50\n100\n40\n\nq\n");
  std::ostringstream out, err;
  CHECK_EQ(ott::utils::run_interactive("", in, out, err, "ott-utils"), 0);
  CHECK(out.str().find("pick a number or a name") != std::string::npos);
  CHECK(out.str().find("New average cost") != std::string::npos);
  CHECK(out.str().find("$45.00 / share") != std::string::npos);
  // one utility by name, a default taken, again, then quit
  std::istringstream in2("100\n110\n\nq\n");
  std::ostringstream out2;
  CHECK_EQ(ott::utils::run_interactive("percent_change", in2, out2, err, "ott-utils"), 0);
  CHECK(out2.str().find("+10.00%") != std::string::npos);
  std::istringstream in3("");
  std::ostringstream out3;
  CHECK_EQ(ott::utils::run_interactive("nope", in3, out3, err, "ott-utils"), 2);
}

int main() { return ooa_test::run_all(); }
