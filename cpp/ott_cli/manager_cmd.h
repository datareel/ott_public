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
// `ott manager` and `ott alerts` (the process manager's commands; docs/manager.md):
//
//   ott manager start | stop [--force] | status [--json] | ensure | run      start it in the background, stop it,
//                                                                            show it; ensure: start it if it is not
//                                                                            running (cron); run: in this terminal
//   ott manager run-now JOB | pause JOB | resume JOB | reload | test [low|normal|high|urgent]
//   ott manager jobs | init | service systemd|cron|windows                  the jobs; the example settings files;
//                                                                            the service files to install by hand
//   ott alerts list [--day YYYY-MM-DD] [--all] [--limit N] | follow | rules | mute WHAT | unmute WHAT | test
// ----------------------------------------------------------- //
#ifndef OTT_CLI_MANAGER_CMD_H
#define OTT_CLI_MANAGER_CMD_H

#include <map>
#include <string>
#include <vector>

#include "sources.h"

namespace ott {
namespace cli {

struct CmdArgs {
  std::vector<std::string> pos;   // the words after the command ("start", "pause", "news")
  std::map<std::string, std::string> opt;
  bool has(const std::string &k) const { return opt.count(k) > 0; }
  std::string get(const std::string &k, const std::string &d = "") const {
    auto it = opt.find(k);
    return it == opt.end() ? d : it->second;
  }
};

// data: the data folder; keys: the key reader (Pushover's key); key_flags: the unlock options to pass on to the
// background manager and its jobs (file paths and switches, never a value)
int manager_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, const std::vector<std::string> &key_flags);
int alerts_command(const CmdArgs &a, const std::string &data);

}  // namespace cli
}  // namespace ott

#endif  // OTT_CLI_MANAGER_CMD_H
