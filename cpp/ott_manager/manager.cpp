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
// The process manager (manager.h).
// ----------------------------------------------------------- //
#include "manager.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "calendar.h"
#include "platform.h"

namespace fs = std::filesystem;

namespace ott {
namespace mgr {

namespace {

std::string iso(std::int64_t t) { return t ? ooa::eastern_iso(t * 1000000000LL) : std::string(); }

JobConfig J(const char *name, const char *what, std::vector<std::string> args, const char *market, int every, int timeout) {
  JobConfig j;
  j.name = name;
  j.what = what;
  j.args = std::move(args);
  j.market = market;
  j.every_min = every;
  j.timeout_s = timeout;
  return j;
}

bool in_window(const JobConfig &j, const MarketTime &mt) {
  if(j.market == "stocks") {
    if(!mt.trading_day) return false;
    if(!j.sessions.empty() && !j.sessions.count(mt.session)) return false;
  }
  return mt.minute >= j.start_min && mt.minute < j.end_min;
}

std::string last_line(const std::string &s) {
  std::string t = s;
  while(!t.empty() && (t.back() == '\n' || t.back() == '\r')) t.pop_back();
  auto nl = t.rfind('\n');
  t = nl == std::string::npos ? t : t.substr(nl + 1);
  return t.size() > 300 ? t.substr(0, 300) : t;
}

bool write_json_file(const std::string &path, const json &j, std::string *error) {
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f) {
      if(error) *error = "cannot write " + tmp;
      return false;
    }
    f << j.dump(1) << "\n";
  }
  return platform::replace_file(tmp, path, error);
}

}  // namespace

// ---- paths ----

Paths::Paths(const std::string &data_dir) : data(data_dir) {
  dir = platform::path_join(data, "manager");
  logs = platform::path_join(data, "logs");
}
std::string Paths::status() const { return platform::path_join(dir, "status.json"); }
std::string Paths::control() const { return platform::path_join(dir, "control"); }
std::string Paths::events_day(const std::string &day) const {
  return platform::path_join(platform::path_join(dir, "events"), day + ".jsonl");
}
std::string Paths::alert_state() const { return platform::path_join(dir, "alert_state.json"); }
std::string Paths::config() const { return platform::path_join(dir, "manager.json"); }
std::string Paths::alerts() const { return platform::path_join(dir, "alerts.json"); }
std::string Paths::lock() const { return platform::path_join(dir, "manager.lock"); }
std::string Paths::job_events(const std::string &job) const {
  return platform::path_join(platform::path_join(dir, "jobs"), job + ".events");
}
std::string Paths::job_log(const std::string &job) const { return platform::path_join(logs, "job_" + job + ".log"); }
std::string Paths::manager_log() const { return platform::path_join(logs, "manager.log"); }

// ---- the jobs ----

ManagerConfig default_config(bool standalone) {
  ManagerConfig c;
  JobConfig g = J("gainers", "the Nasdaq screen's big movers (10% and more, up or down)", {"watch", "gainers"}, "stocks", 5, 180);
  g.sessions = {Session::Pre, Session::Regular, Session::After};
  JobConfig cg = J("crypto_movers", "Coinbase's big 24-hour movers", {"watch", "gainers", "--crypto"}, "crypto", 15, 180);
  JobConfig pr = J("prices", "price alerts (ott alert), watch list moves and volume spikes", {"watch", "prices"}, "any", 2, 300);
  JobConfig nw = J("news", "headlines and SEC filings on the watch list and positions", {"watch", "news"}, "any", 10, 300);
  nw.start_min = 5 * 60;
  nw.end_min = 23 * 60;
  JobConfig po = J("positions", "the virtual positions: P/L moves, stops, option expiry and assignment risk, liquidation distance",
                   {"watch", "positions"}, "any", 5, 120);
  JobConfig ea = J("earnings", "earnings dates of watched and held stocks (the next 3 days)", {"watch", "earnings"}, "any", 0, 120);
  ea.times = {7 * 60 + 30};
  JobConfig wa = J("wash", "wash sale windows opening and closing (ott tax)", {"watch", "wash"}, "any", 0, 60);
  wa.times = {7 * 60};
  JobConfig sip = J("scan_sip", "OSA's SIP day trade scan (stocks in play, longs and shorts)", {"scan", "sip", "--top", "10"}, "stocks", 0, 1200);
  sip.times = {8 * 60 + 45, 9 * 60 + 45, 10 * 60 + 30, 12 * 60, 14 * 60, 15 * 60 + 30};
  JobConfig sw = J("scan_swing", "OSA's TAM swing plans", {"scan", "swing", "--top", "10"}, "stocks", 0, 2400);
  sw.times = {16 * 60 + 30};
  JobConfig cip = J("scan_cip", "OCA's CIP crypto day trade scan", {"scan", "cip", "--top", "10"}, "crypto", 60, 1200);
  JobConfig ha = J("halts", "Nasdaq's trade halts and resumptions (watched and held symbols high)", {"watch", "halts"}, "stocks", 2, 120);
  ha.sessions = {Session::Pre, Session::Regular, Session::After};
  JobConfig ow = J("options_watch", "the watch list's and holdings' option chains: IV jumps, unusual options flow", {"watch", "options"},
                   "stocks", 15, 600);
  ow.sessions = {Session::Regular};
  JobConfig dj = J("data_jobs", "the standalone data jobs (ott jobs due; OTT_STANDALONE=1 only)", {"jobs", "due"}, "any", 10, 1800);
  dj.enabled = standalone;
  // the real time feeds (ott feed run): off until turned on in manager.json ({"feed": {"enabled": true}}), since a
  // stock stream takes Alpaca's one market data connection for the key
  JobConfig fd = J("feed", "the real time feeds: the watch list's quotes into the quote store (Coinbase, Alpaca IEX)",
                   {"feed", "run", "--seconds", "290"}, "any", 5, 330);
  fd.enabled = false;
  c.jobs = {g, cg, pr, nw, po, ea, wa, sip, sw, cip, ha, ow, dj, fd};
  return c;
}

bool load_config(const std::string &path, ManagerConfig &c, std::string *error) {
  std::ifstream f(path);
  if(!f) return true;
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    if(error) *error = path + ": not JSON";
    return false;
  }
  try {
    c.max_parallel = std::max(1, j.value("max_parallel", c.max_parallel));
    c.max_load = j.value("max_load", c.max_load);
    if(j.contains("jobs"))
      for(auto it = j["jobs"].begin(); it != j["jobs"].end(); ++it) {
        const json &o = it.value();
        auto x = std::find_if(c.jobs.begin(), c.jobs.end(), [&](const JobConfig &k) { return k.name == it.key(); });
        if(x == c.jobs.end()) {
          if(!o.contains("args")) {
            if(error) *error = path + ": a new job (" + it.key() + ") needs \"args\"";
            return false;
          }
          JobConfig n;
          n.name = it.key();
          n.market = "any";
          c.jobs.push_back(n);
          x = c.jobs.end() - 1;
        }
        JobConfig &k = *x;
        k.enabled = o.value("enabled", k.enabled);
        k.what = o.value("what", k.what);
        if(o.contains("args")) k.args = o["args"].get<std::vector<std::string>>();
        k.market = o.value("market", k.market);
        if(o.contains("every_minutes")) {
          k.every_min = o["every_minutes"].get<int>();
          if(!o.contains("times")) k.times.clear();
        }
        if(o.contains("times")) {
          k.times.clear();
          for(const auto &t : o["times"]) {
            int m = parse_hhmm(t.get<std::string>());
            if(m < 0) {
              if(error) *error = path + ": " + k.name + ": bad time " + t.get<std::string>();
              return false;
            }
            k.times.push_back(m);
          }
          if(!o.contains("every_minutes")) k.every_min = 0;
        }
        if(o.contains("start")) k.start_min = parse_hhmm(o["start"].get<std::string>());
        if(o.contains("end")) k.end_min = parse_hhmm(o["end"].get<std::string>());
        if(k.start_min < 0 || k.end_min < 0) {
          if(error) *error = path + ": " + k.name + ": bad start or end (HH:MM)";
          return false;
        }
        if(o.contains("sessions")) {
          k.sessions.clear();
          for(const auto &s : o["sessions"]) {
            Session v;
            if(!parse_session(s.get<std::string>(), v)) {
              if(error) *error = path + ": " + k.name + ": bad session " + s.get<std::string>();
              return false;
            }
            k.sessions.insert(v);
          }
        }
        k.timeout_s = o.value("timeout_seconds", k.timeout_s);
        k.stale_min = o.value("stale_minutes", k.stale_min);
        if(k.market != "stocks" && k.market != "crypto" && k.market != "any") {
          if(error) *error = path + ": " + k.name + ": market is stocks, crypto or any";
          return false;
        }
        if(k.every_min <= 0 && k.times.empty()) {
          if(error) *error = path + ": " + k.name + ": needs every_minutes or times";
          return false;
        }
      }
  } catch(const std::exception &e) {
    if(error) *error = path + ": " + e.what();
    return false;
  }
  return true;
}

bool job_due(const JobConfig &j, JobState &s, std::int64_t now) {
  if(s.running) return false;
  if(s.run_now) return true;
  if(!j.enabled || s.paused) return false;
  const MarketTime mt = market_time(now);
  if(s.times_day != mt.day()) {
    s.times_day = mt.day();
    s.times_done.clear();
  }
  if(!in_window(j, mt)) return false;
  if(!j.times.empty()) {
    for(int t : j.times)   // a time not yet run today, at most an hour late (a manager started at 15:00 skips 08:45)
      if(t <= mt.minute && mt.minute - t < 60 && !s.times_done.count(t)) return true;
    return false;
  }
  if(j.every_min <= 0) return false;
  return !s.last_start || now - s.last_start >= static_cast<std::int64_t>(j.every_min) * 60;
}

std::int64_t next_run(const JobConfig &j, const JobState &s, std::int64_t now) {
  if(!j.enabled || s.paused) return 0;
  const MarketTime mt = market_time(now);
  if(!j.times.empty()) {
    for(int t : j.times)
      if(t > mt.minute || (t <= mt.minute && mt.minute - t < 60 && !s.times_done.count(t)))
        if(j.market != "stocks" || mt.trading_day) return eastern_utc(mt.y, mt.m, mt.d, std::max(t, mt.minute));
    return 0;
  }
  if(j.every_min <= 0) return 0;
  std::int64_t at = s.last_start ? s.last_start + static_cast<std::int64_t>(j.every_min) * 60 : now;
  return std::max(at, now);
}

// ---- the manager ----

Manager::Manager(Paths paths, ManagerConfig cfg, Router &router, std::string self, RunFn run)
    : p_(std::move(paths)), cfg_(std::move(cfg)), router_(router), self_(std::move(self)), run_(std::move(run)) {
  std::error_code ec;
  for(const std::string &d : {p_.dir, p_.logs, p_.control(), platform::path_join(p_.dir, "events"), platform::path_join(p_.dir, "jobs")})
    fs::create_directories(fs::u8path(d), ec);
  if(!run_)
    run_ = [](const JobConfig &, const std::vector<std::string> &argv, int timeout_s) {
      platform::ProgramResult r = platform::run_program(argv, "", timeout_s);
      RunResult x;
      x.started = r.started;
      x.timed_out = r.timed_out;
      x.rc = r.exit_code;
      x.out = std::move(r.out);
      x.err = std::move(r.err);
      x.error = r.error;
      return x;
    };
  for(const auto &j : cfg_.jobs) state_[j.name];
}

Manager::~Manager() { wait_jobs(); }

void Manager::wait_jobs() {
  for(auto &t : threads_)
    if(t.second.joinable()) t.second.join();
  threads_.clear();
}

int Manager::running_jobs() const {
  int n = 0;
  for(const auto &kv : state_) n += kv.second.running ? 1 : 0;
  return n;
}

const JobConfig *Manager::job(const std::string &name) const {
  for(const auto &j : cfg_.jobs)
    if(j.name == name) return &j;
  return nullptr;
}

void Manager::append_log(const std::string &path, const std::string &text) {
  std::error_code ec;
  if(fs::exists(fs::u8path(path), ec) && fs::file_size(fs::u8path(path), ec) > 2u * 1024u * 1024u) {
    std::string old = path + ".1";
    fs::remove(fs::u8path(old), ec);
    fs::rename(fs::u8path(path), fs::u8path(old), ec);
  }
  std::ofstream f(path, std::ios::binary | std::ios::app);
  f << text;
}

void Manager::log(const std::string &line) {
  const std::int64_t now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  append_log(p_.manager_log(), iso(now) + " " + line + "\n");
}

Outcome Manager::raise(Event e, std::int64_t now) {
  if(!e.time) e.time = now;
  const MarketTime mt = market_time(e.time);
  Outcome o = router_.route(e, mt);
  // a repeat of an open problem, or the all-clear of one never open: nothing to log (the watchers send them each run)
  if(o.suppressed == "already open" || o.suppressed == "not open") return o;
  json j = e.to_json();
  j["time_et"] = iso(e.time);
  j["key"] = event_key(e);
  j["sent"] = o.sent;
  if(!o.failed.empty()) j["failed"] = o.failed;
  if(!o.suppressed.empty()) j["suppressed"] = o.suppressed;
  if(o.recovered) j["recovered"] = true;
  std::ofstream f(p_.events_day(mt.day()), std::ios::binary | std::ios::app);
  f << j.dump() << "\n";
  if(today_ != mt.day()) {
    today_ = mt.day();
    events_today_ = 0;
  }
  events_today_++;
  recent_.push_back(j);
  if(recent_.size() > 50) recent_.erase(recent_.begin(), recent_.begin() + static_cast<long>(recent_.size() - 50));
  for(const auto &kv : o.failed) log("alert " + event_key(e) + ": " + kv.first + ": " + kv.second);
  return o;
}

void Manager::commands(std::int64_t now) {
  std::error_code ec;
  std::vector<fs::path> files;
  for(const auto &de : fs::directory_iterator(fs::u8path(p_.control()), ec))
    if(de.path().extension() == ".json") files.push_back(de.path());
  if(!files.empty()) changed_ = true;
  std::sort(files.begin(), files.end());
  for(const auto &f : files) {
    json j;
    {
      std::ifstream in(f);
      j = json::parse(in, nullptr, false);
    }
    fs::remove(f, ec);
    if(j.is_discarded() || !j.is_object()) continue;
    const std::string cmd = j.value("cmd", ""), name = j.value("job", "");
    log("command " + cmd + (name.empty() ? "" : " " + name));
    if(cmd == "stop") {
      stopping_ = true;
    } else if(cmd == "reload") {
      ManagerConfig c = default_config(platform::env("OTT_STANDALONE") == "1");
      std::string err;
      if(load_config(p_.config(), c, &err)) {
        c.extra_args = cfg_.extra_args;
        cfg_ = c;
        for(const auto &x : cfg_.jobs) state_[x.name];
      } else {
        log("reload: " + err);
      }
      AlertSettings s;
      if(load_alert_settings(p_.alerts(), s, &err)) router_.set_settings(s);
      else log("reload: " + err);
    } else if(cmd == "test") {
      Event e;
      e.kind = "test";
      e.key = "test:" + std::to_string(now);
      e.priority = name.empty() ? "high" : name;
      e.title = "test alert";
      e.text = "a test from ott manager test: every channel that is set up should show this";
      e.job = "manager";
      raise(e, now);
    } else if(state_.count(name)) {
      JobState &s = state_[name];
      if(cmd == "run") s.run_now = true;
      if(cmd == "pause") s.paused = true;
      if(cmd == "resume") s.paused = false;
    }
  }
}

void Manager::start_job(const JobConfig &j, std::int64_t now, bool threads) {
  JobState &s = state_[j.name];
  s.running = true;
  s.run_now = false;
  s.last_start = now;
  const MarketTime mt = market_time(now);
  for(int t : j.times)
    if(t <= mt.minute && mt.minute - t < 60) s.times_done.insert(t);
  const std::string ev = p_.job_events(j.name);
  std::error_code ec;
  fs::remove(fs::u8path(ev), ec);
  std::vector<std::string> argv = {self_, "--data-dir", p_.data};
  argv.insert(argv.end(), j.args.begin(), j.args.end());
  argv.insert(argv.end(), cfg_.extra_args.begin(), cfg_.extra_args.end());
  argv.push_back("--events");
  argv.push_back(ev);
  JobConfig copy = j;
  auto work = [this, copy, argv, now]() {
    RunResult r = run_(copy, argv, copy.timeout_s);
    std::lock_guard<std::mutex> g(mu_);
    done_.push_back({copy.name, std::move(r), now});
  };
  if(threads) threads_[j.name] = std::thread(work);
  else work();
}

void Manager::finish(const Done &d, std::int64_t now) {
  JobState &s = state_[d.job];
  s.running = false;
  s.last_end = now;
  s.duration = static_cast<double>(now - d.start);
  s.runs++;
  s.rc = d.r.rc;
  const bool ok = d.r.started && !d.r.timed_out && d.r.rc == 0;
  if(ok) {
    s.last_ok = now;
    s.error.clear();
    if(s.consecutive_fails >= 3) {
      Event e;
      e.kind = "health";
      e.key = "fail:" + d.job;
      e.title = "job " + d.job + " failing";
      e.priority = "high";
      e.state = "clear";
      e.job = "manager";
      raise(e, now);
    }
    s.consecutive_fails = 0;
  } else {
    s.fails++;
    s.consecutive_fails++;
    s.error = !d.r.started ? d.r.error : d.r.timed_out ? "timed out" : "exit " + std::to_string(d.r.rc) + ": " + last_line(d.r.err);
    if(s.consecutive_fails == 3) {
      Event e;
      e.kind = "health";
      e.key = "fail:" + d.job;
      e.title = "job " + d.job + " failing";
      e.text = "3 runs in a row failed: " + s.error;
      e.priority = "high";
      e.state = "open";
      e.job = "manager";
      raise(e, now);
    }
  }
  // the job's log: the run's head line, then its output (the last 20 KB)
  std::string out = d.r.out + d.r.err;
  if(out.size() > 20000) out = "...\n" + out.substr(out.size() - 20000);
  append_log(p_.job_log(d.job), "=== " + iso(d.start) + " ET  " + (ok ? "ok" : "FAILED " + s.error) + "  " +
                                    std::to_string(static_cast<long long>(s.duration)) + " s\n" + out +
                                    (out.empty() || out.back() == '\n' ? "" : "\n"));
  // its events
  std::vector<Event> evs = read_events(p_.job_events(d.job));
  s.events = static_cast<int>(evs.size());
  for(Event &e : evs) {
    e.job = d.job;
    raise(e, now);
  }
  std::error_code ec;
  fs::remove(fs::u8path(p_.job_events(d.job)), ec);
}

void Manager::health(std::int64_t now) {
  const MarketTime mt = market_time(now);
  for(const auto &j : cfg_.jobs) {
    JobState &s = state_[j.name];
    int stale = j.stale_min > 0 ? j.stale_min : (j.every_min > 0 ? 3 * j.every_min + 5 : 0);
    if(!stale || !j.enabled || s.paused) continue;
    const std::int64_t base = s.last_ok ? s.last_ok : started_;
    const bool late = in_window(j, mt) && now - base > static_cast<std::int64_t>(stale) * 60;
    const std::string key = "stale:" + j.name;
    const auto open = router_.open_keys();
    const bool is_open = std::find(open.begin(), open.end(), key) != open.end();
    if(late && !is_open) {
      Event e;
      e.kind = "health";
      e.key = key;
      e.title = "job " + j.name + " stale";
      e.text = "no good run since " + (s.last_ok ? iso(s.last_ok) + " ET" : std::string("the manager started")) +
               (s.error.empty() ? "" : "; last error: " + s.error);
      e.priority = "high";
      e.state = "open";
      e.job = "manager";
      raise(e, now);
    } else if(is_open && s.last_ok && now - s.last_ok <= static_cast<std::int64_t>(stale) * 60) {
      Event e;
      e.kind = "health";
      e.key = key;
      e.title = "job " + j.name + " stale";
      e.state = "clear";
      e.priority = "high";
      e.job = "manager";
      raise(e, now);
    }
  }
}

void Manager::tick(std::int64_t now, bool threads) {
  if(!started_) {
    started_ = now;
    log("manager started (pid " + std::to_string(platform::process_id()) + ")");
  }
  commands(now);
  std::vector<Done> done;
  {
    std::lock_guard<std::mutex> g(mu_);
    done.swap(done_);
  }
  if(!done.empty()) changed_ = true;
  for(const Done &d : done) {
    auto t = threads_.find(d.job);   // the job's thread has handed its result over: it ends now
    if(t != threads_.end()) {
      if(t->second.joinable()) t->second.join();
      threads_.erase(t);
    }
    finish(d, now);
  }
  if(!stopping_) {
    health(now);
    int running = 0;
    for(const auto &kv : state_) running += kv.second.running ? 1 : 0;
    const double load = cfg_.max_load > 0 ? platform::load_average() : -1;
    for(const auto &j : cfg_.jobs) {
      if(running >= cfg_.max_parallel) break;
      JobState &s = state_[j.name];
      if(!job_due(j, s, now)) continue;
      if(load > cfg_.max_load) {
        s.error = "waiting: the load average " + std::to_string(load).substr(0, 5) + " is over max_load";
        continue;
      }
      start_job(j, now, threads);
      changed_ = true;
      running++;
      if(!threads) {   // inline: finish at once
        std::vector<Done> d2;
        {
          std::lock_guard<std::mutex> g(mu_);
          d2.swap(done_);
        }
        for(const Done &d : d2) finish(d, now);
        running--;
      }
    }
  }
  for(const auto &j : cfg_.jobs) state_[j.name].next_run = next_run(j, state_[j.name], now);
  // the status file: every few seconds, and at once when a job started or ended or a command came (the window)
  if(now - last_status_ >= cfg_.status_every_s || changed_ || stopping_ || !threads) {
    write_status(now);
    changed_ = false;
  }
  std::string err;
  router_.save(&err);
}

void Manager::write_status(std::int64_t now) {
  last_status_ = now;
  const MarketTime mt = market_time(now);
  json j = json::object();
  j["pid"] = platform::process_id();
  j["started"] = iso(started_);
  j["updated"] = iso(now);
  j["updated_utc"] = now;
  j["stopping"] = stopping_;
  j["data"] = p_.data;
  j["market"] = {{"day", mt.day()}, {"time", mt.hhmm()}, {"session", session_name(mt.session)}, {"trading_day", mt.trading_day},
                 {"close", hhmm_text(mt.close_minute)}, {"holiday", mt.holiday}};
  j["load"] = platform::load_average();
  j["max_parallel"] = cfg_.max_parallel;
  j["jobs"] = json::array();
  for(const auto &c : cfg_.jobs) {
    const JobState &s = state_[c.name];
    std::string sched;
    if(!c.times.empty())
      for(int t : c.times) sched += (sched.empty() ? "at " : " ") + hhmm_text(t);
    else sched = "every " + std::to_string(c.every_min) + " min";
    if(c.market == "stocks") sched += ", trading days";
    j["jobs"].push_back({{"name", c.name}, {"what", c.what}, {"enabled", c.enabled}, {"paused", s.paused}, {"running", s.running},
                         {"schedule", sched}, {"last_start", iso(s.last_start)}, {"last_end", iso(s.last_end)},
                         {"last_ok", iso(s.last_ok)}, {"next_run", iso(s.next_run)}, {"duration", s.duration}, {"rc", s.rc},
                         {"runs", s.runs}, {"fails", s.fails}, {"consecutive_fails", s.consecutive_fails},
                         {"events", s.events}, {"error", s.error}});
  }
  j["channels"] = router_.channels_json();
  j["open_alerts"] = router_.open_keys();
  j["events_today"] = today_ == mt.day() ? events_today_ : 0;
  j["recent"] = recent_;
  std::string err;
  write_json_file(p_.status(), j, &err);
}

void Manager::run(std::atomic<bool> &stop) {
  while(true) {
    const std::int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    tick(now, true);
    if(stopping_ || stop) break;
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
  stopping_ = true;
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  write_status(now);
  log("manager stopped");
  // jobs still running finish on their own (each has its time limit); this process does not wait for them
  for(auto &t : threads_)
    if(t.second.joinable()) t.second.detach();
  threads_.clear();
}

// ---- for the CLI and the Monitor window ----

bool send_command(const Paths &p, const std::string &cmd, const std::string &job, std::string *error) {
  std::error_code ec;
  fs::create_directories(fs::u8path(p.control()), ec);
  static int n = 0;
  const std::int64_t ns = platform::wall_clock_ns();
  const std::string name = std::to_string(ns) + "_" + std::to_string(platform::process_id()) + "_" + std::to_string(n++) + ".json";
  json j = {{"cmd", cmd}};
  if(!job.empty()) j["job"] = job;
  return write_json_file(platform::path_join(p.control(), name), j, error);
}

json read_status(const Paths &p) {
  std::ifstream f(p.status());
  if(!f) return json::object();
  json j = json::parse(f, nullptr, false);
  return j.is_discarded() ? json::object() : j;
}

bool manager_running(const Paths &p) {
  std::error_code ec;
  if(!fs::exists(fs::u8path(p.lock()), ec)) return false;
  platform::FileLock l;
  std::string err;
  if(l.acquire(p.lock(), false, &err)) {
    l.release();
    return false;
  }
  return true;
}

}  // namespace mgr
}  // namespace ott
