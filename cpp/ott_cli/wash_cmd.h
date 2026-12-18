// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/18/2026
// Date Last Modified: 12/18/2026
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
// ----------------------------------------------------------- //
// wash_cmd.h: the wash sale warning before an order, and the open wash sale windows (docs/tax.md, "Wash sale
// warnings"). It warns and never blocks: a wash sale can be worth taking (the loss is deferred into the new
// shares' basis, not lost, unless the buy is in an IRA).
// ----------------------------------------------------------- //
#ifndef OTT_CLI_WASH_CMD_H
#define OTT_CLI_WASH_CMD_H

#include <map>
#include <ostream>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"
#include "tax.h"

namespace ott {
namespace cli {

// The repo's reviewed data folder (data/; replacements.json's identical groups), set once by main
void set_wash_repo_data(const std::string &dir);

// The tax records for a wash sale check: <data>/tax/trades.csv, profile.json (IRA accounts, crypto setting),
// replacements.json (the data folder's, else the repo's). false with no trades.csv (nothing to check)
bool load_wash_records(const std::string &data, std::vector<tax::Trade> &trades, tax::Settings &s, std::string *error);

// One order's check as text ("WASH SALE WARNING ..." lines; nothing when the order washes nothing and has no checks)
void print_order_check(const tax::OrderCheck &c, std::ostream &out, const std::string &what);
nlohmann::ordered_json order_check_json(const tax::OrderCheck &c);

// The broker order hook: checks one order against <data>/tax and prints the warning to stderr. account: the tax
// account (the broker's name: webull, alpaca, schwab). action: BUY SELL SHORT COVER. price 0 when not known.
// Returns the check as JSON (null when there are no records or nothing to say). Never fails the order.
nlohmann::ordered_json wash_order_warning(const std::string &data, const std::string &account, const std::string &symbol,
                                          const std::string &action, const std::string &asset, double qty, double price,
                                          const std::string &mode, bool print);

// `ott tax windows`: every wash sale window open today
void print_wash_windows(const std::vector<tax::WashWindow> &w, tax::Day today, std::ostream &out);
nlohmann::ordered_json wash_windows_json(const std::vector<tax::WashWindow> &w, tax::Day today);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_WASH_CMD_H
