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
// picks.cpp: the scan picks, their windows and their outcome labels (picks.h)
// ----------------------------------------------------------- //
#include "picks.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <set>

#include "calendar.h"

namespace ott::review {

namespace {

using oj = nlohmann::ordered_json;
constexpr std::int64_t kNs = 1000000000LL;
constexpr std::int64_t kDay = 86400;

// A number field: a number, or a numeric string; d when absent
double num(const oj &j, const char *k, double d = 0) {
  if(!j.is_object() || !j.contains(k)) return d;
  const oj &v = j[k];
  if(v.is_number()) return v.get<double>();
  if(v.is_string()) {
    const std::string s = v.get<std::string>();
    char *end = nullptr;
    double x = std::strtod(s.c_str(), &end);
    if(end && end != s.c_str()) return x;
  }
  return d;
}
std::string str(const oj &j, const char *k) {
  if(!j.is_object() || !j.contains(k)) return "";
  const oj &v = j[k];
  return v.is_string() ? v.get<std::string>() : v.is_null() ? "" : v.dump();
}
std::string lower(std::string s) {
  for(char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::int64_t et_at(const std::string &day, int hour, int minute) {
  ooa::Date d;
  if(!ooa::parse_date(day, d)) return 0;
  return ooa::eastern_to_utc(d, hour, minute) / kNs;
}
std::string et_day(std::int64_t t) { return ooa::date_text(ooa::utc_to_eastern_date(t * kNs)); }

void finish(Pick &p) {
  p.day = et_day(p.t);
  p.at = eastern_text(p.t);
  p.id = p.method + "|" + p.day + "|" + p.symbol + "|" + p.side;
}

bool usable(const Pick &p) {
  if(p.symbol.empty() || p.entry <= 0 || p.stop <= 0 || p.target_1 <= 0) return false;
  if(p.side == "long") return p.stop < p.entry && p.target_1 > p.entry;
  return p.stop > p.entry && p.target_1 < p.entry;
}

// OSA's SIP: the day list, this session's list, the short list. The window: from the scan (or the session's start
// for a past day's run) to the session's end (pre-market and regular: 16:00; after hours: 20:00).
void sip_picks(const oj &s, std::int64_t now, std::vector<Pick> &out) {
  const std::string day = str(s, "session_day"), phase = str(s, "phase");
  const int sh = phase == "pre" ? 4 : phase == "post" ? 16 : 9, sm = phase == "regular" || phase.empty() ? 30 : 0;
  const std::int64_t start = et_at(day, sh, sm), end = et_at(day, phase == "post" ? 20 : 16, 0);
  std::int64_t t = now;
  if(et_day(now) != day || now < start || now >= end) t = start;   // a past (or early) run: from the session's start
  std::set<std::string> seen;
  auto add = [&](Pick p) {
    p.method = "sip";
    p.asset = "stock";
    p.t = t;
    p.interval = "5m";
    p.fill_by = end;
    p.end = end;
    finish(p);
    if(usable(p) && seen.insert(p.id).second && p.t < p.end) out.push_back(p);
  };
  for(const char *list : {"daytrade", "session"}) {
    if(!s.contains(list) || !s[list].is_array()) continue;
    for(const auto &r : s[list]) {
      Pick p;
      p.symbol = str(r, "Ticker");
      p.side = lower(str(r, "Side"));
      if(p.side != "short") p.side = "long";
      p.action = str(r, "Action");
      p.score = num(r, "SIP_Score");
      p.entry = num(r, "Entry");
      p.stop = num(r, "Stop");
      p.target_1 = num(r, "Target_1");
      p.target_2 = num(r, "Target_2");
      add(p);
    }
  }
  if(s.contains("shorts") && s["shorts"].is_array())
    for(const auto &r : s["shorts"]) {
      Pick p;
      p.symbol = str(r, "Ticker");
      p.side = "short";
      p.action = "SHORT";
      p.score = num(r, "Short_Score");
      p.entry = num(r, "Short_Entry");
      p.stop = num(r, "Stop_Cover");
      p.target_1 = num(r, "Cover_Target_1");
      p.target_2 = num(r, "Cover_Target_2");
      add(p);
    }
}

// OCA's CIP: the day trade list. The window: 6 hours to fill, 24 hours in all (crypto trades around the clock).
void cip_picks(const oj &s, std::int64_t now, std::vector<Pick> &out) {
  std::string g = str(s, "generated");
  std::replace(g.begin(), g.end(), ' ', 'T');
  std::int64_t t = now;
  if(!g.empty() && eastern_seconds(g, t) == false) t = now;
  std::set<std::string> seen;
  if(!s.contains("daytrade") || !s["daytrade"].is_array()) return;
  for(const auto &r : s["daytrade"]) {
    Pick p;
    p.method = "cip";
    p.asset = "crypto";
    p.symbol = str(r, "Product");
    p.side = lower(str(r, "Side")) == "short" ? "short" : "long";
    p.action = str(r, "Action");
    p.score = num(r, "CIP_Score");
    p.entry = num(r, "Entry");
    p.stop = num(r, "Stop");
    p.target_1 = num(r, "Target_1");
    p.target_2 = num(r, "Target_2");
    p.t = t;
    p.interval = "5m";
    p.fill_by = t + 6 * 3600;
    p.end = t + kDay;
    finish(p);
    if(usable(p) && seen.insert(p.id).second) out.push_back(p);
  }
}

// OSA's TAM swing and FAM long hold plans: the entry zone by the plan's buy-by day (a week when it has none), the
// closing stop, Sell 1 and Sell 2; over after 6 weeks (swing) or 26 weeks (long). Daily bars, from the next day.
void hold_picks(const oj &s, const std::string &method, std::int64_t now, std::vector<Pick> &out) {
  if(!s.contains("picks") || !s["picks"].is_array()) return;
  for(const auto &k : s["picks"]) {
    if(!str(k, "error").empty() || !k.contains("plan") || !k["plan"].is_object()) continue;
    const oj &pl = k["plan"];
    Pick p;
    p.method = method;
    p.asset = "stock";
    p.symbol = str(k, "ticker");
    p.side = "long";
    p.action = str(pl, "status");
    if(k.contains("row")) p.score = num(k["row"], "Score");
    p.entry = num(pl, "entry_high");
    p.entry_low = num(pl, "entry_low");
    if(p.entry <= 0) p.entry = num(pl, "entry");
    p.stop = num(pl, "stop");
    if(pl.contains("targets") && pl["targets"].is_array()) {
      if(pl["targets"].size() > 0) p.target_1 = num(pl["targets"][0], "price");
      if(pl["targets"].size() > 1) p.target_2 = num(pl["targets"][1], "price");
    }
    p.stop_on_close = true;
    p.interval = "1d";
    p.t = now;
    std::string by = str(pl, "entry_by");
    p.fill_by = by.size() >= 10 ? et_at(by.substr(0, 10), 16, 0) : 0;
    if(p.fill_by <= now) p.fill_by = now + 7 * kDay;
    p.end = now + (method == "long" ? 182 : 42) * kDay;
    finish(p);
    if(usable(p)) out.push_back(p);
  }
}

// The day a daily bar is for: providers stamp it at UTC midnight, Eastern midnight or the open
std::string bar_day(std::int64_t t) { return ooa::date_text(ooa::civil_from_days((t + 6 * 3600) / kDay)); }

}  // namespace

std::string eastern_text(std::int64_t t) { return ooa::eastern_iso(t * kNs); }

bool eastern_seconds(const std::string &text, std::int64_t &t) {
  ooa::Timestamp ts = 0;
  if(text.size() < 16 || !ooa::parse_time(text, ts)) return false;
  t = ts / kNs;
  return true;
}

bool picks_from_scan(const oj &scan, std::int64_t now, std::vector<Pick> &out, std::string &error) {
  const std::string schema = scan.is_object() ? str(scan, "schema") : "";
  if(schema == "ott_scan_sip/1") sip_picks(scan, now, out);
  else if(schema == "ott_scan_cip/1") cip_picks(scan, now, out);
  else if(schema == "ott_scan_swing/1") hold_picks(scan, "swing", now, out);
  else if(schema == "ott_scan_long/1") hold_picks(scan, "long", now, out);
  else {
    error = "not a scan answer (" + (schema.empty() ? std::string("no schema") : schema) +
            "): give `ott scan sip|cip|swing|long --json`";
    return false;
  }
  return true;
}

oj pick_json(const Pick &p) {
  oj j = {{"id", p.id}, {"day", p.day}, {"at", p.at}, {"t", p.t}, {"method", p.method}, {"asset", p.asset},
          {"symbol", p.symbol}, {"side", p.side}, {"action", p.action}, {"score", p.score}, {"entry", p.entry}};
  if(p.entry_low > 0) j["entry_low"] = p.entry_low;
  j["stop"] = p.stop;
  j["target_1"] = p.target_1;
  j["target_2"] = p.target_2;
  if(p.stop_on_close) j["stop_on_close"] = true;
  j["interval"] = p.interval;
  j["fill_by"] = p.fill_by;
  j["end"] = p.end;
  return j;
}

bool pick_from_json(const nlohmann::json &j, Pick &p) {
  if(!j.is_object() || !j.contains("id") || !j.contains("symbol")) return false;
  p.id = j.value("id", "");
  p.day = j.value("day", "");
  p.at = j.value("at", "");
  p.t = j.value("t", (std::int64_t)0);
  p.method = j.value("method", "");
  p.asset = j.value("asset", "stock");
  p.symbol = j.value("symbol", "");
  p.side = j.value("side", "long");
  p.action = j.value("action", "");
  p.score = j.value("score", 0.0);
  p.entry = j.value("entry", 0.0);
  p.entry_low = j.value("entry_low", 0.0);
  p.stop = j.value("stop", 0.0);
  p.target_1 = j.value("target_1", 0.0);
  p.target_2 = j.value("target_2", 0.0);
  p.stop_on_close = j.value("stop_on_close", false);
  p.interval = j.value("interval", "5m");
  p.fill_by = j.value("fill_by", (std::int64_t)0);
  p.end = j.value("end", (std::int64_t)0);
  return !p.id.empty() && !p.symbol.empty();
}

oj outcome_json(const Outcome &o) {
  auto r4 = [](double x) { return std::round(x * 10000) / 10000; };
  return {{"id", o.id}, {"result", o.result}, {"filled_at", o.filled_at}, {"fill", o.fill}, {"exit_at", o.exit_at},
          {"exit", o.exit}, {"r", r4(o.r)}, {"mfe", r4(o.mfe)}, {"mae", r4(o.mae)}, {"minutes", std::round(o.minutes)},
          {"bars", o.bars}, {"labeled", o.labeled}};
}

bool outcome_from_json(const nlohmann::json &j, Outcome &o) {
  if(!j.is_object() || !j.contains("id") || !j.contains("result")) return false;
  o.id = j.value("id", "");
  o.result = j.value("result", "");
  o.filled_at = j.value("filled_at", "");
  o.exit_at = j.value("exit_at", "");
  o.fill = j.value("fill", 0.0);
  o.exit = j.value("exit", 0.0);
  o.r = j.value("r", 0.0);
  o.mfe = j.value("mfe", 0.0);
  o.mae = j.value("mae", 0.0);
  o.minutes = j.value("minutes", 0.0);
  o.bars = j.value("bars", 0);
  o.labeled = j.value("labeled", "");
  return !o.id.empty();
}

bool label_pick(const Pick &p, std::vector<Bar5> bars, std::int64_t now, Outcome &out) {
  const bool daily = p.interval == "1d";
  const bool lng = p.side != "short";
  std::sort(bars.begin(), bars.end(), [](const Bar5 &x, const Bar5 &y) { return x.t < y.t; });
  std::vector<Bar5> in;
  for(const Bar5 &b : bars) {
    if(b.h <= 0 || b.l <= 0) continue;
    if(daily ? bar_day(b.t) <= p.day : b.t < p.t) continue;   // a daily plan starts the next day
    if(b.t >= p.end) break;
    in.push_back(b);
  }
  out = Outcome();
  out.id = p.id;
  out.labeled = eastern_text(now);
  const double risk = std::fabs(p.entry - p.stop);
  if(risk <= 0) return false;
  // the fill
  std::size_t i = 0;
  for(; i < in.size(); i++) {
    const Bar5 &b = in[i];
    if(b.t >= p.fill_by) {
      i = in.size();
      break;
    }
    if(lng ? b.l <= p.entry : b.h >= p.entry) {
      out.fill = lng ? std::min(p.entry, b.o) : std::max(p.entry, b.o);
      out.filled_at = eastern_text(b.t);
      break;
    }
  }
  if(i >= in.size()) {   // no fill: settled once the fill window is over and a bar after it was seen (or now is past)
    if(now < p.fill_by || in.empty()) return false;
    out.result = "no_fill";
    out.bars = (int)in.size();
    return true;
  }
  const std::int64_t fill_t = in[i].t;
  const double sgn = lng ? 1 : -1;
  auto rr = [&](double px) { return sgn * (px - out.fill) / risk; };
  double stop = p.stop;
  bool hit1 = false;
  out.mfe = out.mae = 0;
  for(std::size_t k = i; k < in.size(); k++) {
    const Bar5 &b = in[k];
    out.bars = (int)(k - i + 1);
    const double fav = lng ? b.h : b.l, adv = lng ? b.l : b.h;
    // the stop first (a closing stop: the close; on the fill bar only what came after the fill can count)
    const double stop_px = p.stop_on_close && !hit1 ? b.c : adv;
    if(lng ? stop_px <= stop : stop_px >= stop) {
      double px = stop;
      if(k > i && !p.stop_on_close && (lng ? b.o < stop : b.o > stop)) px = b.o;   // a gap through the stop
      if(p.stop_on_close && !hit1) px = b.c;
      out.mae = std::min(out.mae, rr(adv));
      out.mfe = std::max(out.mfe, rr(fav));
      out.exit = hit1 ? p.target_1 : px;
      out.result = hit1 ? "t1" : "stop";
      out.exit_at = eastern_text(b.t);
      out.r = rr(out.exit);
      out.minutes = (b.t - fill_t) / 60.0;
      return true;
    }
    out.mae = std::min(out.mae, rr(adv));
    out.mfe = std::max(out.mfe, rr(fav));
    if(p.target_2 > 0 && (lng ? fav >= p.target_2 : fav <= p.target_2)) {
      out.exit = p.target_2;
      out.result = "t2";
      out.exit_at = eastern_text(b.t);
      out.r = rr(out.exit);
      out.minutes = (b.t - fill_t) / 60.0;
      return true;
    }
    if(!hit1 && (lng ? fav >= p.target_1 : fav <= p.target_1)) {
      hit1 = true;
      stop = out.fill;   // break-even
      if(p.target_2 <= 0) {   // no second target: the trade ends at target 1
        out.exit = p.target_1;
        out.result = "t1";
        out.exit_at = eastern_text(b.t);
        out.r = rr(out.exit);
        out.minutes = (b.t - fill_t) / 60.0;
        return true;
      }
    }
  }
  if(now < p.end) return false;   // still open: wait for the window's end
  const Bar5 &last = in.back();
  out.result = hit1 ? "t1" : "open";
  out.exit = hit1 ? p.target_1 : last.c;
  out.exit_at = eastern_text(last.t);
  out.r = rr(out.exit);
  out.minutes = (last.t - fill_t) / 60.0;
  return true;
}

std::vector<nlohmann::json> read_jsonl(const std::string &path) {
  std::vector<nlohmann::json> rows;
  std::ifstream in(std::filesystem::u8path(path));
  std::string line;
  while(std::getline(in, line)) {
    if(line.empty()) continue;
    auto j = nlohmann::json::parse(line, nullptr, false);
    if(!j.is_discarded() && j.is_object()) rows.push_back(std::move(j));
  }
  return rows;
}

bool append_jsonl(const std::string &path, const std::vector<oj> &rows, std::string &error) {
  if(rows.empty()) return true;
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::u8path(path).parent_path(), ec);
  std::ofstream f(std::filesystem::u8path(path), std::ios::app | std::ios::binary);
  for(const oj &r : rows) f << r.dump() << "\n";
  if(!f) {
    error = "cannot write " + path;
    return false;
  }
  return true;
}

}  // namespace ott::review
