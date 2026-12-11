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
// The standalone data jobs (docs/PLAN.md section 11; docs/data_sources.md): on a node without OSA / OCA / OOA
// (OTT_STANDALONE=1) OTT fills its own data folder from the data sources. A shared node reads OSA / OCA / OOA's data
// instead (no feed paid for twice), so the jobs refuse to run there.
//
//   symbols        the listed symbols                  -> <data>/ref/symbols.tsv            weekdays from 07:00 ET
//   short_volume   FINRA's latest daily short volume   -> <data>/ref/short_volume/DATE.tsv  weekdays from 18:30 ET
//   rates          the Treasury yield curve, this year -> <data>/ref/rates/YEAR.tsv         weekdays from 18:00 ET
//   earnings       the next 14 days' earnings dates    -> <data>/ref/earnings.tsv           daily from 07:00 ET (keyed)
//   bars_daily     each watch list symbol's daily bars -> the bar cache (400 days the first time, then the tail)
//                                                                                           daily from 16:30 ET
//   bars_intraday  each watch list symbol's 5m bars    -> the bar cache (the last 2 days)   every 30 min
//
// The watch list: <data>/watchlist.txt, one symbol a line (stocks AAPL, crypto pairs BTC-USD; # comments).
// The schedule: a job of every_minutes >= 1440 runs once an Eastern day inside its window; a shorter one runs every
// every_minutes inside its window. <data>/jobs.json changes any job's schedule: {"bars_intraday": {"every_minutes": 15}}.
// The state (each job's last run, result, rows): <data>/jobs/state.json. One `ott jobs` at a time (jobs/jobs.lock).
// Every file is written to a temporary name and renamed over the old one, so a reader never sees half a file.
// ----------------------------------------------------------- //
#ifndef OTT_DATA_JOBS_H
#define OTT_DATA_JOBS_H

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "sources.h"

namespace ott {
namespace data {

class BarCache;

struct JobConfig {
  std::string name;
  std::string what;              // one line for `ott jobs list`
  bool enabled = true;
  int every_minutes = 1440;
  int start_min = 0;             // the window, minutes after Eastern midnight
  int end_min = 24 * 60;
  bool weekdays = false;         // Monday to Friday only
};

struct JobState {
  std::int64_t last_run = 0;     // UTC epoch seconds
  std::int64_t last_ok = 0;
  bool ok = false;
  int rows = 0;
  std::string note;
};

// True when OTT_STANDALONE=1 (this node has no OSA / OCA / OOA data to read)
bool standalone();

class Jobs {
public:
  Jobs(std::string data_dir, Sources &s, Http &http, BarCache *cache);
  // The built-in jobs, <data>/jobs.json's changes, <data>/jobs/state.json
  bool load(std::string &error);
  const std::vector<JobConfig> &list() const { return jobs_; }
  const JobState &state(const std::string &name) { return state_[name]; }
  bool due(const JobConfig &j, std::int64_t now) const;
  // Run one job now (whatever its schedule); saves the state
  JobState run(const std::string &name, std::int64_t now);
  // The watch list (stocks and crypto pairs)
  std::vector<std::string> watchlist() const;

private:
  bool save_state(std::string &error);
  bool write_table(const std::string &path, const Table &t, std::string &error);
  JobState run_job(const JobConfig &j, std::int64_t now);
  std::string dir_;
  Sources &s_;
  Http &http_;
  BarCache *cache_;
  std::vector<JobConfig> jobs_;
  std::map<std::string, JobState> state_;
};

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_JOBS_H
