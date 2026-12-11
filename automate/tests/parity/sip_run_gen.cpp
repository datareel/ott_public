// ----------------------------------------------------------- //
// C++ Source Code File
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
// The SIP run parity fixture's two ends (sip_run_gen.sh runs osa_prod's own osa_sip_run between them):
//
//   sip_run_gen write DIR      write the made-up inputs folder of sip_run_case.h into DIR
//   sip_run_gen collect OUT    print what osa_sip_run --stage csv wrote under OUT (the stage files, the CSV files of
//                              OUT/data, the run's universe from the archive) as the fixture's text
// ----------------------------------------------------------- //
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "sip_run_case.h"

namespace fs = std::filesystem;

static std::string slurp(const fs::path &p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

int main(int argc, char **argv) {
  if(argc != 3) { std::cerr << "usage: sip_run_gen write DIR | collect OUT\n"; return 2; }
  std::string mode = argv[1], dir = argv[2];
  if(mode == "write") return parity::write_sip_run_case(dir) ? 0 : 1;
  std::map<std::string, std::string> files;
  for(const char *n : {"selection.json", "rows.jsonl", "failed.json", "daytrade.jsonl", "session.jsonl", "lists.json"})
    if(fs::exists(fs::path(dir) / n)) files[n] = slurp(fs::path(dir) / n);
  const fs::path data = fs::path(dir) / "data";
  for(const std::string rel : {std::string("screeners/sip/reports"), std::string("var/internal/screeners/sip/reports")}) {
    if(!fs::exists(data / rel)) continue;
    for(auto &e : fs::directory_iterator(data / rel))
      if(e.is_regular_file() && e.path().extension() == ".csv") files[rel + "/" + e.path().filename().string()] = slurp(e.path());
  }
  if(fs::exists(data / "screeners/sip/reports/archive"))
    for(auto &e : fs::directory_iterator(data / "screeners/sip/reports/archive"))
      if(e.path().filename().string().rfind("sip_universe_", 0) == 0) files["screeners/sip/reports/sip_universe.csv"] = slurp(e.path());
  std::printf("# osa_prod cpp/osa_sip_run/osa_sip_run.cpp --stage csv on sip_run_case.h's inputs folder\n");
  std::fputs(parity::sip_run_report(files).c_str(), stdout);
  return 0;
}
