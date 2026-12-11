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
// `ott manager` and `ott alerts` (manager_cmd.h; docs/manager.md).
// ----------------------------------------------------------- //
#include "manager_cmd.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <thread>

#include "channels.h"
#include "http.h"
#include "manager.h"
#include "platform.h"
#include "watchers.h"

namespace ott {
namespace cli {

namespace fs = std::filesystem;
using mgr::json;

namespace {

std::atomic<bool> g_stop{false};
extern "C" void on_stop_signal(int) { g_stop = true; }

int fail(const std::string &why) {
  std::cerr << "ott: " << why << "\n";
  return 1;
}

std::int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

void pause_ms(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

bool load_all(const mgr::Paths &p, mgr::ManagerConfig &cfg, mgr::AlertSettings &al, std::string &err) {
  cfg = mgr::default_config(platform::env("OTT_STANDALONE") == "1");
  if(!mgr::load_config(p.config(), cfg, &err)) return false;
  al = mgr::default_alert_settings();
  if(!mgr::load_alert_settings(p.alerts(), al, &err)) return false;
  mgr::WatchSettings w;
  return mgr::load_watch_settings(platform::path_join(p.dir, "watch.json"), w, &err);
}

std::string quote_arg(const std::string &s) {
  if(s.find_first_of(" \t\"'") == std::string::npos && !s.empty()) return s;
#ifdef _WIN32
  return "\"" + s + "\"";
#else
  std::string o = "'";
  for(char c : s) o += c == '\'' ? std::string("'\\''") : std::string(1, c);
  return o + "'";
#endif
}

std::string command_line(const std::vector<std::string> &v) {
  std::string o;
  for(const auto &x : v) o += (o.empty() ? "" : " ") + quote_arg(x);
  return o;
}

std::string self_or_ott() {
  std::string s = platform::self_path();
  return s.empty() ? std::string("ott") : s;
}

void print_status(const json &s, bool running) {
  if(!running) std::cout << "the manager is not running";
  else std::cout << "the manager is running (pid " << s.value("pid", 0L) << ", since " << s.value("started", "?") << " ET)";
  if(s.contains("updated")) std::cout << "; status of " << s.value("updated", "") << " ET";
  std::cout << "\n";
  if(s.contains("market") && s["market"].is_object()) {
    const json &m = s["market"];
    std::cout << "market: " << m.value("day", "") << " " << m.value("time", "") << " ET, " << m.value("session", "")
              << (m.value("trading_day", false) ? ", a trading day (close " + m.value("close", "") + ")" : ", not a trading day")
              << (m.value("holiday", "").empty() ? "" : " (" + m.value("holiday", "") + ")") << "\n";
  }
  if(s.contains("jobs") && s["jobs"].is_array()) {
    std::printf("%-14s %-8s %-38s %-19s %-19s %5s %5s %6s  %s\n", "job", "state", "schedule", "last ok", "next run", "runs",
                "fails", "events", "error");
    for(const auto &j : s["jobs"]) {
      std::string state = !j.value("enabled", true) ? "off" : j.value("paused", false) ? "paused" : j.value("running", false) ? "RUNNING" : "idle";
      std::string sched = j.value("schedule", "");
      if(sched.size() > 38) sched = sched.substr(0, 35) + "...";
      std::printf("%-14s %-8s %-38s %-19s %-19s %5d %5d %6d  %s\n", j.value("name", "").c_str(), state.c_str(), sched.c_str(),
                  j.value("last_ok", "").c_str(), j.value("next_run", "").c_str(), j.value("runs", 0), j.value("fails", 0),
                  j.value("events", 0), j.value("error", "").c_str());
    }
  }
  if(s.contains("channels") && s["channels"].is_object()) {
    std::cout << "channels:";
    for(auto it = s["channels"].begin(); it != s["channels"].end(); ++it)
      std::cout << "  " << it.key() << " " << (it.value().value("ready", false) ? "ready" : "OFF (" + it.value().value("why", "") + ")")
                << ", " << it.value().value("sent_today", 0) << " sent today";
    std::cout << "\n";
  }
  if(s.contains("open_alerts") && s["open_alerts"].is_array() && !s["open_alerts"].empty()) {
    std::cout << "open problems:";
    for(const auto &k : s["open_alerts"]) std::cout << " " << k.get<std::string>();
    std::cout << "\n";
  }
  if(s.contains("events_today")) std::cout << "events today: " << s.value("events_today", 0) << " (ott alerts list)\n";
}

std::string event_line(const json &j) {
  std::string t = j.value("time_et", "");
  if(t.size() >= 19) t = t.substr(11, 8);
  std::string o = t + "  " + j.value("priority", "normal");
  while(o.size() < 18) o += ' ';
  o += j.value("kind", "");
  while(o.size() < 32) o += ' ';
  o += j.value("title", "");
  if(!j.value("text", "").empty()) o += " -- " + j.value("text", "");
  if(!j.value("link", "").empty()) o += "  [" + j.value("link", "") + "]";
  std::string sent;
  if(j.contains("sent") && j["sent"].is_array())
    for(const auto &c : j["sent"]) sent += (sent.empty() ? "" : ",") + c.get<std::string>();
  if(!sent.empty()) o += "  -> " + sent;
  else if(!j.value("suppressed", "").empty()) o += "  (" + j.value("suppressed", "") + ")";
  if(j.contains("failed") && j["failed"].is_object())
    for(auto it = j["failed"].begin(); it != j["failed"].end(); ++it)
      o += "  " + it.key() + " failed: " + (it.value().is_string() ? it.value().get<std::string>() : it.value().dump());
  return o;
}

bool write_if_missing(const std::string &path, const std::string &text) {
  std::error_code ec;
  if(fs::exists(fs::u8path(path), ec)) {
    std::cout << "  " << path << " is there (left as it is)\n";
    return true;
  }
  std::string err;
  std::string tmp = path + ".tmp";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary);
    f << text;
    if(!f) return false;
  }
  if(!platform::replace_file(tmp, path, &err)) return false;
  std::cout << "  wrote " << path << "\n";
  return true;
}

int run_manager(const mgr::Paths &p, data::KeyReader keys, const std::vector<std::string> &key_flags) {
  std::string err;
  std::error_code ec;
  fs::create_directories(fs::u8path(p.dir), ec);
  fs::create_directories(fs::u8path(p.control()), ec);
  fs::create_directories(fs::u8path(p.logs), ec);
  fs::create_directories(fs::u8path(platform::path_join(p.dir, "events")), ec);
  fs::create_directories(fs::u8path(platform::path_join(p.dir, "jobs")), ec);
  platform::FileLock lock;
  if(!lock.acquire(p.lock(), false, &err)) return fail("a manager already runs on " + p.data + " (ott manager status)");
  mgr::ManagerConfig cfg;
  mgr::AlertSettings al;
  if(!load_all(p, cfg, al, err)) return fail(err);
  cfg.extra_args = key_flags;
  // old control files are from before this start: a stop sent to a dead manager must not stop this one
  for(const auto &de : fs::directory_iterator(fs::u8path(p.control()), ec)) fs::remove(de.path(), ec);
  data::TlsTransport net;
  data::Http http(net);
  mgr::Router router(al, p.alert_state());
  router.add_channel(std::unique_ptr<mgr::Channel>(new mgr::DesktopChannel()));
  router.add_channel(std::unique_ptr<mgr::Channel>(new mgr::PushoverChannel(http, keys)));
  router.add_channel(std::unique_ptr<mgr::Channel>(new mgr::NtfyChannel(http, al.ntfy_server, al.ntfy_topic)));
  router.add_channel(std::unique_ptr<mgr::Channel>(new mgr::SmtpChannel(false, al, keys)));
  router.add_channel(std::unique_ptr<mgr::Channel>(new mgr::SmtpChannel(true, al, keys)));
  json ch = router.channels_json();   // asks for the key database's password now (a terminal), not mid-run
  std::cout << "OTT manager on " << p.data << " (pid " << platform::process_id() << "); channels:";
  for(auto it = ch.begin(); it != ch.end(); ++it)
    std::cout << " " << it.key() << (it.value().value("ready", false) ? " ready" : " off (" + it.value().value("why", "") + ")") << ";";
  std::cout << "\n  status: ott manager status; events: ott alerts follow; stop: ott manager stop (or Ctrl-C)\n" << std::flush;
  std::signal(SIGINT, on_stop_signal);
  std::signal(SIGTERM, on_stop_signal);
  mgr::Manager m(p, cfg, router, self_or_ott());
  m.run(g_stop);
  std::cout << "OTT manager stopped\n" << std::flush;
  if(m.running_jobs() > 0) {
    // jobs still running end on their own time limits; this process leaves now without waiting for them
    lock.release();
    std::fflush(nullptr);
    std::_Exit(0);
  }
  return 0;
}

std::string service_text(const std::string &kind, const std::string &self, const std::string &data,
                         const std::vector<std::string> &key_flags) {
  std::vector<std::string> run = {self, "--data-dir", data, "manager", "run"};
  run.insert(run.end(), key_flags.begin(), key_flags.end());
  std::vector<std::string> ensure = {self, "--data-dir", data, "manager", "ensure"};
  ensure.insert(ensure.end(), key_flags.begin(), key_flags.end());
  if(kind == "systemd")
    return "# ~/.config/systemd/user/ott-manager.service (a user service: it runs in your desktop session, so desktop\n"
           "# notifications reach you). Install by hand:\n"
           "#   mkdir -p ~/.config/systemd/user && ott manager service systemd > ~/.config/systemd/user/ott-manager.service\n"
           "#   systemctl --user daemon-reload && systemctl --user enable --now ott-manager\n"
           "#   (to run it without a login too: loginctl enable-linger $USER)\n"
           "[Unit]\n"
           "Description=OTT process manager (Open Trading Tools: screener alerts, news, real-time events)\n"
           "After=network-online.target\n\n"
           "[Service]\n"
           "Type=simple\n"
           "ExecStart=" + command_line(run) + "\n"
           "Restart=on-failure\n"
           "RestartSec=30\n"
           "Nice=10\n\n"
           "[Install]\n"
           "WantedBy=default.target\n";
  if(kind == "cron") {
    std::string bus = platform::env("XDG_RUNTIME_DIR");
    return "# A crontab line (crontab -e): every 5 minutes, start the manager if it is not running.\n"
           "# Cron has no desktop session: the DBUS line lets notify-send reach your desktop.\n" +
           (bus.empty() ? std::string("# DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/<your uid>/bus\n")
                        : "DBUS_SESSION_BUS_ADDRESS=unix:path=" + bus + "/bus\n") +
           "*/5 * * * * " + command_line(ensure) + " >/dev/null 2>&1\n";
  }
  // windows: Task Scheduler, at logon and every 5 minutes (ensure starts it only when it is not running)
  std::string tr = "\\\"" + self + "\\\" --data-dir \\\"" + data + "\\\" manager ensure";
  for(const auto &f : key_flags) tr += " " + (f.find(' ') == std::string::npos ? f : "\\\"" + f + "\\\"");
  return "REM Task Scheduler (run in a Command Prompt as yourself, not as an administrator):\n"
         "schtasks /Create /F /TN \"OTT manager\" /SC ONLOGON /RL LIMITED /TR \"" + tr + "\"\n"
         "schtasks /Create /F /TN \"OTT manager ensure\" /SC MINUTE /MO 5 /RL LIMITED /TR \"" + tr + "\"\n"
         "REM remove: schtasks /Delete /F /TN \"OTT manager\" & schtasks /Delete /F /TN \"OTT manager ensure\"\n";
}

const char *kManagerExample =
    "{\n"
    "  \"max_parallel\": 2,\n"
    "  \"max_load\": 0,\n"
    "  \"jobs\": {\n"
    "    \"news\": {\"every_minutes\": 10, \"start\": \"05:00\", \"end\": \"23:00\"},\n"
    "    \"scan_sip\": {\"times\": [\"08:45\", \"09:45\", \"10:30\", \"12:00\", \"14:00\", \"15:30\"]},\n"
    "    \"crypto_movers\": {\"enabled\": true}\n"
    "  }\n"
    "}\n";

const char *kAlertsExample =
    "{\n"
    "  \"cooldown_minutes\": 60,\n"
    "  \"quiet\": {\"start\": \"22:00\", \"end\": \"07:00\"},\n"
    "  \"daily_cap\": 60,\n"
    "  \"muted\": [],\n"
    "  \"ntfy_server\": \"https://ntfy.sh\",\n"
    "  \"ntfy_topic\": \"\",\n"
    "  \"smtp\": {\"host\": \"\", \"port\": 587, \"security\": \"starttls\", \"from\": \"\", \"email_to\": [], \"text_to\": []},\n"
    "  \"rules\": [\n"
    "    {\"name\": \"desktop\", \"min_priority\": \"normal\", \"channels\": [\"desktop\"]},\n"
    "    {\"name\": \"phone\", \"min_priority\": \"high\", \"channels\": [\"pushover\", \"ntfy\", \"email\", \"text\"]}\n"
    "  ]\n"
    "}\n";

}  // namespace

int manager_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, const std::vector<std::string> &key_flags) {
  const std::string sub = a.pos.empty() ? "status" : a.pos[0];
  mgr::Paths p(data);
  std::string err;
  const bool running = mgr::manager_running(p);
  if(sub == "run") return run_manager(p, std::move(keys), key_flags);
  if(sub == "start" || sub == "ensure") {
    if(running) {
      std::cout << "the manager is already running on " << data << "\n";
      return 0;
    }
    mgr::ManagerConfig cfg;
    mgr::AlertSettings al;
    if(!load_all(p, cfg, al, err)) return fail(err);
    std::error_code ec;
    fs::create_directories(fs::u8path(p.logs), ec);
    const std::string self = platform::self_path();
    if(self.empty()) return fail("cannot find this program's own path to start it");
    std::vector<std::string> argv = {self, "--data-dir", data, "manager", "run"};
    argv.insert(argv.end(), key_flags.begin(), key_flags.end());
    long pid = 0;
    if(!platform::spawn_detached(argv, p.manager_log(), &pid, &err)) return fail("start: " + err);
    for(int i = 0; i < 50 && !mgr::manager_running(p); i++) pause_ms(100);
    if(!mgr::manager_running(p)) return fail("the manager did not start (see " + p.manager_log() + ")");
    std::cout << "started the manager on " << data << " (pid " << pid << "); log " << p.manager_log() << "\n";
    return 0;
  }
  if(sub == "stop") {
    if(!running) {
      std::cout << "the manager is not running\n";
      return 0;
    }
    if(!mgr::send_command(p, "stop", "", &err)) return fail(err);
    for(int i = 0; i < 150 && mgr::manager_running(p); i++) pause_ms(100);
    if(mgr::manager_running(p)) {
      const long pid = mgr::read_status(p).value("pid", 0L);
      if(!a.has("force") || pid <= 0) return fail("the manager has not stopped yet (ott manager stop --force ends it)");
      platform::terminate_process(pid);
      for(int i = 0; i < 50 && mgr::manager_running(p); i++) pause_ms(100);
      if(mgr::manager_running(p)) return fail("pid " + std::to_string(pid) + " still holds the manager lock");
    }
    std::cout << "stopped the manager\n";
    return 0;
  }
  if(sub == "status") {
    json s = mgr::read_status(p);
    if(a.has("json")) {
      s["running"] = running;
      std::cout << s.dump(2) << "\n";
      return 0;
    }
    if(!running && s.empty()) {
      std::cout << "the manager is not running and has never run on " << data << " (ott manager start)\n";
      return 3;
    }
    print_status(s, running);
    return running ? 0 : 3;
  }
  if(sub == "run-now" || sub == "pause" || sub == "resume") {
    if(a.pos.size() < 2) return fail("manager " + sub + " JOB (ott manager jobs lists them)");
    mgr::ManagerConfig cfg;
    mgr::AlertSettings al;
    if(!load_all(p, cfg, al, err)) return fail(err);
    bool known = false;
    for(const auto &j : cfg.jobs) known = known || j.name == a.pos[1];
    if(!known) return fail("no job " + a.pos[1] + " (ott manager jobs)");
    if(!running) return fail("the manager is not running (ott manager start)");
    if(!mgr::send_command(p, sub == "run-now" ? "run" : sub, a.pos[1], &err)) return fail(err);
    std::cout << sub << " " << a.pos[1] << ": sent\n";
    return 0;
  }
  if(sub == "reload" || sub == "test") {
    if(!running) return fail("the manager is not running (ott manager start)");
    if(sub == "reload") {
      mgr::ManagerConfig cfg;
      mgr::AlertSettings al;
      if(!load_all(p, cfg, al, err)) return fail(err + " (not reloaded)");
    }
    std::string pri = a.pos.size() > 1 ? a.pos[1] : "";
    if(!pri.empty() && pri != "low" && pri != "normal" && pri != "high" && pri != "urgent")
      return fail("manager test [low|normal|high|urgent]");
    if(!mgr::send_command(p, sub, pri, &err)) return fail(err);
    std::cout << sub << ": sent" << (sub == "test" ? " (ott alerts list shows where it went)" : "") << "\n";
    return 0;
  }
  if(sub == "jobs") {
    mgr::ManagerConfig cfg;
    mgr::AlertSettings al;
    if(!load_all(p, cfg, al, err)) return fail(err);
    std::printf("%-14s %-4s %-7s %-44s  %s\n", "job", "on", "market", "schedule", "command / what");
    for(const auto &j : cfg.jobs) {
      std::string sched;
      for(int t : j.times) sched += (sched.empty() ? "at " : " ") + mgr::hhmm_text(t);
      if(sched.empty()) sched = "every " + std::to_string(j.every_min) + " min";
      if(j.start_min > 0 || j.end_min < 24 * 60) sched += " " + mgr::hhmm_text(j.start_min) + "-" + mgr::hhmm_text(j.end_min);
      if(!j.sessions.empty()) {
        sched += " (";
        bool first = true;
        for(auto s : j.sessions) {
          sched += std::string(first ? "" : ",") + mgr::session_name(s);
          first = false;
        }
        sched += ")";
      }
      std::string cmd = "ott";
      for(const auto &x : j.args) cmd += " " + x;
      std::printf("%-14s %-4s %-7s %-44s  %s: %s\n", j.name.c_str(), j.enabled ? "yes" : "no", j.market.c_str(), sched.c_str(),
                  cmd.c_str(), j.what.c_str());
    }
    std::cout << "changes: " << p.config() << " (ott manager init writes an example; docs/manager.md)\n";
    return 0;
  }
  if(sub == "init") {
    std::error_code ec;
    fs::create_directories(fs::u8path(p.dir), ec);
    std::cout << "the manager's settings in " << p.dir << ":\n";
    bool ok = write_if_missing(p.config(), kManagerExample) && write_if_missing(p.alerts(), kAlertsExample) &&
              write_if_missing(platform::path_join(p.dir, "watch.json"), mgr::watch_settings_json(mgr::WatchSettings()).dump(2) + "\n");
    if(!ok) return fail("cannot write in " + p.dir);
    std::cout << "the watch list: " << platform::path_join(data, "watchlist.txt") << " (one symbol a line)\n"
              << "Pushover: ott keys set pushover --fields password,username (password = the app token, username = your user key)\n"
              << "ntfy: put your topic in alerts.json's ntfy_topic (anyone who knows a topic can read it: pick a long random one)\n"
              << "e-mail and text: alerts.json's smtp (host, port 587 starttls or 465 tls, from, email_to, text_to: the carrier's\n"
              << "  e-mail to SMS address), and the login: ott keys set smtp --fields username,password (an app password)\n";
    return 0;
  }
  if(sub == "service") {
    const std::string kind = a.pos.size() > 1 ? a.pos[1] : "";
    if(kind != "systemd" && kind != "cron" && kind != "windows") return fail("manager service systemd|cron|windows");
    std::cout << service_text(kind, self_or_ott(), data, key_flags);
    return 0;
  }
  return fail("manager start|stop [--force]|status [--json]|ensure|run|run-now JOB|pause JOB|resume JOB|reload|test [PRIORITY]|jobs|init|service systemd|cron|windows");
}

namespace {

// alerts.json changed by fn (its other keys kept as they are), checked by the manager's own reader, and swapped in
// whole; the running manager reads it again
int edit_alerts(const mgr::Paths &p, const std::function<std::string(json &)> &fn, const std::string &done) {
  json j = json::object();
  {
    std::ifstream f(fs::u8path(p.alerts()));
    if(f) j = json::parse(f, nullptr, false);
  }
  if(j.is_discarded() || !j.is_object()) return fail(p.alerts() + ": not a JSON object");
  const std::string why = fn(j);
  if(!why.empty()) return fail(why);
  std::string err;
  mgr::AlertSettings check = mgr::default_alert_settings();
  std::error_code ec;
  fs::create_directories(fs::u8path(p.dir), ec);
  const std::string tmp = p.alerts() + ".tmp";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary);
    f << j.dump(2) << "\n";
    if(!f) return fail("cannot write " + tmp);
  }
  if(!mgr::load_alert_settings(tmp, check, &err)) {
    fs::remove(fs::u8path(tmp), ec);
    return fail(err);
  }
  if(!platform::replace_file(tmp, p.alerts(), &err)) return fail(err);
  std::cout << done << " (" << p.alerts() << ")\n";
  if(mgr::manager_running(p)) mgr::send_command(p, "reload", "", &err);
  return 0;
}

// The channels a rule may name (the event log always gets every event)
const std::vector<std::string> kRuleChannels = {"desktop", "pushover", "ntfy", "email", "text"};

std::vector<std::string> csv_words(const std::string &s, bool upper) {
  std::vector<std::string> out;
  std::string w;
  auto flush = [&] {
    while(!w.empty() && w.back() == ' ') w.pop_back();
    if(!w.empty()) out.push_back(w);
    w.clear();
  };
  for(char c : s) {
    if(c == ',') flush();
    else if(!(c == ' ' && w.empty())) w += upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(c))) : c;
  }
  flush();
  return out;
}

// ott alerts rule set|rm|enable|disable NAME [...] (docs/manager.md)
int rule_command(const CmdArgs &a, const mgr::Paths &p) {
  const std::string usage =
      "alerts rule set NAME [--channels desktop,pushover,ntfy,email,text] [--min-priority low|normal|high|urgent] [--kinds K1,K2] "
      "[--symbols S1,S2] [--cooldown MINUTES|default] [--enabled yes|no] | rule rm NAME | rule enable NAME | rule disable NAME";
  if(a.pos.size() < 3 || a.pos[2].empty()) return fail(usage);
  const std::string verb = a.pos[1], name = a.pos[2];
  if(verb != "set" && verb != "rm" && verb != "enable" && verb != "disable") return fail(usage);
  if(verb == "set") {   // check the values before reading the file
    if(a.has("min-priority")) {
      const std::string pr = a.get("min-priority");
      if(pr != "low" && pr != "normal" && pr != "high" && pr != "urgent") return fail("--min-priority: low, normal, high or urgent");
    }
    if(a.has("channels"))
      for(const auto &c : csv_words(a.get("channels"), false))
        if(std::find(kRuleChannels.begin(), kRuleChannels.end(), c) == kRuleChannels.end())
          return fail("--channels: " + c + " is not a channel (desktop, pushover, ntfy, email, text)");
    if(a.has("cooldown") && a.get("cooldown") != "default") {
      const std::string c = a.get("cooldown");
      if(c.empty() || c.find_first_not_of("0123456789") != std::string::npos) return fail("--cooldown: minutes (0 or more) or default");
    }
    if(a.has("enabled") && a.get("enabled") != "yes" && a.get("enabled") != "no") return fail("--enabled: yes or no");
  }
  std::string done;
  return edit_alerts(
      p,
      [&](json &j) -> std::string {
        if(!j.contains("rules") || !j["rules"].is_array())   // the built-in rules, written out so they can change
          j["rules"] = mgr::alert_settings_json(mgr::default_alert_settings())["rules"];
        json &rules = j["rules"];
        std::size_t at = rules.size();
        for(std::size_t i = 0; i < rules.size(); i++)
          if(rules[i].is_object() && rules[i].value("name", "") == name) at = i;
        if(verb != "set" && at == rules.size()) return "no rule named " + name + " (ott alerts rules)";
        if(verb == "rm") {
          rules.erase(at);
          done = "removed the rule " + name;
          return "";
        }
        if(verb == "enable" || verb == "disable") {
          rules[at]["enabled"] = verb == "enable";
          done = verb + "d the rule " + name;
          return "";
        }
        const bool fresh = at == rules.size();
        if(fresh && csv_words(a.get("channels"), false).empty()) return "a new rule needs --channels (desktop, pushover, ntfy, email, text)";
        json r = fresh ? json{{"name", name}, {"enabled", true}, {"min_priority", "normal"}} : rules[at];
        if(a.has("channels")) r["channels"] = csv_words(a.get("channels"), false);
        if(a.has("min-priority")) r["min_priority"] = a.get("min-priority");
        if(a.has("kinds")) r["kinds"] = csv_words(a.get("kinds"), false);
        if(a.has("symbols")) r["symbols"] = csv_words(a.get("symbols"), true);
        if(a.has("enabled")) r["enabled"] = a.get("enabled") == "yes";
        if(a.has("cooldown")) {
          if(a.get("cooldown") == "default") r.erase("cooldown_minutes");
          else r["cooldown_minutes"] = std::atoi(a.get("cooldown").c_str());
        }
        if(fresh) rules.push_back(r);
        else rules[at] = r;
        done = (fresh ? "added the rule " : "changed the rule ") + name;
        return "";
      },
      done);
}

}  // namespace

int alerts_command(const CmdArgs &a, const std::string &data) {
  const std::string sub = a.pos.empty() ? "list" : a.pos[0];
  mgr::Paths p(data);
  std::string err;
  const std::string today = mgr::market_time(now_s()).day();
  if(sub == "list") {
    const std::string day = a.get("day", today);
    std::ifstream f(fs::u8path(p.events_day(day)));
    if(!f && a.has("json")) {
      std::cout << json({{"schema", "ott_events/1"}, {"day", day}, {"events", json::array()}}).dump(1) << "\n";
      return 0;
    }
    if(!f) {
      std::cout << "no events on " << day << "\n";
      return 0;
    }
    std::vector<json> rows;
    std::string line;
    while(std::getline(f, line)) {
      json j = json::parse(line, nullptr, false);
      if(j.is_discarded()) continue;
      const bool sent = j.contains("sent") && j["sent"].is_array() && !j["sent"].empty();
      if(!a.has("all") && !sent && mgr::priority_rank(j.value("priority", "normal")) < 1) continue;
      rows.push_back(j);
    }
    const std::size_t limit = static_cast<std::size_t>(std::max(1, std::atoi(a.get("limit", "200").c_str())));
    std::size_t from = rows.size() > limit ? rows.size() - limit : 0;
    if(a.has("json")) {   // the Alerts window
      json out = {{"schema", "ott_events/1"}, {"day", day}, {"events", json::array()}};
      for(std::size_t i = from; i < rows.size(); i++) out["events"].push_back(rows[i]);
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    for(std::size_t i = from; i < rows.size(); i++) std::cout << event_line(rows[i]) << "\n";
    std::cout << rows.size() << " event(s) on " << day << (a.has("all") ? "" : " (--all adds the low ones not sent)") << "\n";
    return 0;
  }
  if(sub == "follow") {
    std::signal(SIGINT, on_stop_signal);
    std::string day = today;
    std::streamoff at = 0;
    {
      std::ifstream f(fs::u8path(p.events_day(day)), std::ios::binary | std::ios::ate);
      if(f) at = f.tellg();
    }
    std::cout << "following " << p.events_day(day) << " (Ctrl-C ends)\n" << std::flush;
    const long limit_s = std::atol(a.get("seconds", "0").c_str());   // the tests: stop after this long
    const std::int64_t start = now_s();
    while(!g_stop && (limit_s <= 0 || now_s() - start < limit_s)) {
      const std::string d = mgr::market_time(now_s()).day();
      if(d != day) {
        day = d;
        at = 0;
      }
      std::ifstream f(fs::u8path(p.events_day(day)), std::ios::binary);
      if(f) {
        f.seekg(at);
        std::string line;
        while(std::getline(f, line)) {
          if(f.eof()) break;   // a line still being written
          at = f.tellg();
          json j = json::parse(line, nullptr, false);
          if(!j.is_discarded()) std::cout << event_line(j) << "\n" << std::flush;
        }
      }
      pause_ms(1000);
    }
    return 0;
  }
  if(sub == "rules") {
    mgr::AlertSettings al = mgr::default_alert_settings();
    if(!mgr::load_alert_settings(p.alerts(), al, &err)) return fail(err);
    json s = mgr::read_status(p);
    if(a.has("json")) {   // the Alerts window's Rules page
      json out = {{"schema", "ott_alert_rules/1"}, {"file", p.alerts()}, {"settings", mgr::alert_settings_json(al)},
                  {"channels", kRuleChannels}, {"status", s.contains("channels") ? s["channels"] : json::object()}};
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    std::cout << mgr::alert_settings_json(al).dump(2) << "\n";
    if(s.contains("channels")) {
      std::cout << "channels (from the running manager's status):";
      for(auto it = s["channels"].begin(); it != s["channels"].end(); ++it)
        std::cout << "  " << it.key() << " " << (it.value().value("ready", false) ? "ready" : "OFF (" + it.value().value("why", "") + ")");
      std::cout << "\n";
    }
    return 0;
  }
  if(sub == "mute" || sub == "unmute") {
    if(a.pos.size() < 2) return fail("alerts " + sub + " SYMBOL|KEY");
    const std::string what = a.pos[1];
    return edit_alerts(
        p,
        [&](json &j) -> std::string {
          json m = j.contains("muted") && j["muted"].is_array() ? j["muted"] : json::array();
          json out = json::array();
          for(const auto &x : m)
            if(!(x.is_string() && x.get<std::string>() == what)) out.push_back(x);
          if(sub == "mute") out.push_back(what);
          j["muted"] = out;
          return "";
        },
        (sub == "mute" ? "muted " : "unmuted ") + what);
  }
  if(sub == "rule") return rule_command(a, p);
  if(sub == "test") {
    if(!mgr::manager_running(p)) return fail("the manager is not running (ott manager start)");
    if(!mgr::send_command(p, "test", a.pos.size() > 1 ? a.pos[1] : "", &err)) return fail(err);
    std::cout << "test: sent (ott alerts list shows where it went)\n";
    return 0;
  }
  return fail("alerts list [--day D] [--all] [--limit N] | follow | rules [--json] | rule set|rm|enable|disable NAME | mute WHAT | unmute WHAT | test [PRIORITY]");
}

}  // namespace cli
}  // namespace ott
