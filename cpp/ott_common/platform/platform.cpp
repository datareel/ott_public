// ----------------------------------------------------------- //
// C++ Source Code File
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
// The platform layer (platform.h). POSIX and Win32 calls live here only.
// ----------------------------------------------------------- //
#include "platform.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>
#include <filesystem>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <io.h>
#include <process.h>
#else
#include <cerrno>
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace ott {
namespace platform {

#ifdef _WIN32
namespace {
std::wstring widen(const std::string &s) {
  if(s.empty()) return std::wstring();
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<std::size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
  return w;
}
std::string narrow(const std::wstring &w) {
  if(w.empty()) return std::string();
  int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
  std::string s(static_cast<std::size_t>(n), '\0');
  WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
  return s;
}
}  // namespace
#endif

const char *os_name() {
#if defined(_WIN32)
  return "windows";
#elif defined(__linux__)
  return "linux";
#else
  return "unknown";
#endif
}

std::string env(const char *name) {
#ifdef _WIN32
  std::wstring wn = widen(name);
  DWORD n = GetEnvironmentVariableW(wn.c_str(), nullptr, 0);
  if(n == 0) return std::string();
  std::wstring v(n, L'\0');
  n = GetEnvironmentVariableW(wn.c_str(), &v[0], n);
  v.resize(n);
  return narrow(v);
#else
  const char *v = std::getenv(name);
  return v ? std::string(v) : std::string();
#endif
}

std::string home_dir() {
#ifdef _WIN32
  std::string h = env("USERPROFILE");
#else
  std::string h = env("HOME");
#endif
  return h.empty() ? std::string(".") : h;
}

std::string path_join(const std::string &a, const std::string &b) {
  return (fs::u8path(a) / fs::u8path(b)).u8string();
}

std::string default_data_dir() { return path_join(home_dir(), "ott_data"); }

std::string temp_dir() {
  std::error_code ec;
  fs::path p = fs::temp_directory_path(ec);   // $TMPDIR (or /tmp); GetTempPathW (%TMP%, %TEMP%)
  if(ec) return ".";
  std::string s = p.u8string();
  while(s.size() > 1 && (s.back() == '/' || s.back() == '\\')) s.pop_back();
  return s;
}

long process_id() {
#ifdef _WIN32
  return static_cast<long>(_getpid());
#else
  return static_cast<long>(::getpid());
#endif
}

bool stdin_is_terminal() {
#ifdef _WIN32
  return _isatty(_fileno(stdin)) != 0;
#else
  return ::isatty(STDIN_FILENO) != 0;
#endif
}

void init_console() {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif
}

std::int64_t wall_clock_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

bool replace_file(const std::string &from, const std::string &to, std::string *error) {
#ifdef _WIN32
  if(!MoveFileExW(widen(from).c_str(), widen(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    if(error) *error = "cannot replace " + to + " (error " + std::to_string(GetLastError()) + ")";
    return false;
  }
  return true;
#else
  std::error_code ec;
  fs::rename(from, to, ec);   // rename(2): atomic on one file system
  if(ec) {
    if(error) *error = "cannot replace " + to + ": " + ec.message();
    return false;
  }
  return true;
#endif
}

bool make_private_dir(const std::string &dir, std::string *error) {
  std::error_code ec;
  fs::create_directories(fs::u8path(dir), ec);
  if(ec) {
    if(error) *error = "cannot create " + dir + ": " + ec.message();
    return false;
  }
#ifndef _WIN32
  fs::permissions(fs::u8path(dir), fs::perms::owner_all, fs::perm_options::replace, ec);
  if(ec) {
    if(error) *error = "cannot set the mode of " + dir + ": " + ec.message();
    return false;
  }
#endif
  return true;
}

bool write_private_file(const std::string &path, const std::string &data, std::string *error) {
  const std::string tmp = path + ".tmp";
  std::error_code ec;
  fs::remove(fs::u8path(tmp), ec);
#ifdef _WIN32
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary | std::ios::trunc);
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    f.flush();
    if(!f) {
      f.close();
      fs::remove(fs::u8path(tmp), ec);
      if(error) *error = "cannot write " + tmp;
      return false;
    }
  }
#else
  int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
  if(fd < 0) {
    if(error) *error = "cannot create " + tmp + ": " + std::strerror(errno);
    return false;
  }
  std::size_t off = 0;
  bool ok = true;
  while(off < data.size()) {
    ssize_t n = ::write(fd, data.data() + off, data.size() - off);
    if(n < 0 && errno == EINTR) continue;
    if(n <= 0) {
      ok = false;
      break;
    }
    off += static_cast<std::size_t>(n);
  }
  if(ok && ::fsync(fd) != 0) ok = false;
  ::close(fd);
  if(!ok) {
    fs::remove(fs::u8path(tmp), ec);
    if(error) *error = "cannot write " + tmp;
    return false;
  }
#endif
  if(!replace_file(tmp, path, error)) {
    fs::remove(fs::u8path(tmp), ec);
    return false;
  }
  return true;
}

bool owned_by_other(const std::string &path) {
#ifdef _WIN32
  (void)path;
  return false;
#else
  struct stat st;
  if(::stat(path.c_str(), &st) != 0) return false;
  return st.st_uid != ::geteuid();
#endif
}

bool write_scratch_file(const std::string &path, const std::string &data, std::string *error) {
  std::error_code ec;
#ifdef _WIN32
  if(fs::exists(fs::u8path(path), ec)) {
    if(error) *error = "cannot create " + path + ": it exists";
    return false;
  }
  std::ofstream f(fs::u8path(path), std::ios::binary | std::ios::trunc);
  f.write(data.data(), static_cast<std::streamsize>(data.size()));
  f.flush();
  if(!f) {
    f.close();
    scrub_file(path);
    if(error) *error = "cannot write " + path;
    return false;
  }
  return true;
#else
  int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
  if(fd < 0) {
    if(error) *error = "cannot create " + path + ": " + std::strerror(errno);
    return false;
  }
  std::size_t off = 0;
  bool ok = true;
  while(off < data.size()) {
    ssize_t n = ::write(fd, data.data() + off, data.size() - off);
    if(n < 0 && errno == EINTR) continue;
    if(n <= 0) {
      ok = false;
      break;
    }
    off += static_cast<std::size_t>(n);
  }
  ::close(fd);
  if(!ok) {
    scrub_file(path);
    if(error) *error = "cannot write " + path;
  }
  return ok;
#endif
}

void scrub_file(const std::string &path) {
  std::error_code ec;
  auto n = fs::file_size(fs::u8path(path), ec);
  if(!ec && n > 0) {
    std::fstream f(fs::u8path(path), std::ios::binary | std::ios::in | std::ios::out);   // in place: no truncate
    if(f) {
      const std::string zeros(4096, '\0');
      for(std::uintmax_t left = n; left > 0 && f;) {
        std::size_t k = left < zeros.size() ? static_cast<std::size_t>(left) : zeros.size();
        f.write(zeros.data(), static_cast<std::streamsize>(k));
        left -= k;
      }
      f.flush();
    }
  }
  fs::remove(fs::u8path(path), ec);
}

bool others_can_access(const std::string &path) {
#ifdef _WIN32
  (void)path;
  return false;
#else
  struct stat st;
  if(::stat(path.c_str(), &st) != 0) return false;
  return (st.st_mode & 077) != 0;
#endif
}

FileLock::~FileLock() { release(); }

bool FileLock::acquire(const std::string &path, bool wait, std::string *error) {
  release();
#ifdef _WIN32
  HANDLE h = CreateFileW(widen(path).c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                         OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if(h == INVALID_HANDLE_VALUE) {
    if(error) *error = "cannot open the lock file " + path;
    return false;
  }
  OVERLAPPED ov{};
  DWORD flags = LOCKFILE_EXCLUSIVE_LOCK | (wait ? 0 : LOCKFILE_FAIL_IMMEDIATELY);
  if(!LockFileEx(h, flags, 0, 1, 0, &ov)) {
    CloseHandle(h);
    if(error) *error = "another ott process holds " + path;
    return false;
  }
  handle_ = h;
#else
  int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
  if(fd < 0) {
    if(error) *error = "cannot open the lock file " + path;
    return false;
  }
  if(::flock(fd, LOCK_EX | (wait ? 0 : LOCK_NB)) != 0) {
    ::close(fd);
    if(error) *error = "another ott process holds " + path;
    return false;
  }
  fd_ = fd;
#endif
  held_ = true;
  return true;
}

void FileLock::release() {
  if(!held_) return;
#ifdef _WIN32
  OVERLAPPED ov{};
  UnlockFileEx(static_cast<HANDLE>(handle_), 0, 1, 0, &ov);
  CloseHandle(static_cast<HANDLE>(handle_));
  handle_ = nullptr;
#else
  ::flock(fd_, LOCK_UN);
  ::close(fd_);
  fd_ = -1;
#endif
  held_ = false;
}

std::string find_program(const std::string &name) {
  std::error_code ec;
  if(name.find('/') != std::string::npos || name.find('\\') != std::string::npos)
    return fs::is_regular_file(fs::u8path(name), ec) ? name : std::string();
#ifdef _WIN32
  // a bare name: NAME.exe, else NAME.cmd / NAME.bat (the cloud CLIs az and gcloud are .cmd scripts; a file with no
  // extension beside them is a POSIX shell script Windows cannot run); a name with an extension as given
  const char sep = ';';
  const bool has_ext = fs::u8path(name).has_extension();
  const std::vector<std::string> exts = has_ext ? std::vector<std::string>{""} : std::vector<std::string>{".exe", ".cmd", ".bat"};
#else
  const char sep = ':';
  const std::vector<std::string> exts = {""};
#endif
  std::string path = env("PATH");
  std::size_t p = 0;
  while(p <= path.size()) {
    std::size_t q = path.find(sep, p);
    std::string dir = path.substr(p, q == std::string::npos ? std::string::npos : q - p);
    if(!dir.empty()) {
      for(const std::string &e : exts) {
        std::string f = path_join(dir, name + e);
        if(fs::is_regular_file(fs::u8path(f), ec)) {
#ifndef _WIN32
          if(::access(f.c_str(), X_OK) != 0) continue;
#endif
          return f;
        }
      }
    }
    if(q == std::string::npos) break;
    p = q + 1;
  }
  return std::string();
}

#ifdef _WIN32
namespace {
std::wstring quote_arg(const std::wstring &a) {   // the CommandLineToArgvW rules
  if(!a.empty() && a.find_first_of(L" \t\n\v\"") == std::wstring::npos) return a;
  std::wstring q = L"\"";
  for(std::size_t i = 0;; i++) {
    std::size_t bs = 0;
    while(i < a.size() && a[i] == L'\\') {
      i++;
      bs++;
    }
    if(i == a.size()) {
      q.append(bs * 2, L'\\');
      break;
    }
    if(a[i] == L'"') q.append(bs * 2 + 1, L'\\');
    else q.append(bs, L'\\');
    q.push_back(a[i]);
  }
  q.push_back(L'"');
  return q;
}
// A .cmd or .bat program runs through cmd.exe: cmd /d /s /c "<the quoted command line>" (/s keeps the inner quotes).
// Every argument is put in double quotes, so & | < > ( ) and spaces stay text for cmd.exe; cmd.exe still expands
// %VAR% and reads ^ and ! inside quotes, so an argument holding % ^ ! " or a line break is refused. A trailing
// backslash is doubled (the CommandLineToArgvW rule) so it cannot escape the closing quote.
bool script_command(const std::vector<std::string> &argv, std::wstring &exe, std::wstring &cmd, std::string *error) {
  std::string ext = fs::u8path(argv[0]).extension().u8string();
  for(char &c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if(ext != ".cmd" && ext != ".bat") return true;
  for(const std::string &a : argv)
    if(a.find_first_of("%^!\"\r\n") != std::string::npos) {
      if(error) *error = "an argument for the script " + argv[0] + " holds % ^ ! \" or a line break: refused";
      return false;
    }
  cmd.clear();
  for(const std::string &a : argv) {
    std::wstring w = widen(a);
    std::size_t bs = 0;
    while(bs < w.size() && w[w.size() - 1 - bs] == L'\\') bs++;
    cmd += (cmd.empty() ? L"\"" : L" \"") + w + std::wstring(bs, L'\\') + L"\"";
  }
  const wchar_t *cs = _wgetenv(L"ComSpec");
  exe = cs && *cs ? cs : L"C:\\Windows\\System32\\cmd.exe";
  cmd = quote_arg(exe) + L" /d /s /c \"" + cmd + L"\"";
  return true;
}
void read_all(HANDLE h, std::string *out) {
  char buf[4096];
  DWORD n = 0;
  while(ReadFile(h, buf, sizeof(buf), &n, nullptr) && n > 0) out->append(buf, n);
}
}  // namespace

ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input) {
  return run_program(argv, input, 0);
}

ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input, int timeout_s) {
  ProgramResult r;
  if(argv.empty()) {
    r.error = "no program";
    return r;
  }
  SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
  HANDLE in_r = nullptr, in_w = nullptr, out_r = nullptr, out_w = nullptr, err_r = nullptr, err_w = nullptr;
  if(!CreatePipe(&in_r, &in_w, &sa, 0) || !CreatePipe(&out_r, &out_w, &sa, 0) || !CreatePipe(&err_r, &err_w, &sa, 0)) {
    r.error = "CreatePipe failed";
    return r;
  }
  SetHandleInformation(in_w, HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(out_r, HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(err_r, HANDLE_FLAG_INHERIT, 0);
  std::wstring cmd;
  for(const std::string &a : argv) cmd += (cmd.empty() ? L"" : L" ") + quote_arg(widen(a));
  std::wstring exe = widen(argv[0]);
  if(!script_command(argv, exe, cmd, &r.error)) {
    for(HANDLE h : {in_r, in_w, out_r, out_w, err_r, err_w}) CloseHandle(h);
    return r;
  }
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = in_r;
  si.hStdOutput = out_w;
  si.hStdError = err_w;
  PROCESS_INFORMATION pi{};
  BOOL ok = CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
  CloseHandle(in_r);
  CloseHandle(out_w);
  CloseHandle(err_w);
  if(!ok) {
    CloseHandle(in_w);
    CloseHandle(out_r);
    CloseHandle(err_r);
    r.error = "cannot run " + argv[0];
    return r;
  }
  r.started = true;
  std::thread to([&]() {
    DWORD n = 0;
    std::size_t off = 0;
    while(off < input.size() && WriteFile(in_w, input.data() + off, static_cast<DWORD>(input.size() - off), &n, nullptr)) off += n;
    CloseHandle(in_w);
  });
  // the time limit: end the program (its pipes close, so the reads below return)
  HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  std::thread tw([&]() {
    if(timeout_s <= 0) return;
    HANDLE hs[2] = {pi.hProcess, done};
    if(WaitForMultipleObjects(2, hs, FALSE, static_cast<DWORD>(timeout_s) * 1000) == WAIT_TIMEOUT) {
      r.timed_out = true;
      TerminateProcess(pi.hProcess, 1);
    }
  });
  std::thread te([&]() { read_all(err_r, &r.err); });
  read_all(out_r, &r.out);
  to.join();
  te.join();
  WaitForSingleObject(pi.hProcess, INFINITE);
  SetEvent(done);
  tw.join();
  CloseHandle(done);
  DWORD code = 1;
  GetExitCodeProcess(pi.hProcess, &code);
  r.exit_code = static_cast<int>(code);
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  CloseHandle(out_r);
  CloseHandle(err_r);
  return r;
}

bool spawn_detached(const std::vector<std::string> &argv, const std::string &log_path, long *pid, std::string *error) {
  if(argv.empty()) {
    if(error) *error = "no program";
    return false;
  }
  SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
  HANDLE log = CreateFileW(widen(log_path).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, nullptr);
  HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
  if(log == INVALID_HANDLE_VALUE || nul == INVALID_HANDLE_VALUE) {
    if(log != INVALID_HANDLE_VALUE) CloseHandle(log);
    if(nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if(error) *error = "cannot open " + log_path;
    return false;
  }
  std::wstring cmd;
  for(const std::string &a : argv) cmd += (cmd.empty() ? L"" : L" ") + quote_arg(widen(a));
  // The child inherits the log and NUL only: not this process's own standard handles (a caller reading our output
  // through a pipe would otherwise wait for the manager to end before it saw the end of the pipe)
  HANDLE inherit[2] = {nul, log};
  SIZE_T size = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
  std::vector<unsigned char> attr_buf(size);
  auto *attrs = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attr_buf.data());
  bool have_list = InitializeProcThreadAttributeList(attrs, 1, 0, &size) &&
                   UpdateProcThreadAttribute(attrs, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit, sizeof(inherit), nullptr,
                                             nullptr);
  STARTUPINFOEXW si{};
  si.StartupInfo.cb = sizeof(si);
  si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  si.StartupInfo.hStdInput = nul;
  si.StartupInfo.hStdOutput = log;
  si.StartupInfo.hStdError = log;
  si.lpAttributeList = have_list ? attrs : nullptr;
  PROCESS_INFORMATION pi{};
  std::wstring exe = widen(argv[0]);
  BOOL ok = CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, TRUE,
                           CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP | (have_list ? EXTENDED_STARTUPINFO_PRESENT : 0),
                           nullptr, nullptr, &si.StartupInfo, &pi);
  if(have_list) DeleteProcThreadAttributeList(attrs);
  CloseHandle(log);
  CloseHandle(nul);
  if(!ok) {
    if(error) *error = "cannot run " + argv[0];
    return false;
  }
  if(pid) *pid = static_cast<long>(pi.dwProcessId);
  CloseHandle(pi.hProcess);
  CloseHandle(pi.hThread);
  return true;
}

bool process_alive(long pid) {
  if(pid <= 0) return false;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
  if(!h) return false;
  DWORD code = 0;
  bool alive = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
  CloseHandle(h);
  return alive;
}

bool terminate_process(long pid) {
  HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
  if(!h) return false;
  bool ok = TerminateProcess(h, 1) != 0;
  CloseHandle(h);
  return ok;
}

std::string self_path() {
  std::wstring w(32768, L'\0');
  DWORD n = GetModuleFileNameW(nullptr, &w[0], static_cast<DWORD>(w.size()));
  if(n == 0 || n >= w.size()) return "";
  w.resize(n);
  return narrow(w);
}

namespace {
std::string ps_quote(const std::string &s) {
  std::string o = "'";
  for(char c : s) {
    if(c == '\'') o += "''";
    else if(c == '\r' || c == '\n') o += ' ';
    else o += c;
  }
  return o + "'";
}
}  // namespace

bool desktop_notify(const std::string &title, const std::string &body, bool urgent, std::string *error) {
  // A Windows toast through PowerShell's own app id (a desktop program needs no registration then)
  std::string ps = find_program("powershell");
  if(ps.empty()) {
    if(error) *error = "no powershell";
    return false;
  }
  std::string script =
      "[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null\n"
      "$t = [Windows.UI.Notifications.ToastNotificationManager]::GetTemplateContent([Windows.UI.Notifications.ToastTemplateType]::ToastText02)\n"
      "$x = $t.GetElementsByTagName('text')\n"
      "$x.Item(0).AppendChild($t.CreateTextNode(" + ps_quote(title) + ")) > $null\n"
      "$x.Item(1).AppendChild($t.CreateTextNode(" + ps_quote(body) + ")) > $null\n" +
      std::string(urgent ? "$t.DocumentElement.SetAttribute('scenario', 'reminder')\n" : "") +
      "$n = [Windows.UI.Notifications.ToastNotification]::new($t)\n"
      "[Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier("
      "'{1AC14E77-02E7-4E5D-B744-2EB1AE5198B7}\\WindowsPowerShell\\v1.0\\powershell.exe').Show($n)\n";
  ProgramResult r = run_program({ps, "-NoProfile", "-NonInteractive", "-Command", "-"}, script, 30);
  if(!r.started || r.exit_code != 0) {
    if(error) *error = r.started ? "powershell: " + r.err.substr(0, 200) : r.error;
    return false;
  }
  return true;
}

double load_average() { return -1; }

bool read_hidden(const std::string &prompt, std::string &out) {
  out.clear();
  HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
  DWORD mode = 0;
  if(!stdin_is_terminal() || !GetConsoleMode(h, &mode)) return false;
  std::cerr << prompt << std::flush;
  SetConsoleMode(h, mode & ~static_cast<DWORD>(ENABLE_ECHO_INPUT));
  bool ok = static_cast<bool>(std::getline(std::cin, out));
  SetConsoleMode(h, mode);
  std::cerr << "\n";
  if(!out.empty() && out.back() == '\r') out.pop_back();
  return ok;
}

void wipe(std::string &s) {
  if(!s.empty()) SecureZeroMemory(&s[0], s.size());
  s.clear();
}
#else
ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input) {
  return run_program(argv, input, 0);
}

ProgramResult run_program(const std::vector<std::string> &argv, const std::string &input, int timeout_s) {
  ProgramResult r;
  if(argv.empty()) {
    r.error = "no program";
    return r;
  }
  int in[2], out[2], err[2];
  if(::pipe(in) != 0 || ::pipe(out) != 0 || ::pipe(err) != 0) {
    r.error = std::string("pipe: ") + std::strerror(errno);
    return r;
  }
  std::vector<char *> args;
  for(const std::string &a : argv) args.push_back(const_cast<char *>(a.c_str()));
  args.push_back(nullptr);
  pid_t pid = ::fork();
  if(pid < 0) {
    r.error = std::string("fork: ") + std::strerror(errno);
    return r;
  }
  if(pid == 0) {
    if(timeout_s > 0) ::setpgid(0, 0);   // its own group: the time limit stops its children too
    ::dup2(in[0], 0);
    ::dup2(out[1], 1);
    ::dup2(err[1], 2);
    for(int fd : {in[0], in[1], out[0], out[1], err[0], err[1]}) ::close(fd);
    ::execv(args[0], args.data());
    const char msg[] = "cannot run the program\n";
    ssize_t ignored = ::write(2, msg, sizeof(msg) - 1);
    (void)ignored;
    ::_exit(127);
  }
  ::close(in[0]);
  ::close(out[1]);
  ::close(err[1]);
  r.started = true;
  // Write the input and read both outputs together (a full pipe on either side must not stall the other)
  struct sigaction ign{}, old{};
  ign.sa_handler = SIG_IGN;
  ::sigaction(SIGPIPE, &ign, &old);
  std::size_t off = 0;
  int wfd = in[1];
  ::fcntl(wfd, F_SETFL, ::fcntl(wfd, F_GETFL) | O_NONBLOCK);   // poll says "room for some", not "room for all"
  if(input.empty()) {
    ::close(wfd);
    wfd = -1;
  }
  bool out_open = true, err_open = true;
  char buf[4096];
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeout_s > 0 ? timeout_s : 0);
  while(out_open || err_open || wfd >= 0) {
    int wait_ms = -1;
    if(timeout_s > 0 && !r.timed_out) {
      auto left = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now()).count();
      if(left <= 0) {
        r.timed_out = true;
        ::kill(-pid, SIGKILL);
        ::kill(pid, SIGKILL);
      } else {
        wait_ms = static_cast<int>(std::min<long long>(left, 1000));
      }
    }
    pollfd p[3];
    int n = 0, io = -1, ie = -1, iw = -1;
    if(out_open) { p[n] = {out[0], POLLIN, 0}; io = n++; }
    if(err_open) { p[n] = {err[0], POLLIN, 0}; ie = n++; }
    if(wfd >= 0) { p[n] = {wfd, POLLOUT, 0}; iw = n++; }
    if(::poll(p, static_cast<nfds_t>(n), wait_ms) < 0) {
      if(errno == EINTR) continue;
      break;
    }
    if(io >= 0 && p[io].revents) {
      ssize_t k = ::read(out[0], buf, sizeof(buf));
      if(k > 0) r.out.append(buf, static_cast<std::size_t>(k));
      else out_open = false;
    }
    if(ie >= 0 && p[ie].revents) {
      ssize_t k = ::read(err[0], buf, sizeof(buf));
      if(k > 0) r.err.append(buf, static_cast<std::size_t>(k));
      else err_open = false;
    }
    if(iw >= 0 && p[iw].revents) {
      ssize_t k = (p[iw].revents & POLLOUT) ? ::write(wfd, input.data() + off, std::min<std::size_t>(input.size() - off, 65536)) : -1;
      if(k > 0) off += static_cast<std::size_t>(k);
      bool again = k < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) && (p[iw].revents & POLLOUT);
      if((k <= 0 && !again) || off >= input.size()) {
        ::close(wfd);
        wfd = -1;
      }
    }
  }
  ::sigaction(SIGPIPE, &old, nullptr);
  ::close(out[0]);
  ::close(err[0]);
  int status = 0;
  while(::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
  }
  r.exit_code = WIFEXITED(status) ? WEXITSTATUS(status) : 128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
  if(r.exit_code == 127 && r.err.find("cannot run the program") != std::string::npos) {
    r.started = false;
    r.error = "cannot run " + argv[0];
  }
  return r;
}

bool spawn_detached(const std::vector<std::string> &argv, const std::string &log_path, long *pid, std::string *error) {
  if(argv.empty()) {
    if(error) *error = "no program";
    return false;
  }
  int logfd = ::open(log_path.c_str(), O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0600);
  int nul = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
  int pp[2];
  if(logfd < 0 || nul < 0 || ::pipe(pp) != 0) {
    if(logfd >= 0) ::close(logfd);
    if(nul >= 0) ::close(nul);
    if(error) *error = "cannot open " + log_path;
    return false;
  }
  std::vector<char *> args;
  for(const std::string &a : argv) args.push_back(const_cast<char *>(a.c_str()));
  args.push_back(nullptr);
  pid_t first = ::fork();
  if(first < 0) {
    if(error) *error = std::string("fork: ") + std::strerror(errno);
    return false;
  }
  if(first == 0) {
    // the first child starts a new session and forks the daemon, then exits: the daemon is nobody's child here
    ::setsid();
    pid_t d = ::fork();
    if(d != 0) {
      long v = static_cast<long>(d);
      ssize_t ignored = ::write(pp[1], &v, sizeof(v));
      (void)ignored;
      ::_exit(d < 0 ? 1 : 0);
    }
    ::dup2(nul, 0);
    ::dup2(logfd, 1);
    ::dup2(logfd, 2);
    ::close(pp[0]);
    ::close(pp[1]);
    ::execv(args[0], args.data());
    const char msg[] = "cannot run the program\n";
    ssize_t ignored = ::write(2, msg, sizeof(msg) - 1);
    (void)ignored;
    ::_exit(127);
  }
  ::close(pp[1]);
  ::close(logfd);
  ::close(nul);
  long v = -1;
  ssize_t k = ::read(pp[0], &v, sizeof(v));
  ::close(pp[0]);
  int status = 0;
  while(::waitpid(first, &status, 0) < 0 && errno == EINTR) {
  }
  if(k != static_cast<ssize_t>(sizeof(v)) || v <= 0) {
    if(error) *error = "could not start " + argv[0];
    return false;
  }
  if(pid) *pid = v;
  return true;
}

bool process_alive(long pid) { return pid > 0 && (::kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM); }

bool terminate_process(long pid) { return pid > 0 && ::kill(static_cast<pid_t>(pid), SIGTERM) == 0; }

std::string self_path() {
  std::error_code ec;
  fs::path p = fs::read_symlink("/proc/self/exe", ec);
  return ec ? std::string() : p.string();
}

bool desktop_notify(const std::string &title, const std::string &body, bool urgent, std::string *error) {
  std::string ns = find_program("notify-send");
  if(ns.empty()) {
    if(error) *error = "no notify-send (the libnotify package)";
    return false;
  }
  ProgramResult r = run_program({ns, "-a", "OTT", "-u", urgent ? "critical" : "normal", title, body}, "", 20);
  if(!r.started || r.exit_code != 0) {
    if(error) *error = r.started ? "notify-send: " + r.err.substr(0, 200) : r.error;
    return false;
  }
  return true;
}

double load_average() {
  std::ifstream f("/proc/loadavg");
  double v = -1;
  if(!(f >> v)) return -1;
  return v;
}

bool read_hidden(const std::string &prompt, std::string &out) {
  out.clear();
  if(!stdin_is_terminal()) return false;
  termios old{}, quiet{};
  if(::tcgetattr(STDIN_FILENO, &old) != 0) return false;
  quiet = old;
  quiet.c_lflag &= ~static_cast<tcflag_t>(ECHO);
  std::cerr << prompt << std::flush;
  ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &quiet);
  bool ok = static_cast<bool>(std::getline(std::cin, out));
  ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &old);
  std::cerr << "\n";
  return ok;
}

void wipe(std::string &s) {
  if(!s.empty()) {
    volatile char *p = &s[0];
    for(std::size_t i = 0; i < s.size(); i++) p[i] = 0;
  }
  s.clear();
}
#endif

}  // namespace platform
}  // namespace ott
