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
// The alerts: events, rules, the router's de-duplication (alert_router.h).
// ----------------------------------------------------------- //
#include "alert_router.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

#include "platform.h"

namespace ott {
namespace mgr {

json Event::to_json() const {
  json j = json::object();
  if(time) j["time"] = time;
  if(!job.empty()) j["job"] = job;
  j["kind"] = kind;
  j["key"] = key;
  if(!symbol.empty()) j["symbol"] = symbol;
  j["priority"] = priority;
  j["title"] = title;
  if(!text.empty()) j["text"] = text;
  if(!link.empty()) j["link"] = link;
  j["state"] = state;
  if(cooldown_min >= 0) j["cooldown_minutes"] = cooldown_min;
  return j;
}

bool Event::from_json(const json &j, Event &e) {
  if(!j.is_object()) return false;
  auto s = [&](const char *k) { return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string(); };
  e = Event();
  if(j.contains("time") && j["time"].is_number_integer()) e.time = j["time"].get<std::int64_t>();
  e.job = s("job");
  e.kind = s("kind");
  e.key = s("key");
  e.symbol = s("symbol");
  e.priority = s("priority").empty() ? "normal" : s("priority");
  e.title = s("title");
  e.text = s("text");
  e.link = s("link");
  e.state = s("state").empty() ? "event" : s("state");
  if(j.contains("cooldown_minutes") && j["cooldown_minutes"].is_number_integer())
    e.cooldown_min = std::max(0, j["cooldown_minutes"].get<int>());
  if(e.state != "event" && e.state != "open" && e.state != "clear") return false;
  return !e.kind.empty() && !e.title.empty();
}

int priority_rank(const std::string &p) {
  if(p == "low") return 0;
  if(p == "high") return 2;
  if(p == "urgent") return 3;
  return 1;
}

std::string event_key(const Event &e) { return e.key.empty() ? e.kind + ":" + e.symbol + ":" + e.title : e.key; }

bool write_events(const std::string &path, const std::vector<Event> &events, std::string *error) {
  std::ofstream f(path, std::ios::binary | std::ios::app);
  if(!f) {
    if(error) *error = "cannot write " + path;
    return false;
  }
  for(const Event &e : events) f << e.to_json().dump() << "\n";
  return static_cast<bool>(f);
}

std::vector<Event> read_events(const std::string &path) {
  std::vector<Event> v;
  std::ifstream f(path);
  std::string line;
  while(std::getline(f, line)) {
    json j = json::parse(line, nullptr, false);
    Event e;
    if(!j.is_discarded() && Event::from_json(j, e)) v.push_back(e);
  }
  return v;
}

AlertSettings default_alert_settings() {
  AlertSettings s;
  Rule desk;
  desk.name = "desktop";
  desk.min_priority = "normal";
  desk.channels = {"desktop"};
  Rule phone;
  phone.name = "phone";
  phone.min_priority = "high";
  phone.channels = {"pushover", "ntfy", "email", "text"};
  s.rules = {desk, phone};
  return s;
}

bool load_alert_settings(const std::string &path, AlertSettings &s, std::string *error) {
  s = default_alert_settings();
  std::ifstream f(path);
  if(!f) return true;
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    if(error) *error = path + ": not JSON";
    return false;
  }
  try {
    s.cooldown_min = j.value("cooldown_minutes", s.cooldown_min);
    s.daily_cap = j.value("daily_cap", s.daily_cap);
    if(j.contains("quiet")) {
      if(j["quiet"].is_null()) {
        s.quiet_start = s.quiet_end = -1;
      } else {
        s.quiet_start = parse_hhmm(j["quiet"].value("start", hhmm_text(s.quiet_start)));
        s.quiet_end = parse_hhmm(j["quiet"].value("end", hhmm_text(s.quiet_end)));
      }
    }
    if(j.contains("muted"))
      for(const auto &m : j["muted"]) s.muted.insert(m.get<std::string>());
    s.ntfy_server = j.value("ntfy_server", s.ntfy_server);
    s.ntfy_topic = j.value("ntfy_topic", s.ntfy_topic);
    if(j.contains("smtp") && j["smtp"].is_object()) {
      const json &m = j["smtp"];
      s.smtp_host = m.value("host", s.smtp_host);
      s.smtp_port = m.value("port", s.smtp_port);
      s.smtp_security = m.value("security", s.smtp_security);
      s.email_from = m.value("from", s.email_from);
      if(m.contains("email_to"))
        for(const auto &x : m["email_to"]) s.email_to.push_back(x.get<std::string>());
      if(m.contains("text_to"))
        for(const auto &x : m["text_to"]) s.text_to.push_back(x.get<std::string>());
      if(s.smtp_security != "starttls" && s.smtp_security != "tls") {
        if(error) *error = path + ": smtp security is starttls or tls (never plain text)";
        return false;
      }
    }
    if(j.contains("rules")) {
      s.rules.clear();
      for(const auto &r : j["rules"]) {
        Rule x;
        x.name = r.value("name", "rule " + std::to_string(s.rules.size() + 1));
        x.enabled = r.value("enabled", true);
        if(r.contains("kinds"))
          for(const auto &k : r["kinds"]) x.kinds.insert(k.get<std::string>());
        if(r.contains("symbols"))
          for(const auto &k : r["symbols"]) x.symbols.insert(k.get<std::string>());
        x.min_priority = r.value("min_priority", x.min_priority);
        if(r.contains("channels"))
          for(const auto &k : r["channels"]) x.channels.push_back(k.get<std::string>());
        x.cooldown_min = r.value("cooldown_minutes", -1);
        s.rules.push_back(x);
      }
    }
  } catch(const std::exception &e) {
    if(error) *error = path + ": " + e.what();
    return false;
  }
  return true;
}

json alert_settings_json(const AlertSettings &s) {
  json j = json::object();
  j["cooldown_minutes"] = s.cooldown_min;
  j["daily_cap"] = s.daily_cap;
  j["quiet"] = s.quiet_start < 0 ? json(nullptr) : json{{"start", hhmm_text(s.quiet_start)}, {"end", hhmm_text(s.quiet_end)}};
  j["muted"] = s.muted;
  j["ntfy_server"] = s.ntfy_server;
  j["ntfy_topic"] = s.ntfy_topic;
  j["smtp"] = {{"host", s.smtp_host}, {"port", s.smtp_port}, {"security", s.smtp_security}, {"from", s.email_from},
               {"email_to", s.email_to}, {"text_to", s.text_to}};
  j["rules"] = json::array();
  for(const Rule &r : s.rules) {
    json x = {{"name", r.name}, {"enabled", r.enabled}, {"kinds", r.kinds}, {"symbols", r.symbols},
              {"min_priority", r.min_priority}, {"channels", r.channels}};
    if(r.cooldown_min >= 0) x["cooldown_minutes"] = r.cooldown_min;
    j["rules"].push_back(x);
  }
  return j;
}

Router::Router(AlertSettings s, std::string state_path) : s_(std::move(s)), state_path_(std::move(state_path)) { load(); }

void Router::add_channel(std::unique_ptr<Channel> c) { channels_.push_back(std::move(c)); }

void Router::load() {
  std::ifstream f(state_path_);
  if(!f) return;
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) return;
  day_ = j.value("day", "");
  if(j.contains("sent_today"))
    for(auto it = j["sent_today"].begin(); it != j["sent_today"].end(); ++it) sent_today_[it.key()] = it.value().get<int>();
  if(j.contains("keys"))
    for(auto it = j["keys"].begin(); it != j["keys"].end(); ++it) {
      KeyState k;
      k.open = it.value().value("open", false);
      k.last_sent = it.value().value("last_sent", static_cast<std::int64_t>(0));
      k.count = it.value().value("count", 0);
      keys_[it.key()] = k;
    }
}

bool Router::save(std::string *error) const {
  json j = json::object();
  j["day"] = day_;
  j["sent_today"] = sent_today_;
  j["keys"] = json::object();
  for(const auto &kv : keys_)
    j["keys"][kv.first] = {{"open", kv.second.open}, {"last_sent", kv.second.last_sent}, {"count", kv.second.count}};
  const std::string tmp = state_path_ + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f) {
      if(error) *error = "cannot write " + tmp;
      return false;
    }
    f << j.dump() << "\n";
  }
  return platform::replace_file(tmp, state_path_, error);
}

std::vector<std::string> Router::open_keys() const {
  std::vector<std::string> v;
  for(const auto &kv : keys_)
    if(kv.second.open) v.push_back(kv.first);
  return v;
}

json Router::channels_json() {
  json j = json::object();
  for(auto &c : channels_) {
    std::string why;
    bool ok = c->ready(why);
    j[c->name()] = {{"ready", ok}, {"why", why}, {"sent_today", sent_today_.count(c->name()) ? sent_today_[c->name()] : 0}};
  }
  return j;
}

Outcome Router::route(const Event &e, const MarketTime &mt) {
  Outcome o;
  if(mt.day() != day_) {   // a new Eastern day: the daily cap starts over; "event" keys of past days are forgotten
    day_ = mt.day();
    sent_today_.clear();
    for(auto it = keys_.begin(); it != keys_.end();) {
      if(!it->second.open && e.time - it->second.last_sent > 7 * 86400) it = keys_.erase(it);
      else ++it;
    }
  }
  const std::string key = event_key(e);
  KeyState &k = keys_[key];
  const bool urgent = priority_rank(e.priority) >= 3;
  // the de-duplication
  int cooldown = s_.cooldown_min;
  if(e.state == "open") {
    if(k.open) o.suppressed = "already open";
  } else if(e.state == "clear") {
    if(!k.open) o.suppressed = "not open";
    else o.recovered = true;
  }
  // the rules that match decide the channels (and the cooldown)
  std::set<std::string> want;
  for(const Rule &r : s_.rules) {
    if(!r.enabled) continue;
    if(!r.kinds.empty() && !r.kinds.count(e.kind)) continue;
    if(!r.symbols.empty() && !r.symbols.count(e.symbol)) continue;
    if(priority_rank(e.priority) < priority_rank(r.min_priority)) continue;
    for(const auto &c : r.channels) want.insert(c);
    if(r.cooldown_min >= 0) cooldown = r.cooldown_min;
  }
  if(e.cooldown_min >= 0) cooldown = e.cooldown_min;
  if(o.suppressed.empty() && e.state == "event" && k.last_sent && e.time - k.last_sent < static_cast<std::int64_t>(cooldown) * 60)
    o.suppressed = "cooldown";
  if(o.suppressed.empty() && !urgent && (s_.muted.count(e.symbol) || s_.muted.count(key))) o.suppressed = "muted";
  if(o.suppressed.empty() && !urgent && s_.quiet_start >= 0 && s_.quiet_start != s_.quiet_end) {
    bool quiet = s_.quiet_start < s_.quiet_end ? (mt.minute >= s_.quiet_start && mt.minute < s_.quiet_end)
                                                : (mt.minute >= s_.quiet_start || mt.minute < s_.quiet_end);
    if(quiet) o.suppressed = "quiet hours";
  }
  // the key's state moves even when nothing is sent (a quiet-hours open is still open)
  if(e.state == "open") k.open = true;
  if(e.state == "clear") k.open = false;
  if(!o.suppressed.empty()) return o;
  if(want.empty()) o.suppressed = "no rule";
  for(auto &c : channels_) {
    if(!want.count(c->name())) continue;
    std::string why;
    if(!c->ready(why)) continue;   // a channel not set up is skipped quietly (its status says why)
    int &n = sent_today_[c->name()];
    if(!urgent && s_.daily_cap > 0 && n >= s_.daily_cap) {
      o.failed[c->name()] = "daily cap";
      continue;
    }
    Event x = e;
    if(o.recovered) x.title = "recovered: " + x.title;
    std::string err;
    if(c->send(x, err)) {
      o.sent.push_back(c->name());
      n++;
    } else {
      o.failed[c->name()] = err;
    }
  }
  k.last_sent = e.time;
  k.count++;
  return o;
}

}  // namespace mgr
}  // namespace ott
