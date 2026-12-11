// ----------------------------------------------------------- //
// C++ Source Code File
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
// The launcher's configuration (launcher_config.h), no window: reading the file, bad lines, adding an app, the
// example's new apps offered once, the command line split and placeholders, why an app cannot start, the tile
// letters, and starting an app (argument 1: the ott program, run with --version) with its log and pid file.
// ctest points HOME (USERPROFILE on Windows) and the configuration at a scratch folder.
// ----------------------------------------------------------- //
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "launcher_config.h"
#include "test_main.h"

using namespace ottlaunch;

namespace {

std::string g_ott;   // the ott program
fs::path g_dir;      // scratch

std::string Scratch(const std::string &name) { return (g_dir / name).u8string(); }

void Put(const std::string &path, const std::string &text) {
  std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc);
  f << text;
}

}  // namespace

TEST(parse_sections_and_bad_lines) {
  Config c = ParseConfig("# c\n[launcher]\ntitle = Mine\n\n[OTT Chart]\ncommand = {bin}/ott_chart\nGroup = Charts\n"
                         "label = CH\nother = x\n[OTT Chart]\ncommand = again\nnot a pair\n[bad\n");
  CHECK_EQ(c.Title(), std::string("Mine"));
  CHECK_EQ(c.apps.size(), (size_t)1);
  CHECK_EQ(c.apps[0].name, std::string("OTT Chart"));
  CHECK_EQ(c.apps[0].group, std::string("Charts"));
  CHECK_EQ(c.apps[0].label, std::string("CH"));
  CHECK_EQ(c.errors.size(), (size_t)3);   // the second [OTT Chart] (its keys skipped quietly), "not a pair", [bad
  CHECK_EQ(ParseConfig("").Title(), std::string("OTT apps"));
  CHECK_EQ(ParseConfig("[A]\ngroup =\n").apps[0].group, std::string("Apps"));
}

TEST(argv_split_and_placeholders) {
  bool ok = false;
  std::vector<std::string> a = Argv("{bin}/ott 'two words' \"q\\\"x\" a\\ b ~/f", &ok);
  CHECK(ok);
  CHECK_EQ(a.size(), (size_t)5);
  CHECK_EQ(a[0], Slashes(BinDir()) + "/ott");
  CHECK_EQ(a[1], std::string("two words"));
  CHECK_EQ(a[2], std::string("q\"x"));
  CHECK_EQ(a[3], std::string("a b"));
  CHECK_EQ(a[4], Slashes(Home()) + "/f");
  CHECK_EQ(Argv("{data}")[0], Slashes(DataDir()));
  Argv("x 'open", &ok);
  CHECK(!ok);
}

TEST(problem_says_why) {
  App a;
  a.command = "";
  CHECK_EQ(Problem(a), std::string("no command"));
  a.command = "x 'open";
  CHECK(Problem(a).find("quote") != std::string::npos);
  a.command = Scratch("no_such_program");
  CHECK(Problem(a).find("is not there") != std::string::npos);
  a.command = "ott_no_such_program_on_path";
  CHECK(Problem(a).find("not on the PATH") != std::string::npos);
  a.command = g_ott + " --version";
  CHECK_EQ(Problem(a), std::string(""));
}

TEST(tile_letters_and_names) {
  CHECK_EQ(ShortLabel("OTT Option Chain"), std::string("OC"));
  CHECK_EQ(ShortLabel("Scanner"), std::string("SCA"));
  CHECK_EQ(ShortLabel("OTT Plan (swing)"), std::string("PLA.sw"));
  CHECK_EQ(TileName("OTT Chart"), std::string("Chart"));
  CHECK_EQ(TileName("Chart"), std::string("Chart"));
  std::vector<App> apps(3);
  apps[0].name = "a"; apps[0].group = "G1";
  apps[1].name = "b"; apps[1].group = "G2";
  apps[2].name = "c"; apps[2].group = "G1";
  std::vector<App> t = TileOrder(apps);
  CHECK_EQ(t[0].name + t[1].name + t[2].name, std::string("acb"));
}

TEST(add_app_and_example_offered_once) {
  std::string cfg = Scratch("l.cfg"), ex = Scratch("example.cfg");
  Put(ex, "[launcher]\ntitle = OTT apps\n\n[OTT Monitor]\ncommand = {bin}/ott_monitor\nadded = 2026-12-08\n");
  EnsureConfig(cfg, ex);
  CHECK_EQ(ReadConfig(cfg).apps.size(), (size_t)1);
  // a new app in the example joins once; deleted by the owner, it stays deleted
  Put(ex, "[launcher]\n[OTT Monitor]\ncommand = {bin}/ott_monitor\nadded = 2026-12-08\n"
          "[OTT Chart]\ncommand = {bin}/ott_chart\nadded = 2026-12-09\n");
  std::vector<std::string> added = MergeNewApps(cfg, ex);
  CHECK_EQ(added.size(), (size_t)1);
  CHECK_EQ(ReadConfig(cfg).apps.size(), (size_t)2);
  Put(cfg, "[launcher]\ntitle = OTT apps\n[OTT Monitor]\ncommand = {bin}/ott_monitor\n");
  CHECK(MergeNewApps(cfg, ex).empty());
  CHECK_EQ(ReadConfig(cfg).apps.size(), (size_t)1);
  App a;
  a.name = "Mine";
  a.command = "{bin}/mine";
  CHECK_EQ(AddApp(cfg, a), std::string(""));
  CHECK(!AddApp(cfg, a).empty());   // the same name again
  a.name = "bad [name]";
  CHECK(!AddApp(cfg, a).empty());
  CHECK_EQ(ReadConfig(cfg).apps.size(), (size_t)2);
  std::error_code ec;
  CHECK(fs::exists(fs::u8path(cfg + ".bak"), ec));
}

TEST(launch_logs_and_tracks_the_app) {
  App a;
  a.name = "OTT Version";
  a.command = "'" + Slashes(g_ott) + "' --version";
  CHECK(LogFile(a).rfind(Home(), 0) == 0);   // under the (scratch) home folder
  std::string err;
  long pid = Launch(a, err);
  CHECK(pid > 0);
  for(int i = 0; i < 100 && IsRunning(a); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  CHECK(!IsRunning(a));
  std::string log;
  CHECK(ReadText(LogFile(a), log));
  CHECK(log.find("--- ") != std::string::npos);
  CHECK(log.find("ott") != std::string::npos);
  App bad;
  bad.name = "Bad";
  bad.command = Scratch("no_such_program");
  CHECK_EQ(Launch(bad, err), -1L);
  CHECK(err.find("is not there") != std::string::npos);
}

int main(int argc, char **argv) {
  g_ott = argc > 1 ? argv[1] : "";
  g_dir = fs::u8path(Home()) / "launcher_test";
  std::error_code ec;
  fs::remove_all(g_dir, ec);
  fs::create_directories(g_dir, ec);
  if(g_ott.empty() || Home().find("launcher_home") == std::string::npos) {
    std::fprintf(stderr, "usage: test_launcher <ott program>, with HOME (USERPROFILE) set to a scratch launcher_home\n");
    return 2;
  }
  return ooa_test::run_all();
}
