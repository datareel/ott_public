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
// The SIP forecast cone parity case: made-up 5 minute bars (two days, 4:00 to 20:00 ET) for SPY and four stocks (a
// steady climber, a choppy one, a thin one with three bars today, one whose last bar is still open), made-up SIP list
// rows (Buy_Start, Sell 1-3, Stop_Exit, ATR_Pct, RVOL, Change, the scores, Regression_Adj, some missing), and three
// models: none (the baseline), a made-up fitted forecast_model.json + calibration.json (fit 3 days before; every
// head kind, one horizon with a missing quantile, a zero sd, a calibration factor past its limit), and a stale one
// (fit 18 days before: the baseline again). cone_case_run() evaluates every row at seven moments of the three
// sessions with cone_model.h's evaluate, the way osa_sip_cone.cpp's loop does, and prints each forecast's to_json.
// The model files go in a temp folder the run makes and removes. Compiled twice: against osa_prod
// cpp/osa_sip_cone (cone_gen.cpp -> fixtures/cone.tsv) and against OTT's copy (test_scans).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_CONE_CASE_H
#define OTT_PARITY_CONE_CASE_H

#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "cone_model.h"

namespace parity {

struct ConeLcg {
  std::uint64_t s;
  double next() {   // 0..1
    s = s * 6364136223846793005ULL + 1442695040888963407ULL;
    return (double)((s >> 11) & ((1ULL << 53) - 1)) / (double)(1ULL << 53);
  }
};

// Two days of 5 minute bars, 4:00-20:00 ET (the thin one: three bars today), drift and noise a bar
inline std::vector<cone::Bar> cone_case_bars(const std::string &sym, double p0, double drift, double noise, double vol,
                                             std::uint64_t seed, bool thin, bool open_last) {
  std::vector<cone::Bar> out;
  ConeLcg g{seed};
  double p = p0;
  for(const char *day : {"2026-12-07", "2026-12-08"}) {
    const bool today = std::string(day) == "2026-12-08";
    for(int m = 240; m < 1200; m += cone::BAR_MIN) {
      if(thin && today && (m < 575 || m > 585)) continue;
      cone::Bar b;
      b.date = day;
      b.start = m;
      b.end = m + cone::BAR_MIN;
      b.o = p;
      double r = drift + noise * (g.next() * 2 - 1);
      p = p * std::exp(r);
      b.c = p;
      b.h = std::max(b.o, b.c) * (1 + noise * 0.5 * g.next());
      b.l = std::min(b.o, b.c) * (1 - noise * 0.5 * g.next());
      b.v = (m >= 570 && m < 960 ? vol : vol * 0.1) * (0.5 + g.next());
      out.push_back(b);
    }
  }
  if(open_last) {
    // today's 10:05 bar is still open (its final flag off): the 10:07 moment's origin is the 10:00 bar
    for(auto &b : out)
      if(b.date == "2026-12-08" && b.start == 605) b.final_ = false;
  }
  (void)sym;
  return out;
}

inline cone::BarMap cone_case_barmap() {
  cone::BarMap m;
  m["SPY"] = cone_case_bars("SPY", 600, 0.00002, 0.0008, 4e5, 11, false, false);
  m["CLMB"] = cone_case_bars("CLMB", 20, 0.0009, 0.004, 9e4, 12, false, false);
  m["CHOP"] = cone_case_bars("CHOP", 7.5, 0.0, 0.012, 3e5, 13, false, false);
  m["THIN"] = cone_case_bars("THIN", 3.1, 0.0003, 0.006, 2e4, 14, true, false);
  m["OPEN"] = cone_case_bars("OPEN", 55, -0.0002, 0.003, 5e4, 15, false, true);
  return m;
}

inline std::vector<cone::Row> cone_case_rows() {
  std::vector<cone::Row> rows;
  rows.push_back({{"Ticker", "CLMB"}, {"Buy_Start", "21.40"}, {"Sell_Target_1", "23.10"}, {"Sell_Target_2", "24.00"},
                  {"Sell_Target_3", "25.5"}, {"Stop_Exit", "20.20"}, {"ATR_Pct", "4.8"}, {"RVOL", "3.2"}, {"Change", "6.1%"},
                  {"PM_Change", "4.0"}, {"AH_Change", "1.1"}, {"Day_Trade_Score", "81"}, {"Session_Score", "77"},
                  {"Regression_Adj", "-2.5"}});
  rows.push_back({{"Ticker", "CHOP"}, {"Buy_Start", "$7.40"}, {"Sell_Target_1", "8.05"}, {"Stop_Exit", "7.10"},
                  {"ATR_Pct", "9.5"}, {"Rel_Volume", "1.4"}, {"Change", "-2.0"}, {"Day_Trade_Score", "55"}});
  rows.push_back({{"Ticker", "THIN"}, {"Buy_Start", "3.2"}, {"Sell_Target_1", "3.5"}, {"Stop_Exit", "2.95"}, {"Change", "12"}});
  rows.push_back({{"Ticker", "OPEN"}, {"Buy_Start", "54.5"}, {"Sell_Target_1", "57"}, {"Stop_Exit", "53"}, {"ATR_Pct", "2.1"},
                  {"RVOL", "nan"}, {"Session_Score", "62"}});
  rows.push_back({{"Ticker", "GONE"}, {"Buy_Start", "1"}});
  return rows;
}

// A made-up fitted model: coefficients from a fixed generator (15 = intercept + 14 features)
inline nlohmann::json cone_case_model(const std::string &fit_date) {
  using nlohmann::json;
  ConeLcg g{99};
  auto vec = [&](int n, double scale, double base) {
    json a = json::array();
    for(int i = 0; i < n; i++) a.push_back(base + scale * (g.next() * 2 - 1));
    return a;
  };
  json m;
  m["format"] = 1;
  m["version"] = "made-up-1";
  m["fit_date"] = fit_date;
  m["mean"] = vec(cone::N_F, 0.5, 0.0);
  json sd = vec(cone::N_F, 0.4, 1.0);
  sd[5] = 0.0;   // a zero sd: that feature standardizes to 0
  m["sd"] = sd;
  json tod = json::object();
  tod["regular"] = vec(cone::TOD_BUCKETS, 0.3, 1.0);
  tod["pre"] = vec(cone::TOD_BUCKETS - 1, 0.3, 1.0);   // the wrong length: no profile
  m["tod"] = tod;
  json sessions = json::object();
  for(const char *s : {"regular", "pre"}) {
    json q = json::object();
    for(int h : {5, 15, 30, 60}) {
      if(std::string(s) == "pre" && h > 15) continue;
      json hq = json::object();
      for(int t = 0; t < 5; t++) {
        if(h == 60 && t == 4) continue;   // a missing quantile: the normal one for that horizon
        json c = vec(cone::N_F + 1, 0.15, 0.0);
        c[0] = cone::NORMAL_Z[t] * (1.0 + 0.1 * g.next());
        hq[cone::TAU_KEYS[t]] = c;
      }
      q[std::to_string(h)] = hq;
    }
    json n = json::object();
    n["quant"] = q;
    if(std::string(s) == "regular") {
      n["t1_first"] = vec(cone::N_F + 1, 0.3, -0.2);
      n["new_high"] = vec(cone::N_F + 1, 0.3, 0.1);
      n["dip"] = vec(cone::N_F + 1, 0.2, 0.7);
    }
    sessions[s] = n;
  }
  m["sessions"] = sessions;
  return m;
}

inline nlohmann::json cone_case_calibration() {
  using nlohmann::json;
  return json::parse(R"({"regular": {"5": {"c50": 1.2, "c80": 3.0}, "15": {"c50": 0.3, "c80": 1.1}, "60": {"c80": "x"}},
                         "pre": {"5": {"c50": 0.9}}})");
}

// Every row at every moment and model: one line a case (model TAB session TAB now TAB ticker TAB to_json or "none")
inline std::string cone_case_run() {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::temp_directory_path(ec) / ("ott_cone_case_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(dir, ec);
  auto put = [&](const std::string &name, const nlohmann::json &j) {
    std::ofstream o(dir / name, std::ios::binary);
    o << j.dump();
  };
  put("fit.json", cone_case_model("2026-12-05"));
  put("stale.json", cone_case_model("2026-11-20"));
  put("cal.json", cone_case_calibration());
  const std::string day = "2026-12-08";
  struct M {
    const char *name;
    cone::Model m;
  };
  std::vector<M> models = {{"none", cone::load_model((dir / "no_model.json").string(), (dir / "no_cal.json").string(), day)},
                           {"fit", cone::load_model((dir / "fit.json").string(), (dir / "cal.json").string(), day)},
                           {"stale", cone::load_model((dir / "stale.json").string(), (dir / "cal.json").string(), day)}};
  fs::remove_all(dir, ec);
  const cone::BarMap bars = cone_case_barmap();
  const std::vector<cone::Row> rows = cone_case_rows();
  struct When {
    const char *session;
    int now;
  };
  const std::vector<When> moments = {{"pre", 8 * 60 + 2},   {"pre", 9 * 60 + 29},  {"regular", 9 * 60 + 47},
                                     {"regular", 10 * 60 + 7}, {"regular", 15 * 60 + 31}, {"regular", 15 * 60 + 59},
                                     {"post", 17 * 60}};
  std::string out;
  for(const auto &mm : models) {
    out += std::string("model\t") + mm.name + "\t" + (mm.m.ok ? "ok" : "baseline") + "\t" + mm.m.version + "\n";
    for(const auto &w : moments)
      for(const auto &r : rows) {
        out += std::string(mm.name) + "\t" + w.session + "\t" + cone::hhmm(w.now) + "\t" + r.at("Ticker") + "\t";
        auto it = bars.find(r.at("Ticker"));
        cone::Forecast f;
        if(it != bars.end() && cone::evaluate(mm.m, r, w.session, it->second, bars.at("SPY"), day, w.now, f))
          out += cone::to_json(f).dump();
        else
          out += "none";
        out += "\n";
      }
  }
  return out;
}

}  // namespace parity

#endif  // OTT_PARITY_CONE_CASE_H
