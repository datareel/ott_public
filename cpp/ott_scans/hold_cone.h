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
// OSA's TAM and FAM class forecast cones in C++: osa_prod python/osa_forecast_classes/hold_cone.py at 9e0331a (the owner
// 11/25: "lets produce 3 cone classes SIP, TAM, and FAM"), the same steps in the same order.
//
// THE MODEL (one per class, refit once a day): every trading day of every stock in the class's daily bars is a
// sample. At its close: rv (the root mean square of the daily log returns over RV_DAYS: TAM 20, FAM 10), trend (over
// both the 50 and 200 day averages / between / under both), mom (the 2 week return / (rv x sqrt(10)), bucketed) and
// dd (the close / its 52 week high - 1, bucketed). The outcomes: z = the log return to each horizon / (rv x
// sqrt(days)); for each (Sell 1 %, stop %) of the grid, whether a daily high reached Sell 1 before a daily low reached
// the stop within the longest horizon. Cells (trend, mom, dd), then (trend, mom), (trend), all; a cell needs 300
// samples. Calibration: the cells fitted without the last 40 days, scored on them, widen the 50% / 80% bands.
// THE CONE of each plan: from its last close, the price quantiles at each horizon (TAM 1-20 trading days, FAM 5-60),
// the odds of Sell 1 before the stop from the plan's own levels, and the sale day flag (a held stock within 3% of its
// stop or its next sell).
// Not here: the option chain read and the Level 2 reads (they need OSA's Alpaca keys and its Level 2 files), the
// charts and the page.
// Parity: test_scans runs automate/tests/parity/hold_cone_case.h against the output of osa_prod's own hold_cone.py on
// the same bars (automate/tests/parity/hold_cone_gen.sh -> fixtures/hold_cone_tam.json, hold_cone_fam.json).
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_HOLD_CONE_H
#define OTT_SCANS_HOLD_CONE_H

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

namespace ott {
namespace scans {
namespace holdcone {

using json = nlohmann::json;

struct ClassSpec {
  std::vector<int> horizons;
  int rv_days;
  std::string label;
};
inline ClassSpec class_spec(const std::string &cls) {
  if(cls == "fam") return {{5, 10, 20, 40, 60}, 10, "FAM: weeks, the last 2 weeks weighted most"};
  return {{1, 3, 5, 10, 20}, 20, "TAM: days to weeks"};
}

static const double MOM_EDGES[] = {-1.0, 0.0, 1.0};
static const double DD_EDGES[] = {-0.30, -0.10};
static const int T1_GRID[] = {2, 4, 7, 10, 15, 25, 40};
static const int STOP_GRID[] = {2, 4, 7, 10, 15, 25};
static const int N_T1 = 7, N_STOP = 6;
static const double TAUS[] = {0.10, 0.25, 0.50, 0.75, 0.90};
static const int MIN_N = 300;
static const int CAL_DAYS = 40;
static const double NORMAL_Z[] = {-1.2815515655446004, -0.6744897501960817, 0.0, 0.6744897501960817, 1.2815515655446004};
static const double SELL_NEAR_PCT = 3.0;

// One daily bar: [day, open, high, low, close, volume] as the hold run's bars_latest.json keeps it
struct DayBar {
  std::string day;
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

// round(x, d) as Python: the correctly rounded decimal of the double
inline double py_round(double x, int d) {
  if(!std::isfinite(x)) return x;
  char b[512];
  std::snprintf(b, sizeof b, "%.*f", d, x);
  return std::strtod(b, nullptr);
}

// bisect.bisect_right / bisect_left
template <std::size_t N> inline int bisect_right(const double (&a)[N], double x) {
  int i = 0;
  while(i < (int)N && a[i] <= x) i++;
  return i;
}
inline std::size_t bisect_left(const std::vector<double> &a, double x) {
  return (std::size_t)(std::lower_bound(a.begin(), a.end(), x) - a.begin());
}

struct Features {
  std::string trend;
  int mom = 0, dd = 0;
  bool ok = false;
};
inline json features_json(const Features &f) { return json{{"trend", f.trend}, {"mom", f.mom}, {"dd", f.dd}}; }

// '|'.join(f"{k}={f[k]}" for k in level)
inline std::string cell_key(const Features &f, int level) {
  std::string k;
  if(level <= 2) k = "trend=" + f.trend;
  if(level <= 1) k += "|mom=" + std::to_string(f.mom);
  if(level == 0) k += "|dd=" + std::to_string(f.dd);
  return k;
}
static const int N_LEVELS = 4;   // (trend, mom, dd), (trend, mom), (trend,), ()

inline std::string trend_of(double c, const double *s50, const double *s200) {
  std::vector<bool> above;
  for(const double *s : {s50, s200})
    if(s && *s != 0) above.push_back(c > *s);   // python: `if s` (None and 0.0 left out)
  if(above.empty()) return "mixed";
  bool all = std::all_of(above.begin(), above.end(), [](bool b) { return b; });
  bool any = std::any_of(above.begin(), above.end(), [](bool b) { return b; });
  return all ? "up" : !any ? "down" : "mixed";
}

inline double rms_of(const double *r, std::size_t n) {
  if(!n) return std::numeric_limits<double>::quiet_NaN();
  double s = 0;
  for(std::size_t i = 0; i < n; i++) s += r[i] * r[i];
  return std::sqrt(s / (double)n);
}
inline double rv_floor(double rms) { return std::max(std::isnan(rms) ? 0.0 : rms, 0.002); }   // max(rms(...) or 0, 0.002)

// features(): at the last close; ok false with fewer than 60 closes
inline Features features(const std::vector<double> &closes, const std::vector<double> &highs, int rv_days, double &rv) {
  Features f;
  const std::size_t n = closes.size();
  if(n < 60) return f;
  std::vector<double> rets;
  for(std::size_t i = n - (std::size_t)rv_days; i < n; i++) rets.push_back(std::log(closes[i] / closes[i - 1]));
  double r = rms_of(rets.data(), rets.size());
  rv = rv_floor(rets.empty() ? std::numeric_limits<double>::quiet_NaN() : r);
  const double c = closes.back();
  auto sma = [&](std::size_t k, double &out) {
    if(n < k) return false;
    double s = 0;
    for(std::size_t i = n - k; i < n; i++) s += closes[i];
    out = s / (double)k;
    return true;
  };
  double s50 = 0, s200 = 0;
  bool h50 = sma(50, s50), h200 = sma(200, s200);
  f.trend = trend_of(c, h50 ? &s50 : nullptr, h200 ? &s200 : nullptr);
  const double mom = std::log(c / closes[n - 11]) / (rv * std::sqrt(10.0));
  double hi = -std::numeric_limits<double>::infinity();
  for(std::size_t i = n > 252 ? n - 252 : 0; i < n; i++) hi = std::max(hi, highs[i]);
  const double dd = c / hi - 1;
  f.mom = bisect_right(MOM_EDGES, mom);
  f.dd = bisect_right(DD_EDGES, dd);
  f.ok = true;
  return f;
}

// load_bars(): rows with every price > 0; a stock needs 80 rows
inline std::map<std::string, std::vector<DayBar>> clean_bars(const std::map<std::string, std::vector<DayBar>> &in) {
  std::map<std::string, std::vector<DayBar>> out;
  for(const auto &kv : in) {
    std::vector<DayBar> rows;
    for(const auto &r : kv.second)
      if(r.o > 0 && r.h > 0 && r.l > 0 && r.c > 0) rows.push_back(r);
    if(rows.size() >= 80) out[kv.first] = rows;
  }
  return out;
}

struct Sample {
  std::string day;
  Features f;
  std::map<int, double> z;
  bool has_hits = false;
  int hits[N_T1][N_STOP] = {};
};

// samples(): every day 60 .. len - 2 of every stock
inline std::vector<Sample> samples(const std::map<std::string, std::vector<DayBar>> &bars, const ClassSpec &spec) {
  const int longest = *std::max_element(spec.horizons.begin(), spec.horizons.end());
  const int rvd = spec.rv_days;
  std::vector<Sample> out;
  for(const auto &kv : bars) {
    const auto &rows = kv.second;
    const int n = (int)rows.size();
    std::vector<double> closes, highs, lows, lr(1, 0.0), csum(1, 0.0);
    for(const auto &r : rows) {
      closes.push_back(r.c);
      highs.push_back(r.h);
      lows.push_back(r.l);
    }
    for(int j = 1; j < n; j++) lr.push_back(std::log(closes[j] / closes[j - 1]));
    for(double c : closes) csum.push_back(csum.back() + c);
    for(int i = 60; i < n - 1; i++) {
      // features_at(i)
      double rv = rv_floor(rms_of(lr.data() + (i - rvd + 1), (std::size_t)rvd));
      const double c = closes[i];
      double s50 = (csum[i + 1] - csum[i + 1 - 50]) / 50, s200 = 0;
      bool h200 = i + 1 >= 200;
      if(h200) s200 = (csum[i + 1] - csum[i + 1 - 200]) / 200;
      Sample s;
      s.f.trend = trend_of(c, &s50, h200 ? &s200 : nullptr);
      const double mom = std::log(c / closes[i - 10]) / (rv * std::sqrt(10.0));
      double hi = -std::numeric_limits<double>::infinity();
      for(int j = std::max(0, i - 251); j <= i; j++) hi = std::max(hi, highs[j]);
      s.f.mom = bisect_right(MOM_EDGES, mom);
      s.f.dd = bisect_right(DD_EDGES, c / hi - 1);
      s.f.ok = true;
      s.day = rows[i].day;
      for(int h : spec.horizons)
        if(i + h < n) s.z[h] = std::log(closes[i + h] / c) / (rv * std::sqrt((double)h));
      if(i + longest < n) {
        std::vector<double> rmax, rmin;
        double mh = 0.0, ml = std::numeric_limits<double>::infinity();
        for(int j = i + 1; j <= i + longest; j++) {
          mh = std::max(mh, highs[j]);
          ml = std::min(ml, lows[j]);
          rmax.push_back(mh);
          rmin.push_back(-ml);
        }
        std::size_t first_dn[N_STOP];
        for(int k = 0; k < N_STOP; k++) first_dn[k] = bisect_left(rmin, -c * (1 - STOP_GRID[k] / 100.0));
        for(int a = 0; a < N_T1; a++) {
          std::size_t fu = bisect_left(rmax, c * (1 + T1_GRID[a] / 100.0));
          for(int k = 0; k < N_STOP; k++) s.hits[a][k] = fu < (std::size_t)longest && fu < first_dn[k] ? 1 : 0;
        }
        s.has_hits = true;
      }
      out.push_back(s);
    }
  }
  return out;
}

inline double quant(std::vector<double> xs, double t) {
  std::sort(xs.begin(), xs.end());
  double p = t * (double)(xs.size() - 1);
  std::size_t a = (std::size_t)std::floor(p);
  std::size_t b = std::min(a + 1, xs.size() - 1);
  return xs[a] + (xs[b] - xs[a]) * (p - (double)a);
}

inline json cell_stats(const std::vector<const Sample *> &ss, const std::vector<int> &hz) {
  json st;
  st["n"] = ss.size();
  st["h"] = json::object();
  for(int h : hz) {
    std::vector<double> v;
    for(auto *s : ss) {
      auto it = s->z.find(h);
      if(it != s->z.end()) v.push_back(it->second);
    }
    if(v.size() >= 50) {
      json q = json::array();
      for(double t : TAUS) q.push_back(py_round(quant(v, t), 5));
      std::size_t up = 0;
      for(double x : v) up += x > 0;
      st["h"][std::to_string(h)] = {{"n", v.size()}, {"q", q}, {"p_up", py_round((double)up / (double)v.size(), 4)}};
    }
  }
  json grid = json::array();
  for(int a = 0; a < N_T1; a++) {
    json row = json::array();
    for(int k = 0; k < N_STOP; k++) {
      std::size_t n = 0, hit = 0;
      for(auto *s : ss)
        if(s->has_hits) {
          n++;
          hit += (std::size_t)s->hits[a][k];
        }
      row.push_back(n >= 50 ? json(py_round((double)hit / (double)n, 4)) : json(nullptr));
    }
    grid.push_back(row);
  }
  st["hit"] = grid;
  return st;
}

inline json build_cells(const std::vector<const Sample *> &ss, const std::vector<int> &hz) {
  json cells = json::object();
  for(int lv = 0; lv < N_LEVELS; lv++) {
    std::map<std::string, std::vector<const Sample *>> g;
    std::vector<std::string> order;   // python's defaultdict keeps first-seen order (the keys are unique anyway)
    for(auto *s : ss) {
      std::string k = cell_key(s->f, lv);
      if(!g.count(k)) order.push_back(k);
      g[k].push_back(s);
    }
    for(const auto &k : order)
      if((int)g[k].size() >= MIN_N || lv == N_LEVELS - 1) cells[k] = cell_stats(g[k], hz);
  }
  return cells;
}

// lookup(): the first level whose cell exists and passes pred -> (key, cell)
inline const json *lookup(const json &cells, const Features &f, const std::function<bool(const json &)> &pred, std::string *key = nullptr) {
  for(int lv = 0; lv < N_LEVELS; lv++) {
    std::string k = cell_key(f, lv);
    auto it = cells.find(k);
    if(it != cells.end() && pred(*it)) {
      if(key) *key = k;
      return &(*it);
    }
  }
  return nullptr;
}

inline json calibrate(const std::vector<Sample> &ss, const std::vector<int> &hz) {
  std::set<std::string> dayset;
  for(const auto &s : ss) dayset.insert(s.day);
  std::vector<std::string> days(dayset.begin(), dayset.end());
  json out = json::object();
  if((int)days.size() <= CAL_DAYS + 60) return out;
  const std::string cut = days[days.size() - CAL_DAYS];
  std::vector<const Sample *> before;
  for(const auto &s : ss)
    if(s.day < cut) before.push_back(&s);
  json cells = build_cells(before, hz);
  for(int h : hz) {
    const std::string hk = std::to_string(h);
    std::vector<std::array<double, 5>> devs;
    for(const auto &s : ss) {
      auto zi = s.z.find(h);
      if(s.day < cut || zi == s.z.end()) continue;
      const json *c = lookup(cells, s.f, [&](const json &x) { return x["h"].contains(hk); });
      if(c) {
        const json &q = (*c)["h"][hk]["q"];
        double q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3], q4 = q[4];
        devs.push_back({zi->second - q2, q2 - q1, q3 - q2, q2 - q0, q4 - q2});
      }
    }
    if(devs.size() < 200) continue;
    auto factor = [&](int inner, double nominal) {
      double lo = 1.0, hi = 2.5;
      for(int it = 0; it < 40; it++) {
        double mid = (lo + hi) / 2;
        std::size_t in = 0;
        for(const auto &d : devs)
          if(-mid * d[1 + 2 * inner] <= d[0] && d[0] <= mid * d[2 + 2 * inner]) in++;
        double cov = (double)in / (double)devs.size();
        if(cov < nominal) lo = mid;
        else hi = mid;
      }
      return py_round(hi, 4);
    };
    out[hk] = {{"c50", factor(0, 0.50)}, {"c80", factor(1, 0.80)}, {"n", devs.size()}};
  }
  return out;
}

// fit(): the class model (fit_date: the caller's day)
inline json fit(const std::map<std::string, std::vector<DayBar>> &raw, const std::string &cls, const std::string &fit_date) {
  const ClassSpec spec = class_spec(cls);
  auto bars = clean_bars(raw);
  std::vector<Sample> ss = samples(bars, spec);
  std::vector<const Sample *> all;
  for(const auto &s : ss) all.push_back(&s);
  std::string up = cls;
  for(auto &ch : up) ch = (char)std::toupper((unsigned char)ch);
  json m;
  m["format"] = 1;
  m["class"] = up;
  m["kind"] = "daily";
  m["fit_date"] = fit_date;
  m["stocks"] = bars.size();
  m["samples"] = ss.size();
  m["horizons_days"] = spec.horizons;
  m["rv_days"] = spec.rv_days;
  m["mom_edges"] = std::vector<double>(std::begin(MOM_EDGES), std::end(MOM_EDGES));
  m["dd_edges"] = std::vector<double>(std::begin(DD_EDGES), std::end(DD_EDGES));
  m["t1_grid"] = std::vector<int>(std::begin(T1_GRID), std::end(T1_GRID));
  m["stop_grid"] = std::vector<int>(std::begin(STOP_GRID), std::end(STOP_GRID));
  m["taus"] = std::vector<double>(std::begin(TAUS), std::end(TAUS));
  m["levels"] = json::array({json::array({"trend", "mom", "dd"}), json::array({"trend", "mom"}), json::array({"trend"}), json::array()});
  m["calibration"] = calibrate(ss, spec.horizons);
  m["cells"] = build_cells(all, spec.horizons);
  return m;
}

// grid_odds(): Sell 1 before the stop, bilinear on the cell's grid; nullopt when a corner has too few samples
inline std::optional<double> grid_odds(const json &model, const json &cell, double t1_pct, double stop_pct) {
  const json &g = cell["hit"];
  std::vector<double> tg = model["t1_grid"].get<std::vector<double>>(), sg = model["stop_grid"].get<std::vector<double>>();
  auto loc = [](const std::vector<double> &grid, double x, std::size_t &a, double &w) {
    x = std::max(grid.front(), std::min(grid.back(), x));
    a = 0;
    while(a + 1 < grid.size() - 1 && grid[a + 1] < x) a++;
    w = (x - grid[a]) / (grid[a + 1] - grid[a]);
  };
  std::size_t ta, sa;
  double tw, sw;
  loc(tg, t1_pct, ta, tw);
  loc(sg, stop_pct, sa, sw);
  std::size_t tb = std::min(ta + 1, tg.size() - 1), sb = std::min(sa + 1, sg.size() - 1);
  const json *v[4] = {&g[ta][sa], &g[ta][sb], &g[tb][sa], &g[tb][sb]};
  for(auto *x : v)
    if(!x->is_number()) return std::nullopt;
  double a0 = *v[0], a1 = *v[1], b0 = *v[2], b1 = *v[3];
  return (1 - tw) * ((1 - sw) * a0 + sw * a1) + tw * ((1 - sw) * b0 + sw * b1);
}

// num(): a positive finite number, else none
inline std::optional<double> num(const std::string &text) {
  std::size_t a = text.find_first_not_of(" \t\r\n"), b = text.find_last_not_of(" \t\r\n");
  if(a == std::string::npos) return std::nullopt;
  std::string s = text.substr(a, b - a + 1);
  char *end = nullptr;
  double v = std::strtod(s.c_str(), &end);
  if(end == s.c_str() || *end) return std::nullopt;
  if(!std::isfinite(v) || v <= 0) return std::nullopt;
  return v;
}
inline json num_json(const std::optional<double> &v) { return v ? json(*v) : json(nullptr); }

using PlanRow = std::map<std::string, std::string>;   // the class's top list row (Ticker, Price, Status, Stop, Sell_1..3, ...)
inline std::string row_get(const PlanRow &r, const char *k) {
  auto it = r.find(k);
  return it == r.end() ? std::string() : it->second;
}

// evaluate(): the cone of each row (no option chain, no Level 2: null)
inline json evaluate(const std::map<std::string, std::vector<DayBar>> &raw, const std::string &cls, const json &model,
                     const std::vector<PlanRow> &rows) {
  const ClassSpec spec = class_spec(cls);
  auto bars = clean_bars(raw);
  std::string up = cls;
  for(auto &ch : up) ch = (char)std::toupper((unsigned char)ch);
  auto ticker_of = [](const PlanRow &r) {
    std::string t = row_get(r, "Ticker");
    std::size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
    t = a == std::string::npos ? "" : t.substr(a, b - a + 1);
    for(auto &ch : t) ch = (char)std::toupper((unsigned char)ch);
    return t;
  };
  // the held stocks near a stop or a sell
  std::map<std::string, std::string> near;
  for(const auto &r : rows) {
    std::string sym = ticker_of(r);
    auto px = num(row_get(r, "Price"));
    std::string status = row_get(r, "Status");
    for(auto &ch : status) ch = (char)std::toupper((unsigned char)ch);
    bool held = status.rfind("HOLD", 0) == 0 || num(row_get(r, "Held"));
    if(sym.empty() || !px || !held) continue;
    auto stop = num(row_get(r, "Stop"));
    std::vector<double> sells;
    for(const char *k : {"Sell_1", "Sell_2", "Sell_3"}) {
      auto v = num(row_get(r, k));
      if(v && row_get(r, (std::string(k) + "_Hit").c_str()).empty()) sells.push_back(*v);
    }
    if(stop && (*px / *stop - 1) * 100 <= SELL_NEAR_PCT) {
      auto cost = num(row_get(r, "Average_Cost"));
      near[sym] = cost && *stop < *cost ? "loss" : "gain";
    } else if(!sells.empty() && (1 - *px / *std::min_element(sells.begin(), sells.end())) * 100 <= SELL_NEAR_PCT) {
      near[sym] = "gain";
    }
  }
  json out = json::array();
  const json &calm = model.contains("calibration") ? model["calibration"] : json::object();
  for(const auto &r : rows) {
    const std::string sym = ticker_of(r);
    auto bi = bars.find(sym);
    if(bi == bars.end()) continue;
    const auto &b = bi->second;
    std::vector<double> closes, highs;
    for(const auto &x : b) {
      closes.push_back(x.c);
      highs.push_back(x.h);
    }
    double rv = 0;
    Features f = features(closes, highs, spec.rv_days, rv);
    if(!f.ok) continue;
    const double p0 = closes.back();
    json hz_out = json::object();
    std::string key0;
    bool have_key0 = false;
    for(int h : spec.horizons) {
      const std::string hk = std::to_string(h);
      std::string key;
      const json *c = lookup(model["cells"], f, [&](const json &x) { return x["h"].contains(hk); }, &key);
      if(!c) continue;
      if(!have_key0) {
        key0 = key;
        have_key0 = true;
      }
      const json &q = (*c)["h"][hk]["q"];
      int best = -1;
      for(auto it = calm.begin(); it != calm.end(); ++it) {
        int k = std::atoi(it.key().c_str());
        if(k <= h) best = std::max(best, k);
      }
      json cal = calm.contains(hk) ? calm[hk] : json();
      if(cal.is_null() || cal.empty()) cal = best >= 0 ? calm[std::to_string(best)] : json::object();
      if(cal.is_null() || cal.empty()) cal = json::object();
      const double c50 = cal.value("c50", 1.0), c80 = cal.value("c80", 1.0);
      const double q0 = q[0], q1 = q[1], md = q[2], q3 = q[3], q4 = q[4];
      const double z[5] = {md - c80 * (md - q0), md - c50 * (md - q1), md, md + c50 * (q3 - md), md + c80 * (q4 - md)};
      const double sc = rv * std::sqrt((double)h);
      json node = json::object();
      static const char *KEYS[] = {"q10", "q25", "q50", "q75", "q90"};
      for(int t = 0; t < 5; t++) node[KEYS[t]] = py_round(p0 * std::exp(z[t] * sc), 4);
      node["cut"] = false;
      node["days"] = h;
      node["sigma"] = py_round((z[4] - z[0]) * sc / (2 * 1.2815515655446004), 6);
      json base = json::array();
      for(double nz : NORMAL_Z) base.push_back(py_round(p0 * std::exp(nz * sc), 4));
      node["base"] = base;
      node["p_up"] = (*c)["h"][hk]["p_up"];
      hz_out[hk] = node;
    }
    auto stop = num(row_get(r, "Stop")), t1 = num(row_get(r, "Sell_1"));
    json p_t1 = nullptr;
    if(stop && t1 && *t1 > p0 && p0 > *stop) {
      const double tp = (*t1 / p0 - 1) * 100, sp = (1 - *stop / p0) * 100;
      const json *c = lookup(model["cells"], f, [&](const json &x) { return grid_odds(model, x, tp, sp).has_value(); });
      if(c) p_t1 = py_round(*grid_odds(model, *c, tp, sp), 4);
    }
    json o;
    o["options"] = nullptr;
    o["ticker"] = sym;
    o["class"] = up;
    o["model"] = "daily";
    o["origin_time"] = b.back().day;
    o["origin_price"] = py_round(p0, 4);
    o["rv_daily"] = py_round(rv, 5);
    o["features"] = features_json(f);
    o["cell"] = have_key0 ? json(key0) : json(nullptr);
    o["horizons"] = hz_out;
    o["p_t1_first"] = p_t1;
    o["window_days"] = *std::max_element(spec.horizons.begin(), spec.horizons.end());
    o["baseline"] = hz_out.empty();
    o["levels"] = {{"entry_low", num_json(num(row_get(r, "Entry_Low")))}, {"entry_high", num_json(num(row_get(r, "Entry_High")))},
                   {"stop", num_json(stop)}, {"t1", num_json(t1)}, {"t2", num_json(num(row_get(r, "Sell_2")))},
                   {"t3", num_json(num(row_get(r, "Sell_3")))}};
    o["status"] = r.count("Status") ? json(row_get(r, "Status")) : json(nullptr);
    auto ni = near.find(sym);
    o["sale_day"] = ni != near.end() ? json(ni->second) : json(nullptr);
    o["level2_sell_day"] = nullptr;
    out.push_back(o);
  }
  return out;
}

}  // namespace holdcone
}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_HOLD_CONE_H
