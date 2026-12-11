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
// `ott settings` (the settings window's command; docs/cli.md): the settings files of the data folder (and the
// launcher's), each checked by the loader that reads it before it is saved, with a change history and restore.
//
//   ott settings [list] [--json]                       the settings: name, file, whether it is there, its history
//   ott settings show NAME [--at STAMP] [--json]        the file's text (or an older version's)
//   ott settings set NAME --file FILE                   check FILE, keep the current version in the history, save
//   ott settings history NAME [--json]                  the older versions, the newest first
//   ott settings diff NAME STAMP [--json]               an older version against the current one, line by line
//   ott settings restore NAME STAMP                     put an older version back (the current one joins the history)
//
// The history: <data>/settings_history/NAME/YYYYMMDD-HHMMSS.EXT (Eastern time). A change to the manager's settings
// asks a running manager to reload.
// ----------------------------------------------------------- //
#ifndef OTT_CLI_SETTINGS_CMD_H
#define OTT_CLI_SETTINGS_CMD_H

#include <string>

#include "manager_cmd.h"

namespace ott {
namespace cli {

int settings_command(const CmdArgs &a, const std::string &data);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_SETTINGS_CMD_H
