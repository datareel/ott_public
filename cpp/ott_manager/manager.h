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
// The process manager (`ott manager`; docs/manager.md, docs/PLAN.md section 5). One process per data folder runs
// every automated job on its schedule (the market clock for stocks, any hour for crypto), each job as its own `ott`
// child with a time limit, reads the events each job reports, sends them through the alert router, and watches its
// own jobs (a job that fails three times in a row, a job whose results went stale). It never places an order.
//
// Files (<data>/manager/):
//   manager.json      the jobs' schedules (changes over the built-in ones: docs/manager.md)
//   alerts.json       the alert rules, quiet hours, cooldowns, mutes, ntfy topic (alert_router.h)
//   status.json       what the Monitor window and `ott manager status` show (rewritten every few seconds)
//   alert_state.json  the de-duplication state
//   events/DAY.jsonl  every event with what was done with it (the event log; `ott alerts list`, `--follow`)
//   control/*.json    commands from `ott manager ...` and the Monitor window: stop, run, pause, resume, reload, test
//   jobs/<job>.events the job's events file while it runs
//   manager.lock      one manager a data folder
// Logs: <data>/logs/manager.log, <data>/logs/job_<job>.log.
// ----------------------------------------------------------- //
#ifndef OTT_MANAGER_MANAGER_H
#define OTT_MANAGER_MANAGER_H

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "alert_router.h"
#include "market_clock.h"

namespace ott {
namespace mgr {

struct JobConfig {
  std::string name, what;
  bool enabled = true;
  std::vector<std::string> args;     // the `ott` command line after "ott" (the manager adds --data-dir and --events)
  std::string market = "stocks";     // stocks: trading days and the sessions below; crypto or any: every day
  std::set<Session> sessions;        // stocks: the sessions it runs in (empty: any time of a trading day)
  int every_min = 0;                 // every N minutes inside the window
  std::vector<int> times;            // or at these Eastern minutes (each once a day)
  int start_min = 0, end_min = 24 * 60;
  int timeout_s = 600;
  int stale_min = 0;                 // no success for this long while it should run: a health alert (0: 3 x every_min)
};

struct JobState {
  bool running = false, paused = false;
  std::int64_t last_start = 0, last_end = 0, last_ok = 0, next_run = 0;
  int rc = 0, runs = 0, fails = 0, consecutive_fails = 0, events = 0;
  double duration = 0;
  std::string error;
  std::set<int> times_done;          // today's "times" already run
  std::string times_day;
  bool run_now = false;
};

struct ManagerConfig {
  std::vector<JobConfig> jobs;
  int max_parallel = 2;              // jobs at once
  double max_load = 0;               // no new job while the load average is above this (0: no limit)
  int status_every_s = 5;
  std::vector<std::string> extra_args;   // added to every job (the key database's unlock flags: paths only)
};

// The built-in jobs (docs/manager.md has the table); standalone: OTT_STANDALONE=1 (the data jobs run too)
ManagerConfig default_config(bool standalone);
// manager.json over the built-in jobs: {"max_parallel": 2, "jobs": {"news": {"enabled": false, "every_minutes": 15,
// "times": ["09:00"], "start": "06:00", "end": "20:00", "sessions": ["pre", "regular"], "args": [...],
// "timeout_seconds": 600}, "my_job": {... a new one needs "args"}}}
bool load_config(const std::string &path, ManagerConfig &c, std::string *error);

// When the job should run next at or after now (0: not today or disabled); due: it should start now
bool job_due(const JobConfig &j, JobState &s, std::int64_t now);
std::int64_t next_run(const JobConfig &j, const JobState &s, std::int64_t now);

// How a job is started: a child `ott` (the real one), or the tests' fake
struct RunResult {
  bool started = false, timed_out = false;
  int rc = -1;
  std::string out, err, error;
};
using RunFn = std::function<RunResult(const JobConfig &j, const std::vector<std::string> &argv, int timeout_s)>;

struct Paths {
  std::string data;                  // the data folder
  std::string dir;                   // <data>/manager
  std::string logs;                  // <data>/logs
  explicit Paths(const std::string &data_dir = "");
  std::string status() const;
  std::string control() const;
  std::string events_day(const std::string &day) const;
  std::string alert_state() const;
  std::string config() const;
  std::string alerts() const;
  std::string lock() const;
  std::string job_events(const std::string &job) const;
  std::string job_log(const std::string &job) const;
  std::string manager_log() const;
};

class Manager {
public:
  // self: the `ott` program the jobs run; run: how they are started (null: platform::run_program with the limit)
  Manager(Paths paths, ManagerConfig cfg, Router &router, std::string self, RunFn run = nullptr);
  ~Manager();
  // One pass: commands, finished jobs and their events, health, due jobs, the status file. threads: jobs run in
  // their own threads (false: inline, the tests)
  void tick(std::int64_t now, bool threads = true);
  // Until a stop command (or stop set): a tick a second
  void run(std::atomic<bool> &stop);
  bool stopping() const { return stopping_; }
  const std::map<std::string, JobState> &states() const { return state_; }
  const ManagerConfig &config() const { return cfg_; }
  // Route one event as if a job had reported it (the test command, and the health checks)
  Outcome raise(Event e, std::int64_t now);
  void write_status(std::int64_t now);
  void log(const std::string &line);
  void wait_jobs();
  int running_jobs() const;

private:
  Paths p_;
  ManagerConfig cfg_;
  Router &router_;
  std::string self_;
  RunFn run_;
  std::map<std::string, JobState> state_;
  std::mutex mu_;
  struct Done {
    std::string job;
    RunResult r;
    std::int64_t start = 0;
  };
  std::vector<Done> done_;
  std::map<std::string, std::thread> threads_;
  bool stopping_ = false, changed_ = false;
  std::int64_t started_ = 0, last_status_ = 0;
  std::vector<json> recent_;   // the last events, for the status file
  int events_today_ = 0;
  std::string today_;

  void commands(std::int64_t now);
  void finish(const Done &d, std::int64_t now);
  void health(std::int64_t now);
  void start_job(const JobConfig &j, std::int64_t now, bool threads);
  const JobConfig *job(const std::string &name) const;
  void append_log(const std::string &path, const std::string &text);
};

// A command for a running manager (the CLI and the Monitor window): stop, run JOB, pause JOB, resume JOB, reload,
// test. Written as <data>/manager/control/<time>_<n>.json; the manager reads and removes it within a second.
bool send_command(const Paths &p, const std::string &cmd, const std::string &job, std::string *error);
// The status file (an empty object when there is none)
json read_status(const Paths &p);
// True when a manager holds the data folder's lock
bool manager_running(const Paths &p);

}  // namespace mgr
}  // namespace ott

#endif  // OTT_MANAGER_MANAGER_H
