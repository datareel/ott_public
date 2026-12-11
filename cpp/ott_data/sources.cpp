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
// The data sources: settings, order, the fallback router (sources.h).
// ----------------------------------------------------------- //
#include "sources.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>

#include "bar_cache.h"
#include "nlohmann/json.hpp"
#include "platform.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace ott {
namespace data {

bool Provider::has(const std::string &cap) const {
  return std::find(cfg_.caps.begin(), cfg_.caps.end(), cap) != cfg_.caps.end();
}

bool Provider::handles(const std::string &symbol) const {
  bool crypto = is_crypto_pair(symbol);
  bool wants_crypto = std::find(cfg_.assets.begin(), cfg_.assets.end(), "crypto") != cfg_.assets.end();
  bool wants_stock = std::find(cfg_.assets.begin(), cfg_.assets.end(), "stock") != cfg_.assets.end();
  return crypto ? wants_crypto : wants_stock;
}

Status Provider::bars(Http &, const BarRequest &, std::vector<Bar> &) { return Status::no("no bars"); }

Status Provider::table(Http &, const std::string &cap, const std::map<std::string, std::string> &, Table &) {
  return Status::no("no " + cap);
}

std::int64_t interval_seconds(const std::string &i) {
  static const std::map<std::string, std::int64_t> m = {{"1m", 60},    {"5m", 300},   {"15m", 900},
                                                        {"1h", 3600},  {"6h", 21600}, {"1d", 86400}};
  auto it = m.find(i);
  return it == m.end() ? 0 : it->second;
}

bool is_crypto_pair(const std::string &s) {
  auto d = s.find('-');
  if(d == std::string::npos || d == 0 || d + 1 >= s.size()) return false;
  std::string q = s.substr(d + 1);
  return q == "USD" || q == "USDC" || q == "USDT" || q == "EUR" || q == "GBP" || q == "BTC" || q == "ETH";
}

std::string config_json(const SourceConfig &c) {
  json j;
  j["name"] = c.name;
  j["title"] = c.title;
  j["kind"] = c.kind;
  j["enabled"] = c.enabled;
  j["caps"] = c.caps;
  j["assets"] = c.assets;
  j["base_url"] = c.base_url;
  j["key"] = c.key;
  j["docs"] = c.docs;
  j["limits"] = c.limits;
  j["terms"] = c.terms;
  j["min_interval_ms"] = c.polite.min_interval_ms;
  j["retries"] = c.polite.retries;
  j["backoff_ms"] = c.polite.backoff_ms;
  j["timeout_s"] = c.polite.timeout_s;
  j["user_agent"] = c.polite.user_agent;
  return j.dump(2) + "\n";
}

bool apply_config_json(const std::string &text, SourceConfig &c, std::string &error) {
  json j = json::parse(text, nullptr, false, true);
  if(j.is_discarded() || !j.is_object()) {
    error = "not a JSON object";
    return false;
  }
  try {
    for(auto it = j.begin(); it != j.end(); ++it) {
      const std::string &k = it.key();
      const json &v = it.value();
      if(k == "name") {
        if(v.get<std::string>() != c.name) {
          error = "name is " + v.get<std::string>() + ", the file is for " + c.name;
          return false;
        }
      } else if(k == "title") c.title = v.get<std::string>();
      else if(k == "kind") c.kind = v.get<std::string>();
      else if(k == "enabled") c.enabled = v.get<bool>();
      else if(k == "caps") c.caps = v.get<std::vector<std::string>>();
      else if(k == "assets") c.assets = v.get<std::vector<std::string>>();
      else if(k == "base_url") c.base_url = v.get<std::string>();
      else if(k == "key") c.key = v.get<std::string>();
      else if(k == "docs") c.docs = v.get<std::string>();
      else if(k == "limits") c.limits = v.get<std::string>();
      else if(k == "terms") c.terms = v.get<std::string>();
      else if(k == "min_interval_ms") c.polite.min_interval_ms = std::max(0, v.get<int>());
      else if(k == "retries") c.polite.retries = std::clamp(v.get<int>(), 0, 10);
      else if(k == "backoff_ms") c.polite.backoff_ms = std::max(0, v.get<int>());
      else if(k == "timeout_s") c.polite.timeout_s = std::clamp(v.get<int>(), 1, 600);
      else if(k == "user_agent") c.polite.user_agent = v.get<std::string>();
      else if(k.empty() || k[0] != '_') {   // "_comment" and the like are allowed
        error = "unknown setting " + k;
        return false;
      }
    }
  } catch(const std::exception &e) {
    error = e.what();
    return false;
  }
  return true;
}

namespace {
bool read_file(const std::string &path, std::string &out) {
  std::ifstream f(fs::u8path(path), std::ios::binary);
  if(!f) return false;
  std::stringstream ss;
  ss << f.rdbuf();
  out = ss.str();
  return true;
}
}  // namespace

Sources::Sources(std::string dir) : dir_(std::move(dir)) {}

void Sources::add(std::unique_ptr<Provider> p) { list_.push_back(std::move(p)); }

bool Sources::load(std::string &error) {
  list_ = builtin_providers();
  order_.clear();
  for(auto &p : list_) {
    std::string path = platform::path_join(dir_, p->config().name + ".json"), text;
    if(!read_file(path, text)) continue;
    std::string why;
    if(!apply_config_json(text, p->config(), why)) {
      error = path + ": " + why;
      return false;
    }
  }
  std::string path = platform::path_join(dir_, "order.json"), text;
  if(read_file(path, text)) {
    json j = json::parse(text, nullptr, false, true);
    if(j.is_discarded() || !j.is_object()) {
      error = path + ": not a JSON object";
      return false;
    }
    for(auto it = j.begin(); it != j.end(); ++it) {
      if(!it.value().is_array()) continue;
      std::vector<std::string> names;
      for(const auto &n : it.value())
        if(n.is_string()) names.push_back(n.get<std::string>());
      order_[it.key()] = names;
    }
  }
  return true;
}

Provider *Sources::find(const std::string &name) const {
  for(const auto &p : list_)
    if(p->config().name == name) return p.get();
  return nullptr;
}

std::vector<std::string> Sources::capabilities() const {
  static const std::vector<std::string> known = {"bars_daily", "bars_intraday", "symbols", "filings", "short_volume",
                                                 "rates", "series", "earnings", "market_products", "market_book",
                                                 "fear_greed", "stock_screener"};
  std::vector<std::string> out;
  for(const auto &c : known)
    for(const auto &p : list_)
      if(p->has(c)) {
        out.push_back(c);
        break;
      }
  return out;
}

std::vector<Provider *> Sources::order(const std::string &cap) const {
  std::vector<Provider *> out;
  std::set<std::string> seen;
  auto it = order_.find(cap);
  if(it != order_.end())
    for(const auto &n : it->second) {
      Provider *p = find(n);
      if(p && p->has(cap) && seen.insert(n).second) out.push_back(p);
    }
  for(const auto &p : list_)
    if(p->has(cap) && seen.insert(p->config().name).second) out.push_back(p.get());
  return out;
}

bool Sources::set_order(const std::string &cap, const std::vector<std::string> &names, std::string &error) {
  for(const auto &n : names) {
    Provider *p = find(n);
    if(!p) {
      error = "no source " + n;
      return false;
    }
    if(!p->has(cap)) {
      error = n + " has no " + cap;
      return false;
    }
  }
  if(!platform::make_private_dir(dir_, &error)) return false;
  std::string path = platform::path_join(dir_, "order.json"), text;
  json j = json::object();
  if(read_file(path, text)) {
    j = json::parse(text, nullptr, false, true);
    if(j.is_discarded() || !j.is_object()) j = json::object();
  }
  if(names.empty()) j.erase(cap);
  else j[cap] = names;
  std::string tmp = path + ".tmp";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary | std::ios::trunc);
    f << j.dump(2) << "\n";
    if(!f) {
      error = "cannot write " + tmp;
      return false;
    }
  }
  if(!platform::replace_file(tmp, path, &error)) return false;
  if(names.empty()) order_.erase(cap);
  else order_[cap] = names;
  return true;
}

void Sources::set_keys(const KeyReader &k) {
  for(auto &p : list_) p->set_keys(k);
}

// Router --------------------------------------------------------------------------------------------------------

namespace {
std::int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
std::string bar_cap(std::int64_t sec) { return sec >= 86400 ? "bars_daily" : "bars_intraday"; }
}  // namespace

Status Router::bars(const BarRequest &req0, std::vector<Bar> &out, FetchNote &note, const std::string &only,
                    bool refresh) {
  out.clear();
  BarRequest req = req0;
  const std::int64_t sec = interval_seconds(req.interval);
  if(!sec) return Status::bad("unknown interval " + req.interval + " (1m 5m 15m 1h 6h 1d)");
  if(req.to <= req.from) return Status::bad("an empty time range");
  const std::string cap = bar_cap(sec);
  // The cache: when it holds bars up to the last whole interval before `to`, nothing is fetched
  std::vector<Bar> cached;
  if(cache_ && cache_->is_open()) cached = cache_->get(req.symbol, sec, req.from, req.to);
  // The source "cache": the bar cache alone, nothing is asked (offline: the manual's examples, `review import-bars`)
  if(only == "cache") {
    if(cached.empty()) return Status::bad("no cached " + req.interval + " bars of " + req.symbol + " in that range");
    out = cached;
    note.source = "cache";
    note.cached = static_cast<int>(cached.size());
    return Status::good();
  }
  // A range that reaches the interval still open (today's day bar during the session) always asks again for its
  // end: a cached bar of an open interval is not final
  const bool open_end = req.to > now_s() - sec;
  const std::int64_t last_whole = std::min(req.to, now_s()) - sec;   // the last bar that can be complete
  if(!refresh && !open_end && !cached.empty() && cached.front().t <= req.from + sec * 4 &&
     cached.back().t >= last_whole - sec * 4 && only.empty()) {
    out = cached;
    note.source = "cache";
    note.cached = static_cast<int>(cached.size());
    return Status::good();
  }
  // Ask only for what the cache lacks at the end (the start of the range is filled when the cache has no bars)
  if(!refresh && !cached.empty() && cached.front().t <= req.from + sec * 4) req.from = cached.back().t;
  std::vector<Provider *> list;
  if(!only.empty()) {
    Provider *p = s_.find(only);
    if(!p) return Status::bad("no source " + only);
    list.push_back(p);
  } else {
    list = s_.order(cap);
  }
  for(Provider *p : list) {
    const SourceConfig &c = p->config();
    if(!c.enabled) {
      note.tried.push_back(c.name + ": turned off");
      continue;
    }
    if(!p->has(cap) || !p->handles(req.symbol)) {
      note.tried.push_back(c.name + ": not for " + req.symbol + " " + req.interval);
      continue;
    }
    std::vector<Bar> got;
    Status st = p->bars(http_, req, got);
    if(!st.ok) {
      note.tried.push_back(c.name + ": " + st.error);
      continue;
    }
    std::sort(got.begin(), got.end(), [](const Bar &a, const Bar &b) { return a.t < b.t; });
    got.erase(std::unique(got.begin(), got.end(), [](const Bar &a, const Bar &b) { return a.t == b.t; }), got.end());
    note.source = c.name;
    note.fetched = static_cast<int>(got.size());
    if(cache_ && cache_->is_open() && !got.empty()) {
      cache_->put(req.symbol, sec, got, c.name, now_s());
      out = cache_->get(req0.symbol, sec, req0.from, req0.to);
      note.cached = static_cast<int>(out.size()) - note.fetched;
      if(note.cached < 0) note.cached = 0;
    } else {
      // no cache: the source's bars, with the cached head when there was one
      std::map<std::int64_t, Bar> m;
      for(const Bar &b : cached) m[b.t] = b;
      for(const Bar &b : got) m[b.t] = b;
      for(auto &kv : m)
        if(kv.first >= req0.from && kv.first < req0.to) out.push_back(kv.second);
    }
    return Status::good();
  }
  if(!cached.empty() && only.empty()) {   // every source failed: the cache's bars, said so (not when one source was asked)
    out = cached;
    note.source = "cache (the sources failed)";
    note.cached = static_cast<int>(cached.size());
    return Status::good();
  }
  std::string why = "no source answered " + req.symbol + " " + req.interval;
  for(const auto &t : note.tried) why += "; " + t;
  return Status::bad(why);
}

Status Router::table(const std::string &cap, const std::map<std::string, std::string> &args, Table &out,
                     FetchNote &note, const std::string &only) {
  std::vector<Provider *> list;
  if(!only.empty()) {
    Provider *p = s_.find(only);
    if(!p) return Status::bad("no source " + only);
    list.push_back(p);
  } else {
    list = s_.order(cap);
  }
  for(Provider *p : list) {
    const SourceConfig &c = p->config();
    if(!c.enabled) {
      note.tried.push_back(c.name + ": turned off");
      continue;
    }
    if(!p->has(cap)) {
      note.tried.push_back(c.name + ": no " + cap);
      continue;
    }
    out = Table();
    Status st = p->table(http_, cap, args, out);
    if(!st.ok) {
      note.tried.push_back(c.name + ": " + st.error);
      continue;
    }
    note.source = c.name;
    note.fetched = static_cast<int>(out.rows.size());
    return Status::good();
  }
  std::string why = "no source answered " + cap;
  for(const auto &t : note.tried) why += "; " + t;
  return Status::bad(why);
}

}  // namespace data
}  // namespace ott
