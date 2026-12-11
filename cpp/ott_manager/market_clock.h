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
// The US stock market's clock for the process manager (docs/manager.md): Eastern time, the NYSE holidays and early
// closes (by the exchange's rules, so any year works), and the session a moment is in:
//
//   pre      04:00 - 09:30 ET            regular  09:30 - 16:00 (13:00 on an early close)
//   after    16:00 (13:00) - 20:00 (17:00)   closed   the rest, weekends and holidays
//
// Crypto has no clock: a crypto job runs any day, any hour.
// ----------------------------------------------------------- //
#ifndef OTT_MANAGER_MARKET_CLOCK_H
#define OTT_MANAGER_MARKET_CLOCK_H

#include <cstdint>
#include <string>

namespace ott {
namespace mgr {

enum class Session { Closed, Pre, Regular, After };
const char *session_name(Session s);
bool parse_session(const std::string &s, Session &out);

struct MarketTime {
  int y = 1970, m = 1, d = 1;
  int weekday = 4;            // 0 Sunday .. 6 Saturday
  int minute = 0;             // minutes after Eastern midnight
  bool trading_day = false;
  int close_minute = 960;     // 16:00, or 13:00 on an early close
  Session session = Session::Closed;
  std::string holiday;        // the holiday's name on a weekday the market is shut
  std::string day() const;    // YYYY-MM-DD (Eastern)
  std::string hhmm() const;   // HH:MM (Eastern)
};

// UTC epoch seconds -> the market's time
MarketTime market_time(std::int64_t utc_sec);
// The NYSE holiday on that day ("" none); weekends are not holidays
std::string nyse_holiday(int y, int m, int d);
// 780 (13:00) on an NYSE early close, else 960
int nyse_close_minute(int y, int m, int d);
// The UTC epoch seconds of an Eastern wall time on a day
std::int64_t eastern_utc(int y, int m, int d, int minute);
// "HH:MM" -> minutes (-1 when not a time)
int parse_hhmm(const std::string &s);
std::string hhmm_text(int minute);

}  // namespace mgr
}  // namespace ott

#endif  // OTT_MANAGER_MARKET_CLOCK_H
