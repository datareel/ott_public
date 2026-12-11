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
// Stocks in play (SIP), the run (docs/PLAN.md section 2.1, the sixth scan method ported): osa_prod's osa_sip_run
// (cpp/osa_sip_run/osa_sip_run.cpp main, stages select, score, lists, csv) step for step on a run inputs folder
// (meta.json with the settings, universe.csv, gainers.csv, news_hot.json, picks.json, bars.jsonl, inputs.json,
// corrections.json, bar_sources.json, the dtypes files): which stocks the run analyzes, one scored row per stock
// (the SIP score, direction, plan, reasons), the day trade lists (the day list and the session's list: the blended
// levels, the technical gate, the ETF rule, the regression's corrections, the entry style, the exit rules), the
// short day trade list (settings short_top > 0), the movers, and the CSV files OSA writes, byte for byte.
// It returns the files as text: OSA's stage files (selection.json, rows.jsonl, failed.json, daytrade.jsonl,
// session.jsonl, lists.json) and OSA's data folder files (screeners/sip/reports/...: the public file and its
// var/internal twin). Left out: the charts, the HTML pages, the watch list, the archive copies, the forecast cone.
// Parity: test_scans runs it on the inputs folder of automate/tests/parity/sip_run_case.h and compares every file
// with the fixture osa_prod's own osa_sip_run wrote on that folder (sip_run_gen.sh).
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_SIP_RUN_H
#define OTT_SCANS_SIP_RUN_H

#include <map>
#include <string>
#include <vector>

#include "sip_run_io.h"
#include "sip_run_select.h"
#include "sip_run_score.h"
#include "sip_run_lists.h"
#include "sip_run_outputs.h"
#include "sip_run_shorts.h"

namespace ott {
namespace scans {

struct SipRunResult {
  bool ok = false;
  std::string error;                          // why nothing was scored or the inputs could not be read
  siprun::Selection selection;
  std::vector<siprun::Row> scored;            // one row per analyzed stock (rows.jsonl)
  siprun::json failed = siprun::json::object();
  std::vector<siprun::Row> daytrade, session, shorts;   // the day list, the session list, the short list
  std::string phase, label, session_day;
  std::vector<std::string> log;
  std::map<std::string, std::string> files;   // OSA's file names -> text (see above)
};

// The run on one inputs folder (OSA's stages select -> csv)
inline SipRunResult sip_run(const std::string &inputs) {
  using namespace siprun;
  SipRunResult res;
  RunInputs in;
  std::string err;
  if(!in.load(inputs, err)) {
    res.error = err;
    return res;
  }
  res.selection = select(in);
  res.files["selection.json"] = selection_json(in, res.selection).dump(1) + "\n";
  use_market_tz();
  RunBars bars;
  if(!bars.load(inputs, err)) {
    res.error = err;
    return res;
  }
  json tin;
  std::string e2;
  if(!read_json(inputs + "/inputs.json", tin, e2) || !tin.is_object()) tin = json::object();
  osacore::Params p;
  try {
    p = params_from_settings(in.settings);
  } catch(const std::exception &e) {
    res.error = std::string("settings: ") + e.what();
    return res;
  }
  if(in.settings.contains("model_params") && in.settings["model_params"].is_object() &&
     in.settings["model_params"].contains("sip"))
    DT().load(in.settings["model_params"]["sip"]);
  int64_t now_ns = in.meta.contains("now_ns") && in.meta["now_ns"].is_number() ? in.meta["now_ns"].get<int64_t>() : 0;
  int64_t now_wall_ns = in.meta.contains("now_wall_ns") && in.meta["now_wall_ns"].is_number()
                            ? in.meta["now_wall_ns"].get<int64_t>()
                            : now_ns;
  std::string rows;
  for(auto &sym : res.selection.symbols) {
    std::string why;
    json row = score_row(sym, in, bars, tin, res.selection, p, now_ns, now_wall_ns, why);
    if(row.is_null()) {
      res.failed[sym] = why;
      continue;
    }
    rows += row.dump() + "\n";
    res.scored.push_back(row);
  }
  res.files["rows.jsonl"] = rows;
  res.files["failed.json"] = res.failed.dump(1) + "\n";
  if(res.scored.empty()) {
    res.error = "no stock was scored (" + std::to_string(res.failed.size()) + " failed)";
    return res;
  }
  json hot = jbool(in.settings, "news_hot", true) ? in.news_hot : json::array();
  std::vector<json> picks = run_picks(in.picks, in.phase.empty() ? session_phase(in.now) : in.phase);
  std::vector<Row> scored = res.scored;
  for(auto &r : scored) {
    mark_news_hot(r, hot);
    mark_pick(r, picks);
  }
  std::vector<Row> results = results_rows(scored);
  json corr, srcs;
  if(!read_json(inputs + "/corrections.json", corr, e2) || !corr.is_object()) corr = json::object();
  if(!read_json(inputs + "/bar_sources.json", srcs, e2) || !srcs.is_object()) srcs = json::object();
  DTSettings S{in.settings};
  TechSettings ts = TechSettings::from(in.settings);
  Clock c = Clock::from(now_ns);
  BarsReader br{bars, srcs, S.text("bars_source", "auto"), S.text("intraday_period", "5d"), S.text("intraday_interval", "5m"),
                &tin, &p, jstr(in.settings, "history", "1y")};
  Lists L = build(results, S, ts, c, corr, br);
  std::string dl, sl;
  for(size_t i : L.keep) {
    Row r = L.day.rows[i];
    strip_private(r);
    dl += r.dump() + "\n";
  }
  for(size_t i : L.session_order) {
    Row r = L.session.rows[i];
    strip_private(r);
    sl += r.dump() + "\n";
  }
  json meta = {{"session_day", ymd_iso(L.session_day)}, {"label", L.label}, {"phase", L.phase},
               {"has_session", L.has_session}, {"day_picks", L.keep.size()}, {"session_picks", L.session_order.size()},
               {"pool", L.day.rows.size()}, {"premium_regime", L.premium_regime}};
  res.files["daytrade.jsonl"] = dl;
  res.files["session.jsonl"] = sl;
  res.files["lists.json"] = meta.dump(1) + "\n";
  res.phase = L.phase;
  res.label = L.label;
  res.session_day = ymd_iso(L.session_day);

  // the CSV files (OSA's data folder paths)
  const std::string rep = "screeners/sip/reports/";
  auto put_public = [&](const std::string &rel, const Table2 &t) {
    res.files["var/internal/" + rel] = to_csv(t);
    res.files[rel] = to_csv(public_table(t));
  };
  for(size_t i : L.keep) res.daytrade.push_back(L.day.rows[i]);
  for(size_t i : L.session_order) res.session.push_back(L.session.rows[i]);
  Table2 dt = dt_frame(res.daytrade);
  round4(dt);
  put_public(rep + "sip_daytrade_top10.csv", dt);
  if(L.has_session) {
    Table2 st = dt_frame(res.session);
    round4(st);
    put_public(rep + "sip_daytrade_top10_" + L.phase + ".csv", st);
  }
  json udt, gdt;
  if(!read_json(inputs + "/universe_dtypes.json", udt, e2)) udt = json::object();
  if(!read_json(inputs + "/gainers_dtypes.json", gdt, e2)) gdt = json::object();
  bool use_gainers = !in.gainers.empty() || L.phase == "post";
  Table2 mv = movers_table(use_gainers ? in.gainers : in.universe, use_gainers ? gdt : udt,
                           (int)S.num("movers_top", 25), S.num("movers_min_change", 0.02));
  if(mv.rows) put_public(rep + "sip_movers_" + L.phase + ".csv", mv);
  put_public(rep + "sip_candidates.csv", candidates_table(scored, results));
  if(!in.universe.empty()) res.files[rep + "sip_universe.csv"] = to_csv(screen_table(in.universe, udt));
  if(S.num("short_top", 0) > 0) {
    try {
      res.shorts = shorts::build(results, S, c, L.phase);
      std::string body = to_csv(shorts::frame(res.shorts));
      res.files[rep + "sip_daytrade_short_top10.csv"] = body;
      res.files[rep + "sip_daytrade_short_top10_" + L.phase + ".csv"] = body;
      res.log.push_back("short list: " + std::to_string(res.shorts.size()) + " picks");
    } catch(const std::exception &e) {
      res.log.push_back(std::string("short list failed: ") + e.what());
    }
  }
  res.ok = true;
  return res;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_SIP_RUN_H
