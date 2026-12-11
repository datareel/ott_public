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
// OTT's keys from a copy of the drsecrets database (the owner 12/08: "for the keys copy the drsecrets file already in
// use"): the EPDB database OSA / OCA / OOA read through osa_prod automate/drsecrets.sh, copied to
// <data>/keys/drtrade_secrets.ehd (+ .ehx). OTT reads it with epdb_auth_tool, unlocked as drsecrets' master mode
// does (--key = the database's master key file, at its own path: never copied), or by the usual ott keys methods.
//
// The settings: <data>/keys/drsecrets.json (or the file $OTT_DRSECRETS names):
//   {"database": "<data>/keys/drtrade_secrets.ehd", "master_key": "/path/of/the/master/key/file",
//    "alpaca_paper": "<name>"}   (alpaca/paper/<name>: the paper account whose key reads Alpaca's data)
//
// The map: OTT's key names (a source's "key" setting) -> drsecrets' record titles and fields, as drsecrets.sh's
// map has them (field 2 = username, 3 = password, 6 = account-information, 8 = notes). Only view and data records
// are in it. Trade and live records (coinbase/trade, alpaca/live, webull/paper, webull/live, schwab/live) and the
// alert mail account are never read: a request for one is refused by name, before epdb_auth_tool is run.
// ----------------------------------------------------------- //
#ifndef OTT_KEYS_DRSECRETS_H
#define OTT_KEYS_DRSECRETS_H

#include <string>
#include <vector>

namespace ott {
namespace keys {

struct DrsEntry {
  std::string ott;          // OTT's key name (alpaca_paper, fred, finnhub, sec_edgar, ...)
  std::string field;        // OTT's field (username, password, notes)
  std::string record;       // the drsecrets record title ("alpaca/paper/*": the name from the settings)
  std::string drs_field;    // the drsecrets field
  std::string what;         // one line for `ott keys drsecrets`
};

// The view and data keys OTT may read
const std::vector<DrsEntry> &drsecrets_map();
// The records OTT never reads (trade, live, mail)
const std::vector<std::string> &drsecrets_blocked();
bool drsecrets_is_blocked(const std::string &record);

struct DrsSettings {
  std::string file;         // the settings file read ("" = none)
  std::string database;     // the copy (default <data>/keys/drtrade_secrets.ehd)
  std::string master_key;   // the master key file's path (never copied)
  std::string alpaca_paper; // alpaca/paper/<name>
};

// Read <keys_dir>/drsecrets.json (or $OTT_DRSECRETS). False when there is none; error set when it is bad.
bool drsecrets_settings(const std::string &keys_dir, DrsSettings &s, std::string &error);

// OTT's (key, field) -> the drsecrets record and field. False with why (not a data key, a trade / live record,
// no alpaca_paper name)
bool drsecrets_lookup(const DrsSettings &s, const std::string &ott, const std::string &field, std::string &record,
                      std::string &drs_field, std::string &why);

}  // namespace keys
}  // namespace ott

#endif  // OTT_KEYS_DRSECRETS_H
