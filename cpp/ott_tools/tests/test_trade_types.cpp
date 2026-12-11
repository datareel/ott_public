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
// The phase 1 trade types beyond OOA's own tests: stock shorts (borrow table, locate, SSR, the borrow fee),
// multi-leg option combos, crypto spot with fractional coins, and crypto futures long and short (margin, funding,
// liquidation, dated settlement). Every expected number is worked out by hand in the comments.
// ----------------------------------------------------------- //

#include <filesystem>
#include <fstream>
#include <sstream>

#include "test_main.h"
#include "platform.h"

#include "calendar.h"
#include "crypto_account.h"
#include "short_rules.h"
#include "virtual_account.h"
#include "workspace.h"

using namespace ott;
namespace fs = std::filesystem;

namespace {
Timestamp et(int y, int mo, int d, int h, int mi) { return ooa::eastern_to_utc(ooa::Date{y, mo, d}, h, mi); }

Price P(double dollars) { return static_cast<Price>(dollars * 10000 + (dollars < 0 ? -0.5 : 0.5)); }

MarketRecord u(Timestamp ts, const std::string &sym, double last, double bid = 0, double ask = 0) {
  MarketRecord r;
  r.ts = ts;
  r.kind = MarketRecord::Kind::Underlying;
  r.underlying = sym;
  r.last = P(last);
  r.bid = P(bid);
  r.ask = P(ask);
  return r;
}

MarketRecord opt(Timestamp ts, const std::string &occ, double bid, double ask) {
  MarketRecord r;
  r.ts = ts;
  r.kind = MarketRecord::Kind::Option;
  r.contract = *ooa::parse_occ(occ);
  r.underlying = r.contract.root;
  r.bid = P(bid);
  r.ask = P(ask);
  r.bid_size = r.ask_size = 100;
  r.volume = 500;
  r.open_interest = 1000;
  return r;
}

std::string scratch(const char *name) {
  fs::path p = fs::u8path(platform::temp_dir()) / (std::string(name) + "_" + std::to_string(platform::process_id()));
  fs::remove_all(p);
  fs::create_directories(p);
  return p.string();
}

CryptoOrder corder(std::uint64_t id, Timestamp ts, const char *action, const char *symbol, const char *qty, double limit = 0,
                   int leverage = 1, const char *tif = "GTC") {
  CryptoOrder o;
  o.id = id;
  o.ts = ts;
  o.action = action;
  o.symbol = symbol;
  parse_qty(qty, o.qty);
  o.limit = P(limit);
  o.leverage = leverage;
  o.tif = tif;
  return o;
}
}  // namespace

// ---- stock shorts --------------------------------------------------------------------------------------------------

TEST(borrow_table_round_trip) {
  std::string dir = scratch("ott_test_borrow");
  std::string path = platform::path_join(dir, "borrow.csv"), err;
  std::map<std::string, BorrowEntry> t, back;
  CHECK(load_borrow(path, t, &err));   // missing: empty
  CHECK(t.empty());
  t["GME"] = BorrowEntry{"GME", "htb", 0.25};
  t["XYZ"] = BorrowEntry{"XYZ", "none", 0};
  CHECK(save_borrow(path, t, &err));
  CHECK(load_borrow(path, back, &err));
  CHECK_EQ(back.size(), 2u);
  CHECK_EQ(back["GME"].status, std::string("htb"));
  CHECK(back["GME"].annual_rate == 0.25);
  CHECK_EQ(borrow_of(back, "SPY").status, std::string("etb"));   // not listed: easy to borrow
  {
    std::ofstream(fs::u8path(path)) << "symbol,status,annual_rate\nGME,maybe,0.1\n";
  }
  CHECK(!load_borrow(path, back, &err));
  CHECK(err.find(":2:") != std::string::npos);
  fs::remove_all(fs::u8path(dir));
}

TEST(short_sale_checks) {
  BorrowEntry etb{"SPY", "etb", 0}, htb{"GME", "htb", 0.25}, none{"XYZ", "none", 0};
  SsrState off, on;
  on.active = true;
  on.why = "test";
  CHECK_EQ(check_short_sale(etb, off, 0, P(100), false), std::string());
  CHECK(check_short_sale(none, off, 0, P(100), true).find("no shares to borrow") != std::string::npos);
  CHECK(check_short_sale(htb, off, 0, P(100), false).find("--locate") != std::string::npos);
  CHECK_EQ(check_short_sale(htb, off, 0, P(100), true), std::string());
  // SSR: no market short, a limit must be above the bid
  CHECK(check_short_sale(etb, on, 0, P(100), false).find("SSR") != std::string::npos);
  CHECK(check_short_sale(etb, on, P(100), P(100), false).find("above the bid") != std::string::npos);
  CHECK_EQ(check_short_sale(etb, on, P(100.01), P(100), false), std::string());
}

TEST(ssr_holds_the_trigger_day_and_the_next) {
  // 12/07 closes at 100; 12/08 drops to 89.90 at 10:30 (10.1% down): SSR from 10:30 on 12/08 through 12/09
  std::vector<MarketRecord> rows = {
      u(et(2026, 12, 7, 10, 0), "XYZ", 104), u(et(2026, 12, 7, 15, 59), "XYZ", 100),
      u(et(2026, 12, 8, 10, 0), "XYZ", 95),  u(et(2026, 12, 8, 10, 30), "XYZ", 89.90),
      u(et(2026, 12, 8, 15, 59), "XYZ", 92), u(et(2026, 12, 9, 10, 0), "XYZ", 93),
      u(et(2026, 12, 10, 10, 0), "XYZ", 94),
  };
  CHECK(!ssr_state(rows, "XYZ", et(2026, 12, 7, 15, 59)).active);
  CHECK(!ssr_state(rows, "XYZ", et(2026, 12, 8, 10, 15)).active);   // 95 is only 5% down
  SsrState s = ssr_state(rows, "XYZ", et(2026, 12, 8, 10, 31));
  CHECK(s.active);
  CHECK(s.why.find("89.9") != std::string::npos);
  CHECK(ssr_state(rows, "XYZ", et(2026, 12, 9, 11, 0)).active);    // the next trading day
  CHECK(!ssr_state(rows, "XYZ", et(2026, 12, 10, 11, 0)).active);  // and not the day after
  CHECK(!ssr_state(rows, "ABC", et(2026, 12, 9, 11, 0)).active);
  // exactly 10% down triggers it (rule 201: "10% or more")
  std::vector<MarketRecord> ten = {u(et(2026, 12, 7, 15, 59), "XYZ", 100), u(et(2026, 12, 8, 10, 0), "XYZ", 90)};
  CHECK(ssr_state(ten, "XYZ", et(2026, 12, 8, 10, 1)).active);
}

TEST(short_stock_margin_and_borrow_fee) {
  // Monday 12/07: short 10 SPY at the bid 599.99 in a margin account; SPY's hard-to-borrow rate 36%:
  // the 4:00 PM close charges 10 x 600.00 (the last print) x 0.36 x 1 day / 360 = 6.00
  Workspace ws;
  ws.root = scratch("ott_test_short");
  std::string err;
  CHECK(ensure_dirs(ws, &err));
  std::vector<MarketRecord> rows = {u(et(2026, 12, 7, 9, 30), "SPY", 600.00, 599.99, 600.01),
                                    u(et(2026, 12, 8, 9, 30), "SPY", 600.00, 599.99, 600.01)};
  Ticket t{"short", "SPY", 10, 0, 0, "", ""};
  ooa::OrderSubmit o;
  CHECK_EQ(to_submit(t, 0, o), std::string());
  CHECK(append_order(ws, et(2026, 12, 7, 10, 0), o, &err));
  OrderLog log;
  CHECK(load_order_log(ws, log, &err));
  AccountSettings st;
  st.type = "margin";
  st.borrow_rate = 0.05;
  st.borrow_rates["SPY"] = 0.36;
  std::ostringstream j;
  ooa::AccountSummary acc;
  std::vector<std::string> violations;
  CHECK(replay(rows, log, st, et(2026, 12, 8, 10, 0), j, [&](ooa::Session &s) {
    acc = s.account();
    violations = s.violations();
    CHECK_EQ(s.ledger().position("S:SPY"), -10);
    CHECK_EQ(s.order(1)->average_price(), P(599.99));
  }, &err));
  CHECK(violations.empty());
  CHECK_EQ(acc.fees, P(6.00));
  CHECK(j.str().find("\"event\": \"borrow_fee\"") != std::string::npos);
  // the general rate when the symbol has none: 10 x 600 x 0.05 / 360 = 0.83333 -> 0.8333
  st.borrow_rates.clear();
  std::ostringstream j2;
  CHECK(replay(rows, log, st, et(2026, 12, 8, 10, 0), j2, [&](ooa::Session &s) { acc = s.account(); }, &err));
  CHECK_EQ(acc.fees, P(0.8333));
  // a cash account refuses the short (Reg T: shorts need a margin account)
  st.type = "cash";
  std::ostringstream j3;
  CHECK(replay(rows, log, st, et(2026, 12, 8, 10, 0), j3, [&](ooa::Session &s) {
    CHECK_EQ(s.ledger().position("S:SPY"), 0);
  }, &err));
  fs::remove_all(fs::u8path(ws.root));
}

// ---- option combos ---------------------------------------------------------------------------------------------

TEST(combo_orders) {
  ooa::OrderSubmit o;
  CHECK_EQ(combo_submit("bto:SPY261218C00600000*1|STO:SPY261218C00610000", 2, P(5.30), "", "spread", o), std::string());
  CHECK_EQ(o.legs.size(), 2u);
  CHECK_EQ(o.legs[0].intent, std::string("BTO"));
  CHECK_EQ(o.legs[1].ratio, 1);
  CHECK_EQ(o.type, std::string("limit"));
  CHECK_EQ(order_row(5, o).substr(0, 60), std::string("5,COMBO,BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1,2,"));
  CHECK(!combo_submit("BTO:SPY261218C00600000*1", 1, 0, "", "", o).empty());                          // one leg
  CHECK(!combo_submit("BUY:SPY261218C00600000|STO:SPY261218C00610000", 1, 0, "", "", o).empty());    // intent
  CHECK(!combo_submit("BTO:SPY|STO:SPY261218C00610000", 1, 0, "", "", o).empty());                   // not an option
  CHECK(!combo_submit("BTO:SPY261218C00600000*0|STO:SPY261218C00610000", 1, 0, "", "", o).empty());  // ratio
  CHECK(!combo_submit("BTO:SPY261218C00600000|STO:SPY261218C00610000", 0, 0, "", "", o).empty());    // qty

  // A call debit spread fills at ask - bid = 10.10 - 4.90 = 5.20 a combo (the limit 5.30 is marketable)
  Workspace ws;
  ws.root = scratch("ott_test_combo");
  std::string err;
  CHECK(ensure_dirs(ws, &err));
  Timestamp t0 = et(2026, 12, 7, 9, 30), t1 = et(2026, 12, 7, 10, 0);
  std::vector<MarketRecord> rows = {u(t0, "SPY", 600.00, 599.99, 600.01), opt(t0, "SPY261218C00600000", 9.90, 10.10),
                                    opt(t0, "SPY261218C00610000", 4.90, 5.10)};
  CHECK_EQ(combo_submit("BTO:SPY261218C00600000|STO:SPY261218C00610000", 2, P(5.30), "", "", o), std::string());
  CHECK(append_order(ws, t1, o, &err));
  OrderLog log;
  CHECK(load_order_log(ws, log, &err));
  CHECK_EQ(log.orders.size(), 1u);
  CHECK_EQ(log.orders[0].second.legs.size(), 2u);
  AccountSettings st;
  st.type = "margin";
  std::ostringstream j;
  CHECK(replay(rows, log, st, t1 + 1, j, [&](ooa::Session &s) {
    CHECK(s.violations().empty());
    CHECK_EQ(s.order(1)->filled, 2);
    CHECK_EQ(s.order(1)->average_price(), P(5.20));
    CHECK_EQ(s.ledger().position("O:SPY261218C00600000"), 2);
    CHECK_EQ(s.ledger().position("O:SPY261218C00610000"), -2);
    // cash: 100000 - 2 x 100 x 5.20 - 4 contracts x 0.65 = 98957.40
    CHECK_EQ(s.account().cash, P(98957.40));
  }, &err));
  fs::remove_all(fs::u8path(ws.root));
}

// ---- crypto -----------------------------------------------------------------------------------------------------

TEST(crypto_quantities_and_symbols) {
  Qty q = 0;
  CHECK(parse_qty("0.5", q) && q == 50000000);
  CHECK(parse_qty("1", q) && q == kQtyScale);
  CHECK(parse_qty(".00000001", q) && q == 1);
  CHECK(parse_qty("12.34567891", q) && q == 1234567891);
  CHECK(!parse_qty("0.000000001", q));   // finer than 1e-8
  CHECK(!parse_qty("-1", q));
  CHECK(!parse_qty("1e3", q));
  CHECK(!parse_qty("", q));
  CHECK(!parse_qty(".", q));
  CHECK_EQ(qty_text(150000000), std::string("1.5"));
  CHECK_EQ(qty_text(1), std::string("0.00000001"));
  CHECK_EQ(qty_text(-200000000), std::string("-2"));
  CHECK_EQ(notional(25000000, P(91510)), P(22877.50));   // 0.25 x 91510
  CHECK_EQ(notional(1, P(90000)), 9);                      // 1e-8 BTC x 90000 = 0.0009 -> 9 units
  CHECK_EQ(notional(-kQtyScale, P(100)), -P(100));
  ooa::Date d;
  CHECK(crypto_kind("BTC-USD") == CryptoKind::Spot);
  CHECK(crypto_kind("BTC-PERP") == CryptoKind::Perpetual);
  CHECK(crypto_kind("BTC-20261226", &d) == CryptoKind::Dated);
  CHECK(d.year == 2026 && d.month == 12 && d.day == 26);
  CHECK(crypto_kind("BTC-20261340") == CryptoKind::NotCrypto);
  CHECK(crypto_kind("SPY") == CryptoKind::NotCrypto);
  CHECK_EQ(spot_pair_of("ETH-PERP"), std::string("ETH-USD"));
  CHECK_EQ(spot_pair_of("ETH-20261226"), std::string("ETH-USD"));
  CHECK_EQ(spot_pair_of("ETH-USD"), std::string("ETH-USD"));
}

TEST(crypto_spot_fractional) {
  // buy 0.5 at the ask 90010 (taker 0.6%: 45005 x 0.006 = 270.03); sell 0.2 limit 91000 rests, fills when the bid
  // reaches 91000 (maker 0.4%: 18200 x 0.004 = 72.80); realized 0.2 x (91000 - 90010) = 198
  Timestamp t0 = et(2026, 12, 7, 9, 30), t1 = et(2026, 12, 7, 10, 0), t2 = et(2026, 12, 7, 11, 0);
  std::vector<MarketRecord> rows = {u(t0, "BTC-USD", 90000, 89990, 90010), u(t0, "SPY", 600, 599.99, 600.01),
                                    u(t2, "BTC-USD", 91010, 91000, 91020)};
  std::vector<CryptoOrder> orders = {corder(1, t1, "buy", "BTC-USD", "0.5"), corder(2, t1, "sell", "BTC-USD", "0.2", 91000),
                                     corder(3, t1, "short", "BTC-USD", "1"), corder(4, t1, "sell", "BTC-USD", "5"),
                                     corder(5, t1, "buy", "BTC-USD", "0.1", 80000, 1, "IOC")};
  std::ostringstream j1;
  CryptoSession s(CryptoConfig(), j1);
  s.run(rows, orders, {}, t2);
  CHECK(s.violations().empty());
  CHECK_EQ(s.order(1)->state, std::string("filled"));
  CHECK_EQ(s.order(1)->avg_price, P(90010));
  CHECK_EQ(s.order(1)->fee, P(270.03));
  CHECK_EQ(s.order(2)->state, std::string("filled"));
  CHECK_EQ(s.order(2)->avg_price, P(91000));
  CHECK_EQ(s.order(2)->fee, P(72.80));
  CHECK_EQ(s.order(3)->state, std::string("rejected"));   // no spot shorts
  CHECK(s.order(3)->reason.find("BTC-PERP") != std::string::npos);
  CHECK_EQ(s.order(4)->state, std::string("rejected"));   // more than held
  CHECK_EQ(s.order(5)->state, std::string("cancelled"));  // IOC, not marketable
  CHECK_EQ(s.spot_qty("BTC-USD"), 30000000);
  CryptoSummary m = s.summary();
  CHECK_EQ(m.cash, P(72852.17));    // 100000 - 45005 - 270.03 + 18200 - 72.80
  CHECK_EQ(m.realized, P(198));
  CHECK_EQ(m.fees, P(342.83));
  // the same inputs, the same journal
  std::ostringstream j2;
  CryptoSession again(CryptoConfig(), j2);
  again.run(rows, orders, {}, t2);
  CHECK_EQ(j1.str(), j2.str());
  CHECK(j1.str().find("\"event\": \"fill\"") != std::string::npos);
  // a cancel before the bid reaches the limit leaves the sell unfilled
  std::ostringstream j3;
  CryptoSession c(CryptoConfig(), j3);
  c.run(rows, {orders[0], orders[1]}, {{t1 + 5, 2}}, t2);
  CHECK_EQ(c.order(2)->state, std::string("cancelled"));
  CHECK_EQ(c.spot_qty("BTC-USD"), 50000000);
}

TEST(crypto_perpetual_short_funding_and_liquidation) {
  // short 1 BTC-PERP at 10x at the bid 89990: margin 8999, fee 0.05% = 44.995; m = 0.5 / 10 = 0.05;
  // liquidation price (89990 + 8999) / 1.05 = 94275.2381
  Timestamp t0 = et(2026, 12, 7, 9, 30), t1 = et(2026, 12, 7, 10, 0);
  Timestamp t2 = et(2026, 12, 7, 11, 30), t3 = et(2026, 12, 7, 12, 0);
  std::vector<MarketRecord> rows = {u(t0, "BTC-USD", 90000, 89990, 90010), u(t2, "BTC-USD", 90000, 89990, 90010),
                                    u(t3, "BTC-USD", 95000, 94990, 95010)};
  std::vector<CryptoOrder> orders = {corder(1, t1, "short", "BTC-PERP", "1", 0, 10)};
  std::ostringstream j;
  CryptoSession s(CryptoConfig(), j);
  s.run(rows, orders, {}, t2);
  CHECK(s.violations().empty());
  CHECK_EQ(s.order(1)->avg_price, P(89990));
  CHECK_EQ(s.future_qty("BTC-PERP"), -kQtyScale);
  auto pos = s.positions();
  CHECK_EQ(pos.size(), 1u);
  // funding at 16:00 UTC (11:00 ET): 1 x 90000 x 0.0001 = 9.00, paid by the longs: the short receives it into
  // its margin (8999 + 9 = 9008), the liquidation price moves out to (89990 + 9008) / 1.05 = 94283.8095
  CHECK_EQ(pos[0].margin, P(9008));
  CHECK_EQ(pos[0].funding_paid, -P(9));
  CHECK_EQ(pos[0].liq_price, 942838095);
  CHECK_EQ(s.summary().cash, P(90956.005));
  CHECK(j.str().find("\"event\": \"funding\"") != std::string::npos);
  // without the funding the liquidation price is (89990 + 8999) / 1.05
  std::ostringstream j0;
  CryptoSession early(CryptoConfig(), j0);
  early.run(rows, orders, {}, t1 + 1);
  CHECK_EQ(early.positions()[0].liq_price, 942752381);
  // 95000 passes it: closed at 94283.8095, loss 4293.8095, the margin left (4714.1905) is the liquidation fee
  std::ostringstream jl;
  CryptoSession l(CryptoConfig(), jl);
  l.run(rows, orders, {}, t3);
  CHECK(l.violations().empty());
  CHECK_EQ(l.future_qty("BTC-PERP"), 0);
  CryptoSummary m = l.summary();
  CHECK_EQ(m.realized, -42938095);
  CHECK_EQ(m.fees, P(44.995) + 47141905);
  CHECK_EQ(m.cash, P(90956.005));   // the whole margin is gone: 100000 - 8999 - 44.995
  CHECK(jl.str().find("\"event\": \"liquidation\"") != std::string::npos);
  // leverage limits and a sell with no long
  std::ostringstream jx;
  CryptoSession x(CryptoConfig(), jx);
  x.run(rows, {corder(1, t1, "short", "BTC-PERP", "1", 0, 50), corder(2, t1, "sell", "BTC-PERP", "1", 0, 2)}, {}, t1 + 1);
  CHECK_EQ(x.order(1)->state, std::string("rejected"));
  CHECK_EQ(x.order(2)->state, std::string("rejected"));
}

TEST(crypto_futures_long_close_and_dated_settlement) {
  // long 2 BTC-PERP at 4x at the ask 90010, sell 2 at the bid 90990 after the rise: +1960, fees 0.05% each way
  Timestamp t0 = et(2026, 12, 7, 9, 30), t1 = et(2026, 12, 7, 10, 0), t2 = et(2026, 12, 7, 10, 30);
  std::vector<MarketRecord> rows = {u(t0, "BTC-USD", 90000, 89990, 90010), u(t2, "BTC-USD", 91000, 90990, 91010),
                                    u(et(2026, 12, 11, 15, 0), "BTC-USD", 92000, 91990, 92010),
                                    u(et(2026, 12, 12, 10, 0), "BTC-USD", 95000, 94990, 95010)};
  std::vector<CryptoOrder> orders = {corder(1, t1, "buy", "BTC-PERP", "2", 0, 4), corder(2, t2 + 1, "sell", "BTC-PERP", "2", 0, 4),
                                     corder(3, t1, "buy", "BTC-20261211", "0.1", 0, 2)};
  std::ostringstream j;
  CryptoSession s(CryptoConfig(), j);
  s.run(rows, orders, {}, t2 + 2);
  CHECK(s.violations().empty());
  CHECK_EQ(s.future_qty("BTC-PERP"), 0);
  // perp: 2 x (90990 - 90010) = 1960; fees 180020 x 0.0005 = 90.01 and 181980 x 0.0005 = 90.99
  // dated: 0.1 x 90010 = 9001, margin 4500.50, fee 4.5005
  CryptoSummary m = s.summary();
  CHECK_EQ(m.realized, P(1960));
  CHECK_EQ(m.fees, P(90.01 + 90.99 + 4.5005));
  CHECK_EQ(m.margin, P(4500.50));
  // after 4:00 PM ET on 12/11 the dated future settles at its mark then (92000): 0.1 x (92000 - 90010) = 199
  std::ostringstream j2;
  CryptoSession t(CryptoConfig(), j2);
  t.run(rows, orders, {}, et(2026, 12, 12, 10, 0));
  CHECK(t.violations().empty());
  CHECK_EQ(t.future_qty("BTC-20261211"), 0);
  CHECK_EQ(t.summary().realized, P(1960 + 199));
  CHECK(j2.str().find("\"event\": \"settlement\"") != std::string::npos);
  // an order on an expired future is refused
  std::ostringstream j3;
  CryptoSession u3(CryptoConfig(), j3);
  u3.run(rows, {corder(1, et(2026, 12, 12, 10, 1), "buy", "BTC-20261211", "0.1", 0, 2)}, {}, et(2026, 12, 12, 11, 0));
  CHECK_EQ(u3.order(1)->state, std::string("rejected"));
}

TEST(crypto_order_log_round_trip) {
  Workspace ws;
  ws.root = scratch("ott_test_crypto_log");
  std::string err;
  CHECK(ensure_dirs(ws, &err));
  CryptoOrder a = corder(1, 100, "buy", "BTC-USD", "0.00012345", 91000.5);
  a.tag = "dca";
  CryptoOrder b = corder(2, 200, "short", "ETH-PERP", "3", 0, 5, "IOC");
  CHECK(append_crypto_order(ws, a, &err));
  CHECK(append_crypto_order(ws, b, &err));
  CHECK(append_crypto_cancel(ws, 300, 1, &err));
  a.tag = "x,y";
  CHECK(!append_crypto_order(ws, a, &err));
  std::vector<CryptoOrder> orders;
  std::vector<std::pair<Timestamp, std::uint64_t>> cancels;
  CHECK(load_crypto_log(ws, orders, cancels, &err));
  CHECK_EQ(orders.size(), 2u);
  CHECK_EQ(orders[0].qty, 12345);
  CHECK_EQ(orders[0].limit, P(91000.5));
  CHECK_EQ(orders[0].tag, std::string("dca"));
  CHECK_EQ(orders[1].leverage, 5);
  CHECK_EQ(orders[1].tif, std::string("IOC"));
  CHECK_EQ(orders[1].limit, 0);
  CHECK_EQ(cancels.size(), 1u);
  CHECK_EQ(cancels[0].second, 1u);
  fs::remove_all(fs::u8path(ws.root));
}

int main() { return ooa_test::run_all(); }
