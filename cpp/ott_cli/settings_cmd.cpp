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
// ott settings: the settings files, checked, with a change history and restore (settings_cmd.h)
// ----------------------------------------------------------- //
#include "settings_cmd.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <sstream>
#include <vector>

#include "alert_router.h"
#include "calendar.h"
#include "clock.h"
#include "manager.h"
#include "nlohmann/json.hpp"
#include "platform.h"
#include "short_rules.h"
#include "tax.h"
#include "watchers.h"
#include "workspace.h"

namespace ott {
namespace cli {

namespace fs = std::filesystem;
using oj = nlohmann::ordered_json;

namespace {

int fail(const std::string &why) {
  std::cerr << "ott: " << why << "\n";
  return 1;
}

struct Setting {
  std::string name, title, file, format;   // format: json, text, csv
  std::function<bool(const std::string &path, std::string &why)> check;   // the loader that reads it
};

bool JsonObject(const std::string &path, std::string &why) {
  std::ifstream f(fs::u8path(path), std::ios::binary);
  oj j = oj::parse(f, nullptr, false, true);
  if(j.is_discarded() || !j.is_object()) {
    why = "not a JSON object";
    return false;
  }
  return true;
}

std::string LauncherFile() {
  const std::string c = platform::env("OTT_LAUNCHER_CONFIG");
  if(!c.empty()) return c;
  return platform::path_join(platform::path_join(platform::path_join(platform::home_dir(), ".config"), "ott"), "ott_launcher.cfg");
}

std::vector<Setting> Settings(const std::string &data) {
  const std::string mdir = platform::path_join(data, "manager");
  std::vector<Setting> s;
  s.push_back({"account", "The virtual accounts: starting cash, cash, margin or portfolio margin, commissions, the borrow rate",
               platform::path_join(platform::path_join(data, "virtual"), "account.json"), "json", [](const std::string &p, std::string &why) {
                 if(!JsonObject(p, why)) return false;
                 // load_settings reads <root>/virtual/account.json: a scratch root holding the candidate
                 std::error_code ec;
                 fs::path root = fs::u8path(p).parent_path() / ".settings_check";
                 fs::create_directories(root / "virtual", ec);
                 fs::copy_file(fs::u8path(p), root / "virtual" / "account.json", fs::copy_options::overwrite_existing, ec);
                 Workspace ws;
                 ws.root = root.u8string();
                 AccountSettings a;
                 bool ok = load_settings(ws, a, &why);
                 fs::remove_all(root, ec);
                 return ok;
               }});
  s.push_back({"manager", "The process manager: its jobs, their times and switches", platform::path_join(mdir, "manager.json"), "json",
               [](const std::string &p, std::string &why) {
                 mgr::ManagerConfig c = mgr::default_config(platform::env("OTT_STANDALONE") == "1");
                 return JsonObject(p, why) && mgr::load_config(p, c, &why);
               }});
  s.push_back({"alerts", "The alert rules: channels, priorities, quiet hours, the muted symbols", platform::path_join(mdir, "alerts.json"), "json",
               [](const std::string &p, std::string &why) {
                 mgr::AlertSettings a = mgr::default_alert_settings();
                 return JsonObject(p, why) && mgr::load_alert_settings(p, a, &why);
               }});
  s.push_back({"watch", "The watchers: move and volume thresholds, the gainers, news and earnings settings",
               platform::path_join(mdir, "watch.json"), "json", [](const std::string &p, std::string &why) {
                 mgr::WatchSettings w;
                 return JsonObject(p, why) && mgr::load_watch_settings(p, w, &why);
               }});
  s.push_back({"tax_profile", "The tax profile: filing status, the year, other income, the lot method",
               platform::path_join(platform::path_join(data, "tax"), "profile.json"), "json", [](const std::string &p, std::string &why) {
                 tax::Profile pr;
                 return JsonObject(p, why) && tax::load_profile(p, pr, &why);
               }});
  s.push_back({"sources", "The data sources' order (which source is asked first for what)",
               platform::path_join(platform::path_join(data, "sources"), "order.json"), "json", JsonObject});
  s.push_back({"watchlist", "The default watch list (one symbol a line; # starts a comment)", platform::path_join(data, "watchlist.txt"), "text",
               [](const std::string &, std::string &) { return true; }});
  s.push_back({"borrow", "The hard to borrow table for virtual shorts (symbol, rate, shares)", platform::path_join(data, "borrow.csv"), "csv",
               [](const std::string &p, std::string &why) {
                 std::map<std::string, BorrowEntry> b;
                 return load_borrow(p, b, &why);
               }});
  s.push_back({"launcher", "The launcher's tiles (~/.config/ott/ott_launcher.cfg)", LauncherFile(), "text",
               [](const std::string &p, std::string &why) {
                 std::ifstream f(fs::u8path(p));
                 std::string l;
                 while(std::getline(f, l))
                   if(!l.empty() && l[0] == '[') return true;
                 why = "no [Tile] section";
                 return false;
               }});
  return s;
}

std::string ReadText(const std::string &path, bool *exists = nullptr) {
  std::ifstream f(fs::u8path(path), std::ios::binary);
  if(exists) *exists = static_cast<bool>(f);
  std::ostringstream o;
  o << f.rdbuf();
  return o.str();
}

std::string HistoryDir(const std::string &data, const Setting &s) {
  return platform::path_join(platform::path_join(data, "settings_history"), s.name);
}

std::string Ext(const Setting &s) { return s.format == "json" ? ".json" : s.format == "csv" ? ".csv" : ".txt"; }

std::vector<std::string> Stamps(const std::string &data, const Setting &s) {   // the newest first
  std::vector<std::string> out;
  std::error_code ec;
  const fs::path d = fs::u8path(HistoryDir(data, s));
  if(fs::is_directory(d, ec))
    for(const auto &e : fs::directory_iterator(d, ec))
      if(e.path().extension() == Ext(s)) out.push_back(e.path().stem().u8string());
  std::sort(out.rbegin(), out.rend());
  return out;
}

// The current file into the history (when there is one); "" or why not
std::string Keep(const std::string &data, const Setting &s, std::string *stamp_out = nullptr) {
  std::error_code ec;
  if(!fs::exists(fs::u8path(s.file), ec)) return "";
  std::string t = ooa::eastern_iso(ooa::SimClock::system_wall());   // 2026-12-08T22:30:00
  std::string stamp = t.substr(0, 4) + t.substr(5, 2) + t.substr(8, 2) + "-" + t.substr(11, 2) + t.substr(14, 2) + t.substr(17, 2);
  const fs::path d = fs::u8path(HistoryDir(data, s));
  fs::create_directories(d, ec);
  std::string name = stamp;
  for(int n = 2; fs::exists(d / (name + Ext(s)), ec); n++) name = stamp + "-" + std::to_string(n);
  fs::copy_file(fs::u8path(s.file), d / (name + Ext(s)), ec);
  if(ec) return "cannot keep " + s.file + " in the history: " + ec.message();
  if(stamp_out) *stamp_out = name;
  return "";
}

// Check `candidate`, keep the current file, then put the candidate in place
int Install(const std::string &data, const Setting &s, const std::string &text, const std::string &what) {
  std::string why = write_guard(data);
  if(!why.empty()) return fail(why);
  std::error_code ec;
  fs::create_directories(fs::u8path(s.file).parent_path(), ec);
  const std::string tmp = s.file + ".check";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary);
    f << text;
    if(!f) return fail("cannot write " + tmp);
  }
  if(!s.check(tmp, why)) {
    fs::remove(fs::u8path(tmp), ec);
    return fail(s.name + ": not saved: " + why);
  }
  fs::remove(fs::u8path(tmp), ec);
  std::string kept;
  why = Keep(data, s, &kept);
  if(!why.empty()) return fail(why);
  if(!write_file_atomic(s.file, text, &why)) return fail(why);
  std::cout << s.name << ": " << what << " (" << s.file << ")" << (kept.empty() ? "" : "; the version before is " + kept) << "\n";
  if(s.name == "manager" || s.name == "alerts" || s.name == "watch") {
    mgr::Paths p(data);
    if(mgr::manager_running(p) && mgr::send_command(p, "reload", "", &why)) std::cout << "asked the running manager to reload\n";
  }
  return 0;
}

std::vector<std::string> Lines(const std::string &t) {
  std::vector<std::string> out;
  std::istringstream in(t);
  std::string l;
  while(std::getline(in, l)) {
    if(!l.empty() && l.back() == '\r') l.pop_back();
    out.push_back(l);
  }
  return out;
}

// A line diff (the longest common subsequence): ' ' same, '-' only in a, '+' only in b
std::vector<std::pair<char, std::string>> Diff(const std::vector<std::string> &a, const std::vector<std::string> &b) {
  const std::size_t n = a.size(), m = b.size();
  std::vector<std::vector<int>> L(n + 1, std::vector<int>(m + 1, 0));
  for(std::size_t i = n; i-- > 0;)
    for(std::size_t j = m; j-- > 0;) L[i][j] = a[i] == b[j] ? L[i + 1][j + 1] + 1 : std::max(L[i + 1][j], L[i][j + 1]);
  std::vector<std::pair<char, std::string>> out;
  std::size_t i = 0, j = 0;
  while(i < n && j < m) {
    if(a[i] == b[j]) out.push_back({' ', a[i]}), i++, j++;
    else if(L[i + 1][j] >= L[i][j + 1]) out.push_back({'-', a[i++]});
    else out.push_back({'+', b[j++]});
  }
  while(i < n) out.push_back({'-', a[i++]});
  while(j < m) out.push_back({'+', b[j++]});
  return out;
}

}  // namespace

int settings_command(const CmdArgs &a, const std::string &data) {
  const std::string sub = a.pos.empty() ? "list" : a.pos[0];
  const auto all = Settings(data);
  if(sub == "list") {
    oj out = {{"schema", "ott_settings/1"}, {"data", data}, {"settings", oj::array()}};
    for(const Setting &s : all) {
      std::error_code ec;
      const bool there = fs::exists(fs::u8path(s.file), ec);
      out["settings"].push_back({{"name", s.name}, {"title", s.title}, {"file", s.file}, {"format", s.format}, {"exists", there},
                                 {"bytes", there ? static_cast<long long>(fs::file_size(fs::u8path(s.file), ec)) : 0LL},
                                 {"history", Stamps(data, s).size()}});
    }
    if(a.has("json")) std::cout << out.dump(1) << "\n";
    else
      for(const auto &x : out["settings"])
        std::cout << x["name"].get<std::string>() << std::string(13 - std::min<std::size_t>(12, x["name"].get<std::string>().size()), ' ')
                  << (x["exists"].get<bool>() ? "      " : "(none)") << " " << x["history"].get<std::size_t>() << " older  "
                  << x["file"].get<std::string>() << "\n";
    return 0;
  }
  if(a.pos.size() < 2) return fail("settings list | show NAME [--at STAMP] | set NAME --file FILE | history NAME | diff NAME STAMP | restore NAME STAMP");
  auto it = std::find_if(all.begin(), all.end(), [&](const Setting &s) { return s.name == a.pos[1]; });
  if(it == all.end()) return fail("no setting " + a.pos[1] + " (ott settings list)");
  const Setting &s = *it;
  auto old_path = [&](const std::string &stamp) {
    for(char ch : stamp)
      if(!std::isdigit(static_cast<unsigned char>(ch)) && ch != '-') return std::string();
    return platform::path_join(HistoryDir(data, s), stamp + Ext(s));
  };
  if(sub == "show") {
    std::string path = s.file;
    if(a.has("at")) {
      path = old_path(a.get("at"));
      std::error_code ec;
      if(path.empty() || !fs::exists(fs::u8path(path), ec)) return fail(s.name + ": no version " + a.get("at"));
    }
    bool there = false;
    const std::string text = ReadText(path, &there);
    if(a.has("json"))
      std::cout << oj({{"schema", "ott_setting/1"}, {"name", s.name}, {"title", s.title}, {"file", s.file}, {"format", s.format},
                       {"at", a.get("at")}, {"exists", there}, {"text", text}}).dump(1) << "\n";
    else
      std::cout << (there ? text : "(" + s.file + " is not there: the defaults apply)\n");
    return 0;
  }
  if(sub == "set") {
    if(!a.has("file")) return fail("settings set NAME --file FILE");
    bool there = false;
    const std::string text = ReadText(a.get("file"), &there);
    if(!there) return fail("cannot read " + a.get("file"));
    if(ReadText(s.file) == text) {
      std::cout << s.name << ": no change\n";
      return 0;
    }
    return Install(data, s, text, "saved");
  }
  if(sub == "history") {
    const auto st = Stamps(data, s);
    if(a.has("json")) {
      oj out = {{"schema", "ott_setting_history/1"}, {"name", s.name}, {"versions", oj::array()}};
      for(const auto &x : st) {
        std::error_code ec;
        out["versions"].push_back({{"stamp", x}, {"bytes", static_cast<long long>(fs::file_size(fs::u8path(old_path(x)), ec))}});
      }
      std::cout << out.dump(1) << "\n";
    } else {
      for(const auto &x : st) std::cout << x << "\n";
      if(st.empty()) std::cout << s.name << ": no older versions\n";
    }
    return 0;
  }
  if(sub == "diff" || sub == "restore") {
    if(a.pos.size() < 3) return fail("settings " + sub + " NAME STAMP (ott settings history NAME)");
    const std::string path = old_path(a.pos[2]);
    bool there = false;
    const std::string old = path.empty() ? "" : ReadText(path, &there);
    if(!there) return fail(s.name + ": no version " + a.pos[2]);
    if(sub == "restore") {
      if(ReadText(s.file) == old) {
        std::cout << s.name << ": " << a.pos[2] << " is the current version\n";
        return 0;
      }
      return Install(data, s, old, "restored " + a.pos[2]);
    }
    auto d = Diff(Lines(old), Lines(ReadText(s.file)));
    int changed = 0;
    for(const auto &x : d) changed += x.first != ' ';
    if(a.has("json")) {
      oj out = {{"schema", "ott_setting_diff/1"}, {"name", s.name}, {"stamp", a.pos[2]}, {"changed", changed}, {"lines", oj::array()}};
      for(const auto &x : d) out["lines"].push_back({{"op", std::string(1, x.first)}, {"text", x.second}});
      std::cout << out.dump(1) << "\n";
    } else {
      std::cout << "--- " << s.name << " " << a.pos[2] << "\n+++ " << s.name << " now\n";
      for(const auto &x : d) std::cout << x.first << x.second << "\n";
    }
    return 0;
  }
  return fail("settings list | show NAME [--at STAMP] | set NAME --file FILE | history NAME | diff NAME STAMP | restore NAME STAMP");
}

}  // namespace cli
}  // namespace ott
