// ----------------------------------------------------------- //
// C++ Header File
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
// Price alerts (<data>/alerts.csv): "NVDA above 200", "BTC-USD below 80000". An alert fires once, when a check
// sees the symbol's price at or past its level, and then stays fired (with the time and the price) until removed.
//
// File: header "id,symbol,op,level,state,created,fired_time,fired_price"; times are Eastern ISO text.
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_ALERTS_H
#define OTT_TOOLS_ALERTS_H

#include <functional>
#include <string>
#include <vector>

#include "types.h"

namespace ott {

using ooa::Price;
using ooa::Timestamp;

struct Alert {
  int id = 0;
  std::string symbol;
  std::string op;            // above or below
  Price level = 0;
  std::string state = "active";   // active or fired
  std::string created;
  std::string fired_time;
  Price fired_price = 0;
};

// Missing file: empty list (true)
bool load_alerts(const std::string &path, std::vector<Alert> &out, std::string *error);
bool save_alerts(const std::string &path, const std::vector<Alert> &alerts, std::string *error);
// The next free id
int next_alert_id(const std::vector<Alert> &alerts);
// Fire the active alerts whose symbol's price (price_of: false when unknown) is at or past the level; returns the
// indexes fired now
std::vector<std::size_t> check_alerts(std::vector<Alert> &alerts, const std::function<bool(const std::string &, Price &)> &price_of,
                                      Timestamp now);

}  // namespace ott

#endif  // OTT_TOOLS_ALERTS_H
