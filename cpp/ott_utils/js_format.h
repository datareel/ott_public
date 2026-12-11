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
// Number parsing and formatting that gives the same text as the OSA site's calculators (osa_utils.js in the
// websites repo, ocacore/stocks/utils), so `ott util` and the site agree to the cent:
//
//   js_num(text)        parseFloat(text with $ , % and white space removed): the longest leading decimal number
//                       ("12abc" -> 12); NaN when there is none
//   js_list(text)       the text split on white space and commas, the numbers in it (non-numbers dropped)
//   js_locale2(v)       v.toLocaleString('en-US', {2 decimals}): ICU rounds the shortest round-trip decimal of v
//                       half away from zero (1.005 -> "1.01"), groups thousands, and shows -0 as "-0.00"
//   js_fixed(v, f)      v.toFixed(f): rounds the exact binary value, ties away from zero (1.005 -> "1.00",
//                       0.125 -> "0.13"); 1e21 and up as js_number
//   js_number(v)        String(v): the shortest round-trip form (0.1 + 0.2 -> "0.30000000000000004", 1e-7)
//   js_money(v)         the site's money(): "$1,234.50", "-$3.20", "--" when not finite
//   js_n2(v)            the site's n2(): js_locale2, "--" when not finite
//   js_pct(v)           the site's pct(): "+5.00%", "-2.13%", "--" when not finite
//
// Only the C++ standard library: ott-utils has no DataReel dependency.
// ----------------------------------------------------------- //
#ifndef OTT_UTILS_JS_FORMAT_H
#define OTT_UTILS_JS_FORMAT_H

#include <string>
#include <vector>

namespace ott {
namespace utils {

double js_num(const std::string &text);
std::vector<double> js_list(const std::string &text);
std::string js_locale2(double v);
std::string js_fixed(double v, int decimals);
std::string js_number(double v);
std::string js_money(double v);
std::string js_n2(double v);
std::string js_pct(double v);

}  // namespace utils
}  // namespace ott

#endif  // OTT_UTILS_JS_FORMAT_H
