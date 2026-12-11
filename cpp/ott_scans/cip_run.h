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
// Coins in play, the whole run (docs/PLAN.md section 2.1, the fifth scan method ported): oca_prod's cip_run.h
// run() step for step: screen every Coinbase coin (the snapshot and the universe), analyze the requested pairs, the
// "always" pairs and the most active (cip_coin), the market's hour-of-week profile and peak window, BTC's 24 hours,
// Fear & Greed, the day trade top 10 with the order book check, the gainers over 1, 4 and 24 hours, every analyzed
// coin best first. It returns OCA's report files as text, byte for byte (OCA writes them under
// $OCA_DATA/screeners/cip/reports): OTT shows them and keeps them under <data>/scans/cip (ott scan cip).
// Left out: OCA's HTML pages and public copies (OTT's windows are phase 3), the watch list file and the archive
// copies (OTT keeps each run's files in its own folder).
// Parity: test_scans runs it on the market of automate/tests/parity/cip_run_case.h and compares every file with
// the fixture oca_prod's own run() wrote (cip_run_gen.cpp).
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_CIP_RUN_H
#define OTT_SCANS_CIP_RUN_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "cip_signals.h"
#include "frame.h"
#include "providers.h"   // before universe.h (it uses providers::upper)
#include "universe.h"

namespace ott {
namespace scans {

// What a CIP run needs from the market (oca_prod cip_run.h MarketSource)
struct CipSource {
  virtual ~CipSource() = default;
  virtual std::vector<oca::py::Row> products() = 0;                                     // PRODUCT rows
  virtual std::vector<oca::py::Row> candles(const std::string &product, int hours) = 0;  // CANDLE rows (throws)
  virtual bool book(const std::string &product, oca::py::Row &out, std::string &err) = 0;
  virtual bool fear_greed(oca::py::Row &out) = 0;                                        // {date, value, label}
};

struct CipRunResult {
  std::string stamp, generated;          // Eastern time: 20261208_143000, 2026-12-08 14:30:00
  std::size_t universe = 0, analyzed = 0;
  std::map<std::string, std::string> failed;       // product -> why
  std::vector<oca::cip::Coin> daytrade;            // the day trade top 10
  std::vector<oca::cip::Coin> ranked;              // every analyzed coin, best first
  std::vector<oca::py::Row> universe_rows;
  std::string market_peak;                         // the market's peak window, in words
  std::map<std::string, std::vector<oca::py::Row>> gainers;   // 1h, 4h, 24h
  // OCA's report files: cip_daytrade_top10.csv, cip_daytrade_levels_24h.csv, cip_candidates.csv,
  // cip_gainers_<1h|4h|24h>.csv, cip_peak_hours.csv, cip_market.json, cip_universe.csv (OCA: archive only)
  std::map<std::string, std::string> files;
};

namespace detail {

// to_ohlcv: CANDLE rows -> the frame indexed by time (duplicates keep the last, sorted)
inline oca::cip::Frame frame_ohlcv(const std::vector<oca::py::Row> &rows, std::string &source) {
  std::map<std::int64_t, const oca::py::Row *> by;
  for(auto &r : rows) by[oca::records::parse_utc(r.s("start"))] = &r;
  oca::cip::Frame f;
  for(auto &kv : by) {
    f.time.push_back(kv.first);
    f.open.push_back(kv.second->f("open"));
    f.high.push_back(kv.second->f("high"));
    f.low.push_back(kv.second->f("low"));
    f.close.push_back(kv.second->f("close"));
    f.volume.push_back(kv.second->f("volume"));
  }
  source = rows.empty() ? "" : rows[0].s("source");
  return f;
}

inline const std::vector<std::string> &lead_columns() {
  static const std::vector<std::string> v = {
      "Product", "CIP_Score", "Action", "Direction", "Side", "Close", "Change_1h", "Change_4h", "Change_24h", "RVOL",
      "ATR_Pct", "RSI_14", "ADX_14", "Peak_Text", "Entry", "Stop", "Target_1", "Target_2", "Reasons",
      "Activity_Score", "Setup_Score", "Direction_Score"};
  return v;
}

inline std::string fmt_local(std::int64_t t, bool stamp) {   // US Eastern: 20261208_143000 / 2026-12-08 14:30:00
  oca::clock::Local l = oca::clock::to_et(t);
  char b[40];
  if(stamp) std::snprintf(b, sizeof(b), "%04d%02u%02u_%02d%02d%02d", l.year, l.month, l.day, l.hour, l.minute, l.second);
  else std::snprintf(b, sizeof(b), "%04d-%02u-%02u %02d:%02d:%02d", l.year, l.month, l.day, l.hour, l.minute, l.second);
  return b;
}

inline oca::cip::J status_json(const oca::cip::PeakStatus &s) {
  using oca::cip::J;
  using oca::py::Value;
  J d = J::dict();
  d.set("state", J::val(Value::str(s.state)));
  if(s.state == "none") return d;
  J w = J::dict();
  w.set("start_how", J::val(Value::integer(s.window.start_how)));
  w.set("end_how", J::val(Value::integer(s.window.end_how)));
  w.set("hours", J::val(Value::integer(s.window.hours)));
  w.set("start", J::val(Value::str(s.window.start)));
  w.set("end", J::val(Value::str(s.window.end)));
  w.set("activity", J::val(Value::number(s.window.activity)));
  w.set("ret_pct", J::val(Value::number(s.window.ret_pct)));
  w.set("up_frac", J::val(Value::number(s.window.up_frac)));
  d.set("window", w);
  if(s.state == "in") d.set("hours_left", J::val(Value::integer(s.hours_left)));
  else d.set("hours_until", J::val(Value::integer(s.hours_until)));
  return d;
}

inline std::vector<oca::py::Row> profile_rows(const oca::cip::Profile &p) {
  using oca::py::Value;
  static const char *days[] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"};
  std::vector<oca::py::Row> rows;
  auto R = [&](double x) { return Value::number(oca::cip::np_round(x, 4)); };
  for(int k = 0; k < 168; k++) {
    oca::py::Row r;
    r["how"] = Value::integer(k);
    r["day"] = Value::str(days[k / 24]);
    r["hour"] = Value::integer(k % 24);
    r["label"] = Value::str(oca::clock::how_label(k));
    r["n"] = Value::integer(p.n[k]);
    r["quote_volume"] = R(p.quote_volume[k]);
    r["range_pct"] = R(p.range_pct[k]);
    r["ret_pct"] = R(p.ret_pct[k]);
    r["up_frac"] = R(p.up_frac[k]);
    r["vol_index"] = R(p.vol_index[k]);
    r["range_index"] = R(p.range_index[k]);
    r["activity"] = R(p.activity[k]);
    rows.push_back(r);
  }
  return rows;
}

}  // namespace detail

// The whole run. products: pairs to analyze besides the screen's (BTC-USD, ...). log: the run's messages.
inline CipRunResult cip_run(const std::vector<std::string> &products, const oca::cip::Settings &st, CipSource &src,
                            std::int64_t now, const std::function<void(const std::string &)> &log) {
  using namespace oca::cip;
  using oca::py::Row;
  using oca::py::Value;
  CipRunResult res;
  res.stamp = detail::fmt_local(now, true);
  res.generated = detail::fmt_local(now, false);

  std::vector<Row> snapshot;
  try {
    snapshot = snapshot_frame(src.products());
  } catch(const std::exception &e) {
    log(std::string("no snapshot from any source: ") + e.what());
  }
  std::vector<Row> universe = build_universe(snapshot, st);
  res.universe = universe.size();
  res.universe_rows = universe;
  std::map<std::string, Row> snaps;
  for(auto &r : universe) snaps.emplace(r.s("Product"), r);
  for(auto &r : snapshot) snaps.emplace(r.s("product_id"), r);   // setdefault
  std::vector<std::string> symbols, order;
  for(auto &p : products) order.push_back(p);
  for(auto &p : st.always) order.push_back(p);
  for(std::size_t i = 0; i < universe.size() && static_cast<int>(i) < st.candidates; i++) order.push_back(universe[i].s("Product"));
  std::set<std::string> seen;
  for(auto &p : order)
    if(seen.insert(p).second) symbols.push_back(p);
  std::string source = universe.empty() ? "none" : universe[0].s("source");
  log("run " + res.stamp + ": " + std::to_string(universe.size()) + " coins pass the screen (" + source +
      "), analyzing " + std::to_string(symbols.size()));

  std::vector<Coin> rows;
  std::vector<Profile> profiles;
  for(auto &p : symbols) {
    try {
      auto it = snaps.find(p);
      Row empty;
      std::vector<Row> candles;
      try {
        candles = src.candles(p, st.hourly_days * 24);
      } catch(const std::exception &e) {
        throw std::runtime_error(std::string("data: ") + e.what());
      }
      std::string csource;
      Frame h = detail::frame_ohlcv(candles, csource);
      if(static_cast<int>(h.size()) < st.min_bars)
        throw std::runtime_error("data: only " + std::to_string(h.size()) + " hourly bars, need at least " +
                                 std::to_string(st.min_bars));
      Coin c = cip_coin(p, h, it == snaps.end() ? empty : it->second, st, now, csource);
      Frame hi = h;
      calculate_indicators(hi, true);
      profiles.push_back(build_profile(hi));
      rows.push_back(c);
    } catch(const std::exception &e) {
      std::string w = e.what();
      bool data = w.rfind("data: ", 0) == 0;
      if(data) w = w.substr(6);
      res.failed[p] = w;
      log(p + (data ? ": skipped - " : ": failed: ") + w);
    }
  }
  res.analyzed = rows.size();
  if(rows.empty()) {
    log("no coin could be analyzed");
    return res;
  }

  Profile profile = market_profile(profiles);
  Row market;
  market["Session"] = str(oca::clock::primary_session(now));
  J mj = J::dict();
  mj.set("Session", J::val(str(oca::clock::primary_session(now))));
  J sess = J::list();
  for(auto &s : oca::clock::sessions_at(now)) sess.push(J::val(str(s)));
  mj.set("Sessions", sess);
  for(auto &c : rows)
    if(c.r.s("Product") == BTC) {
      market["BTC_Change_24h"] = *c.r.get("Change_24h");
      mj.set("BTC_Change_24h", J::val(*c.r.get("Change_24h")));
      mj.set("BTC_Price", J::val(*c.r.get("Close")));
      break;
    }
  Row fg;
  if(src.fear_greed(fg)) {
    J f = J::dict();
    for(auto &kv : fg.kv) f.set(kv.first, J::val(kv.second));
    mj.set("Fear_Greed", f);
  } else {
    log("Fear & Greed unavailable");
    mj.set("Fear_Greed", J::val(Value::null()));
  }
  auto mwin = peak_windows(profile, st.peak_threshold);
  PeakStatus mstatus = window_status(mwin, now);
  std::string mpeak = window_text(mstatus);
  res.market_peak = mpeak.empty() ? "none above the threshold" : mpeak;
  mj.set("Market_Peak", J::val(str(res.market_peak)));
  mj.set("Market_Peak_Status", detail::status_json(mstatus));

  // the candidates, best first (CIP_Score down, Product up), lead columns first
  std::vector<Coin> sorted = rows;
  std::stable_sort(sorted.begin(), sorted.end(), [](const Coin &a, const Coin &b) {
    double x = a.r.f("CIP_Score"), y = b.r.f("CIP_Score");
    if(x != y) return x > y;
    return a.r.s("Product") < b.r.s("Product");
  });
  res.ranked = sorted;
  std::vector<Row> crow;
  for(auto &c : rows) crow.push_back(c.r);   // the column order of DataFrame(rows): first seen, in run order
  std::vector<std::string> all = columns_of(crow), cols;
  std::set<std::string> lead(detail::lead_columns().begin(), detail::lead_columns().end()),
      drop = {"Peak_Status", "Warnings", "Exit_Rules", "_windows", "_closes", "_blocks"};
  std::set<std::string> have(all.begin(), all.end());
  for(auto &c : detail::lead_columns())
    if(have.count(c)) cols.push_back(c);
  for(auto &c : all)
    if(!lead.count(c) && !drop.count(c)) cols.push_back(c);

  BookFn bookfn = [&](const std::string &p, Row &b, std::string &err) { return src.book(p, b, err); };
  DayTradeList dt = build(rows, st.book ? bookfn : BookFn(), st, now, market, log);
  res.daytrade = dt.keep;
  res.files["cip_daytrade_top10.csv"] = to_csv(to_frame(dt.keep), CSV_COLUMNS());
  res.files["cip_daytrade_levels_24h.csv"] = to_csv(blocks_frame(dt.keep), BLOCK_COLUMNS());

  // gainers: 24 h from the whole universe, 1 h and 4 h from the analyzed coins
  std::string session = oca::clock::primary_session(now);
  std::vector<Row> analyzed;
  for(auto &c : sorted) {
    Row x;
    for(auto &kv : c.r.kv) x[kv.first == "Close" ? "Price" : kv.first] = kv.second;
    x["Session"] = str(session);
    analyzed.push_back(x);
  }
  res.gainers["1h"] = gainers(analyzed, "Change_1h", st.gainers_top, st.gainers_min_change / 4);
  res.gainers["4h"] = gainers(analyzed, "Change_4h", st.gainers_top, st.gainers_min_change / 2);
  res.gainers["24h"] = universe_gainers(universe, st.gainers_top, st.gainers_min_change);
  for(const char *k : {"1h", "4h", "24h"}) {
    res.files[std::string("cip_gainers_") + k + ".csv"] = to_csv(res.gainers[k], GAINER_COLUMNS());
    log(std::string("gainers ") + k + ": " + std::to_string(res.gainers[k].size()) + " coins");
  }

  static const std::vector<std::string> pcols = {"how", "day", "hour", "label", "n", "quote_volume", "range_pct", "ret_pct",
                                                 "up_frac", "vol_index", "range_index", "activity"};
  res.files["cip_peak_hours.csv"] = to_csv(detail::profile_rows(profile), pcols);
  mj.set("Generated", J::val(str(res.generated)));
  mj.set("Trading_Day", J::val(str(oca::clock::day_string(dt.day))));
  mj.set("Weekend", J::val(Value::boolean(dt.weekend)));
  mj.set("Flatten_Time", J::val(str(st.flatten_time)));
  res.files["cip_market.json"] = json_dumps(clean(mj), 2);

  std::vector<Row> srows;
  for(auto &c : sorted) srows.push_back(c.r);
  res.files["cip_candidates.csv"] = to_csv(srows, cols);
  if(!universe.empty()) res.files["cip_universe.csv"] = to_csv(universe, columns_of(universe));
  log("run " + res.stamp + " finished: " + std::to_string(rows.size()) + " analyzed, " +
      std::to_string(res.failed.size()) + " failed");
  return res;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_CIP_RUN_H
