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
// OSA's news items parity fixture, made by osa_prod's own cpp/osa_managers/news_items.cpp on news_case.h's made-up
// headlines. osa_prod reads the company names from a data folder: this writes news/facts/facts.json in a temp
// folder (removed at the end) with the case's names. TZ is left to news_items.cpp (it sets America/New_York).
// Linux only.
//
//   O=~/git/osa_prod/cpp; g++ -std=gnu++17 -O2 -ffp-contract=off -I $O/osa_managers -I $O/3plibs/third_party
//       -I automate/tests/parity automate/tests/parity/news_gen.cpp $O/osa_managers/news_items.cpp
//       -lpcre2-8 -lcrypto -o SCRATCH/news_gen && SCRATCH/news_gen > automate/tests/fixtures/news.tsv
// ----------------------------------------------------------- //
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>

#include "news_case.h"

int main() {
  unsetenv("OSA_NEWS_FAKE_NOW");
  std::filesystem::path dir = std::filesystem::temp_directory_path() / ("ott_news_gen_" + std::to_string(std::rand()));
  std::filesystem::create_directories(dir / "news" / "facts");
  std::string out = parity::news_case_run([&](const std::map<std::string, std::string> &names) {
    nlohmann::json doc = {{"symbols", nlohmann::json::object()}};
    for(const auto &kv : names) doc["symbols"][kv.first] = {{"company", kv.second}};
    std::ofstream(dir / "news" / "facts" / "facts.json") << doc.dump();
    return osan::Companies(dir.string());
  });
  std::filesystem::remove_all(dir);
  std::cout << out;
  return 0;
}
