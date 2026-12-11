// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// feed_cmd.h: `ott feed run|status`: the real time feeds into the quote store (data/feeds.h; docs/data_sources.md)
// ----------------------------------------------------------- //
#ifndef OTT_CLI_FEED_CMD_H
#define OTT_CLI_FEED_CMD_H

#include <string>

#include "manager_cmd.h"

namespace ott {
namespace cli {

// data: the data folder; sources_dir: <data>/sources; store_dir: the quote store; keys: the key reader (Alpaca's
// data key, the keyed option chain sources)
int feed_command(const CmdArgs &a, const std::string &data, const std::string &sources_dir, const std::string &store_dir,
                 data::KeyReader keys);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_FEED_CMD_H
