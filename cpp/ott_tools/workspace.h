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
// The OTT data folder: where the ott command keeps its market data store, the virtual account and the alerts.
//
//   <data>/store/              the quote store (DataReel 7.5 chain store, the OOA format: store/chain_store.h)
//   <data>/virtual/account.json   the virtual account's settings (starting cash, cash, margin or portfolio margin, fees)
//   <data>/virtual/orders.csv     every order entered, in time order (the OOA orders script format)
//   <data>/virtual/cancels.csv    every cancel request: time,order_id
//   <data>/virtual/journal.jsonl  the books, rebuilt by a replay of the store with the orders (never edited)
//   <data>/alerts.csv             price alerts
//
// The folder is --data-dir, else $OTT_DATA, else ~/ott_data (%USERPROFILE%\ott_data on Windows), mode 700. OTT never writes inside osa_data, oca_data or
// ooa_data: write_guard() refuses them (phase 1 reads them only when given as --db).
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_WORKSPACE_H
#define OTT_TOOLS_WORKSPACE_H

#include <map>
#include <string>

#include "platform.h"
#include "types.h"

namespace ott {

using ooa::Price;
using ooa::Timestamp;

struct Workspace {
  std::string root;
  std::string store_dir() const { return platform::path_join(root, "store"); }
  std::string virtual_dir() const { return platform::path_join(root, "virtual"); }
  std::string account_json() const { return platform::path_join(virtual_dir(), "account.json"); }
  std::string orders_csv() const { return platform::path_join(virtual_dir(), "orders.csv"); }
  std::string cancels_csv() const { return platform::path_join(virtual_dir(), "cancels.csv"); }
  std::string journal() const { return platform::path_join(virtual_dir(), "journal.jsonl"); }
  std::string alerts_csv() const { return platform::path_join(root, "alerts.csv"); }
  std::string borrow_csv() const { return platform::path_join(root, "borrow.csv"); }
  std::string crypto_orders_csv() const { return platform::path_join(virtual_dir(), "crypto_orders.csv"); }
  std::string crypto_cancels_csv() const { return platform::path_join(virtual_dir(), "crypto_cancels.csv"); }
  std::string crypto_journal() const { return platform::path_join(virtual_dir(), "crypto_journal.jsonl"); }
  // One ott process writes the account at a time (platform::FileLock)
  std::string lock_file() const { return platform::path_join(virtual_dir(), "ott.lock"); }
};

// --data-dir (when not empty), else $OTT_DATA, else $HOME/ott_data
std::string resolve_data_dir(const std::string &option);

// "" when OTT may write in dir; otherwise why not (a folder named osa_data, oca_data or ooa_data on its path)
std::string write_guard(const std::string &dir);

// Create the data folder and its virtual/ folder (after write_guard)
bool ensure_dirs(const Workspace &ws, std::string *error);

// The virtual account's settings (virtual/account.json)
struct AccountSettings {
  Price starting_cash = 100000LL * 10000;   // $100,000
  std::string type = "cash";                // cash, margin (Reg T) or portfolio (portfolio margin)
  Price per_contract = 6500;                // $0.65 an option contract
  Price per_share = 0;                      // stock commission per share
  Price crypto_cash = 100000LL * 10000;     // the crypto account's starting cash (crypto_account.h)
  double borrow_rate = 0.03;                // the general (easy to borrow) annual borrow rate of short stock
  // Not in account.json: the hard-to-borrow rates from borrow.csv (load_borrow, short_rules.h), set by the caller
  std::map<std::string, double> borrow_rates;
};

// Missing file: the defaults (true). A malformed file: false and why.
bool load_settings(const Workspace &ws, AccountSettings &out, std::string *error);
bool save_settings(const Workspace &ws, const AccountSettings &s, std::string *error);

// Write a whole file through a temporary file and a rename (readers never see half a file)
bool write_file_atomic(const std::string &path, const std::string &text, std::string *error);

}  // namespace ott

#endif  // OTT_TOOLS_WORKSPACE_H
