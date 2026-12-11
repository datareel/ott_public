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
// The FAM fundamentals parity fixture, made by osa_prod's own fam_fund.h (cpp/osa_hold) on the made-up company
// profiles, splits and statements of fam_fund_case.h (no network). Python's float repr is osa_prod osa_hold/osa_tam_swing.cpp's repr_float, copied.
//
//   O=~/git/osa_prod/cpp; g++ -std=gnu++17 -O2 -ffp-contract=off -I $O/osa_hold -I $O/osa_fetch -I $O/osa_core_eval \
//       -I $O/osa_sip_inputs -I $O/3plibs/third_party -I automate/tests/parity automate/tests/parity/fam_fund_gen.cpp \
//       -lcurl -o SCRATCH/fam_fund_gen && SCRATCH/fam_fund_gen > automate/tests/fixtures/fam_fund.tsv
// ----------------------------------------------------------- //
#include <charconv>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string>

#include "py_json.h"

// repr(float) (osa_prod osa_hold/osa_tam_swing.cpp repr_float)
static std::string repr_float(double x) {
  if(std::isnan(x)) return "nan";
  if(std::isinf(x)) return x > 0 ? "inf" : "-inf";
  if(x == 0) return std::signbit(x) ? "-0.0" : "0.0";
  char buf[64];
  auto r = std::to_chars(buf, buf + sizeof(buf), x, std::chars_format::scientific);
  std::string s(buf, r.ptr);
  bool neg = s[0] == '-';
  if(neg) s.erase(0, 1);
  size_t e = s.find('e');
  std::string mant = s.substr(0, e);
  int exp = std::stoi(s.substr(e + 1));
  std::string digits;
  for(char ch : mant) if(ch != '.') digits += ch;
  std::string out;
  if(exp >= -4 && exp < 16) {
    if(exp >= 0) {
      if((int)digits.size() <= exp + 1) out = digits + std::string((size_t)(exp + 1 - (int)digits.size()), '0') + ".0";
      else out = digits.substr(0, (size_t)exp + 1) + "." + digits.substr((size_t)exp + 1);
    } else out = "0." + std::string((size_t)(-exp - 1), '0') + digits;
  } else {
    out = digits.substr(0, 1);
    if(digits.size() > 1) out += "." + digits.substr(1);
    char eb[16];
    snprintf(eb, sizeof(eb), "e%c%02d", exp < 0 ? '-' : '+', std::abs(exp));
    out += eb;
  }
  return neg ? "-" + out : out;
}
std::string sipinputs::py_float_repr(double x) { return repr_float(x); }

#include "fam_fund_case.h"

int main() {
  std::cout << parity::fam_fund_case_run();
  return 0;
}
