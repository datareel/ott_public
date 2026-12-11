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
// The market clock (market_clock.h). Eastern time from OOA's calendar (the US daylight saving rules); the NYSE
// holidays and early closes by the exchange's rules (NYSE Rule 7.2 and its published calendars).
// ----------------------------------------------------------- //
#include "market_clock.h"

#include <cstdio>
#include <cstdlib>

#include "calendar.h"

namespace ott {
namespace mgr {

namespace {

ooa::Date mk(int y, int m, int d) {
  ooa::Date x;
  x.year = y;
  x.month = m;
  x.day = d;
  return x;
}
int wd(int y, int m, int d) { return ooa::weekday(mk(y, m, d)); }
bool same(const ooa::Date &a, int m, int d) { return a.month == m && a.day == d; }
// The nth (1..) weekday w (0 Sunday) of a month; n = -1: the last
ooa::Date nth(int y, int m, int w, int n) {
  if(n > 0) {
    ooa::Date first = mk(y, m, 1);
    int add = (w - ooa::weekday(first) + 7) % 7 + (n - 1) * 7;
    return ooa::add_days(first, add);
  }
  ooa::Date next = m == 12 ? mk(y + 1, 1, 1) : mk(y, m + 1, 1);
  ooa::Date last = ooa::add_days(next, -1);
  return ooa::add_days(last, -((ooa::weekday(last) - w + 7) % 7));
}
// Easter Sunday (the Gregorian computus)
ooa::Date easter(int y) {
  int a = y % 19, b = y / 100, c = y % 100, d = b / 4, e = b % 4, f = (b + 8) / 25, g = (b - f + 1) / 3;
  int h = (19 * a + b - d - g + 15) % 30, i = c / 4, k = c % 4, l = (32 + 2 * e + 2 * i - h - k) % 7;
  int m = (a + 11 * h + 22 * l) / 451;
  int month = (h + l - 7 * m + 114) / 31, day = (h + l - 7 * m + 114) % 31 + 1;
  return mk(y, month, day);
}
// A fixed date holiday observed on Friday when it falls on Saturday, Monday when on Sunday
ooa::Date observed(int y, int m, int d) {
  int w = wd(y, m, d);
  ooa::Date x = mk(y, m, d);
  if(w == 6) return ooa::add_days(x, -1);
  if(w == 0) return ooa::add_days(x, 1);
  return x;
}
bool eq(const ooa::Date &a, const ooa::Date &b) { return a.year == b.year && a.month == b.month && a.day == b.day; }

}  // namespace

const char *session_name(Session s) {
  switch(s) {
    case Session::Pre: return "pre";
    case Session::Regular: return "regular";
    case Session::After: return "after";
    default: return "closed";
  }
}

bool parse_session(const std::string &s, Session &out) {
  if(s == "pre" || s == "premarket") out = Session::Pre;
  else if(s == "regular" || s == "open" || s == "rth") out = Session::Regular;
  else if(s == "after" || s == "afterhours" || s == "post") out = Session::After;
  else if(s == "closed") out = Session::Closed;
  else return false;
  return true;
}

std::string nyse_holiday(int y, int m, int d) {
  const ooa::Date x = mk(y, m, d);
  const int w = ooa::weekday(x);
  if(w == 0 || w == 6) return "";
  // New Year's Day: observed on Monday from a Sunday; a Saturday New Year's is not moved to the Friday before
  // (NYSE Rule 7.2: that Friday ends the accounting year)
  if(same(x, 1, 1) || (w == 1 && same(x, 1, 2))) return "New Year's Day";
  if(eq(x, nth(y, 1, 1, 3))) return "Martin Luther King Jr. Day";
  if(eq(x, nth(y, 2, 1, 3))) return "Washington's Birthday";
  if(eq(x, ooa::add_days(easter(y), -2))) return "Good Friday";
  if(eq(x, nth(y, 5, 1, -1))) return "Memorial Day";
  if(y >= 2022 && eq(x, observed(y, 6, 19))) return "Juneteenth";
  if(eq(x, observed(y, 7, 4))) return "Independence Day";
  if(eq(x, nth(y, 9, 1, 1))) return "Labor Day";
  if(eq(x, nth(y, 11, 4, 4))) return "Thanksgiving Day";
  if(eq(x, observed(y, 12, 25))) return "Christmas Day";
  return "";
}

int nyse_close_minute(int y, int m, int d) {
  const ooa::Date x = mk(y, m, d);
  const int w = ooa::weekday(x);
  if(w == 0 || w == 6 || !nyse_holiday(y, m, d).empty()) return 960;
  // the day after Thanksgiving; Christmas Eve on a weekday; July 3 when the 4th is a weekday after it (Tue-Fri)
  if(eq(x, ooa::add_days(nth(y, 11, 4, 4), 1))) return 780;
  if(same(x, 12, 24)) return 780;
  if(same(x, 7, 3)) {
    int w4 = wd(y, 7, 4);
    if(w4 >= 2 && w4 <= 5) return 780;
  }
  return 960;
}

std::string MarketTime::day() const {
  char b[16];
  std::snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d);
  return b;
}

std::string MarketTime::hhmm() const { return hhmm_text(minute); }

std::string hhmm_text(int minute) {
  char b[8];
  std::snprintf(b, sizeof b, "%02d:%02d", (minute / 60) % 24, minute % 60);
  return b;
}

int parse_hhmm(const std::string &s) {
  if(s.size() != 5 || s[2] != ':') return -1;
  for(int i : {0, 1, 3, 4})
    if(s[i] < '0' || s[i] > '9') return -1;
  int h = std::atoi(s.substr(0, 2).c_str()), m = std::atoi(s.substr(3, 2).c_str());
  if(h > 24 || m > 59 || (h == 24 && m)) return -1;
  return h * 60 + m;
}

std::int64_t eastern_utc(int y, int m, int d, int minute) {
  return ooa::eastern_to_utc(mk(y, m, d), minute / 60, minute % 60) / 1000000000LL;
}

MarketTime market_time(std::int64_t utc_sec) {
  MarketTime t;
  int sod = 0;
  ooa::Date e = ooa::utc_to_eastern_date(utc_sec * 1000000000LL, &sod);
  t.y = e.year;
  t.m = e.month;
  t.d = e.day;
  t.weekday = ooa::weekday(e);
  t.minute = sod / 60;
  t.holiday = nyse_holiday(t.y, t.m, t.d);
  t.trading_day = t.weekday != 0 && t.weekday != 6 && t.holiday.empty();
  t.close_minute = nyse_close_minute(t.y, t.m, t.d);
  if(!t.trading_day) t.session = Session::Closed;
  else if(t.minute >= 240 && t.minute < 570) t.session = Session::Pre;
  else if(t.minute >= 570 && t.minute < t.close_minute) t.session = Session::Regular;
  else if(t.minute >= t.close_minute && t.minute < t.close_minute + 240) t.session = Session::After;
  else t.session = Session::Closed;
  return t;
}

}  // namespace mgr
}  // namespace ott
