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
// The platform layer: paths, environment, time, atomic replace, private folders and file locks. Files go under the
// system scratch folder, removed at the end.
// ----------------------------------------------------------- //
#include <filesystem>
#include <fstream>
#include <sstream>

#include "test_main.h"
#include <chrono>
#include <thread>
#include <cstdio>
#include "platform.h"

using namespace ott;
namespace fs = std::filesystem;

namespace {
std::string scratch(const char *name) {
  std::string p = platform::path_join(platform::temp_dir(), std::string(name) + "_" + std::to_string(platform::process_id()));
  fs::remove_all(fs::u8path(p));
  return p;
}
std::string slurp(const std::string &p) {
  std::ifstream in(fs::u8path(p));
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}
}  // namespace

TEST(names_and_paths) {
  std::string os = platform::os_name();
  CHECK(os == "linux" || os == "windows");
  CHECK(!platform::home_dir().empty());
  CHECK_EQ(platform::default_data_dir(), platform::path_join(platform::home_dir(), "ott_data"));
  CHECK(fs::is_directory(fs::u8path(platform::temp_dir())));
  std::string j = platform::path_join("a", "b");
  CHECK(j == "a/b" || j == "a\\b");
  CHECK(platform::process_id() > 0);
  CHECK_EQ(platform::env("OTT_SURELY_NOT_SET_12345"), std::string());
}

TEST(wall_clock) {
  std::int64_t t = platform::wall_clock_ns();
  CHECK(t > 1796000000LL * 1000000000LL);   // after 2026-11-30
  CHECK(platform::wall_clock_ns() >= t);
}

TEST(replace_file_and_private_dir) {
  std::string dir = scratch("ott_test_platform");
  std::string err;
  CHECK(platform::make_private_dir(platform::path_join(dir, "deep"), &err));
  CHECK(fs::is_directory(fs::u8path(platform::path_join(dir, "deep"))));
#ifndef _WIN32
  auto perms = fs::status(fs::u8path(platform::path_join(dir, "deep"))).permissions();
  CHECK((perms & fs::perms::all) == fs::perms::owner_all);
#endif
  std::string a = platform::path_join(dir, "a.txt"), b = platform::path_join(dir, "b.txt");
  std::ofstream(fs::u8path(a)) << "new";
  std::ofstream(fs::u8path(b)) << "old";
  CHECK(platform::replace_file(a, b, &err));
  CHECK_EQ(slurp(b), std::string("new"));
  CHECK(!fs::exists(fs::u8path(a)));
  CHECK(!platform::replace_file(a, b, &err));   // the source is gone now
  fs::remove_all(fs::u8path(dir));
}

TEST(file_lock_is_exclusive) {
  std::string dir = scratch("ott_test_lock");
  std::string err;
  CHECK(platform::make_private_dir(dir, &err));
  std::string path = platform::path_join(dir, "ott.lock");
  platform::FileLock one, two;
  CHECK(one.acquire(path, false, &err));
  CHECK(one.held());
  CHECK(!two.acquire(path, false, &err));   // a second holder (another open of the file) is refused
  CHECK(!err.empty());
  one.release();
  CHECK(two.acquire(path, false, &err));
  two.release();
  fs::remove_all(fs::u8path(dir));
}

TEST(run_program_and_wipe) {
  CHECK(platform::find_program("surely-not-a-program-12345").empty());
#ifndef _WIN32
  std::string cat = platform::find_program("cat");
  CHECK(!cat.empty());
  // input on standard input, captured back; a large input does not stall (the outputs are read while writing)
  std::string big(300000, 'x');
  platform::ProgramResult r = platform::run_program({cat}, big);
  CHECK(r.started);
  CHECK_EQ(r.exit_code, 0);
  CHECK_EQ(r.out.size(), big.size());
  // arguments go through as given: no shell expands them
  std::string ls = platform::find_program("ls");
  r = platform::run_program({ls, "/surely/not/here/$HOME*"}, "");
  CHECK(r.exit_code != 0);
  CHECK(r.err.find("$HOME*") != std::string::npos);
  r = platform::run_program({"/surely/not/a/program"}, "");
  CHECK(!r.started);
#endif
  std::string s = "secret";
  platform::wipe(s);
  CHECK(s.empty());
  std::string h;
  if(!platform::stdin_is_terminal()) CHECK(!platform::read_hidden("x", h));
}

TEST(time_limit_detach_and_processes) {
  CHECK(!platform::self_path().empty());
  CHECK(platform::process_alive(platform::process_id()));
  CHECK(!platform::process_alive(0));
  // a program that runs too long is stopped at the time limit
#ifdef _WIN32
  std::string ps = platform::find_program("powershell");
  std::vector<std::string> slow = {ps, "-NoProfile", "-Command", "Start-Sleep -Seconds 20"};
  std::vector<std::string> nap = {ps, "-NoProfile", "-Command", "Start-Sleep -Seconds 2"};
#else
  std::string sh = platform::find_program("sh");
  std::vector<std::string> slow = {sh, "-c", "sleep 20"};
  std::vector<std::string> nap = {sh, "-c", "sleep 2"};
#endif
  auto t0 = std::chrono::steady_clock::now();
  platform::ProgramResult r = platform::run_program(slow, "", 2);
  auto secs = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - t0).count();
  CHECK(r.started);
  CHECK(r.timed_out);
  CHECK(secs < 15);
  // a detached program runs on its own and its output goes to the log
  const std::string log = platform::path_join(platform::temp_dir(), "ott_platform_detach_" + std::to_string(platform::process_id()) + ".log");
  long pid = 0;
  std::string err;
  CHECK(platform::spawn_detached(nap, log, &pid, &err));
  CHECK(pid > 0);
  CHECK(platform::process_alive(pid));
  for(int i = 0; i < 100 && platform::process_alive(pid); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
  CHECK(!platform::process_alive(pid));
  std::remove(log.c_str());
  double la = platform::load_average();
#ifdef _WIN32
  CHECK(la < 0);
#else
  CHECK(la >= 0);
#endif
}

int main() { return ooa_test::run_all(); }
