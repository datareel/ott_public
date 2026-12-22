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
// tax_more_cmd.h: the year-end tax commands (docs/tax.md, "Year end: P&L by ticker and the harvest by risk")
//
//   ott tax import-chase FILE.csv --account chase|chase_ira [--ira] [--replace]
//                                    a J.P. Morgan Self-Directed Investing (Chase) activity or realized gain / loss CSV
//   ott tax pnl [--year Y] [--by-account] [--ira] [--csv FILE] [--json]
//                                    realized this year and unrealized now, by ticker (options under their stock)
//   ott tax harvest --rank eps [--target-net -3000] [--eps FILE] [--eps-value SYM=X,..] [--fetch-eps]
//                   [--missing-first] [--include-gains] [--json]
//                                    sell or trim from the weakest EPS until the year's net realized reaches the target
//   ott broker fills BROKER --mode live [--from D] [--to D] [--out FILE] [--account NAME] [--no-positions]
//   ott broker pnl BROKER --mode live [--year Y] [--from D] [--csv FILE] [--json]
//                                    the broker's filled orders as trades.csv rows; P&L by ticker from them
// ----------------------------------------------------------- //
#ifndef OTT_CLI_TAX_MORE_CMD_H
#define OTT_CLI_TAX_MORE_CMD_H

#include <map>
#include <string>
#include <vector>

#include "broker.h"
#include "manager_cmd.h"
#include "tax.h"

namespace ott {
namespace cli {

// What `ott tax` already loaded (ott_cli.cpp's tax_load)
struct TaxView {
  std::string data_dir, tax_dir, sources_dir;
  data::KeyReader keys;
  tax::Book *book = nullptr;
  tax::Profile *profile = nullptr;
  std::map<std::string, double> *prices = nullptr;
  const std::map<std::string, std::vector<std::string>> *replacements = nullptr;
  tax::Day today = 0;
};

// <tax_dir>/realized.csv (when there is one) into the book, after build_book; false + error on a bad file
bool tax_apply_realized(const std::string &tax_dir, const tax::Settings &s, tax::Book &book, std::string &error, int *superseded = nullptr);

int tax_import_chase(const CmdArgs &a, const std::string &data_dir);
int tax_pnl(const CmdArgs &a, TaxView &v);
int tax_harvest_risk(const CmdArgs &a, TaxView &v);

// ott broker fills|pnl BROKER (the broker is open, in its mode): reads only
int broker_fills(const CmdArgs &a, const std::string &broker, const std::string &mode, broker::Broker &b, const std::string &data_dir);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_TAX_MORE_CMD_H
