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
// The standalone data jobs (jobs.h).
// ----------------------------------------------------------- //
#include "jobs.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "bar_cache.h"
#include "calendar.h"
#include "nlohmann/json.hpp"
#include "platform.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace ott {
namespace data {

bool standalone() { return platform::env("OTT_STANDALONE") == "1"; }

namespace {

JobConfig job(const char *name, const char *what, int every, int start_h, int start_m, bool weekdays) {
  JobConfig j;
  j.name = name;
  j.what = what;
  j.every_minutes = every;
  j.start_min = start_h * 60 + start_m;
  j.weekdays = weekdays;
  return j;
}

bool read_file(const std::string &path, std::string &out) {
  std::ifstream f(fs::u8path(path), std::ios::binary);
  if(!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  out = ss.str();
  return true;
}

bool write_file(const std::string &path, const std::string &text, std::string &error) {
  fs::path p = fs::u8path(path);
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  std::string tmp = path + ".tmp";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary | std::ios::trunc);
    f << text;
    if(!f) {
      error = "cannot write " + tmp;
      return false;
    }
  }
  return platform::replace_file(tmp, path, &error);
}

// "HH:MM" -> minutes (-1 when malformed)
int hhmm(const std::string &s) {
  if(s.size() != 5 || s[2] != ':') return -1;
  int h = std::atoi(s.substr(0, 2).c_str()), m = std::atoi(s.substr(3, 2).c_str());
  return h >= 0 && h <= 24 && m >= 0 && m < 60 ? h * 60 + m : -1;
}

}  // namespace

Jobs::Jobs(std::string data_dir, Sources &s, Http &http, BarCache *cache)
    : dir_(std::move(data_dir)), s_(s), http_(http), cache_(cache) {}

bool Jobs::load(std::string &error) {
  jobs_ = {job("symbols", "the listed symbols -> ref/symbols.tsv", 1440, 7, 0, true),
           job("short_volume", "FINRA's latest daily short volume -> ref/short_volume/DATE.tsv", 1440, 18, 30, true),
           job("rates", "the Treasury yield curve, this year -> ref/rates/YEAR.tsv", 1440, 18, 0, true),
           job("earnings", "the next 14 days' earnings dates -> ref/earnings.tsv (keyed: finnhub)", 1440, 7, 0, false),
           job("bars_daily", "the watch list's daily bars -> the bar cache", 1440, 16, 30, false),
           job("bars_intraday", "the watch list's 5 minute bars -> the bar cache", 30, 0, 0, false)};
  std::string text, path = platform::path_join(dir_, "jobs.json");
  if(read_file(path, text)) {
    json j = json::parse(text, nullptr, false, true);
    if(j.is_discarded() || !j.is_object()) {
      error = path + ": not a JSON object";
      return false;
    }
    for(auto it = j.begin(); it != j.end(); ++it) {
      if(!it.key().empty() && it.key()[0] == '_') continue;
      auto jt = std::find_if(jobs_.begin(), jobs_.end(), [&](const JobConfig &c) { return c.name == it.key(); });
      if(jt == jobs_.end()) {
        error = path + ": no job " + it.key();
        return false;
      }
      try {
        for(auto f = it.value().begin(); f != it.value().end(); ++f) {
          if(f.key() == "enabled") jt->enabled = f.value().get<bool>();
          else if(f.key() == "every_minutes") jt->every_minutes = std::max(1, f.value().get<int>());
          else if(f.key() == "weekdays") jt->weekdays = f.value().get<bool>();
          else if(f.key() == "start_et" || f.key() == "end_et") {
            int m = hhmm(f.value().get<std::string>());
            if(m < 0) {
              error = path + ": " + it.key() + "." + f.key() + " is HH:MM";
              return false;
            }
            (f.key() == "start_et" ? jt->start_min : jt->end_min) = m;
          } else {
            error = path + ": " + it.key() + ": unknown setting " + f.key();
            return false;
          }
        }
      } catch(const std::exception &e) {
        error = path + ": " + it.key() + ": " + e.what();
        return false;
      }
    }
  }
  state_.clear();
  path = platform::path_join(platform::path_join(dir_, "jobs"), "state.json");
  if(read_file(path, text)) {
    json j = json::parse(text, nullptr, false);
    if(j.is_object())
      for(auto it = j.begin(); it != j.end(); ++it) {
        JobState s;
        s.last_run = it.value().value("last_run", 0LL);
        s.last_ok = it.value().value("last_ok", 0LL);
        s.ok = it.value().value("ok", false);
        s.rows = it.value().value("rows", 0);
        s.note = it.value().value("note", "");
        state_[it.key()] = s;
      }
  }
  return true;
}

bool Jobs::save_state(std::string &error) {
  json j = json::object();
  for(const auto &kv : state_)
    j[kv.first] = {{"last_run", kv.second.last_run}, {"last_ok", kv.second.last_ok}, {"ok", kv.second.ok},
                   {"rows", kv.second.rows}, {"note", kv.second.note}};
  return write_file(platform::path_join(platform::path_join(dir_, "jobs"), "state.json"), j.dump(2) + "\n", error);
}

bool Jobs::due(const JobConfig &j, std::int64_t now) const {
  if(!j.enabled) return false;
  int sod = 0;
  ooa::Date d = ooa::utc_to_eastern_date(now * ooa::kNsPerSecond, &sod);
  int wd = ooa::weekday(d);
  if(j.weekdays && (wd == 0 || wd == 6)) return false;
  int min = sod / 60;
  if(min < j.start_min || min >= j.end_min) return false;
  auto it = state_.find(j.name);
  if(it == state_.end() || it->second.last_run == 0) return true;
  if(j.every_minutes >= 1440) {   // once an Eastern day
    ooa::Date last = ooa::utc_to_eastern_date(it->second.last_run * ooa::kNsPerSecond);
    return ooa::days_from_civil(last) < ooa::days_from_civil(d);
  }
  return now - it->second.last_run >= static_cast<std::int64_t>(j.every_minutes) * 60;
}

std::vector<std::string> Jobs::watchlist() const {
  std::vector<std::string> out;
  std::string text;
  if(!read_file(platform::path_join(dir_, "watchlist.txt"), text)) return out;
  std::istringstream is(text);
  std::string l;
  while(std::getline(is, l)) {
    auto h = l.find('#');
    if(h != std::string::npos) l = l.substr(0, h);
    l.erase(std::remove_if(l.begin(), l.end(), [](unsigned char c) { return std::isspace(c); }), l.end());
    std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if(!l.empty() && std::find(out.begin(), out.end(), l) == out.end()) out.push_back(l);
  }
  return out;
}

bool Jobs::write_table(const std::string &path, const Table &t, std::string &error) {
  std::string o;
  auto line = [&](const std::vector<std::string> &v) {
    for(std::size_t i = 0; i < v.size(); i++) o += (i ? "\t" : "") + v[i];
    o += "\n";
  };
  line(t.columns);
  for(const auto &r : t.rows) line(r);
  return write_file(path, o, error);
}

JobState Jobs::run_job(const JobConfig &j, std::int64_t now) {
  JobState s;
  s.last_run = now;
  Router rt(s_, http_, cache_);
  FetchNote n;
  Table t;
  Status st;
  std::string err;
  const std::string ref = platform::path_join(dir_, "ref");
  auto table_job = [&](const std::string &cap, const std::map<std::string, std::string> &args,
                       const std::string &path_of_first_column_date) {
    st = rt.table(cap, args, t, n);
    if(!st.ok) return;
    std::string path = path_of_first_column_date;
    if(path.find("DATE") != std::string::npos) {
      std::string day = t.rows.empty() ? "none" : t.rows[0][0];
      path.replace(path.find("DATE"), 4, day);
    }
    if(!write_table(path, t, err)) st = Status::bad(err);
    s.rows = static_cast<int>(t.rows.size());
    s.note = std::to_string(s.rows) + " rows from " + n.source + " -> " + path;
  };
  if(j.name == "symbols") {
    table_job("symbols", {}, platform::path_join(ref, "symbols.tsv"));
  } else if(j.name == "short_volume") {
    table_job("short_volume", {}, platform::path_join(platform::path_join(ref, "short_volume"), "DATE.tsv"));
  } else if(j.name == "rates") {
    std::string year = ooa::date_text(ooa::utc_to_eastern_date(now * ooa::kNsPerSecond)).substr(0, 4);
    table_job("rates", {{"year", year}}, platform::path_join(platform::path_join(ref, "rates"), year + ".tsv"));
  } else if(j.name == "earnings") {
    std::string from = ooa::date_text(ooa::utc_to_eastern_date(now * ooa::kNsPerSecond));
    std::string to = ooa::date_text(ooa::add_days(ooa::utc_to_eastern_date(now * ooa::kNsPerSecond), 14));
    table_job("earnings", {{"from", from}, {"to", to}}, platform::path_join(ref, "earnings.tsv"));
  } else if(j.name == "bars_daily" || j.name == "bars_intraday") {
    const bool daily = j.name == "bars_daily";
    if(!cache_ || !cache_->is_open()) {
      st = Status::bad("no bar cache");
    } else {
      auto list = watchlist();
      if(list.empty()) {
        st = Status::good();
        s.note = "the watch list is empty (" + platform::path_join(dir_, "watchlist.txt") + ")";
      } else {
        int good = 0;
        std::vector<std::string> failed;
        for(const auto &sym : list) {
          BarRequest r;
          r.symbol = sym;
          r.interval = daily ? "1d" : "5m";
          r.to = now;
          const std::int64_t sec = daily ? 86400 : 300;
          // the first time 400 days (daily) / 2 days (5m); after that from the last cached bar
          r.from = daily ? (now / 86400 - 400) * 86400 : now - 2 * 86400;
          auto have = cache_->get(sym, sec, r.from, r.to);
          if(!have.empty()) r.from = std::max(r.from, have.back().t);
          std::vector<Bar> got;
          FetchNote bn;
          Status bs = rt.bars(r, got, bn);
          if(bs.ok) {
            good++;
            s.rows += bn.fetched;
          } else {
            failed.push_back(sym);
          }
        }
        st = good ? Status::good() : Status::bad("no symbol answered");
        s.note = std::to_string(good) + " of " + std::to_string(list.size()) + " symbols, " + std::to_string(s.rows) +
                 " bars fetched" + (failed.empty() ? "" : "; failed: " + [&] {
                   std::string f;
                   for(const auto &x : failed) f += (f.empty() ? "" : " ") + x;
                   return f;
                 }());
      }
    }
  } else {
    st = Status::bad("no job " + j.name);
  }
  s.ok = st.ok;
  if(!st.ok) s.note = st.error;
  return s;
}

JobState Jobs::run(const std::string &name, std::int64_t now) {
  auto it = std::find_if(jobs_.begin(), jobs_.end(), [&](const JobConfig &c) { return c.name == name; });
  JobState s;
  if(it == jobs_.end()) {
    s.note = "no job " + name;
    return s;
  }
  JobState prev = state_[name];
  s = run_job(*it, now);
  s.last_ok = s.ok ? now : prev.last_ok;
  state_[name] = s;
  std::string err;
  if(!save_state(err)) s.note += "; the state was not saved: " + err;
  return s;
}

}  // namespace data
}  // namespace ott
