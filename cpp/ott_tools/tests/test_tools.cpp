// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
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
// The ott tools library: symbols, bars, the movers screen, alerts, the data folder guard, tickets and the
// virtual account replay (stock and option orders on OOA's engine; crypto and shorts: test_trade_types.cpp). Files go under the system scratch folder (platform::temp_dir()).
// ----------------------------------------------------------- //

#include <cstdlib>
#include <filesystem>
#include <sstream>

#include "test_main.h"
#include "platform.h"

#include "alerts.h"
#include "calendar.h"
#include "market_views.h"
#include "virtual_account.h"
#include "workspace.h"

using namespace ott;
namespace fs = std::filesystem;

namespace {
Timestamp et(int y, int mo, int d, int h, int mi) { return ooa::eastern_to_utc(ooa::Date{y, mo, d}, h, mi); }

MarketRecord u(Timestamp ts, const std::string &sym, double last, double bid = 0, double ask = 0) {
  MarketRecord r;
  r.ts = ts;
  r.kind = MarketRecord::Kind::Underlying;
  r.underlying = sym;
  r.last = static_cast<Price>(last * 10000 + 0.5);
  r.bid = static_cast<Price>(bid * 10000 + 0.5);
  r.ask = static_cast<Price>(ask * 10000 + 0.5);
  return r;
}

MarketRecord opt(Timestamp ts, const std::string &occ, double bid, double ask) {
  MarketRecord r;
  r.ts = ts;
  r.kind = MarketRecord::Kind::Option;
  r.contract = *ooa::parse_occ(occ);
  r.underlying = r.contract.root;
  r.bid = static_cast<Price>(bid * 10000 + 0.5);
  r.ask = static_cast<Price>(ask * 10000 + 0.5);
  r.bid_size = r.ask_size = 100;
  r.volume = 500;
  r.open_interest = 1000;
  return r;
}

std::string scratch(const char *name) {
  fs::path p = fs::u8path(ott::platform::temp_dir()) / (std::string(name) + "_" + std::to_string(ott::platform::process_id()));
  fs::remove_all(p);
  fs::create_directories(p);
  return p.string();
}
}  // namespace

TEST(classify_symbols) {
  ooa::OccSymbol o;
  CHECK(classify("SPY") == AssetKind::Stock);
  CHECK(classify("BTC-USD") == AssetKind::Crypto);
  CHECK(classify("AAPL270115C00200000", &o) == AssetKind::Option);
  CHECK_EQ(o.root, std::string("AAPL"));
  CHECK_EQ(o.strike_milli, 200000);
  CHECK(classify("AAPL  270115C00200000") == AssetKind::Option);
  CHECK_EQ(instrument_of("SPY"), std::string("S:SPY"));
  CHECK_EQ(instrument_of("AAPL  270115C00200000"), std::string("O:AAPL270115C00200000"));
}

TEST(bars_and_chart) {
  std::int64_t s = 0;
  CHECK(parse_interval("5m", s) && s == 300);
  CHECK(parse_interval("1d", s) && s == 86400);
  CHECK(!parse_interval("7m", s));
  std::vector<MarketRecord> rows;
  Timestamp t0 = et(2026, 12, 7, 9, 30);
  const double px[] = {100, 101, 99, 102, 103, 104};
  for(int i = 0; i < 6; i++) rows.push_back(u(t0 + i * 60LL * 1000000000LL, "SPY", px[i]));
  rows.push_back(u(t0, "QQQ", 500));
  auto bars = make_bars(rows, "SPY", 180);   // 3-minute buckets: 9:30-9:32, 9:33-9:35
  CHECK_EQ(bars.size(), 2u);
  CHECK_EQ(bars[0].open, 100 * 10000);
  CHECK_EQ(bars[0].high, 101 * 10000);
  CHECK_EQ(bars[0].low, 99 * 10000);
  CHECK_EQ(bars[0].close, 99 * 10000);
  CHECK_EQ(bars[1].close, 104 * 10000);
  CHECK_EQ(bars[1].prints, 3);
  auto daily = make_bars(rows, "SPY", 86400);
  CHECK_EQ(daily.size(), 1u);
  std::string chart = text_chart(bars, 5);
  CHECK(chart.find("104") != std::string::npos);
  CHECK(chart.find('o') != std::string::npos);
  // An option's bars use the mid
  std::vector<MarketRecord> o = {opt(t0, "SPY261218C00100000", 1.00, 1.20)};
  auto ob = make_bars(o, "SPY261218C00100000", 60);
  CHECK_EQ(ob.size(), 1u);
  CHECK_EQ(ob[0].close, 11000);
}

TEST(screen_gainers_and_losers) {
  std::vector<MarketRecord> rows = {
      u(et(2026, 12, 4, 15, 59), "AAA", 10), u(et(2026, 12, 4, 15, 59), "BBB", 20),
      u(et(2026, 12, 7, 9, 31), "AAA", 11), u(et(2026, 12, 7, 9, 31), "BBB", 18),
      u(et(2026, 12, 7, 9, 31), "CCC", 5), u(et(2026, 12, 7, 10, 0), "CCC", 6),   // no earlier day: from the open
      u(et(2026, 12, 7, 10, 0), "AAA", 12),
  };
  Timestamp at = et(2026, 12, 7, 10, 0);
  auto g = screen_moves(rows, at, true, 0);
  CHECK_EQ(g.size(), 2u);
  CHECK_EQ(g[0].symbol, std::string("AAA"));   // +20%
  CHECK(g[0].change_pct > 19.99 && g[0].change_pct < 20.01);
  CHECK_EQ(g[1].symbol, std::string("CCC"));   // +20% from the open, after AAA (stable order)
  CHECK(g[1].prev_is_open);
  auto l = screen_moves(rows, at, false, 0);
  CHECK_EQ(l.size(), 1u);
  CHECK_EQ(l[0].symbol, std::string("BBB"));
  CHECK_EQ(screen_moves(rows, at, true, 7 * 10000).size(), 1u);   // CCC's 6 is under the minimum
}

TEST(alerts_fire_once_and_round_trip) {
  std::string dir = scratch("ott_test_alerts");
  std::string path = dir + "/alerts.csv";
  std::vector<Alert> a, back;
  std::string err;
  CHECK(load_alerts(path, a, &err) && a.empty());
  Alert x;
  x.id = next_alert_id(a);
  x.symbol = "NVDA";
  x.op = "above";
  x.level = 200 * 10000;
  x.created = "2026-12-08T10:00:00";
  a.push_back(x);
  x.id = next_alert_id(a);
  x.symbol = "BTC-USD";
  x.op = "below";
  x.level = 80000LL * 10000;
  a.push_back(x);
  CHECK_EQ(a[1].id, 2);
  Price nvda = 199 * 10000, btc = 90000LL * 10000;
  auto price_of = [&](const std::string &s, Price &p) {
    if(s == "NVDA") p = nvda;
    else if(s == "BTC-USD") p = btc;
    else return false;
    return true;
  };
  CHECK(check_alerts(a, price_of, 0).empty());
  nvda = 200 * 10000;
  btc = 79000LL * 10000;
  auto fired = check_alerts(a, price_of, et(2026, 12, 8, 10, 5));
  CHECK_EQ(fired.size(), 2u);
  CHECK_EQ(a[0].state, std::string("fired"));
  CHECK_EQ(a[1].fired_price, btc);
  CHECK(check_alerts(a, price_of, 0).empty());   // fired alerts stay fired
  CHECK(save_alerts(path, a, &err));
  CHECK(load_alerts(path, back, &err));
  CHECK_EQ(back.size(), 2u);
  CHECK_EQ(back[1].symbol, std::string("BTC-USD"));
  CHECK_EQ(back[1].fired_price, btc);
  CHECK_EQ(back[0].fired_time, a[0].fired_time);
  fs::remove_all(dir);
}

TEST(write_guard_refuses_production_data) {
  CHECK(!write_guard("/home/x/osa_data").empty());
  CHECK(!write_guard("/home/x/oca_data/virtual").empty());
  CHECK(!write_guard("/home/x/ooa_data").empty());
  CHECK(write_guard("/home/x/ott_data").empty());
  CHECK(write_guard(platform::path_join(platform::temp_dir(), "ott_test")).empty());
}

TEST(settings_round_trip) {
  Workspace ws;
  ws.root = scratch("ott_test_settings");
  std::string err;
  AccountSettings s;
  CHECK(ensure_dirs(ws, &err));
  CHECK(load_settings(ws, s, &err));   // missing: defaults
  CHECK_EQ(s.starting_cash, 100000LL * 10000);
  s.starting_cash = 10000LL * 10000;
  s.type = "margin";
  s.per_share = 50;
  CHECK(save_settings(ws, s, &err));
  AccountSettings b;
  CHECK(load_settings(ws, b, &err));
  CHECK_EQ(b.starting_cash, 10000LL * 10000);
  CHECK_EQ(b.type, std::string("margin"));
  CHECK_EQ(b.per_share, 50);
  fs::remove_all(ws.root);
}

TEST(tickets_map_to_intents) {
  ooa::OrderSubmit o;
  Ticket t;
  t.symbol = "SPY";
  t.qty = 10;
  t.action = "buy";
  CHECK_EQ(to_submit(t, 0, o), std::string());
  CHECK_EQ(o.intent, std::string("BTO"));
  CHECK_EQ(o.stock, std::string("SPY"));
  CHECK_EQ(o.type, std::string("market"));
  CHECK_EQ(o.tif, std::string("DAY"));
  CHECK_EQ(to_submit(t, -10, o), std::string());
  CHECK_EQ(o.intent, std::string("BTC"));
  CHECK(!to_submit(t, -5, o).empty());   // more than the short
  t.action = "sell";
  CHECK(!to_submit(t, 0, o).empty());
  CHECK(!to_submit(t, 5, o).empty());
  CHECK_EQ(to_submit(t, 10, o), std::string());
  CHECK_EQ(o.intent, std::string("STC"));
  t.action = "short";
  CHECK(!to_submit(t, 10, o).empty());
  CHECK_EQ(to_submit(t, 0, o), std::string());
  CHECK_EQ(o.intent, std::string("STO"));
  t.action = "cover";
  CHECK(!to_submit(t, 0, o).empty());
  t.action = "hold";
  CHECK(!to_submit(t, 0, o).empty());
  // crypto trades in its own account (crypto_account.h); stops are options only in this phase
  t.action = "buy";
  t.symbol = "BTC-USD";
  t.stop = 0;
  CHECK(!to_submit(t, 0, o).empty());
  t.symbol = "SPY";
  t.stop = 50000;
  CHECK(!to_submit(t, 0, o).empty());
  t.symbol = "SPY261218C00100000";
  t.limit = 20000;
  CHECK_EQ(to_submit(t, 0, o), std::string());
  CHECK_EQ(o.type, std::string("stop_limit"));
  CHECK_EQ(o.contract.to_compact(), std::string("SPY261218C00100000"));
  CHECK_EQ(order_row(5, o).substr(0, 28), std::string("5,BTO,SPY261218C00100000,10,"));
}

TEST(virtual_account_replays_stock_and_option_orders) {
  Workspace ws;
  ws.root = scratch("ott_test_account");
  std::string err;
  CHECK(ensure_dirs(ws, &err));
  Timestamp t0 = et(2026, 12, 7, 9, 30), t1 = et(2026, 12, 7, 10, 0), t2 = et(2026, 12, 7, 11, 0);
  std::vector<MarketRecord> rows = {
      u(t0, "SPY", 600.00, 599.99, 600.01), u(t0, "BTC-USD", 90000, 89990, 90010),
      opt(t0, "SPY261218C00600000", 9.90, 10.10),
      u(t2, "SPY", 610.00, 609.99, 610.01), u(t2, "BTC-USD", 91000, 90990, 91010),
      opt(t2, "SPY261218C00600000", 14.90, 15.10),
  };
  AccountSettings st;
  auto enter = [&](Timestamp at, const Ticket &t, std::int64_t pos) {
    ooa::OrderSubmit o;
    CHECK_EQ(to_submit(t, pos, o), std::string());
    CHECK(append_order(ws, at, o, &err));
  };
  Ticket a{"buy", "SPY", 10, 0, 0, "", ""};
  Ticket c{"buy", "SPY261218C00600000", 2, 0, 0, "", ""};
  enter(t1, a, 0);
  enter(t1, c, 0);
  OrderLog log;
  CHECK(load_order_log(ws, log, &err));
  CHECK_EQ(log.orders.size(), 2u);
  CHECK_EQ(log.orders[0].second.stock, std::string("SPY"));
  std::ostringstream j1, j2;
  ooa::AccountSummary acc;
  std::vector<ooa::PositionView> pos;
  std::vector<std::string> violations;
  CHECK(replay(rows, log, st, t2, j1, [&](ooa::Session &s) {
    acc = s.account();
    pos = s.positions();
    violations = s.violations();
    CHECK_EQ(s.order(1)->filled, 10);
    CHECK_EQ(s.order(1)->average_price(), 600 * 10000 + 100);       // the ask
    CHECK_EQ(s.order(2)->average_price(), 10 * 10000 + 1000);       // 10.10
  }, &err));
  CHECK(violations.empty());
  CHECK_EQ(pos.size(), 2u);
  // cash: 100000 - 10 x 600.01 - 2 x 100 x 10.10 - 2 x 0.65 fees = 91978.60
  CHECK_EQ(acc.cash, 919786000);
  // At the books' "now" (t2) the call is not yet exercised: replaying to the end of time runs the 12/18 expiry
  std::ostringstream jx;
  std::int64_t shares = 0;
  CHECK(replay(rows, log, st, INT64_MAX, jx, [&](ooa::Session &s) { shares = s.ledger().position("S:SPY"); }, &err));
  CHECK_EQ(shares, 210);
  // The same inputs give the same journal, byte for byte
  CHECK(replay(rows, log, st, t2, j2, nullptr, &err));
  CHECK_EQ(j1.str(), j2.str());
  fs::remove_all(ws.root);
}

int main() { return ooa_test::run_all(); }
