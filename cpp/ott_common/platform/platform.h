// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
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
// The platform layer: the one place in OTT with POSIX-only or Win32-only calls (docs/PLAN.md section 12). Every
// other directory uses these functions, the C++17 standard library and DataReel 7.5, so the same source builds with
// GCC 11+ on Linux and Visual Studio 2022+ (x64) on Windows.
//
//   paths      home_dir(), default_data_dir() (~/ott_data, %USERPROFILE%\ott_data), temp_dir(), path_join()
//   env        env() (UTF-8 on both), os_name()
//   process    process_id(), stdin_is_terminal(), init_console() (UTF-8 console output on Windows)
//   time       wall_clock_ns() (ns since 1970-01-01 UTC)
//   files      replace_file() (atomic replace), make_private_dir() (mode 700 on Linux; the user profile's ACL on
//              Windows), write_private_file() (mode 600), others_can_access(), FileLock (flock / LockFileEx: one
//              writer at a time)
//   programs   find_program() (PATH, and .exe on Windows), run_program() (argv with no shell, stdin from a string,
//              stdout and stderr captured)
//   secrets    read_hidden() (a line from the terminal with no echo), wipe() (clear a string's bytes)
// ----------------------------------------------------------- //
#ifndef OTT_COMMON_PLATFORM_H
#define OTT_COMMON_PLATFORM_H

#include <cstdint>
#include <string>
#include <vector>

namespace ott {
namespace platform {

// "linux" or "windows" (or "unknown")
const char *os_name();

// An environment variable as UTF-8; "" when unset
std::string env(const char *name);

// $HOME on Linux, %USERPROFILE% on Windows ("." when neither is set)
std::string home_dir();

// <home>/ott_data
std::string default_data_dir();

// The system's scratch folder ($TMPDIR or /tmp; %TEMP%)
std::string temp_dir();

// a / b with the native separator
std::string path_join(const std::string &a, const std::string &b);

long process_id();

// True when standard input is a terminal (a person can answer a question)
bool stdin_is_terminal();

// Windows: the console prints UTF-8 (CP_UTF8); Linux: nothing to do
void init_console();

// Wall clock, ns since 1970-01-01 UTC
std::int64_t wall_clock_ns();

// Rename from over to (replacing it) in one step; false and why on failure
bool replace_file(const std::string &from, const std::string &to, std::string *error);

// Create dir (and its parents) readable by the owner only where the system has modes (700 on Linux)
bool make_private_dir(const std::string &dir, std::string *error);
// Write data to path for its owner only (mode 600 on Linux, made that way before a byte is written; on Windows the
// folder's ACL, as make_private_dir) through a temporary file and replace_file(); the temporary copy is wiped on failure
bool write_private_file(const std::string &path, const std::string &data, std::string *error);
// True when users other than the owner may read or write path (Linux: any group or other mode bit; Windows: false,
// the user profile's ACL is relied on)
bool others_can_access(const std::string &path);
// True when path exists and belongs to another user (Linux: its owner is not the effective user; Windows: false)
bool owned_by_other(const std::string &path);
// A short-lived secret file: path is created new (never an existing file) for the owner only (mode 600 on Linux),
// written in place with no copy and no fsync, so scrub_file() can overwrite the same blocks; false and why on failure
bool write_scratch_file(const std::string &path, const std::string &data, std::string *error);
// Overwrite path's bytes with zeros in place (same file, not a replacement), flush, then remove it
void scrub_file(const std::string &path);

// The full path of a program on PATH ("" when not found); a name with a separator is checked as given
std::string find_program(const std::string &name);

struct ProgramResult {
  bool started = false;   // false: the program could not be run (error says why)
  int exit_code = -1;
  std::string out, err, error;
  bool timed_out = false;   // the time limit ran out and the program was stopped
};
// Run argv[0] with argv (no shell: nothing is interpreted), write input to its standard input and close it, and
// capture its standard output and error. Secrets go in input, never in argv (other users can see a command line).
ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input);
// The same with a time limit in seconds (0: none): when it runs out the program is stopped (on Linux its whole
// process group, so a child it started goes too) and timed_out is set
ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input, int timeout_s);

// Start argv in the background, detached from this process and its terminal (a daemon): standard input empty,
// standard output and error appended to log_path. pid: the new process's id
bool spawn_detached(const std::vector<std::string> &argv, const std::string &log_path, long *pid, std::string *error);
// True while the process runs
bool process_alive(long pid);
// Ask a process to stop (SIGTERM; on Windows it is ended)
bool terminate_process(long pid);
// This program's own full path ("" when unknown)
std::string self_path();
// A desktop notification: notify-send on Linux (it needs the desktop session's D-Bus), a toast on Windows
// (through PowerShell); urgent: stays until dismissed where the desktop allows it
bool desktop_notify(const std::string &title, const std::string &body, bool urgent, std::string *error);
// The 1-minute load average; -1 where the system has none (Windows)
double load_average();

// Print prompt to the terminal and read one line with echo off; false when there is no terminal
bool read_hidden(const std::string &prompt, std::string &out);

// Overwrite a string's bytes (a secret held in memory) and clear it
void wipe(std::string &s);

// An advisory lock on a file (created when missing): one holder at a time across processes
class FileLock {
public:
  FileLock() = default;
  ~FileLock();
  FileLock(const FileLock &) = delete;
  FileLock &operator=(const FileLock &) = delete;
  // wait: block until the lock is free; else return false at once when another process holds it
  bool acquire(const std::string &path, bool wait, std::string *error);
  void release();
  bool held() const { return held_; }

private:
  bool held_ = false;
#ifdef _WIN32
  void *handle_ = nullptr;
#else
  int fd_ = -1;
#endif
};

}  // namespace platform
}  // namespace ott

#endif  // OTT_COMMON_PLATFORM_H
