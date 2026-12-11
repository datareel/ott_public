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
// JavaScript-compatible number text (js_format.h).
// ----------------------------------------------------------- //
#include "js_format.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace ott {
namespace utils {

namespace {

bool is_digit(char c) { return c >= '0' && c <= '9'; }
bool is_space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }

// The shortest round-trip decimal of |v| (v finite, not 0): digits with no leading or trailing zeros, and the
// point: |v| = 0.digits x 10^point
void shortest(double v, std::string &digits, int &point) {
  char buf[64];
  auto r = std::to_chars(buf, buf + sizeof(buf), std::fabs(v), std::chars_format::scientific);
  std::string s(buf, r.ptr);   // "1.2345e+02"
  auto e = s.find('e');
  int exp = std::atoi(s.c_str() + e + 1);
  digits.clear();
  for(std::size_t i = 0; i < e; i++)
    if(is_digit(s[i])) digits += s[i];
  while(digits.size() > 1 && digits.back() == '0') digits.pop_back();
  point = exp + 1;
}

// Round int_part.frac_part (an exact or shortest decimal of |v|) to `decimals` places, half away from zero
std::string round_decimal(std::string int_part, std::string frac, int decimals) {
  bool up = static_cast<int>(frac.size()) > decimals && frac[static_cast<std::size_t>(decimals)] >= '5';
  frac.resize(static_cast<std::size_t>(decimals), '0');
  if(up) {
    std::string all = int_part + frac;
    int i = static_cast<int>(all.size()) - 1;
    while(i >= 0 && all[static_cast<std::size_t>(i)] == '9') all[static_cast<std::size_t>(i--)] = '0';
    if(i < 0) all.insert(all.begin(), '1');
    else all[static_cast<std::size_t>(i)]++;
    int_part = all.substr(0, all.size() - frac.size());
    frac = all.substr(all.size() - frac.size());
  }
  std::size_t nz = int_part.find_first_not_of('0');
  int_part = nz == std::string::npos ? "0" : int_part.substr(nz);
  return decimals > 0 ? int_part + "." + frac : int_part;
}

std::string group(const std::string &fixed) {   // "1234567.89" -> "1,234,567.89"
  auto dot = fixed.find('.');
  std::string i = fixed.substr(0, dot), rest = dot == std::string::npos ? "" : fixed.substr(dot);
  std::string out;
  for(std::size_t k = 0; k < i.size(); k++) {
    if(k && (i.size() - k) % 3 == 0) out += ',';
    out += i[k];
  }
  return out + rest;
}

}  // namespace

double js_num(const std::string &text) {
  std::string s;
  for(char c : text)
    if(c != '$' && c != ',' && c != '%' && !is_space(c)) s += c;
  // parseFloat: [+-] (Infinity | digits [. digits] | . digits) [e [+-] digits]: the longest such prefix
  std::size_t i = 0;
  if(i < s.size() && (s[i] == '+' || s[i] == '-')) i++;
  if(s.compare(i, 8, "Infinity") == 0) return (s[0] == '-' ? -1 : 1) * std::numeric_limits<double>::infinity();
  std::size_t start_digits = i;
  while(i < s.size() && is_digit(s[i])) i++;
  bool any = i > start_digits;
  if(i < s.size() && s[i] == '.') {
    std::size_t j = i + 1;
    while(j < s.size() && is_digit(s[j])) j++;
    if(j > i + 1) any = true;
    if(any) i = j;
  }
  if(!any) return std::numeric_limits<double>::quiet_NaN();
  if(i < s.size() && (s[i] == 'e' || s[i] == 'E')) {
    std::size_t j = i + 1;
    if(j < s.size() && (s[j] == '+' || s[j] == '-')) j++;
    std::size_t d = j;
    while(j < s.size() && is_digit(s[j])) j++;
    if(j > d) i = j;
  }
  return std::strtod(s.substr(0, i).c_str(), nullptr);
}

std::vector<double> js_list(const std::string &text) {
  std::vector<double> out;
  std::string cur;
  auto flush = [&]() {
    double v = js_num(cur);
    if(std::isfinite(v)) out.push_back(v);
    cur.clear();
  };
  for(char c : text) {
    if(is_space(c) || c == ',') {
      flush();
    } else {
      cur += c;
    }
  }
  flush();
  return out;
}

std::string js_number(double v) {
  if(std::isnan(v)) return "NaN";
  if(std::isinf(v)) return v < 0 ? "-Infinity" : "Infinity";
  if(v == 0) return "0";
  std::string d;
  int n;
  shortest(v, d, n);
  const int k = static_cast<int>(d.size());
  std::string s = v < 0 ? "-" : "";
  if(k <= n && n <= 21) return s + d + std::string(static_cast<std::size_t>(n - k), '0');
  if(0 < n && n <= 21) return s + d.substr(0, static_cast<std::size_t>(n)) + "." + d.substr(static_cast<std::size_t>(n));
  if(-6 < n && n <= 0) return s + "0." + std::string(static_cast<std::size_t>(-n), '0') + d;
  int e = n - 1;
  std::string es = (e < 0 ? "-" : "+") + std::to_string(e < 0 ? -e : e);
  if(k == 1) return s + d + "e" + es;
  return s + d.substr(0, 1) + "." + d.substr(1) + "e" + es;
}

std::string js_fixed(double v, int decimals) {
  if(!std::isfinite(v)) return js_number(v);
  if(std::fabs(v) >= 1e21) return js_number(v);
  // the exact decimal of the double (at most 1074 fraction digits)
  std::string buf(1500, '\0');
  auto r = std::to_chars(&buf[0], &buf[0] + buf.size(), std::fabs(v), std::chars_format::fixed, 1080);
  std::string s(&buf[0], r.ptr);
  auto dot = s.find('.');
  std::string out = round_decimal(s.substr(0, dot), dot == std::string::npos ? "" : s.substr(dot + 1), decimals);
  return (v < 0 ? "-" : "") + out;   // -0 is not below 0: "0.00"
}

std::string js_locale2(double v) {
  if(std::isnan(v)) return "NaN";
  if(std::isinf(v)) return v < 0 ? "-∞" : "∞";
  std::string out;
  if(v == 0) {
    out = "0.00";
  } else {
    std::string d;
    int n;
    shortest(v, d, n);
    std::string ip, fp;
    const int k = static_cast<int>(d.size());
    if(n <= 0) {
      ip = "0";
      fp = std::string(static_cast<std::size_t>(-n), '0') + d;
    } else if(n >= k) {
      ip = d + std::string(static_cast<std::size_t>(n - k), '0');
    } else {
      ip = d.substr(0, static_cast<std::size_t>(n));
      fp = d.substr(static_cast<std::size_t>(n));
    }
    out = round_decimal(ip, fp, 2);
  }
  return (std::signbit(v) ? "-" : "") + group(out);   // ICU shows the sign of -0
}

std::string js_money(double v) {
  if(!std::isfinite(v)) return "--";
  return (v < 0 ? "-$" : "$") + js_locale2(std::fabs(v));
}

std::string js_n2(double v) { return std::isfinite(v) ? js_locale2(v) : "--"; }

std::string js_pct(double v) {
  if(!std::isfinite(v)) return "--";
  return (v >= 0 ? "+" : "") + js_fixed(v, 2) + "%";
}

}  // namespace utils
}  // namespace ott
