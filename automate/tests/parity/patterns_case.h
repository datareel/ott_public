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
// The pattern detectors' parity case: made-up 1 minute bars of one day (4:00-20:00 ET) for five stocks shaped to set
// the setups off (a gap and go, an opening range break with a flag, a VWAP loss and reclaim, a fade from the high,
// a quiet drifter), made-up daily bars (300 days: a double bottom, a breakout, a slide) and a made-up patterns folder
// (edge_patterns.json, edges.json, book_refs.json) written in a temp folder the run makes and removes.
// patterns_case_run() runs osa_prod's patterns.h the way its trader and tool do: pattern_checks on 1m / 5m / 15m
// (every detection of the day, then the last 3 bars at three moments), with the folder and without, general rules
// on and off; candle_checks on the session; detect_frame on the daily bars. The edge files name patterns the first
// pass found, so the EDGE / NEUTRAL / UNTESTED verdicts all show. One line a result, nlohmann's dump.
// set_root / set_general: how the build under test takes the folder and the general rules switch (osa_prod: the
// environment; OTT: patterns_root_ref() / general_rules_ref()).
// Compiled twice: against osa_prod cpp/osa_trader (patterns_gen.cpp -> fixtures/patterns.tsv) and against OTT's
// copy (test_scans).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_PATTERNS_CASE_H
#define OTT_PARITY_PATTERNS_CASE_H

#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "patterns.h"

namespace parity {

struct PtLcg {
  std::uint64_t s;
  double next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)((s >> 11) & ((1ULL << 53) - 1)) / (double)(1ULL << 53);
  }
};

inline std::string pt_hhmm(const std::string &day, int m) {
  char b[32];
  std::snprintf(b, sizeof b, "%sT%02d:%02d:00", day.c_str(), m / 60, m % 60);
  return b;
}

// One day of 1 minute bars, shaped by a path of (minute, target price) knots with noise
inline otr::Frame pt_intraday(const std::string &day, double p0, const std::vector<std::pair<int, double>> &knots, double noise,
                              double vol, std::uint64_t seed) {
  otr::Frame f;
  PtLcg g{seed};
  double p = p0;
  std::size_t k = 0;
  for(int m = 240; m < 1200; m++) {
    while(k + 1 < knots.size() && knots[k + 1].first <= m) k++;
    double target = knots[k].second;
    if(k + 1 < knots.size()) {
      double a = knots[k].first, b = knots[k + 1].first;
      target = knots[k].second + (knots[k + 1].second - knots[k].second) * (m - a) / (b - a);
    }
    double o = p;
    p = p + (target - p) * 0.35 + p * noise * (g.next() * 2 - 1);
    double c = p;
    double h = std::max(o, c) * (1 + noise * g.next()), l = std::min(o, c) * (1 - noise * g.next());
    double v = (m >= 570 && m < 960 ? vol : vol * 0.15) * (0.4 + g.next()) * (m < 600 && m >= 570 ? 3 : 1);
    if(m % 97 == 13 && m < 570) continue;   // a few missing premarket minutes
    f.push(pt_hhmm(day, m), o, h, l, c, v);
  }
  return f;
}

inline std::vector<std::pair<std::string, otr::Frame>> pt_days() {
  const std::string d = "2026-12-08";
  return {
      {"GAPP", pt_intraday(d, 10.0, {{240, 10.6}, {500, 11.0}, {570, 11.2}, {600, 12.4}, {660, 12.0}, {720, 12.9}, {900, 13.1}, {1199, 12.8}}, 0.002, 4e4, 21)},
      {"ORBF", pt_intraday(d, 40.0, {{240, 40.0}, {570, 40.2}, {585, 40.9}, {600, 40.5}, {640, 40.6}, {660, 41.8}, {800, 41.5}, {960, 42.4}, {1199, 42.3}}, 0.0012, 2e4, 22)},
      {"VWRC", pt_intraday(d, 25.0, {{240, 25.0}, {570, 25.3}, {620, 24.4}, {700, 24.2}, {760, 25.4}, {900, 25.9}, {1199, 25.8}}, 0.0015, 3e4, 23)},
      {"FADE", pt_intraday(d, 6.0, {{240, 6.4}, {570, 6.9}, {610, 7.6}, {700, 6.8}, {840, 6.1}, {960, 5.9}, {1199, 5.95}}, 0.004, 9e4, 24)},
      {"DRFT", pt_intraday(d, 120.0, {{240, 120.0}, {1199, 120.6}}, 0.0006, 1e4, 25)}};
}

// 300 daily bars (dates as midnight), shaped the same way
inline otr::patterns::Bars pt_daily(double p0, const std::vector<std::pair<int, double>> &knots, double noise, std::uint64_t seed) {
  otr::patterns::Bars b;
  PtLcg g{seed};
  double p = p0;
  std::size_t k = 0;
  long long day0 = (long long)std::floor(otr::iso_secs("2025-10-01T00:00:00") / 86400.0);
  int n = 0;
  for(long long dd = day0; n < 300; dd++) {
    int wd = (int)(((dd + 3) % 7 + 7) % 7);
    if(wd >= 5) continue;
    while(k + 1 < knots.size() && knots[k + 1].first <= n) k++;
    double target = knots[k].second;
    if(k + 1 < knots.size()) {
      double a = knots[k].first, c = knots[k + 1].first;
      target = knots[k].second + (knots[k + 1].second - knots[k].second) * (n - a) / (c - a);
    }
    double o = p;
    p = p + (target - p) * 0.3 + p * noise * (g.next() * 2 - 1);
    b.t.push_back(dd * 86400.0);
    b.o.push_back(o);
    b.c.push_back(p);
    b.h.push_back(std::max(o, p) * (1 + noise * g.next()));
    b.l.push_back(std::min(o, p) * (1 - noise * g.next()));
    b.v.push_back(1e6 * (0.5 + g.next()));
    n++;
  }
  return b;
}

inline std::string pt_items(const nlohmann::json &items) {
  std::string out;
  for(const auto &it : items) out += it.dump() + "\n";
  return out;
}

inline std::string patterns_case_run(const std::function<void(const std::string &)> &set_root, const std::function<void(bool)> &set_general) {
  namespace fs = std::filesystem;
  using otr::J;
  const std::string day = "2026-12-08";
  auto days = pt_days();
  const J tfs = J::array({"1m", "5m", "15m"});
  std::string out;
  // pass 1: no folder, every detection of the day
  set_root("");
  set_general(false);
  std::set<std::string> names;
  for(const auto &d : days) {
    J items = otr::patterns::pattern_checks(d.first, day, d.second, tfs, 100000, otr::Opt(), otr::Opt(), otr::Opt(), "ott_no_patterns_dir");
    // the count of each name and time frame, and the last 60 in full (every one would be 5 MB)
    std::map<std::string, int> count;
    for(const auto &it : items) {
      names.insert(it["name"].get<std::string>() + "|" + it["tf"].get<std::string>() + "|" + it["phase"].get<std::string>());
      count[it["tf"].get<std::string>() + " " + it["name"].get<std::string>()]++;
    }
    out += "all\t" + d.first + "\t" + std::to_string(items.size()) + "\n";
    for(const auto &c : count) out += "count\t" + d.first + "\t" + c.first + "\t" + std::to_string(c.second) + "\n";
    J last = J::array();
    for(std::size_t k = items.size() > 60 ? items.size() - 60 : 0; k < items.size(); k++) last.push_back(items[k]);
    out += pt_items(last);
  }
  // the made-up patterns folder: every third name found an edge, every third tested with no edge, the rest untested
  std::error_code ec;
  const fs::path dir = fs::temp_directory_path(ec) / ("ott_patterns_case_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(dir, ec);
  J edge = J::array(), rows = J::array(), refs = J{{"rules", J::object()}, {"general", J::object()}};
  int i = 0;
  for(const auto &n : names) {
    std::string p = n.substr(0, n.find('|')), rest = n.substr(n.find('|') + 1);
    std::string tf = rest.substr(0, rest.find('|')), phase = rest.substr(rest.find('|') + 1);
    const otr::patterns::Pat *pat = otr::patterns::by_name(p);
    int dir_ = pat && pat->direction ? pat->direction : 1;
    if(i % 3 == 0)
      edge.push_back(J{{"pattern", p}, {"tf", tf}, {"direction", dir_}, {"phase", i % 2 ? phase : std::string("all")},
                       {"test_ev_lift", 0.4 + 0.3 * (i % 5)}, {"use", i % 2 ? "entry" : "confirm"}, {"n", 100 + i}});
    if(i % 3 == 1) rows.push_back(J{{"pattern", p}, {"tf", tf}, {"direction", dir_}, {"phase", phase}, {"verdict", i % 2 ? "no_edge" : "edge"}});
    refs["rules"][p] = "Made-up book, chapter " + std::to_string(i);
    i++;
  }
  refs["general"]["doji"] = "Made-up general rule";
  {
    std::ofstream(dir / "edge_patterns.json") << J{{"patterns", edge}}.dump();
    std::ofstream(dir / "edges.json") << J{{"rows", rows}}.dump();
    std::ofstream(dir / "book_refs.json") << refs.dump();
  }
  // pass 2: with the folder, the last 3 bars at three moments, general rules off then on
  set_root(dir.string());
  for(bool general : {false, true}) {
    set_general(general);
    for(const auto &d : days)
      for(int at : {9 * 60 + 47, 11 * 60 + 2, 15 * 60 + 30}) {
        double at_secs = otr::iso_secs(day + "T00:00:00") + at * 60.0;
        J items = otr::patterns::pattern_checks(d.first, day, d.second, tfs, 3, otr::Opt(), otr::Opt(), otr::Opt(), dir.string(), at_secs);
        out += std::string("at\t") + (general ? "general" : "book") + "\t" + d.first + "\t" + std::to_string(at) + "\t" +
               std::to_string(items.size()) + "\n" + pt_items(items);
      }
  }
  set_general(false);
  // the candle checks: the regular session to 10:30, the last 12 bars to 15:00, too few bars
  for(const auto &d : days) {
    std::vector<std::size_t> idx;
    for(std::size_t k = 0; k < d.second.size(); k++)
      if(d.second.t[k] >= day + "T09:30:00" && d.second.t[k] < day + "T10:30:00") idx.push_back(k);
    otr::Frame s = idx.empty() ? otr::Frame() : d.second.slice(idx.front(), idx.back() + 1);
    out += "candles\t" + d.first + "\t" + otr::patterns::candle_checks(s).dump() + "\n";
    std::size_t e = 0;
    while(e < d.second.size() && d.second.t[e] < day + "T15:00:00") e++;
    out += "candles12\t" + d.first + "\t" + otr::patterns::candle_checks(d.second.slice(e >= 12 ? e - 12 : 0, e)).dump() + "\n";
  }
  out += "candles2\t" + otr::patterns::candle_checks(days[0].second.slice(0, 2)).dump() + "\n";
  // the daily detections, with the prior day's close / high / low for the gaps
  const std::vector<std::pair<std::string, otr::patterns::Bars>> dailies = {
      {"DBOT", pt_daily(50, {{0, 60}, {60, 45}, {100, 52}, {140, 45.5}, {180, 53}, {230, 58}, {299, 61}}, 0.012, 31)},
      {"BRKO", pt_daily(20, {{0, 20}, {150, 21}, {200, 20.5}, {240, 24}, {299, 27}}, 0.015, 32)},
      {"SLID", pt_daily(80, {{0, 80}, {120, 70}, {200, 72}, {299, 55}}, 0.02, 33)}};
  for(const auto &d : dailies) {
    const auto &b = d.second;
    std::size_t n = b.size();
    long long dnum = b.day(n - 1);
    auto recs = otr::patterns::detect_frame(b, "1d", dnum, otr::Opt(b.c[n - 2]), otr::Opt(b.h[n - 2]), otr::Opt(b.l[n - 2]));
    out += "daily\t" + d.first + "\t" + std::to_string(recs.size()) + "\n";
    for(const auto &r : recs)
      out += std::to_string(r.bar) + "\t" + r.pattern + "\t" + r.time + "\t" + std::to_string(r.direction) + "\t" + r.price.dump() + "\t" +
             r.level.dump() + "\t" + r.stop.dump() + "\t" + r.target.dump() + "\t" + J(r.strength).dump() + "\t" + r.features.dump() + "\n";
  }
  set_root("");
  fs::remove_all(dir, ec);
  return out;
}

}  // namespace parity

#endif  // OTT_PARITY_PATTERNS_CASE_H
