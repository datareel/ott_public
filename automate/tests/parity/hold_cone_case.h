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
// The TAM / FAM class cone parity case: made-up daily bars (14 stocks over 760 trading days: climbers, fallers, a
// choppy one, a crash and recovery, a short history of 85 days, one of 70 days that the model drops) and each class's
// made-up top list rows (a plan, Sell 1 under the price, a held stock near its stop at a loss, one near a sell, a
// ticker with no bars, missing levels). hold_cone_case_files() writes them as osa_prod's hold_cone.py reads them
// (var/osa_hold/<class>/bars_latest.json, var/internal/screeners/<class>/reports/<class>_top10.csv; the numbers to
// 17 digits, so Python reads the same doubles); test_scans runs OTT's hold_cone.h on the same data in memory.
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_HOLD_CONE_CASE_H
#define OTT_PARITY_HOLD_CONE_CASE_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "hold_cone.h"

namespace parity {

struct HcLcg {
  std::uint64_t s;
  double next() {
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)((s >> 11) & ((1ULL << 53) - 1)) / (double)(1ULL << 53);
  }
};

// Weekdays from 2023-12-04 (no holiday calendar: the model only sorts the day strings)
inline std::vector<std::string> hc_days(int n) {
  std::vector<std::string> out;
  int y = 2023, m = 12, d = 4, wd = 0;   // a Monday
  static const int mdays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  while((int)out.size() < n) {
    if(wd < 5) {
      char b[16];
      std::snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d);
      out.push_back(b);
    }
    wd = (wd + 1) % 7;
    int md = mdays[m - 1] + (m == 2 && y % 4 == 0 ? 1 : 0);
    if(++d > md) {
      d = 1;
      if(++m > 12) {
        m = 1;
        y++;
      }
    }
  }
  return out;
}

struct HcSpec {
  const char *ticker;
  double p0, drift, vol;
  int days;
  int shape;   // 0 plain, 1 crash at 60% then recovery, 2 regime flips every 120 days
};

inline const std::vector<HcSpec> &hc_specs() {
  static const std::vector<HcSpec> s = {
      {"AAAA", 40, 0.0008, 0.015, 760, 0}, {"BBBB", 120, 0.0004, 0.010, 760, 0}, {"CCCC", 25, -0.0005, 0.022, 760, 0},
      {"DDDD", 80, 0.0, 0.030, 760, 2},    {"EEEE", 15, 0.0010, 0.035, 760, 1}, {"FFFF", 300, 0.0003, 0.008, 760, 0},
      {"GGGG", 60, 0.0006, 0.018, 760, 2}, {"HHHH", 9, -0.0008, 0.028, 760, 1}, {"IIII", 200, 0.0002, 0.012, 760, 0},
      {"JJJJ", 33, 0.0012, 0.020, 760, 2}, {"KKKK", 75, -0.0002, 0.016, 760, 0}, {"LLLL", 5, 0.0007, 0.040, 760, 1},
      {"SHRT", 50, 0.0005, 0.015, 85, 0},  {"TINY", 20, 0.0005, 0.015, 70, 0}};
  return s;
}

inline std::map<std::string, std::vector<ott::scans::holdcone::DayBar>> hc_bars() {
  std::map<std::string, std::vector<ott::scans::holdcone::DayBar>> out;
  const std::vector<std::string> all = hc_days(760);
  std::uint64_t seed = 7;
  for(const auto &sp : hc_specs()) {
    HcLcg g{seed++};
    double p = sp.p0;
    std::vector<ott::scans::holdcone::DayBar> rows;
    for(int i = 0; i < sp.days; i++) {
      double drift = sp.drift;
      if(sp.shape == 1 && i > sp.days * 6 / 10 && i < sp.days * 6 / 10 + 15) drift = -0.03;
      if(sp.shape == 2 && (i / 120) % 2 == 1) drift = -drift - 0.001;
      ott::scans::holdcone::DayBar b;
      b.day = all[all.size() - (std::size_t)sp.days + (std::size_t)i];
      b.o = p;
      p = p * std::exp(drift + sp.vol * (g.next() * 2 - 1) * 1.7);
      b.c = p;
      b.h = std::max(b.o, b.c) * (1 + sp.vol * 0.8 * g.next());
      b.l = std::min(b.o, b.c) * (1 - sp.vol * 0.8 * g.next());
      b.v = 1e6 * (0.5 + g.next());
      rows.push_back(b);
    }
    out[sp.ticker] = rows;
  }
  return out;
}

// The class's top list rows, prices from the bars' last close
inline std::vector<ott::scans::holdcone::PlanRow> hc_rows(const std::string &cls) {
  auto bars = hc_bars();
  auto last = [&](const char *t) { return bars[t].back().c; };
  auto f = [](double x) {
    char b[48];
    std::snprintf(b, sizeof b, "%.17g", x);
    return std::string(b);
  };
  const double k = cls == "fam" ? 1.6 : 1.0;   // FAM's levels wider
  std::vector<ott::scans::holdcone::PlanRow> rows;
  rows.push_back({{"Ticker", "AAAA"}, {"Price", f(last("AAAA"))}, {"Status", "OPEN"}, {"Entry_Low", f(last("AAAA") * 0.97)},
                  {"Entry_High", f(last("AAAA"))}, {"Stop", f(last("AAAA") * (1 - 0.06 * k))}, {"Sell_1", f(last("AAAA") * (1 + 0.08 * k))},
                  {"Sell_2", f(last("AAAA") * (1 + 0.15 * k))}, {"Sell_3", f(last("AAAA") * (1 + 0.3 * k))}});
  rows.push_back({{"Ticker", " bbbb "}, {"Price", f(last("BBBB"))}, {"Status", "WAITING"}, {"Stop", f(last("BBBB") * 0.9)},
                  {"Sell_1", f(last("BBBB") * 0.99)}});   // Sell 1 under the price: no odds
  rows.push_back({{"Ticker", "CCCC"}, {"Price", f(last("CCCC"))}, {"Status", "HOLD"}, {"Stop", f(last("CCCC") * 0.98)},
                  {"Sell_1", f(last("CCCC") * 1.2)}, {"Average_Cost", f(last("CCCC") * 1.1)}});   // near the stop, at a loss
  rows.push_back({{"Ticker", "DDDD"}, {"Price", f(last("DDDD"))}, {"Held", "100"}, {"Stop", f(last("DDDD") * 0.8)},
                  {"Sell_1", f(last("DDDD") * 1.02)}, {"Sell_1_Hit", ""}, {"Sell_2", f(last("DDDD") * 1.25)}});   // near a sell
  rows.push_back({{"Ticker", "EEEE"}, {"Price", f(last("EEEE"))}, {"Status", "HOLD"}, {"Stop", f(last("EEEE") * 0.75)},
                  {"Sell_1", f(last("EEEE") * 1.01)}, {"Sell_1_Hit", "1"}, {"Sell_2", f(last("EEEE") * 1.5)}});   // Sell 1 done
  rows.push_back({{"Ticker", "GGGG"}, {"Price", f(last("GGGG"))}, {"Status", "OPEN"}, {"Stop", f(last("GGGG") * 0.5)},
                  {"Sell_1", f(last("GGGG") * 2.5)}});   // off the grid both ways
  rows.push_back({{"Ticker", "JJJJ"}, {"Status", "OPEN"}, {"Stop", "n/a"}, {"Sell_1", "-3"}});
  rows.push_back({{"Ticker", "SHRT"}, {"Price", f(last("SHRT"))}, {"Status", "OPEN"}, {"Stop", f(last("SHRT") * 0.95)},
                  {"Sell_1", f(last("SHRT") * 1.05)}});
  rows.push_back({{"Ticker", "TINY"}, {"Status", "OPEN"}});
  rows.push_back({{"Ticker", "NOPE"}, {"Status", "OPEN"}});
  rows.push_back({{"Ticker", "LLLL"}, {"Price", f(last("LLLL"))}, {"Status", "hold"}, {"Stop", f(last("LLLL") * 0.85)},
                  {"Sell_1", f(last("LLLL") * 1.12)}, {"Sell_3", f(last("LLLL") * 1.4)}});
  return rows;
}

inline const std::vector<std::string> &hc_cols() {
  static const std::vector<std::string> c = {"Ticker", "Price", "Status", "Held", "Entry_Low", "Entry_High", "Stop", "Sell_1",
                                             "Sell_1_Hit", "Sell_2", "Sell_3", "Average_Cost"};
  return c;
}

// The rows as csv.DictReader gives them back: every column, an empty cell as ""
inline std::vector<ott::scans::holdcone::PlanRow> hc_table_rows(const std::string &cls) {
  auto rows = hc_rows(cls);
  for(auto &r : rows)
    for(const auto &c : hc_cols())
      if(!r.count(c)) r[c] = "";
  return rows;
}

// Writes the data folder hold_cone.py reads (the generator's half)
inline bool hold_cone_case_files(const std::string &root) {
  namespace fs = std::filesystem;
  const std::vector<std::string> &cols = hc_cols();
  auto bars = hc_bars();
  for(const char *cls : {"tam", "fam"}) {
    std::error_code ec;
    fs::path bdir = fs::path(root) / "var" / "osa_hold" / cls, rdir = fs::path(root) / "var" / "internal" / "screeners" / cls / "reports";
    fs::create_directories(bdir, ec);
    fs::create_directories(rdir, ec);
    std::ofstream bj(bdir / "bars_latest.json", std::ios::binary);
    bj << "{\"1d\": {";
    bool first = true;
    for(const auto &kv : bars) {
      bj << (first ? "" : ", ") << "\"" << kv.first << "\": [";
      first = false;
      for(std::size_t i = 0; i < kv.second.size(); i++) {
        const auto &b = kv.second[i];
        char line[256];
        std::snprintf(line, sizeof line, "%s[\"%s\", %.17g, %.17g, %.17g, %.17g, %.17g]", i ? ", " : "", b.day.c_str(), b.o, b.h, b.l,
                      b.c, b.v);
        bj << line;
      }
      bj << "]";
    }
    bj << "}}\n";
    std::ofstream csv(rdir / (std::string(cls) + "_top10.csv"), std::ios::binary);
    for(std::size_t i = 0; i < cols.size(); i++) csv << (i ? "," : "") << cols[i];
    csv << "\n";
    for(const auto &r : hc_rows(cls)) {
      for(std::size_t i = 0; i < cols.size(); i++) {
        auto it = r.find(cols[i]);
        csv << (i ? "," : "") << (it == r.end() ? "" : it->second);
      }
      csv << "\n";
    }
    if(!bj || !csv) return false;
  }
  return true;
}

}  // namespace parity

#endif  // OTT_PARITY_HOLD_CONE_CASE_H
