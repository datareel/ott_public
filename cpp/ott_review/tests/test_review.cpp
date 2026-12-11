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
// test_review: the round trips (ott_review/trades.h) on made-up journal entries; the picks, their outcome labels
// and the scoreboard (picks.h, scoreboard.h) on made-up scans and bars; the compare (compare.h) on made-up OSA, OCA and
// OOA logs in a scratch folder
// ----------------------------------------------------------- //
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>

#include "compare.h"
#include "picks.h"
#include "scoreboard.h"
#include "trades.h"

using namespace ott::review;
using oj = nlohmann::ordered_json;

static int g_fail = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    if(!(c)) {                                                      \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);      \
      g_fail++;                                                     \
    }                                                               \
  } while(0)
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }

static oj JFill(const char *time, long long ts, const char *sym, const char *intent, double qty, double price, double realized,
               double fee = 0, const char *id = "1") {
  return {{"time", time}, {"event", "fill"}, {"ts", ts}, {"order_id", id}, {"symbol", sym}, {"intent", intent}, {"qty", qty},
          {"price", price}, {"fee", fee}, {"realized", realized}};
}


static std::int64_t ET(const char *t) {
  std::int64_t s = 0;
  eastern_seconds(t, s);
  return s;
}
// a 5 minute bar n bars after 09:30 ET on 2026-12-09
static Bar5 B(int n, double o, double h, double l, double c) { return {ET("2026-12-09T09:30:00") + n * 300, o, h, l, c}; }
static Pick P(const char *sym, const char *side, double entry, double stop, double t1, double t2) {
  Pick p;
  p.method = "sip";
  p.asset = "stock";
  p.symbol = sym;
  p.side = side;
  p.entry = entry;
  p.stop = stop;
  p.target_1 = t1;
  p.target_2 = t2;
  p.interval = "5m";
  p.t = ET("2026-12-09T09:30:00");
  p.fill_by = p.end = ET("2026-12-09T16:00:00");
  p.day = "2026-12-09";
  p.id = std::string("sip|2026-12-09|") + sym + "|" + side;
  return p;
}

static void test_picks() {
  const std::int64_t later = ET("2026-12-10T12:00:00");
  // the scans' picks
  oj sip = {{"schema", "ott_scan_sip/1"}, {"session_day", "2026-12-09"}, {"phase", "regular"},
            {"daytrade", oj::array({{{"Ticker", "ALFA"}, {"Side", "long"}, {"Action", "BUY_PULLBACK"}, {"SIP_Score", 78.5},
                                     {"Entry", 23.9}, {"Stop", 23.1}, {"Target_1", 25.2}, {"Target_2", 26.4}},
                                    {{"Ticker", "BAD"}, {"Side", "long"}, {"Entry", 10}, {"Stop", 11}, {"Target_1", 12}}})},
            {"session", oj::array({{{"Ticker", "ALFA"}, {"Side", "long"}, {"Entry", 23.9}, {"Stop", 23.1}, {"Target_1", 25.2}}})},
            {"shorts", oj::array({{{"Ticker", "CHRL"}, {"Short_Score", 69}, {"Short_Entry", 8.6}, {"Stop_Cover", 9.05},
                                   {"Cover_Target_1", 7.9}, {"Cover_Target_2", 7.5}}})}};
  std::vector<Pick> v;
  std::string err;
  CHECK(picks_from_scan(sip, later, v, err));
  CHECK(v.size() == 2);   // ALFA once (the day and session lists), BAD's stop is over its entry, CHRL short
  CHECK(v[0].id == "sip|2026-12-09|ALFA|long" && v[0].at == "2026-12-09T09:30:00" && v[0].end == ET("2026-12-09T16:00:00"));
  CHECK(v[1].side == "short" && Near(v[1].stop, 9.05) && v[1].action == "SHORT");
  Pick back;
  CHECK(pick_from_json(nlohmann::json::parse(pick_json(v[1]).dump()), back) && back.id == v[1].id && Near(back.target_2, 7.5));
  oj swing = {{"schema", "ott_scan_swing/1"},
              {"picks", oj::array({{{"ticker", "ECHO"}, {"error", ""}, {"row", {{"Score", 74}}},
                                    {"plan", {{"status", "OPEN"}, {"entry_low", 118.5}, {"entry_high", 121.0}, {"entry_by", "2026-12-16"},
                                              {"stop", 109.8}, {"targets", oj::array({{{"price", 131.0}}, {{"price", 139.5}}})}}}}})}};
  v.clear();
  const std::int64_t rec = ET("2026-12-09T18:00:00");
  CHECK(picks_from_scan(swing, rec, v, err) && v.size() == 1);
  CHECK(v[0].method == "swing" && v[0].interval == "1d" && v[0].stop_on_close && Near(v[0].entry, 121) && Near(v[0].entry_low, 118.5));
  CHECK(v[0].fill_by == ET("2026-12-16T16:00:00") && v[0].end == rec + 42 * 86400);
  oj cip = {{"schema", "ott_scan_cip/1"}, {"generated", "2026-12-09 14:30:00"},
            {"daytrade", oj::array({{{"Product", "HTL-USD"}, {"Side", "long"}, {"CIP_Score", 72}, {"Entry", 1.21}, {"Stop", 1.17}, {"Target_1", 1.3}}})}};
  v.clear();
  CHECK(picks_from_scan(cip, later, v, err) && v.size() == 1 && v[0].asset == "crypto" && v[0].t == ET("2026-12-09T14:30:00"));
  CHECK(!picks_from_scan(oj{{"schema", "ott_trades/1"}}, later, v, err) && !err.empty());

  // the labels
  Outcome o;
  Pick a = P("ALFA", "long", 23.9, 23.1, 25.2, 26.4);
  std::vector<Bar5> bars = {B(0, 24.2, 24.3, 24.0, 24.1), B(1, 24.0, 24.1, 23.8, 24.0), B(2, 24.0, 25.3, 23.95, 25.0), B(3, 25.0, 26.5, 24.9, 26.2)};
  CHECK(label_pick(a, bars, later, o));
  CHECK(o.result == "t2" && Near(o.fill, 23.9) && Near(o.exit, 26.4) && Near(o.r, 2.5 / 0.8) && o.filled_at == "2026-12-09T09:35:00");
  CHECK(Near(o.minutes, 10) && o.mae <= 0);
  // target 1, then back to the fill: t1 (break-even stop), exit at target 1
  Pick c = P("CHRL", "short", 8.6, 9.05, 7.9, 7.5);
  bars = {B(0, 8.5, 8.7, 8.45, 8.6), B(1, 8.5, 8.55, 7.85, 7.95), B(2, 8.0, 8.65, 7.95, 8.6)};
  CHECK(label_pick(c, bars, later, o) && o.result == "t1" && Near(o.fill, 8.6) && Near(o.r, 0.7 / 0.45));
  // the stop, and a gap through it
  Pick s = P("STP", "long", 10, 9.5, 11, 0);
  bars = {B(0, 10.1, 10.2, 9.9, 10.0), B(1, 9.6, 9.7, 9.4, 9.5)};
  CHECK(label_pick(s, bars, later, o) && o.result == "stop" && Near(o.exit, 9.5) && Near(o.r, -1));
  bars = {B(0, 10.1, 10.2, 9.9, 10.0), B(1, 9.2, 9.3, 9.1, 9.2)};
  CHECK(label_pick(s, bars, later, o) && o.result == "stop" && Near(o.exit, 9.2) && Near(o.r, -1.6));
  // the stop and a target in the same bar: the stop
  bars = {B(0, 10.1, 11.2, 9.4, 10.0)};
  CHECK(label_pick(s, bars, later, o) && o.result == "stop");
  // no fill; and pending before the window's end
  bars = {B(0, 10.5, 10.6, 10.2, 10.4)};
  CHECK(label_pick(s, bars, later, o) && o.result == "no_fill");
  CHECK(!label_pick(s, bars, ET("2026-12-09T11:00:00"), o));
  // still open at the end: marked at the last close
  bars = {B(0, 10.1, 10.2, 9.9, 10.0), B(1, 10.0, 10.4, 9.8, 10.3)};
  CHECK(!label_pick(s, bars, ET("2026-12-09T11:00:00"), o));
  CHECK(label_pick(s, bars, later, o) && o.result == "open" && Near(o.r, 0.6) && Near(o.mfe, 0.8) && Near(o.mae, -0.4));
  // no bars: no label
  CHECK(!label_pick(s, {}, later, o));
  // a closing stop (the hold plans): a low under the stop with a close over it is not the stop
  Pick h = P("ECHO", "long", 121, 109.8, 131, 139.5);
  h.method = "swing";
  h.interval = "1d";
  h.stop_on_close = true;
  h.fill_by = ET("2026-12-16T16:00:00");
  h.end = ET("2027-01-20T16:00:00");
  auto D = [](const char *day, double o_, double hh, double l, double cc) { return Bar5{ET((std::string(day) + "T00:00:00").c_str()) + 5 * 3600 - 5 * 3600, o_, hh, l, cc}; };
  bars = {D("2026-12-09", 120, 122, 119, 121), D("2026-12-10", 122, 123, 120.5, 122), D("2026-12-11", 118, 119, 109, 112),
          D("2026-12-14", 112, 132, 111, 130), D("2026-12-15", 130, 140, 129, 139)};
  CHECK(label_pick(h, bars, ET("2027-02-01T12:00:00"), o));
  CHECK(o.result == "t2" && Near(o.fill, 121) && o.filled_at.substr(0, 10) == "2026-12-10");   // the pick day's bar is skipped

  // the scoreboard
  std::vector<Pick> picks = {a, c, s};
  std::map<std::string, Outcome> lab;
  label_pick(a, {B(1, 24.0, 24.1, 23.8, 24.0), B(3, 25.0, 26.5, 24.9, 26.2)}, later, lab[a.id]);
  label_pick(c, {B(0, 8.5, 8.7, 8.45, 8.6), B(1, 8.5, 8.55, 7.85, 7.95), B(2, 8.0, 8.65, 7.95, 8.6)}, later, lab[c.id]);
  oj tr = oj::array({JFill("2026-12-09T09:40:00", 1, "CHRL", "STO", 100, 8.6, 0), JFill("2026-12-09T10:00:00", 2, "CHRL", "BTC", 100, 7.9, 70)});
  Scoreboard sb = build_scoreboard(picks, lab, fills_from_journal(tr), "2026-12-09", "2026-12-09");
  CHECK(sb.rows.size() == 4);   // sip long, sip short, sip total, all
  CHECK(sb.rows[2].method == "sip" && sb.rows[2].side == "all" && sb.rows[2].picks == 3 && sb.rows[2].labeled == 2 && sb.rows[2].filled == 2);
  CHECK(Near(sb.rows[2].hit_rate(), 100) && Near(sb.rows[2].avg_r(), (2.5 / 0.8 + 0.7 / 0.45) / 2));
  CHECK(sb.pending.size() == 1 && sb.pending[0].symbol == "STP");
  CHECK(sb.missed.size() == 1 && sb.missed[0].first.symbol == "ALFA");   // CHRL was traded that day
  CHECK(sb.trips.size() == 1 && sb.by_tag.size() == 1 && sb.by_tag[0].key == "untagged");
  oj sj = scoreboard_json(sb);
  CHECK(sj["schema"] == "ott_scoreboard/1" && sj["rows"].size() == 4 && sj["missed"].size() == 1 && sj["trades"]["closed"] == 1);
  CHECK(build_scoreboard(picks, lab, {}, "2026-12-10", "").rows.empty());
}

// ---- compare: made-up logs in the formats OSA, OCA and OOA write ----
static void Put(const std::filesystem::path &p, const std::string &text) {
  std::filesystem::create_directories(p.parent_path());
  std::ofstream(p, std::ios::binary) << text;
}

static const CompareRow *FindTotal(const Comparison &c, const char *platform, const char *core) {
  for(const auto &r : c.totals)
    if(r.platform == platform && r.core == core && r.strategy.empty()) return &r;
  return nullptr;
}

static void test_compare() {
  namespace fs = std::filesystem;
  CHECK(period_key("2026-12-09", "week") == "2026-12-07");   // a Wednesday: its Monday
  CHECK(period_key("2026-12-07", "week") == "2026-12-07");
  CHECK(period_key("2026-12-13", "week") == "2026-12-07");   // a Sunday
  CHECK(period_key("2027-01-01", "week") == "2026-12-28");
  CHECK(period_key("2026-12-09", "month") == "2026-12" && period_key("2026-12-09", "day") == "2026-12-09");
  CHECK(period_key("2026-12-09", "all") == "all");

  std::vector<Fill> f(3);
  f[0].symbol = f[1].symbol = f[2].symbol = "X";
  f[0].qty = 10, f[0].price = 2;
  f[1].qty = 10, f[1].price = 4;    // average 3
  f[2].qty = -25, f[2].price = 5;   // closes 20 (+40), opens 5 short
  price_realized(f);
  CHECK(Near(f[0].realized, 0) && Near(f[1].realized, 0) && Near(f[2].realized, 40));

  const fs::path root = fs::temp_directory_path() / ("ott_test_compare_" + std::to_string(std::rand()) + std::to_string((long long)std::time(nullptr)));
  const fs::path osa = root / "osa", oca = root / "oca", ooa = root / "ooa";
  // OSA paper: a partly filled buy over two statuses (50 at 10, then 50 at 10.2: average 10.1), sold the next day at 11
  Put(osa / "trading/webull/paper/2026-12-07.jsonl",
      R"({"time": "2026-12-07T09:40:00", "event": "placed", "intent": {"ticker": "ABC", "leg": "b1", "side": "BUY", "quantity": 100, "client_order_id": "o1", "purpose": "entry"}})" "\n"
      R"({"time": "2026-12-07T09:41:00", "event": "status", "client_order_id": "o1", "ticker": "ABC", "status": "PARTIAL_FILLED", "filled_qty": 50, "filled_price": 10})" "\n"
      R"({"time": "2026-12-07T09:42:00", "event": "status", "client_order_id": "o1", "ticker": "ABC", "status": "FILLED", "filled_qty": 100, "filled_price": 10.1})" "\n"
      R"({"time": "2026-12-07T09:43:00", "event": "status", "client_order_id": "o1", "ticker": "ABC", "status": "FILLED", "filled_qty": 100, "filled_price": 10.1})" "\n");
  Put(osa / "trading/webull/paper/2026-12-08.jsonl",
      // Python's bare NaN in a placed line (the line still counts) and a status with a quantity but no price yet (skipped)
      R"({"time": "2026-12-08T10:00:00", "event": "placed", "rating": NaN, "intent": {"ticker": "ABC", "side": "SELL", "quantity": 100, "client_order_id": "o2", "purpose": "exit", "note": "NaN in a string stays"}})" "\n"
      R"({"time": "2026-12-08T10:00:30", "event": "status", "client_order_id": "o2", "ticker": "ABC", "status": "PARTIAL_FILLED", "filled_qty": 50, "filled_price": null})" "\n"
      R"({"time": "2026-12-08T10:01:00", "event": "status", "client_order_id": "o2", "ticker": "ABC", "status": "FILLED", "filled_qty": 100, "filled_price": 11})" "\n");
  // OSA virtual, core alpha, the short book: short 10 at 5, covered at 6
  Put(osa / "cores/alpha/trading/webull/virtual/2026-12-08_short.jsonl",
      R"({"time": "2026-12-08T09:35:00", "event": "placed", "intent": {"ticker": "XYZ", "side": "SHORT", "quantity": 10, "client_order_id": "s1"}})" "\n"
      R"({"time": "2026-12-08T09:36:00", "event": "status", "client_order_id": "s1", "status": "FILLED", "filled_qty": 10, "filled_price": 5})" "\n"
      R"({"time": "2026-12-08T11:00:00", "event": "placed", "intent": {"ticker": "XYZ", "side": "BUY", "quantity": 10, "client_order_id": "s2"}})" "\n"
      R"({"time": "2026-12-08T11:01:00", "event": "status", "client_order_id": "s2", "status": "FILLED", "filled_qty": 10, "filled_price": 6})" "\n");
  Put(osa / "cores/alpha/trading/webull/virtual/2026-12-09.jsonl", "not json\n");
  // OCA core beta: spot (fees cumulative), a futures trade and a winter trade
  Put(oca / "cores/beta/trading/coinbase/virtual/2026-12-08.jsonl",
      R"({"time":"2026-12-08T01:00:00","event":"placed","intent":{"product":"AAA-USD","side":"BUY","base_size":1,"client_order_id":"c1"}})" "\n"
      R"({"time":"2026-12-08T01:01:00","event":"status","client_order_id":"c1","product":"AAA-USD","status":"FILLED","filled_qty":1,"filled_price":100,"fee":1})" "\n"
      R"({"time":"2026-12-08T05:00:00","event":"placed","intent":{"product":"AAA-USD","side":"SELL","base_size":1,"client_order_id":"c2"}})" "\n"
      R"({"time":"2026-12-08T05:01:00","event":"status","client_order_id":"c2","product":"AAA-USD","status":"PARTIAL_FILLED","filled_qty":0.5,"filled_price":90,"fee":0.4})" "\n"
      R"({"time":"2026-12-08T05:02:00","event":"status","client_order_id":"c2","product":"AAA-USD","status":"FILLED","filled_qty":1,"filled_price":90,"fee":1})" "\n");
  Put(oca / "cores/beta/trading/coinbase/virtual_futures/2026-12-08.jsonl",
      R"({"time":"2026-12-08T02:00:00","event":"entry_filled","product":"FUT-1","client_order_id":"f-se","contracts":2,"price":1,"fee":0.5})" "\n"
      R"({"time":"2026-12-08T03:00:00","event":"closed","product":"FUT-1","how":"target","price":0.9,"pnl":20,"fee":0.5})" "\n");
  Put(oca / "cores/beta/trading/coinbase/virtual_winter/2026-12-09.jsonl",
      R"({"time":"2026-12-09T01:00:00","event":"opened","product":"BBB-USD","setup":"trend_short","side":"short","entry":1,"qty":10})" "\n"
      R"({"time":"2026-12-09T02:00:00","event":"closed","product":"BBB-USD","setup":"trend_short","side":"short","how":"stop","entry":1,"price":1.1,"qty":10,"gross":-1,"fee":0.05,"net":-1.1})" "\n");
  // OOA core gamma: an option bought and sold (method m1); one bought that expired worthless (method m2)
  Put(ooa / "cores/gamma/journal.jsonl",
      R"({"time": "2026-12-08T10:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "BTO", "qty": 2, "price": 1, "fee": 0.65, "realized": 0, "decision": {"method": "m1"}})" "\n"
      R"({"time": "2026-12-08T11:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "STC", "qty": 2, "price": 1.5, "fee": 0.65, "realized": 100, "decision": {"method": "m1"}})" "\n"
      R"({"time": "2026-12-08T12:00:00", "event": "fill", "symbol": "ABC261218P00009000", "intent": "BTO", "qty": 1, "price": 0.5, "fee": 0.65, "realized": 0, "decision": {"method": "m2"}})" "\n"
      R"({"time": "2026-12-09T16:00:00", "event": "expired_worthless", "symbol": "ABC261218P00009000", "qty": 1, "realized": -50})" "\n"
      // a combo (one trade): opened and closed as combos; another whose legs expire one by one
      R"({"time": "2026-12-08T10:05:00", "event": "fill", "symbol": "COMBO", "intent": "COMBO", "qty": 1, "net": 0.5, "fee": 1.3, "realized": 0, "legs": [{"symbol": "ABC261218C00011000", "intent": "BTO", "qty": 1, "price": 1}, {"symbol": "ABC261218C00012000", "intent": "STO", "qty": 1, "price": 0.5}], "decision": {"method": "spread"}})" "\n"
      R"({"time": "2026-12-08T13:05:00", "event": "fill", "symbol": "COMBO", "intent": "COMBO", "qty": 1, "net": -0.8, "fee": 1.3, "realized": 30, "legs": [{"symbol": "ABC261218C00012000", "intent": "BTC", "qty": 1, "price": 0.7}, {"symbol": "ABC261218C00011000", "intent": "STC", "qty": 1, "price": 1.5}], "decision": {"method": "spread"}})" "\n"
      R"({"time": "2026-12-08T10:06:00", "event": "fill", "symbol": "COMBO", "intent": "COMBO", "qty": 1, "net": -0.2, "fee": 1.3, "realized": 0, "legs": [{"symbol": "ABC261218P00008000", "intent": "BTO", "qty": 1, "price": 0.2}, {"symbol": "ABC261218P00009500", "intent": "STO", "qty": 1, "price": 0.4}], "decision": {"method": "spread"}})" "\n"
      R"({"time": "2026-12-09T16:00:00", "event": "expired_worthless", "symbol": "ABC261218P00008000", "qty": 1, "realized": -20})" "\n"
      R"({"time": "2026-12-09T16:00:00", "event": "expired_worthless", "symbol": "ABC261218P00009500", "qty": -1, "realized": 40})" "\n");
  Put(ooa / "cores/host.json", "{}");
  Put(ooa / "cores/gamma/core.json", R"({"public_name": "delta"})");
  Put(oca / "etc/ocacore_site.json", R"({"code_names": {"beta": "omega"}})");   // OSA's way: the site config's map

  std::vector<Fill> mine(2);
  mine[0].time = "2026-12-08T09:31:00", mine[0].symbol = "ABC", mine[0].kind = "stock", mine[0].tag = "gap", mine[0].qty = 10, mine[0].price = 10;
  mine[1].time = "2026-12-08T09:50:00", mine[1].symbol = "ABC", mine[1].kind = "stock", mine[1].qty = -10, mine[1].price = 10.5,
  mine[1].realized = 5, mine[1].fee = 1;

  CompareOptions o;
  o.osa = osa.string(), o.oca = oca.string(), o.ooa = ooa.string();
  o.from = "2026-12-08", o.to = "2026-12-09", o.period = "day";
  Comparison c = compare_all(o, mine);
  CHECK(c.warnings.empty());
  const CompareRow *r = FindTotal(c, "osa", "");
  CHECK(r && r->s.trades == 2 && Near(r->s.net, 90 - 10));
  r = FindTotal(c, "osa", "public");
  CHECK(r && r->mode == "paper" && r->s.trades == 1 && Near(r->s.net, 90));
  r = FindTotal(c, "osa", "alpha");
  CHECK(r && r->mode == "virtual" && Near(r->s.net, -10));
  CHECK(core_code_name(oca.string(), "beta") == "omega");
  r = FindTotal(c, "oca", "omega");
  CHECK(r && r->s.trades == 3 && Near(r->s.net, -12 + 19 - 1.1));
  CHECK(!FindTotal(c, "ooa", "gamma"));   // referenced by its code name
  r = FindTotal(c, "ooa", "delta");
  CHECK(r && r->s.trades == 4 && Near(r->s.net, 98.7 - 50.65 + 27.4 + 18.7) && r->folder == "gamma");
  CHECK(core_code_name(ooa.string(), "gamma") == "delta" && core_code_name(osa.string(), "alpha").empty());
  r = FindTotal(c, "you", "journal");
  CHECK(r && r->s.trades == 1 && Near(r->s.net, 4) && Near(r->s.win_rate(), 100));
  bool winter = false, futures = false, m2 = false, gap = false, sip_short = false;
  for(const auto &x : c.rows) {
    winter = winter || (x.strategy == "winter trend_short" && x.period == "2026-12-09" && Near(x.s.net, -1.1));
    futures = futures || (x.strategy == "futures" && Near(x.s.net, 19));
    m2 = m2 || (x.platform == "ooa" && x.strategy == "m2" && x.period == "2026-12-09" && Near(x.s.net, -50.65));
    gap = gap || (x.platform == "you" && x.strategy == "gap");
    sip_short = sip_short || (x.strategy == "sip short" && Near(x.s.net, -10));
  }
  bool spread = false;
  for(const auto &x : c.totals) spread = spread || x.strategy == "spread";
  for(const auto &x : c.rows)
    if(x.platform == "ooa" && x.strategy == "spread") spread = spread || (x.period == "2026-12-08" && x.s.trades == 1 && Near(x.s.net, 27.4));
  CHECK(winter && futures && m2 && gap && sip_short && spread);
  CHECK(c.totals.front().platform == "you");

  // filters: paper only, OSA only; a range before every close
  o.modes = {"paper"};
  c = compare_all(o, mine);
  CHECK(c.totals.size() == 2 && c.totals[0].platform == "osa" && c.totals[0].core.empty() && c.totals[1].mode == "paper");
  o.modes.clear();
  o.platforms = {"ooa"};
  o.period = "week";
  c = compare_all(o, mine);
  CHECK(c.rows.size() == 3 && c.rows[0].period == "2026-12-07");   // m1, m2, spread
  o.platforms.clear();
  o.from = o.to = "2026-12-01";
  c = compare_all(o, mine);
  CHECK(c.rows.empty() && c.totals.empty());
  nlohmann::ordered_json j = compare_json(c);
  CHECK(j["schema"] == "ott_compare/1" && j["rows"].empty());
  o.osa = (root / "missing").string();
  c = compare_all(o, mine);
  CHECK(c.warnings.size() == 1);
  std::error_code ec;
  fs::remove_all(root, ec);
}

int main() {
  oj e = oj::array();
  e.push_back({{"time", "2026-12-08T09:35:00"}, {"event", "order"}, {"ts", 1}, {"order_id", "1"}, {"tag", "gap"}});
  // SPY: buy 10 @ 100, buy 10 @ 102, sell 20 @ 105 -> +80 gross, 2 fees of 1
  e.push_back(JFill("2026-12-08T09:35:00", 1, "SPY", "BTO", 10, 100, 0, 1, "1"));
  e.push_back(JFill("2026-12-08T09:50:00", 2, "SPY", "BTO", 10, 102, 0, 0, "2"));
  e.push_back(JFill("2026-12-08T10:35:00", 3, "SPY", "STC", 20, 105, 80, 1, "3"));
  // an option, a loss
  e.push_back(JFill("2026-12-08T11:00:00", 4, "SPY261218C00600000", "BTO", 2, 5, 0, 1.3, "4"));
  e.push_back(JFill("2026-12-09T10:00:00", 5, "SPY261218C00600000", "STC", 2, 3, -400, 1.3, "5"));
  // a short in the crypto journal, still open, and a crypto spot round trip
  e.push_back({{"time", "2026-12-09T12:00:00"}, {"event", "crypto_fill"}, {"ts", 6}, {"order_id", 1}, {"symbol", "BTC-USD"}, {"kind", "spot"},
               {"action", "buy"}, {"qty", "0.5"}, {"price", 90000}, {"fee", 270}, {"realized", 0}});
  e.push_back({{"time", "2026-12-09T13:00:00"}, {"event", "crypto_fill"}, {"ts", 7}, {"order_id", 2}, {"symbol", "BTC-USD"}, {"kind", "spot"},
               {"action", "sell"}, {"qty", "0.5"}, {"price", 92000}, {"fee", 276}, {"realized", 1000}});
  e.push_back({{"time", "2026-12-09T14:00:00"}, {"event", "crypto_fill"}, {"ts", 8}, {"order_id", 3}, {"symbol", "ETH-PERP"}, {"kind", "perp"},
               {"action", "short"}, {"qty", "2"}, {"price", 3000}, {"fee", 3}, {"realized", 0}});
  // a flip: long 5 -> sell 8 (closes 5, opens short 3)
  e.push_back(JFill("2026-12-09T15:00:00", 9, "AMD", "BTO", 5, 200, 0, 0, "9"));
  e.push_back(JFill("2026-12-09T15:10:00", 10, "AMD", "STC", 8, 210, 50, 0, "10"));

  auto fills = fills_from_journal(e);
  CHECK(fills.size() == 10);
  CHECK(fills[0].tag == "gap");
  CHECK(fills[3].kind == "option" && Near(fills[3].multiplier, 100));
  CHECK(fills[5].kind == "crypto_spot" && Near(fills[5].qty, 0.5));
  CHECK(fills[7].kind == "crypto_future" && Near(fills[7].qty, -2));

  TradeBook b = build_trades(fills);
  CHECK(b.trips.size() == 6);   // SPY, the option, BTC, ETH (open), AMD long, AMD short (open)
  const RoundTrip &spy = b.trips[0];
  CHECK(spy.symbol == "SPY" && spy.direction == "long" && !spy.open);
  CHECK(Near(spy.entry, 101) && Near(spy.exit, 105) && Near(spy.size, 20));
  CHECK(Near(spy.net, 78) && spy.fills == 3 && Near(spy.minutes, 60));
  CHECK(spy.tag == "gap");
  CHECK(b.summary.trades == 4 && b.summary.wins == 3 && b.summary.losses == 1 && b.summary.open == 2);
  CHECK(Near(b.summary.net, 78 - 402.6 + 454 + 50));
  CHECK(Near(b.summary.max_drawdown, 402.6));
  CHECK(b.by_day.size() == 2 && b.by_day[0].key == "2026-12-08" && Near(b.by_day[0].net, 78));
  CHECK(b.by_kind.size() == 3);
  bool short_open = false;
  for(const auto &r : b.trips) short_open = short_open || (r.symbol == "AMD" && r.direction == "short" && r.open && Near(r.size, 3));
  CHECK(short_open);

  TradeBook d = build_trades(fills, "2026-12-08");
  CHECK(d.summary.trades == 1 && Near(d.summary.net, 78));
  oj j = trades_json(b, "");
  CHECK(j["schema"] == "ott_trades/1" && j["trips"].size() == 6 && j["by_hour"].size() > 0);
  test_picks();
  test_compare();
  if(g_fail) return 1;
  std::printf("test_review: all passed\n");
  return 0;
}
