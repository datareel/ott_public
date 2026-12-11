// ----------------------------------------------------------- //
// C++ Header File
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
// The process manager's alerts (docs/manager.md; docs/PLAN.md section 5): the events the jobs report, the rules
// that send them, the de-duplication (one alert per key: open, event, clear), quiet hours, cooldowns, a daily cap,
// mutes, and the channels: the event log (always), the desktop, Pushover, ntfy.
//
// An event is one JSON line (a job writes them to the file its --events option names):
//   {"kind": "scan_hit", "key": "sip:NVDA:long:2026-12-08", "symbol": "NVDA", "priority": "normal",
//    "title": "NVDA day trade (SIP)", "text": "buy 182.10-183.00, stop 179.40, targets 186 / 189",
//    "link": "ott plan NVDA", "state": "event", "cooldown_minutes": 1440}
// state: "event" (sent once per cooldown), "open" (sent once until a "clear" of the same key: a problem),
// "clear" (sent only when that key was open: "recovered").
// priority: low, normal, high, urgent (urgent passes the quiet hours, the mutes and the daily cap).
// ----------------------------------------------------------- //
#ifndef OTT_MANAGER_ALERT_ROUTER_H
#define OTT_MANAGER_ALERT_ROUTER_H

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "market_clock.h"
#include "nlohmann/json.hpp"

namespace ott {
namespace mgr {

using json = nlohmann::json;

struct Event {
  std::int64_t time = 0;       // UTC epoch seconds (the manager sets it)
  std::string job;             // the job that reported it
  std::string kind;            // scan_hit, gainer, price, move, volume, news, filing, position, expiry, earnings, wash, health, test
  std::string key;             // the de-duplication key (empty: kind:symbol:title)
  std::string symbol;
  std::string priority = "normal";
  std::string title, text, link;
  std::string state = "event";
  int cooldown_min = -1;       // an "event" key's own cooldown (a scan hit: once a day); -1: the rules' cooldown
  json to_json() const;
  static bool from_json(const json &j, Event &e);
};
int priority_rank(const std::string &p);   // low 0, normal 1, high 2, urgent 3 (unknown: 1)

// Append events as JSON lines (a job's --events file); false when the file cannot be written
bool write_events(const std::string &path, const std::vector<Event> &events, std::string *error);
// Read a job's events file (bad lines skipped)
std::vector<Event> read_events(const std::string &path);

struct Rule {
  std::string name;
  bool enabled = true;
  std::set<std::string> kinds;       // empty: every kind
  std::set<std::string> symbols;     // empty: every symbol
  std::string min_priority = "low";
  std::vector<std::string> channels; // desktop, pushover, ntfy (the log always gets every event)
  int cooldown_min = -1;             // -1: the settings' cooldown
};

struct AlertSettings {
  std::vector<Rule> rules;
  int cooldown_min = 60;             // an "event" key again only after this
  int quiet_start = 22 * 60, quiet_end = 7 * 60;   // Eastern; desktop and pushes held back (urgent passes); -1: none
  int daily_cap = 60;                // sends a channel a day (the log is never capped)
  std::set<std::string> muted;       // symbols or keys: logged only
  std::string ntfy_server = "https://ntfy.sh";
  std::string ntfy_topic;            // empty: ntfy off
  // E-mail and text (SMTP over TLS); the login and password only from the key database's smtp record
  std::string smtp_host;             // empty: e-mail and text off
  int smtp_port = 587;
  std::string smtp_security = "starttls";   // starttls (587) or tls (465): never plain text
  std::string email_from;
  std::vector<std::string> email_to, text_to;   // text: the carrier's e-mail to SMS addresses (5551234567@vtext.com)
};
// The built-in rules: everything at normal and above to the desktop, high and above to the phone (Pushover, ntfy,
// text) and e-mail; a channel that is not set up is skipped
AlertSettings default_alert_settings();
// <data>/manager/alerts.json (missing: the defaults); its keys as in docs/manager.md
bool load_alert_settings(const std::string &path, AlertSettings &s, std::string *error);
json alert_settings_json(const AlertSettings &s);

class Channel {
public:
  virtual ~Channel() = default;
  virtual std::string name() const = 0;
  // Ready to send (a key or topic set, the program there); why: what is missing
  virtual bool ready(std::string &why) = 0;
  virtual bool send(const Event &e, std::string &error) = 0;
};

// What happened to one event
struct Outcome {
  std::vector<std::string> sent;              // channel names
  std::map<std::string, std::string> failed;  // channel -> error
  std::string suppressed;                     // why nothing was sent ("" when the de-dup let it through)
  bool recovered = false;                     // a clear of an open key
};

class Router {
public:
  // state_path: the de-dup state (<data>/manager/alert_state.json), kept across restarts
  Router(AlertSettings s, std::string state_path);
  void add_channel(std::unique_ptr<Channel> c);
  void set_settings(AlertSettings s) { s_ = std::move(s); }
  const AlertSettings &settings() const { return s_; }
  Outcome route(const Event &e, const MarketTime &mt);
  // Each channel: ready or why not, and sends today
  json channels_json();
  std::vector<std::string> open_keys() const;
  bool save(std::string *error) const;

private:
  struct KeyState {
    bool open = false;
    std::int64_t last_sent = 0;
    int count = 0;
  };
  AlertSettings s_;
  std::string state_path_;
  std::vector<std::unique_ptr<Channel>> channels_;
  std::map<std::string, KeyState> keys_;
  std::string day_;
  std::map<std::string, int> sent_today_;
  void load();
};

// The event's key (its own, or kind:symbol:title)
std::string event_key(const Event &e);

}  // namespace mgr
}  // namespace ott

#endif  // OTT_MANAGER_ALERT_ROUTER_H
