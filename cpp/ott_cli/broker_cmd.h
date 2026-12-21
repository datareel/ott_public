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
// ----------------------------------------------------------- //
// broker_cmd.h: `ott broker`: the broker accounts (PLAN sections 7 and 8; docs/brokers.md)
// ----------------------------------------------------------- //
#ifndef OTT_CLI_BROKER_CMD_H
#define OTT_CLI_BROKER_CMD_H

#include <functional>
#include <string>

#include "manager_cmd.h"

namespace ott {
namespace cli {

// data: the data folder; keys: the key reader; shared_keys: the keys come from the drsecrets copy (OSA's accounts:
// OTT reads them but never writes to them)
// shared_keys: a drsecrets copy is set up; from_drsecrets(record): that key would come from it (a write is then
// refused; OTT's own key for the record, from ott keys set, is used first and lets the write through the switches)
int broker_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, bool shared_keys,
                   std::function<bool(const std::string &record)> from_drsecrets = {});

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_BROKER_CMD_H
