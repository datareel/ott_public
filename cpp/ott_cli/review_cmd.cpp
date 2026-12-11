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
// `ott review` and `ott replay` (review_cmd.h; docs/review.md)
// ----------------------------------------------------------- //
#include "review_cmd.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

#include "bar_cache.h"
#include "calendar.h"
#include "compare.h"
#include "http.h"
#include "picks.h"
#include "platform.h"
#include "scoreboard.h"
#include "sip_run.h"
#include "sources.h"
#include "trades.h"
#include "workspace.h"

namespace ott {
namespace cli {

namespace {

namespace fs = std::filesystem;
namespace rv = ott::review;
using oj = nlohmann::ordered_json;
constexpr std::int64_t kDay = 86400;

int fail(const std::string &why) {
  std::cerr << "ott: " << why << "\n";
  return 1;
}
std::int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
std::string today() { return ooa::date_text(ooa::utc_to_eastern_date(now_s() * 1000000000LL)); }
std::string day_minus(const std::string &day, int n) {
  ooa::Date d;
  if(!ooa::parse_date(day, d)) return day;
  return ooa::date_text(ooa::add_days(d, -n));
}
std::string pj(const std::string &a, const std::string &b) { return platform::path_join(a, b); }
std::string review_dir(const std::string &data, const char *what) { return pj(pj(data, "review"), what); }
std::string fmt(const char *f, double x) {
  char b[64];
  std::snprintf(b, sizeof b, f, x);
  return b;
}
std::string rtext(double r) { return (r >= 0 ? "+" : "") + fmt("%.2f", r) + "R"; }

// The days asked for: DAY | today | all (the first word after the subcommand), --days N (the last N days), --from /
// --to. False + why on a bad one.
bool day_range(const CmdArgs &a, std::size_t at, std::string &from, std::string &to, std::string &why) {
  from.clear();
  to.clear();
  if(a.has("from") || a.has("to")) {
    ooa::Date d;
    if(a.has("from") && !ooa::parse_date(a.get("from"), d)) return (why = "bad --from (YYYY-MM-DD)"), false;
    if(a.has("to") && !ooa::parse_date(a.get("to"), d)) return (why = "bad --to (YYYY-MM-DD)"), false;
    from = a.get("from");
    to = a.get("to");
    return true;
  }
  if(a.has("days")) {
    int n = std::atoi(a.get("days").c_str());
    if(n < 1) return (why = "--days is 1 or more"), false;
    to = today();
    from = day_minus(to, n - 1);
    return true;
  }
  const std::string w = a.pos.size() > at ? a.pos[at] : "all";
  if(w == "all") return true;
  if(w == "today") {
    from = to = today();
    return true;
  }
  ooa::Date d;
  if(!ooa::parse_date(w, d)) return (why = "a day is YYYY-MM-DD, today or all"), false;
  from = to = ooa::date_text(d);
  return true;
}
bool in_range(const std::string &day, const std::string &from, const std::string &to) {
  return (from.empty() || day >= from) && (to.empty() || day <= to);
}

// The store's day files in a range
std::vector<std::string> day_files(const std::string &dir, const std::string &from, const std::string &to) {
  std::vector<std::string> out;
  std::error_code ec;
  for(const auto &e : fs::directory_iterator(fs::u8path(dir), ec)) {
    const std::string n = e.path().filename().u8string();
    if(n.size() != 16 || n.substr(10) != ".jsonl") continue;
    if(in_range(n.substr(0, 10), from, to)) out.push_back(e.path().u8string());
  }
  std::sort(out.begin(), out.end());
  return out;
}
std::vector<rv::Pick> load_picks(const std::string &data, const std::string &from, const std::string &to) {
  std::vector<rv::Pick> out;
  std::set<std::string> seen;
  for(const auto &f : day_files(review_dir(data, "picks"), from, to))
    for(const auto &j : rv::read_jsonl(f)) {
      rv::Pick p;
      if(rv::pick_from_json(j, p) && seen.insert(p.id).second) out.push_back(p);
    }
  return out;
}
std::map<std::string, rv::Outcome> load_labels(const std::string &data, const std::string &from, const std::string &to) {
  std::map<std::string, rv::Outcome> out;
  for(const auto &f : day_files(review_dir(data, "labels"), from, to))
    for(const auto &j : rv::read_jsonl(f)) {
      rv::Outcome o;
      if(rv::outcome_from_json(j, o) && !out.count(o.id)) out[o.id] = o;
    }
  return out;
}

int emit(const oj &j) {
  std::cout << j.dump(1) << "\n";
  return 0;
}

// ---- record ----
bool keep_picks(const oj &scan, const std::string &data, std::int64_t now, oj &out, std::string &err) {
  std::vector<rv::Pick> picks;
  if(!rv::picks_from_scan(scan, now, picks, err)) return false;
  err = write_guard(data);
  if(!err.empty()) return false;
  std::map<std::string, std::vector<oj>> by_day;
  std::map<std::string, std::set<std::string>> kept;
  int skipped = 0;
  out = {{"schema", "ott_review_record/1"}, {"kept", oj::array()}, {"skipped", 0}};
  for(const rv::Pick &p : picks) {
    if(!kept.count(p.day)) {
      auto &ids = kept[p.day];
      for(const auto &j : rv::read_jsonl(pj(review_dir(data, "picks"), p.day + ".jsonl"))) ids.insert(j.value("id", ""));
    }
    if(!kept[p.day].insert(p.id).second) {
      skipped++;
      continue;
    }
    by_day[p.day].push_back(rv::pick_json(p));
    out["kept"].push_back(rv::pick_json(p));
  }
  for(const auto &kv : by_day)
    if(!rv::append_jsonl(pj(review_dir(data, "picks"), kv.first + ".jsonl"), kv.second, err)) return false;
  out["skipped"] = skipped;
  return true;
}

void print_kept(const oj &out) {
  const int skipped = out.value("skipped", 0);
  std::cout << "kept " << out["kept"].size() << " picks for the scoreboard" << (skipped ? " (" + std::to_string(skipped) + " already kept)" : "") << "\n";
  for(const auto &p : out["kept"])
    std::cout << "  " << p["at"].get<std::string>() << "  " << p["method"].get<std::string>() << "  "
              << p["symbol"].get<std::string>() << " " << p["side"].get<std::string>() << "  entry "
              << fmt("%.4g", p["entry"].get<double>()) << " stop " << fmt("%.4g", p["stop"].get<double>()) << " target "
              << fmt("%.4g", p["target_1"].get<double>()) << "\n";
}

int cmd_record(const CmdArgs &a, const std::string &data) {
  if(a.pos.size() < 2) return fail("review record FILE|- [--at YYYY-MM-DDTHH:MM]  (an `ott scan ... --json` answer)");
  std::stringstream ss;
  if(a.pos[1] == "-") ss << std::cin.rdbuf();
  else {
    std::ifstream f(fs::u8path(a.pos[1]), std::ios::binary);
    if(!f) return fail("cannot read " + a.pos[1]);
    ss << f.rdbuf();
  }
  oj scan = oj::parse(ss.str(), nullptr, false);
  if(scan.is_discarded()) return fail(a.pos[1] + ": not JSON");
  std::int64_t now = now_s();
  if(a.has("at") && !rv::eastern_seconds(a.get("at"), now)) return fail("bad --at (YYYY-MM-DDTHH:MM, Eastern)");
  oj out;
  std::string err;
  if(!keep_picks(scan, data, now, out, err)) return fail(err);
  if(a.has("json")) return emit(out);
  print_kept(out);
  return 0;
}

// ---- picks ----
int cmd_picks(const CmdArgs &a, const std::string &data) {
  std::string from, to, why;
  if(!day_range(a, 1, from, to, why)) return fail(why);
  const auto picks = load_picks(data, from, to);
  const auto labels = load_labels(data, from, to);
  if(a.has("json")) {
    oj out = {{"schema", "ott_picks/1"}, {"from", from}, {"to", to}, {"picks", oj::array()}};
    for(const auto &p : picks) {
      oj j = rv::pick_json(p);
      auto it = labels.find(p.id);
      j["outcome"] = it == labels.end() ? oj() : rv::outcome_json(it->second);
      out["picks"].push_back(std::move(j));
    }
    return emit(out);
  }
  if(picks.empty()) std::cout << "no picks kept" << (from.empty() ? "" : " from " + from + " to " + to) << " (ott review record)\n";
  else std::printf("%-19s %-6s %-10s %-5s %10s %10s %10s %10s  %s\n", "picked", "method", "symbol", "side", "entry", "stop",
                   "target 1", "target 2", "outcome");
  for(const auto &p : picks) {
    auto it = labels.find(p.id);
    std::string res = it == labels.end() ? "waiting" : it->second.result;
    if(it != labels.end() && res != "no_fill") res += " " + rtext(it->second.r);
    std::printf("%-19s %-6s %-10s %-5s %10.4g %10.4g %10.4g %10.4g  %s\n", p.at.c_str(), p.method.c_str(), p.symbol.c_str(),
                p.side.c_str(), p.entry, p.stop, p.target_1, p.target_2, res.c_str());
  }
  return 0;
}

// ---- label ----
int cmd_label(const CmdArgs &a, const std::string &data, data::KeyReader keys) {
  std::string from, to, why;
  if(!day_range(a, 1, from, to, why)) return fail(why);
  if(!a.has("days") && !a.has("from") && !a.has("to") && a.pos.size() < 2) from = day_minus(today(), 13);   // two weeks
  why = write_guard(data);
  if(!why.empty()) return fail(why);
  const auto picks = load_picks(data, from, to);
  const auto labels = load_labels(data, "", "");
  std::string err;
  data::BarCache cache;
  if(!cache.open(pj(pj(data, "cache"), "bars"), true, &err)) return fail(err);
  data::Sources src(pj(data, "sources"));
  if(!src.load(err)) return fail(err);
  src.set_keys(keys);
  data::TlsTransport net;
  data::Http http(net);
  data::Router rt(src, http, &cache);
  const bool cache_only = a.has("cache-only");
  const std::int64_t now = a.has("now") ? 0 : now_s();
  std::int64_t at = now;
  if(a.has("now") && !rv::eastern_seconds(a.get("now"), at)) return fail("bad --now");
  std::map<std::string, std::vector<oj>> by_day;
  oj out = {{"schema", "ott_review_label/1"}, {"labeled", oj::array()}, {"waiting", oj::array()}, {"failed", oj::array()}};
  for(const rv::Pick &p : picks) {
    if(labels.count(p.id)) continue;
    const std::int64_t iv = data::interval_seconds(p.interval);
    if(iv <= 0) continue;
    if(at < std::min(p.fill_by, p.end)) {   // nothing to judge yet
      out["waiting"].push_back(p.id);
      continue;
    }
    const std::int64_t f = p.interval == "1d" ? p.t - 3 * kDay : p.t - iv, t = std::min(p.end, at) + iv;
    std::vector<data::Bar> bars;
    if(cache_only) bars = cache.get(p.symbol, iv, f, t);
    else {
      data::BarRequest q;
      q.symbol = p.symbol;
      q.interval = p.interval;
      q.from = f;
      q.to = t;
      data::FetchNote note;
      data::Status st = rt.bars(q, bars, note, a.get("source"));
      if(!st.ok) {
        out["failed"].push_back({{"id", p.id}, {"error", st.error}});
        continue;
      }
    }
    std::vector<rv::Bar5> b5;
    for(const auto &b : bars) b5.push_back({b.t, b.o, b.h, b.l, b.c});
    rv::Outcome o;
    if(!rv::label_pick(p, b5, at, o)) {
      if(b5.empty()) out["failed"].push_back({{"id", p.id}, {"error", "no bars"}});
      else out["waiting"].push_back(p.id);
      continue;
    }
    by_day[p.day].push_back(rv::outcome_json(o));
    oj j = rv::outcome_json(o);
    j["symbol"] = p.symbol;
    j["method"] = p.method;
    j["side"] = p.side;
    out["labeled"].push_back(j);
  }
  for(const auto &kv : by_day)
    if(!rv::append_jsonl(pj(review_dir(data, "labels"), kv.first + ".jsonl"), kv.second, err)) return fail(err);
  if(a.has("json")) return emit(out);
  for(const auto &j : out["labeled"]) {
    std::string r = j["result"].get<std::string>();
    std::cout << "  " << j["method"].get<std::string>() << " " << j["symbol"].get<std::string>() << " " << j["side"].get<std::string>()
              << ": " << r << (r == "no_fill" ? "" : " " + rtext(j["r"].get<double>())) << "\n";
  }
  for(const auto &j : out["failed"]) std::cout << "  " << j["id"].get<std::string>() << ": " << j["error"].get<std::string>() << "\n";
  std::cout << "labelled " << out["labeled"].size() << ", waiting " << out["waiting"].size() << ", failed " << out["failed"].size()
            << "\n";
  return out["failed"].empty() ? 0 : 2;
}

// ---- scoreboard ----
int cmd_scoreboard(const CmdArgs &a, const std::string &data, JournalFn journal) {
  std::string from, to, why;
  if(!day_range(a, 1, from, to, why)) return fail(why);
  oj entries = oj::array();
  int rc = journal("", entries);
  if(rc != 0 && rc != 2) return rc;
  const rv::Scoreboard sb = rv::build_scoreboard(load_picks(data, from, to), load_labels(data, "", ""),
                                                 rv::fills_from_journal(entries), from, to);
  if(a.has("json")) {
    emit(rv::scoreboard_json(sb));
    return rc;
  }
  std::cout << "Scoreboard" << (from.empty() ? ", every day" : ", " + from + " to " + to) << " (R: the move over the planned risk)\n";
  std::printf("%-6s %-5s %-6s %6s %6s %6s %4s %4s %5s %5s %8s %8s %8s %8s\n", "method", "side", "asset", "picks", "filled",
              "wait", "t1", "t2", "stop", "open", "hit %", "avg R", "MFE R", "MAE R");
  for(const auto &s : sb.rows)
    std::printf("%-6s %-5s %-6s %6d %6d %6d %4d %4d %5d %5d %8.1f %8.2f %8.2f %8.2f\n", s.method.c_str(), s.side.c_str(),
                s.asset.c_str(), s.picks, s.filled, s.picks - s.labeled, s.t1, s.t2, s.stop, s.open, s.hit_rate(), s.avg_r(),
                s.filled ? s.sum_mfe / s.filled : 0, s.filled ? s.sum_mae / s.filled : 0);
  if(sb.rows.empty()) std::cout << "  no picks (ott review record, then ott review label)\n";
  if(!sb.by_tag.empty()) {
    std::cout << "\nYour closed trades by tag:\n";
    for(const auto &b : sb.by_tag)
      std::printf("  %-16s %4d trades, %d won, net %s$%.2f\n", b.key.c_str(), b.trades, b.wins, b.net < 0 ? "-" : "", std::fabs(b.net));
  }
  if(!sb.missed.empty()) {
    std::cout << "\nMissed wins (a target reached, no trade that day):\n";
    for(const auto &m : sb.missed)
      std::cout << "  " << m.first.day << "  " << m.first.method << " " << m.first.symbol << " " << m.first.side << ": "
                << m.second.result << " " << rtext(m.second.r) << "\n";
  }
  std::cout << "Not financial advice: what past picks did is no promise of what the next ones will do.\n";
  return rc;
}

// ---- compare ----
// A platform's data folder: --osa-data (and so on), else $OSA_DATA, else ~/osa_data ("" when the name is "none")
std::string platform_dir(const CmdArgs &a, const std::string &name) {
  std::string up = name;
  std::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  std::string d = a.get(name + "-data");
  if(d.empty()) d = platform::env((up + "_DATA").c_str());
  if(d.empty()) d = platform::path_join(platform::home_dir(), name + "_data");
  return d == "none" ? "" : d;
}

std::set<std::string> csv_set(const std::string &s) {
  std::set<std::string> out;
  std::stringstream ss(s);
  std::string w;
  while(std::getline(ss, w, ','))
    if(!w.empty()) out.insert(w == "me" ? "you" : w);
  return out;
}

std::string money_text(double v) {
  char b[32];
  std::snprintf(b, sizeof b, "%s$%.2f", v < 0 ? "-" : "", std::fabs(v));
  return b;
}

int cmd_compare(const CmdArgs &a, const std::string &data, JournalFn journal) {
  (void)data;
  rv::CompareOptions o;
  std::string why;
  if(!a.has("from") && !a.has("to") && !a.has("days") && a.pos.size() < 2) {   // the last 30 days by default
    o.to = today();
    o.from = day_minus(o.to, 29);
  } else if(!day_range(a, 1, o.from, o.to, why)) {
    return fail(why);
  }
  o.period = a.has("period") ? a.get("period") : "week";
  if(o.period != "day" && o.period != "week" && o.period != "month" && o.period != "all")
    return fail("--period is day, week, month or all");
  o.platforms = csv_set(a.get("platform"));
  o.modes = csv_set(a.get("mode"));
  o.cores = csv_set(a.get("core"));
  for(const auto &p : o.platforms)
    if(p != "you" && p != "osa" && p != "oca" && p != "ooa") return fail("--platform takes osa, oca, ooa and me (comma separated)");
  for(const auto &m : o.modes)
    if(m != "virtual" && m != "paper") return fail("--mode takes virtual and paper (comma separated)");
  o.osa = platform_dir(a, "osa");
  o.oca = platform_dir(a, "oca");
  o.ooa = platform_dir(a, "ooa");
  oj entries = oj::array();
  int rc = 0;
  if(o.platforms.empty() || o.platforms.count("you")) {
    rc = journal("", entries);
    if(rc != 0 && rc != 2) return rc;
  }
  const rv::Comparison c = rv::compare_all(o, rv::fills_from_journal(entries));
  if(a.has("json")) {
    emit(rv::compare_json(c));
    return rc;
  }
  std::cout << "Compare, closed trades " << (o.from.empty() ? "every day" : o.from + " to " + o.to) << ", by " << o.period
            << " (you = the OTT journal; osa, oca, ooa = their virtual and paper logs, read only)\n";
  auto line = [](const rv::CompareRow &r, bool total) {
    const std::string who = r.platform + (r.core.empty() ? "" : "/" + r.core) + (r.mode.empty() ? "" : " " + r.mode);
    std::printf("%-10s %-34s %-18s %6d %6.1f %12s %10s %10s %6.2f %10s %10s\n", total ? "total" : r.period.c_str(),
                who.c_str(), total && r.strategy.empty() ? "(all)" : r.strategy.c_str(), r.s.trades, r.s.win_rate(),
                money_text(r.s.net).c_str(), money_text(r.s.avg_win()).c_str(), money_text(r.s.avg_loss()).c_str(),
                r.s.profit_factor(), money_text(r.s.expectancy()).c_str(), money_text(-r.s.max_drawdown).c_str());
  };
  std::printf("%-10s %-34s %-18s %6s %6s %12s %10s %10s %6s %10s %10s\n", "period", "who", "strategy", "trades", "win %",
              "net", "avg win", "avg loss", "PF", "expect", "max DD");
  for(const auto &r : c.rows) line(r, false);
  if(c.rows.empty()) std::cout << "  no closed trades in the range\n";
  if(!c.totals.empty()) {
    std::cout << "\nThe whole range:\n";
    for(const auto &r : c.totals) line(r, true);
  }
  for(const auto &w : c.warnings) std::cout << "note: " << w << "\n";
  std::cout << "Not financial advice: past trades, virtual or paper, are no promise of the next ones.\n";
  return rc;
}

// ---- import-bars ----
int cmd_import_bars(const CmdArgs &a, const std::string &data) {
  if(a.pos.size() < 2) return fail("review import-bars FILE  (an `ott fetch bars SYMBOL --json` answer, ott_bars/1)");
  std::ifstream f(fs::u8path(a.pos[1]), std::ios::binary);
  if(!f) return fail("cannot read " + a.pos[1]);
  std::stringstream ss;
  ss << f.rdbuf();
  auto j = nlohmann::json::parse(ss.str(), nullptr, false);
  if(j.is_discarded() || j.value("schema", "") != "ott_bars/1") return fail(a.pos[1] + ": not an ott_bars/1 answer");
  const std::string sym = j.value("symbol", ""), interval = j.value("interval", "");
  const std::int64_t iv = data::interval_seconds(interval);
  if(sym.empty() || iv <= 0) return fail(a.pos[1] + ": no symbol or a bad interval");
  std::vector<data::Bar> bars;
  for(const auto &b : j["bars"]) {
    if(!b.is_array() || b.size() < 5) continue;
    data::Bar x;
    x.t = b[0].get<std::int64_t>();
    x.o = b[1].get<double>();
    x.h = b[2].get<double>();
    x.l = b[3].get<double>();
    x.c = b[4].get<double>();
    x.v = b.size() > 5 ? b[5].get<double>() : 0;
    bars.push_back(x);
  }
  std::string why = write_guard(data), err;
  if(!why.empty()) return fail(why);
  data::BarCache cache;
  if(!cache.open(pj(pj(data, "cache"), "bars"), true, &err)) return fail(err);
  if(!cache.put(sym, iv, bars, j.value("source", "import"), now_s())) return fail("cannot write the bar cache");
  std::cout << "imported " << bars.size() << " " << interval << " bars of " << sym << " into the bar cache\n";
  return 0;
}

// ---- replay ----
std::vector<std::string> runs_of(const std::string &dir, const std::string &day) {
  std::vector<std::string> out;
  std::string compact = day.substr(0, 4) + day.substr(5, 2) + day.substr(8, 2);
  std::error_code ec;
  for(const auto &e : fs::directory_iterator(fs::u8path(dir), ec)) {
    if(!e.is_directory()) continue;
    const std::string n = e.path().filename().u8string();
    if(n.rfind(day, 0) == 0 || n.rfind(compact, 0) == 0) out.push_back(n);
  }
  std::sort(out.begin(), out.end());
  return out;
}

int cmd_replay(const CmdArgs &a, const std::string &data, JournalFn journal) {
  ooa::Date d;
  const std::string w = a.pos.size() > 1 ? a.pos[1] : "";
  if(w.empty() || (w != "today" && !ooa::parse_date(w, d))) return fail("replay DAY [--rerun] [--json]  (DAY: YYYY-MM-DD or today)");
  const std::string day = w == "today" ? today() : ooa::date_text(d);
  const auto picks = load_picks(data, day, day);
  const auto labels = load_labels(data, day, day);
  oj all = oj::array(), entries = oj::array();
  int rc = journal("", all);
  if(rc != 0 && rc != 2) return rc;
  for(const auto &e : all)
    if(e.value("time", std::string()).rfind(day, 0) == 0) entries.push_back(e);
  const rv::TradeBook book = rv::build_trades(rv::fills_from_journal(all), day);
  const std::string sip = pj(pj(data, "scans"), "sip");
  oj out = {{"schema", "ott_replay/1"}, {"day", day}, {"picks", oj::array()}, {"runs", oj::object()}, {"rerun", oj::array()},
            {"journal", entries}, {"trades", rv::trades_json(book, day)}};
  for(const auto &p : picks) {
    oj j = rv::pick_json(p);
    auto it = labels.find(p.id);
    j["outcome"] = it == labels.end() ? oj() : rv::outcome_json(it->second);
    out["picks"].push_back(std::move(j));
  }
  std::vector<std::string> inputs = runs_of(pj(sip, "inputs"), day), sip_runs, cip_runs = runs_of(pj(pj(data, "scans"), "cip"), day);
  for(const auto &r : runs_of(sip, day))
    if(r != "inputs") sip_runs.push_back(r);
  out["runs"] = {{"sip", sip_runs}, {"sip_inputs", inputs}, {"cip", cip_runs}};
  if(a.has("rerun")) {   // OSA's SIP run again on each saved inputs folder: the same picks as kept?
    std::set<std::string> kept;
    for(const auto &p : picks) kept.insert(p.id);
    for(const auto &stamp : inputs) {
      scans::SipRunResult r = scans::sip_run(pj(pj(sip, "inputs"), stamp));
      oj x = {{"inputs", stamp}};
      if(!r.ok) {
        x["error"] = r.error;
        out["rerun"].push_back(x);
        continue;
      }
      oj scan = {{"schema", "ott_scan_sip/1"}, {"session_day", r.session_day}, {"phase", r.phase},
                 {"daytrade", r.daytrade}, {"session", r.session}, {"shorts", r.shorts}};
      std::vector<rv::Pick> again;
      std::string err;
      rv::picks_from_scan(scan, 0, again, err);
      oj same = oj::array(), fresh = oj::array();
      for(const auto &p : again) (kept.count(p.id) ? same : fresh).push_back(p.symbol + " " + p.side);
      x["phase"] = r.phase;
      x["scored"] = r.scored.size();
      x["picks"] = again.size();
      x["same"] = same;
      x["new"] = fresh;
      out["rerun"].push_back(x);
    }
  }
  if(a.has("json")) {
    emit(out);
    return rc;
  }
  std::cout << "Replay of " << day << "\n\nPicks (" << picks.size() << "):\n";
  if(picks.empty()) std::cout << "  none kept\n";
  for(const auto &p : out["picks"]) {
    std::string res = p["outcome"].is_null() ? "waiting" : p["outcome"]["result"].get<std::string>();
    if(!p["outcome"].is_null() && res != "no_fill") res += " " + rtext(p["outcome"]["r"].get<double>());
    std::cout << "  " << p["at"].get<std::string>().substr(11, 5) << "  " << p["method"].get<std::string>() << " "
              << p["symbol"].get<std::string>() << " " << p["side"].get<std::string>() << ": " << res << "\n";
  }
  std::cout << "\nSaved scan runs: SIP " << sip_runs.size() << ", SIP inputs " << inputs.size() << ", CIP " << cip_runs.size() << "\n";
  for(const auto &x : out["rerun"]) {
    if(x.contains("error")) std::cout << "  rerun " << x["inputs"].get<std::string>() << ": " << x["error"].get<std::string>() << "\n";
    else
      std::cout << "  rerun " << x["inputs"].get<std::string>() << " (" << x["phase"].get<std::string>() << "): " << x["picks"]
                << " picks, " << x["same"].size() << " as kept, " << x["new"].size() << " new\n";
  }
  std::cout << "\nJournal (" << entries.size() << " entries):\n";
  for(const auto &e : entries) {
    std::string ev = e.value("event", ""), line = e.value("time", "").substr(11, 8) + "  " + ev;
    for(const char *k : {"symbol", "intent", "action", "qty", "price", "kind", "text", "reason"})
      if(e.contains(k)) line += std::string(" ") + k + "=" + (e[k].is_string() ? e[k].get<std::string>() : e[k].dump());
    std::cout << "  " << line << "\n";
  }
  const auto &m = book.summary;
  std::printf("\nTrades: %d closed, %d won, net %s$%.2f\n", m.trades, m.wins, m.net < 0 ? "-" : "", std::fabs(m.net));
  return rc;
}

}  // namespace

int record_scan(const nlohmann::ordered_json &scan, const std::string &data, bool quiet) {
  oj out;
  std::string err;
  if(!keep_picks(scan, data, now_s(), out, err)) return fail("record: " + err);
  if(!quiet) print_kept(out);
  return 0;
}

int review_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, JournalFn journal) {
  const std::string sub = a.pos.empty() ? "" : a.pos[0];
  if(sub == "replay") return cmd_replay(a, data, journal);
  if(sub == "record") return cmd_record(a, data);
  if(sub == "picks") return cmd_picks(a, data);
  if(sub == "label") return cmd_label(a, data, keys);
  if(sub == "scoreboard") return cmd_scoreboard(a, data, journal);
  if(sub == "import-bars") return cmd_import_bars(a, data);
  if(sub == "compare") return cmd_compare(a, data, journal);
  return fail("review record|picks|label|scoreboard|import-bars ...; replay DAY  (docs/review.md)");
}

}  // namespace cli
}  // namespace ott
