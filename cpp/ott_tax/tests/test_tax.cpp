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
// The tax tools (tax.h): holding periods, lot methods, IRS Publication 550's wash sale examples, the holding period
// carried by a wash sale, IRA and crypto rules, options and shorts, Section 1256, the 2026 tables against the tax
// amounts printed in Rev. Proc. 2025-32, the estimate, harvesting, the guard and Form 8949. Argument 1: the repo's
// data folder (data/tax). Files go under the system scratch folder only.
// ----------------------------------------------------------- //
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

#include "tax.h"
#include "test_main.h"

using namespace ott::tax;

namespace {

std::string g_data;   // <repo>/data

bool near(double a, double b, double tol = 0.005) { return std::fabs(a - b) <= tol; }
#define CHECK_NEAR(a, b) CHECK(near((a), (b)))

Day D(const char *s) {
  Day d = 0;
  parse_date(s, d);
  return d;
}

Trade T(const char *date, const char *action, const char *sym, double qty, double price, const char *account = "brk",
        Kind kind = Kind::Stock, double fees = 0) {
  Trade t;
  t.date = D(date);
  t.action = action;
  t.symbol = sym;
  t.qty = qty;
  t.price = price;
  t.account = account;
  t.kind = kind;
  t.fees = fees;
  t.multiplier = kind == Kind::Option ? 100 : 1;
  std::string u;
  char r;
  if(kind == Kind::Option && occ_parts(sym, u, r)) t.underlying = u;
  return t;
}

Book book(const std::vector<Trade> &v, Settings s = Settings()) {
  Book b;
  std::string err;
  CHECK(build_book(v, s, b, &err));
  return b;
}

const Lot *lot(const Book &b, int id) {
  for(const Lot &l : b.lots)
    if(l.id == id) return &l;
  return nullptr;
}

Tables tables() {
  Tables t;
  std::string err;
  bool ok = load_tables(g_data + "/tax/2026/federal.json", t, &err);
  if(!ok) std::printf("    %s\n", err.c_str());
  CHECK(ok);
  return t;
}

std::string scratch() {
  std::mt19937_64 r(std::random_device{}());
  auto p = std::filesystem::temp_directory_path() / ("ott_tax_test_" + std::to_string(r() % 1000000000ULL));
  std::filesystem::create_directories(p);
  return p.string();
}

}  // namespace

TEST(dates_and_holding_period) {
  CHECK(date_text(D("2026-12-08")) == "2026-12-08");
  CHECK(D("12/08/2026") == D("2026-12-08"));
  CHECK(D("2026-12-09T16:00:00") == D("2026-12-09"));
  Day x;
  CHECK(!parse_date("2026-02-30", x));
  // one year and a day: the anniversary is still short term
  CHECK(!is_long_term(D("2025-03-10"), D("2026-03-10")));
  CHECK(is_long_term(D("2025-03-10"), D("2026-03-11")));
  CHECK(long_term_day(D("2025-03-10")) == D("2026-03-11"));
  CHECK(add_years(D("2024-02-29"), 1) == D("2025-02-28"));
  std::string u;
  char r;
  CHECK(occ_parts("AAPL270115C00200000", u, r) && u == "AAPL" && r == 'C');
  CHECK(occ_parts("SPXW261218P05000000", u, r) && u == "SPX" && r == 'P');
  CHECK(!occ_parts("AAPL", u, r));
}

// Publication 550, "Wash Sales", example 1: buy 100 for $1,000, sell for $750, buy 100 again for $800 within 30
// days: the $250 loss is disallowed and the new basis is $1,050
TEST(pub550_example_1) {
  Book b = book({T("2026-03-02", "BUY", "XYZ", 100, 10), T("2026-04-01", "SELL", "XYZ", 100, 7.5),
                 T("2026-04-15", "BUY", "XYZ", 100, 8)});
  CHECK_EQ(b.sales.size(), 1u);
  CHECK_NEAR(b.sales[0].proceeds - b.sales[0].cost, -250);
  CHECK_NEAR(b.sales[0].adjustment, 250);
  CHECK_NEAR(b.sales[0].gain(), 0);
  CHECK(b.sales[0].code == "W");
  const Lot *n = lot(b, 2);
  CHECK(n != nullptr);
  CHECK_NEAR(n->basis_ps * n->qty, 1050);
  // the holding period carries: 30 days held before the sale
  CHECK(n->hold_start == D("2026-04-15") - 30);
}

// Example 2: the same, but only 75 shares bought back for $600: $187.50 disallowed, $62.50 deducted, new basis $787.50
TEST(pub550_example_2) {
  Book b = book({T("2026-03-02", "BUY", "XYZ", 100, 10), T("2026-04-01", "SELL", "XYZ", 100, 7.5),
                 T("2026-04-15", "BUY", "XYZ", 75, 8)});
  CHECK_NEAR(b.sales[0].adjustment, 187.5);
  CHECK_NEAR(b.sales[0].gain(), -62.5);
  CHECK_NEAR(lot(b, 2)->basis_ps * 75, 787.5);
}

TEST(wash_from_a_buy_before_the_sale) {
  // two lots; FIFO sells the older at a loss; the newer (bought 19 days before) is the replacement
  Book b = book({T("2026-01-01", "BUY", "ABC", 100, 10), T("2026-01-20", "BUY", "ABC", 100, 8),
                 T("2026-01-25", "SELL", "ABC", 100, 7)});
  CHECK_NEAR(b.sales[0].adjustment, 300);
  CHECK_NEAR(lot(b, 2)->basis_ps, 11);
  // a part of the same purchase left open is not a replacement
  Book c = book({T("2026-01-01", "BUY", "ABC", 100, 10), T("2026-01-10", "SELL", "ABC", 50, 8)});
  CHECK_NEAR(c.sales[0].adjustment, 0);
  CHECK_NEAR(c.sales[0].gain(), -100);
  // outside 30 days: no wash
  Book d = book({T("2026-01-01", "BUY", "ABC", 100, 10), T("2026-02-01", "SELL", "ABC", 100, 8),
                 T("2026-03-04", "BUY", "ABC", 100, 8)});
  CHECK_NEAR(d.sales[0].adjustment, 0);
  // day 30 is in the window
  Book e = book({T("2026-01-01", "BUY", "ABC", 100, 10), T("2026-02-01", "SELL", "ABC", 100, 8),
                 T("2026-03-03", "BUY", "ABC", 100, 8)});
  CHECK_NEAR(e.sales[0].adjustment, 200);
}

TEST(wash_carries_holding_period_to_long_term) {
  Book b = book({T("2025-06-02", "BUY", "LTX", 10, 100), T("2025-12-02", "SELL", "LTX", 10, 80),
                 T("2025-12-10", "BUY", "LTX", 10, 85), T("2026-07-01", "SELL", "LTX", 10, 120)});
  CHECK_EQ(b.sales.size(), 2u);
  // 183 days carried: the replacement is long term in July 2026 (bought only 6.5 months before)
  CHECK(b.sales[1].long_term);
  CHECK_NEAR(b.sales[1].cost, 1050);    // $850 + the $200 disallowed
  CHECK_NEAR(b.sales[1].gain(), 150);
}

TEST(wash_partial_replacement_splits_the_lot) {
  Book b = book({T("2026-05-01", "BUY", "SPL", 100, 50), T("2026-05-20", "SELL", "SPL", 40, 45),
                 T("2026-05-25", "BUY", "SPL", 100, 46), T("2026-07-15", "SELL", "SPL", 160, 50)});
  CHECK_NEAR(b.sales[0].adjustment, 200);   // 40 shares x $5
  // lot 2 (100 at $46) split: 40 carry +$5 each
  double basis = 0;
  for(const Lot &l : b.lots)
    if(l.symbol == "SPL" && l.opened == D("2026-05-25")) basis += l.basis_ps * l.orig_qty;
  CHECK_NEAR(basis, 4600 + 200);
  double total = 0;
  for(const Sale &s : b.sales) total += s.gain();
  // overall: bought 10,000 total, sold 1,800 + 8,000 = 9,800 + the 40 at 45: the net is the same
  CHECK_NEAR(total, 40 * 45 + 160 * 50 - (100 * 50 + 100 * 46));
}

TEST(lot_methods) {
  std::vector<Trade> v = {T("2026-01-05", "BUY", "MTH", 10, 100), T("2026-02-05", "BUY", "MTH", 10, 120),
                          T("2026-03-05", "BUY", "MTH", 10, 90), T("2026-06-01", "SELL", "MTH", 10, 110)};
  Settings s;
  s.method = "fifo";
  CHECK_NEAR(book(v, s).sales[0].gain(), 100);
  s.method = "lifo";
  CHECK_NEAR(book(v, s).sales[0].gain(), 200);
  s.method = "hifo";
  CHECK_NEAR(book(v, s).sales[0].gain(), -100);
  s.method = "lofo";
  CHECK_NEAR(book(v, s).sales[0].gain(), 200);
  // a specific lot
  v.back().lot = 2;
  s.method = "fifo";
  CHECK_NEAR(book(v, s).sales[0].gain(), -100);
  // compare_methods on the open lots
  Book b = book({T("2026-01-05", "BUY", "MTH", 10, 100), T("2026-02-05", "BUY", "MTH", 10, 120)});
  auto rows = compare_methods(b, "", "MTH", 10, 110, D("2026-06-01"));
  CHECK_EQ(rows.size(), 4u);
  CHECK_NEAR(rows[0].gain_st, 100);
  CHECK_NEAR(rows[2].gain_st, -100);
}

TEST(ira_replacement_is_permanent) {
  Settings s;
  s.ira_accounts.insert("ira");
  Book b = book({T("2026-03-02", "BUY", "XYZ", 100, 10), T("2026-04-01", "SELL", "XYZ", 100, 7.5),
                 T("2026-04-15", "BUY", "XYZ", 100, 8, "ira")}, s);
  CHECK_NEAR(b.sales[0].adjustment, 250);
  CHECK(b.sales[0].permanent);
  CHECK_NEAR(lot(b, 2)->basis_ps, 8);   // nothing added in the IRA
  Totals t = year_totals(b, 2026);
  CHECK_NEAR(t.wash_permanent, 250);
}

TEST(crypto_and_identical_groups) {
  std::vector<Trade> v = {T("2026-03-02", "BUY", "BTC-USD", 1, 90000, "cb", Kind::Crypto),
                          T("2026-04-01", "SELL", "BTC-USD", 1, 80000, "cb", Kind::Crypto),
                          T("2026-04-01", "BUY", "BTC-USD", 1, 80000, "cb", Kind::Crypto)};
  Book b = book(v);
  CHECK_NEAR(b.sales[0].gain(), -10000);   // no wash sale rule for spot crypto
  Settings s;
  s.crypto_wash = true;
  CHECK_NEAR(book(v, s).sales[0].adjustment, 10000);
  // share classes in one group
  Settings g;
  g.identical["GOOG"] = "GOOGL";
  g.identical["GOOGL"] = "GOOGL";
  Book c = book({T("2026-03-02", "BUY", "GOOGL", 10, 200), T("2026-04-01", "SELL", "GOOGL", 10, 180),
                 T("2026-04-10", "BUY", "GOOG", 10, 181)}, g);
  CHECK_NEAR(c.sales[0].adjustment, 200);
  // similar funds: flagged, not adjusted
  Settings h;
  h.similar["SPY"] = "SPY";
  h.similar["VOO"] = "SPY";
  Book d = book({T("2026-03-02", "BUY", "SPY", 10, 600), T("2026-04-01", "SELL", "SPY", 10, 580),
                 T("2026-04-10", "BUY", "VOO", 10, 530)}, h);
  CHECK_NEAR(d.sales[0].adjustment, 0);
  CHECK(!d.flags.empty());
}

TEST(options_and_shorts) {
  // a call bought for $2.50 that expires: a $250 loss a contract
  Book b = book({T("2026-05-01", "BUY", "AAPL260619C00250000", 2, 2.5, "brk", Kind::Option, 1.30),
                 T("2026-06-19", "EXPIRE", "AAPL260619C00250000", 2, 0, "brk", Kind::Option)});
  CHECK_EQ(b.sales.size(), 1u);
  CHECK_NEAR(b.sales[0].gain(), -501.30);
  // a put sold to open (SELL with nothing held) and bought back
  Book c = book({T("2026-05-01", "SELL", "AAPL260619P00200000", 1, 3.0, "brk", Kind::Option),
                 T("2026-05-20", "BUY", "AAPL260619P00200000", 1, 1.0, "brk", Kind::Option)});
  CHECK_EQ(c.sales.size(), 1u);
  CHECK(c.sales[0].is_short);
  CHECK_NEAR(c.sales[0].gain(), 200);
  // a stock short and cover: short term
  Book d = book({T("2025-01-02", "SHORT", "GME", 100, 50), T("2026-06-01", "COVER", "GME", 100, 40)});
  CHECK_NEAR(d.sales[0].gain(), 1000);
  CHECK(!d.sales[0].long_term);
  // a loss on the stock with a call bought on it in the window: flagged
  Book e = book({T("2026-03-02", "BUY", "NVDA", 10, 200), T("2026-04-01", "SELL", "NVDA", 10, 180),
                 T("2026-04-05", "BUY", "NVDA260619C00200000", 1, 5, "brk", Kind::Option)});
  bool flagged = false;
  for(const Flag &f : e.flags) flagged = flagged || f.text.find("options") != std::string::npos;
  CHECK(flagged);
  // more sold than held: flagged, not reported
  Book u = book({T("2026-03-02", "SELL", "ZZZ", 10, 10)});
  CHECK(u.sales.empty());
  CHECK(!u.flags.empty());
}

TEST(section_1256) {
  Settings s;
  s.marks[2026]["ESZ6"] = 6100;
  std::vector<Trade> v = {T("2026-03-02", "BUY", "SPX261218C05000000", 1, 10, "brk", Kind::Sec1256),
                         T("2026-04-01", "SELL", "SPX261218C05000000", 1, 20, "brk", Kind::Sec1256),
                         T("2026-11-02", "BUY", "ESZ6", 1, 6000, "brk", Kind::Sec1256)};
  v[0].multiplier = v[1].multiplier = 100;   // an index option (the CSV reader sets 100 from the OCC symbol)
  Book b = book(v, s);
  // the closed option and the open future marked at year end
  CHECK_EQ(b.sales.size(), 2u);
  Totals t = year_totals(b, 2026);
  CHECK_NEAR(t.s1256, 1000 + 100);
  CHECK(b.sales[1].code == "1256 MTM");
  CHECK_NEAR(lot(b, 2)->basis_ps, 6100);
}

// The tables against the tax amounts Rev. Proc. 2025-32 prints at each bracket's top
TEST(tables_2026) {
  Tables t = tables();
  CHECK_EQ(t.year, 2026);
  CHECK_NEAR(bracket_tax(t, "single", 640600), 192979.25);
  CHECK_NEAR(bracket_tax(t, "single", 50400), 5800);
  CHECK_NEAR(bracket_tax(t, "mfj", 768700), 206583.50);
  CHECK_NEAR(bracket_tax(t, "mfj", 211400), 35932);
  CHECK_NEAR(bracket_tax(t, "hoh", 640600), 191171);
  CHECK_NEAR(bracket_tax(t, "hoh", 201750), 39207);
  CHECK_NEAR(bracket_tax(t, "mfs", 384350), 103291.75);
  CHECK_NEAR(t.standard_deduction["mfj"], 32200);
  CHECK_NEAR(t.ltcg_zero_max["mfj"], 98900);
  CHECK_NEAR(t.ltcg_15_max["single"], 545500);
}

TEST(estimate) {
  Tables t = tables();
  Profile p;
  p.status = "single";
  p.other_income = 100000;
  Totals g;
  g.st = 10000;
  Estimate e = estimate(t, p, g);
  CHECK_NEAR(e.taxable, 93900);
  CHECK_NEAR(e.regular_tax, 5800 + 0.22 * (93900 - 50400));
  CHECK_NEAR(e.trades_tax, 2200);
  CHECK_NEAR(e.marginal_st, 0.22);
  // long term stacked on top: part at 0%, part at 15%
  p.other_income = 50000;
  g = Totals();
  g.lt = 20000;
  e = estimate(t, p, g);
  CHECK_NEAR(e.ordinary_taxable, 33900);
  CHECK_NEAR(e.at0, 15550);
  CHECK_NEAR(e.at15, 4450);
  CHECK_NEAR(e.regular_tax, 1240 + 0.12 * (33900 - 12400) + 0.15 * 4450);
  // a net loss: $3,000 against ordinary income, the rest carried (short term first)
  g = Totals();
  g.st = -10000;
  e = estimate(t, p, g);
  CHECK_NEAR(e.loss_deduction, 3000);
  CHECK_NEAR(e.carry_st, 7000);
  CHECK_NEAR(e.carry_lt, 0);
  // netting: a short-term gain eaten by a long-term loss
  g.st = 5000;
  g.lt = -8000;
  e = estimate(t, p, g);
  CHECK_NEAR(e.net, -3000);
  CHECK_NEAR(e.loss_deduction, 3000);
  CHECK_NEAR(e.carry_lt, 0);
  // the 3.8% NIIT over $200,000
  p.other_income = 250000;
  g = Totals();
  g.st = 50000;
  e = estimate(t, p, g);
  CHECK_NEAR(e.niit, 0.038 * 50000);
  // carryforward in
  p.other_income = 100000;
  p.st_carryforward = 4000;
  g = Totals();
  g.st = 10000;
  CHECK_NEAR(estimate(t, p, g).st, 6000);
  // Section 1256: 60% long term
  p.st_carryforward = 0;
  g = Totals();
  g.s1256 = 10000;
  e = estimate(t, p, g);
  CHECK_NEAR(e.lt, 6000);
  CHECK_NEAR(e.st, 4000);
  // the state rate on the gain
  p.state_rate = 0.05;
  g = Totals();
  g.st = 10000;
  CHECK_NEAR(estimate(t, p, g).state, 500);
  // mark-to-market what-if: the wash sale adjustment undone, losses unlimited
  p.state_rate = 0;
  g = Totals();
  g.st = -20000;
  CHECK(trader_whatif_total(t, p, g) < estimate(t, p, g).total);
}

TEST(harvest) {
  Tables t = tables();
  Profile p;
  p.status = "single";
  p.other_income = 120000;
  Book b = book({T("2026-02-02", "BUY", "WIN", 100, 50), T("2026-03-02", "SELL", "WIN", 100, 100),   // +5,000 ST
                 T("2026-04-01", "BUY", "DOG", 100, 80),                                            // down 30 a share
                 T("2025-01-10", "BUY", "OLD", 100, 60),                                            // long term, down 20
                 T("2026-10-01", "BUY", "NEW", 100, 40), T("2026-11-20", "BUY", "NEW", 10, 30)});  // recent buy
  std::map<std::string, double> px = {{"DOG", 50}, {"OLD", 40}, {"NEW", 30}};
  std::map<std::string, std::vector<std::string>> repl = {{"DOG", {"CAT"}}};
  HarvestPlan h = harvest(b, t, p, px, D("2026-12-08"), "st", 0, repl);
  CHECK_NEAR(h.target, 5000);
  CHECK_NEAR(h.total_loss, -5000);   // all of DOG (-3,000 short term), then all of OLD (-2,000 long term)
  CHECK_EQ(h.picks.size(), 2u);
  CHECK(h.picks[0].symbol == "DOG");
  CHECK_NEAR(h.picks[0].qty, 100);
  CHECK(h.picks[0].safe_rebuy == D("2027-01-08"));
  CHECK(h.picks[0].replacements.size() == 1);
  CHECK(h.tax_after < h.tax_before);
  // NEW's first lot is blocked by the buy on 11/20
  CHECK_EQ(h.blocked.size(), 1u);
  CHECK(h.blocked[0].free_day == D("2026-12-21"));
  // a dollar amount: trims
  HarvestPlan a = harvest(b, t, p, px, D("2026-12-08"), "amount", 1000, repl);
  CHECK_NEAR(a.total_loss, -1020);   // 34 DOG shares at $30
  CHECK_NEAR(a.picks[0].qty, 34);
}

TEST(guard) {
  Book b = book({T("2026-11-02", "BUY", "XYZ", 100, 10), T("2026-11-20", "SELL", "XYZ", 100, 8),
                 T("2026-10-01", "BUY", "QQQ", 10, 500)});
  Settings s;
  std::map<std::string, double> px = {{"QQQ", 450}};
  auto g = wash_guard(b, s, "XYZ", D("2026-12-08"), px);
  CHECK_EQ(g.size(), 1u);
  CHECK(g[0].kind == "loss_sale");
  CHECK(g[0].safe_day == D("2026-12-21"));
  CHECK_NEAR(g[0].amount, 200);
  CHECK(wash_guard(b, s, "XYZ", D("2026-12-21"), px).empty());
  auto q = wash_guard(b, s, "QQQ", D("2026-12-08"), px);
  CHECK_EQ(q.size(), 1u);
  CHECK(q[0].kind == "open_loss");
  auto c = wash_guard(b, s, "BTC-USD", D("2026-12-08"), px);
  CHECK(c.size() == 0 || c[0].kind == "flag");
}

TEST(form_8949_and_files) {
  Profile p;
  Book b = book({T("2026-03-02", "BUY", "XYZ", 100, 10), T("2026-04-01", "SELL", "XYZ", 100, 7.5),
                 T("2026-04-15", "BUY", "XYZ", 100, 8)});
  std::string csv = form8949_csv(b, p, 2026);
  CHECK(csv.find("8949,I,A,100 sh XYZ,03/02/2026,04/01/2026,750.00,1000.00,W,250.00,0.00,brk,1") != std::string::npos);
  const std::string dir = scratch();
  // trades CSV round trip
  {
    std::ofstream f(dir + "/in.csv");
    f << "date,account,symbol,action,qty,price,fees,kind\n"
         "2026-03-02,brk,xyz,Buy,100,10,1.00,stock\n"
         "03/05/2026,brk,AAPL260619C00250000,BTO,1,2.50,0.65,\n"
         "2026-04-01,brk,XYZ,STC,\"100\",\"$7.50\",1.00,stock\n";
  }
  std::vector<Trade> v;
  std::string err;
  CHECK(read_trades_csv(dir + "/in.csv", v, &err));
  CHECK_EQ(v.size(), 3u);
  CHECK(v[0].symbol == "XYZ" && v[0].action == "BUY");
  CHECK(v[1].kind == Kind::Option && v[1].multiplier == 100 && v[1].underlying == "AAPL");
  CHECK(v[2].action == "SELL" && near(v[2].price, 7.5));
  CHECK(write_trades_csv(dir + "/out.csv", v, &err));
  std::vector<Trade> w;
  CHECK(read_trades_csv(dir + "/out.csv", w, &err));
  CHECK_EQ(w.size(), 3u);
  CHECK(w[1].kind == Kind::Option && near(w[1].fees, 0.65));
  // the virtual journal
  {
    std::ofstream f(dir + "/journal.jsonl");
    f << "{\"time\": \"2026-12-01T10:00:00\", \"event\": \"start\", \"cash\": 100000}\n"
         "{\"time\": \"2026-12-01T10:01:00\", \"event\": \"fill\", \"symbol\": \"SPY\", \"stock\": true, \"intent\": \"BTO\", \"qty\": 10, \"price\": 600.5, \"fee\": 0}\n"
         "{\"time\": \"2026-12-02T10:01:00\", \"event\": \"fill\", \"symbol\": \"SPY\", \"stock\": true, \"intent\": \"STC\", \"qty\": 4, \"price\": 586.1868, \"fee\": 0}\n"
         "{\"time\": \"2026-12-03T10:01:00\", \"event\": \"fill\", \"symbol\": \"SPY261218C00600000\", \"intent\": \"BTO\", \"qty\": 1, \"price\": 5.1, \"fee\": 0.65}\n"
         "{\"time\": \"2026-12-18T16:00:00\", \"event\": \"expired_worthless\", \"symbol\": \"SPY261218C00600000\", \"qty\": 1}\n";
  }
  std::vector<Trade> j;
  std::vector<std::string> notes;
  CHECK(read_virtual_journal(dir + "/journal.jsonl", false, j, notes, &err));
  CHECK_EQ(j.size(), 4u);
  Book vb = book(j);
  CHECK_EQ(vb.sales.size(), 2u);
  CHECK_NEAR(vb.sales[0].gain(), 4 * (586.1868 - 600.5));
  CHECK_NEAR(vb.sales[1].gain(), -510.65);
  {
    std::ofstream f(dir + "/crypto.jsonl");
    f << "{\"time\": \"2026-12-01T10:01:00\", \"event\": \"fill\", \"symbol\": \"BTC-USD\", \"kind\": \"spot\", \"action\": \"buy\", \"qty\": \"0.25\", \"price\": 90000, \"fee\": 22.5}\n";
  }
  j.clear();
  CHECK(read_virtual_journal(dir + "/crypto.jsonl", true, j, notes, &err));
  CHECK(j.size() == 1 && j[0].kind == Kind::Crypto && near(j[0].qty, 0.25) && j[0].account == "virtual-crypto");
  // profile round trip, replacements file
  Profile q;
  q.status = "mfj";
  q.state_rate = 0.05;
  q.settings.ira_accounts.insert("roth");
  CHECK(save_profile(dir + "/profile.json", q, &err));
  Profile r;
  CHECK(load_profile(dir + "/profile.json", r, &err));
  CHECK(r.status == "mfj" && near(r.state_rate, 0.05) && r.settings.ira_accounts.count("roth"));
  Settings s;
  std::map<std::string, std::vector<std::string>> repl;
  CHECK(load_replacements(g_data + "/tax/replacements.json", s, repl, &err));
  CHECK(wash_group(s, "GOOG") == wash_group(s, "GOOGL"));
  CHECK(s.similar.count("VOO") && !repl["SPY"].empty());
  std::filesystem::remove_all(dir);
}

// ---- 12/18/2026: IRA accounts, broker exports, P&L by ticker, the harvest by risk ----

TEST(ira_sales_not_taxable_and_not_washed) {
  Settings s;
  s.ira_accounts.insert("ira");
  // a loss inside the IRA, with a buy back inside the IRA: no deduction, no wash sale
  Book b = book({T("2026-01-05", "BUY", "XYZ", 10, 50, "ira"), T("2026-03-01", "SELL", "XYZ", 10, 40, "ira"),
                 T("2026-03-10", "BUY", "XYZ", 10, 41, "ira"), T("2026-02-01", "BUY", "ABC", 10, 10, "brk"),
                 T("2026-04-01", "SELL", "ABC", 10, 15, "brk")},
                s);
  CHECK(b.washes.empty());
  Totals t = year_totals(b, 2026);
  CHECK_NEAR(t.st, 50);   // only the taxable account's sale
  CHECK(t.sales == 1);
  // a taxable loss with an IRA buy: permanently disallowed (as before)
  Book c = book({T("2026-01-05", "BUY", "XYZ", 10, 50, "brk"), T("2026-03-01", "SELL", "XYZ", 10, 40, "brk"),
                 T("2026-03-10", "BUY", "XYZ", 10, 41, "ira")},
                s);
  CHECK(c.washes.size() == 1 && c.washes[0].permanent);
  CHECK_NEAR(year_totals(c, 2026).st, 0);
}

TEST(chase_activity_and_realized) {
  const std::string dir = (std::filesystem::temp_directory_path() / "ott_test_tax_chase").u8string();
  std::filesystem::create_directories(dir);
  {
    std::ofstream f(dir + "/act.csv");
    f << "J.P. Morgan Self-Directed Investing\nAccount,...1234\n"
         "Trade Date,Post Date,Type,Description,Ticker,Security Type,Quantity,Price USD,Amount USD,Commission\n"
         "01/12/2026,01/12/2026,Buy,SNAP INC CL A,SNAP,Equity,400,14.25,-5700.00,0\n"
         "02/03/2026,02/03/2026,Dividend,COCA COLA CO,KO,Equity,,,12.40,\n"
         "3/9/2026,3/9/2026,Buy,COFFEE HOLDING CO,JVA,Equity,100,,\"-$501.00\",1.00\n"
         "09/15/2026,09/15/2026,Sell,SNAP INC CL A,SNAP,Equity,-100,10.00,1000.00,0\n"
         "10/01/2026,10/01/2026,Buy to Open,CALL TSLA 01/15/2027 400.00,,Option,1,25.00,-2500.65,0.65\n"
         "10/02/2026,10/02/2026,Sell to Open,AAPL Jan 15 2027 250 Put,AAPL,Option,2,5.10,1019.00,1.00\n"
         "10/03/2026,10/03/2026,Assigned,PUT MSFT 10/02/2026 400.00,MSFT,Option,1,,,\n"
         "Total,,,,,,,,,\n";
  }
  CHECK(chase_file_kind(dir + "/act.csv") == "activity");
  std::vector<Trade> tr;
  ImportReport rep;
  std::string err;
  CHECK(read_chase_activity(dir + "/act.csv", "chase", tr, rep, &err));
  CHECK(tr.size() == 5 && rep.rows == 7 && rep.skipped == 2 && rep.skipped_types["Dividend"] == 1);
  if(tr.size() == 5) {
    CHECK(tr[0].symbol == "SNAP" && tr[0].action == "BUY" && near(tr[0].qty, 400) && near(tr[0].price, 14.25) && tr[0].date == D("2026-01-12"));
    CHECK(tr[1].symbol == "JVA" && tr[1].action == "BUY" && near(tr[1].price, 5.00) && near(tr[1].fees, 1));   // the price from the amount
    CHECK(tr[2].action == "SELL" && near(tr[2].qty, 100));
    CHECK(tr[3].symbol == "TSLA270115C00400000" && tr[3].kind == Kind::Option && near(tr[3].multiplier, 100) && tr[3].action == "BUY");
    CHECK(tr[4].symbol == "AAPL270115P00250000" && tr[4].action == "SELL");
  }
  {
    std::ofstream f(dir + "/gl.csv");
    f << "Realized Gain/Loss\n"
         "Description,Ticker,Quantity,Date Acquired,Date Sold,Proceeds,Cost Basis,Wash Sale Loss Disallowed,Gain/Loss,Term\n"
         "INTEL CORP,INTC,200,03/09/2026,09/15/2026,\"$4,000.00\",\"$6,000.00\",,\"($2,000.00)\",Short Term\n"
         "APPLE INC,AAPL,10,01/05/2024,06/01/2026,2000.00,1500.00,,500.00,Long Term\n"
         "NIO INC,NIO,100,02/01/2026,04/01/2026,400.00,600.00,50.00,-150.00,Short\n"
         "Total,,,,,6400.00,8100.00,50.00,-1650.00,\n";
  }
  CHECK(chase_file_kind(dir + "/gl.csv") == "realized");
  std::vector<RealizedRow> rr;
  CHECK(read_chase_realized(dir + "/gl.csv", "chase", rr, rep, &err));
  CHECK(rr.size() == 3 && rep.notes.empty());
  CHECK(write_realized_csv(dir + "/realized.csv", rr, &err));
  std::vector<RealizedRow> back;
  CHECK(read_realized_csv(dir + "/realized.csv", back, &err) && back.size() == 3);
  // the trades' own chase sales of 2026 are superseded by the file; another account's stay
  Book b = book({T("2026-03-09", "BUY", "INTC", 200, 30, "chase"), T("2026-09-15", "SELL", "INTC", 200, 20, "chase"),
                 T("2026-02-01", "BUY", "F", 10, 10, "webull"), T("2026-05-01", "SELL", "F", 10, 12, "webull")});
  CHECK(apply_realized(b, Settings(), back) == 1);
  Totals t = year_totals(b, 2026);
  CHECK_NEAR(t.st, -2000 - 150 + 20);
  CHECK_NEAR(t.lt, 500);
  CHECK_NEAR(t.wash_disallowed, 50);
  std::filesystem::remove_all(dir);
}

TEST(occ_and_last_weekday) {
  CHECK(occ_symbol("BRK.B", D("2027-01-15"), 'C', 450.5) == "BRKB270115C00450500");
  CHECK(last_weekday(2026) == D("2026-12-31"));   // a Thursday
  CHECK(last_weekday(2027) == D("2027-12-31"));   // a Friday
  CHECK(last_weekday(2028) == D("2028-12-29"));   // Dec 31 2028 is a Sunday
}

TEST(pnl_by_ticker_groups_options) {
  Book b = book({T("2026-03-02", "BUY", "AAPL270115C00200000", 2, 10, "webull", Kind::Option),
                 T("2026-05-05", "SELL", "AAPL270115C00200000", 2, 22, "webull", Kind::Option), T("2026-02-10", "BUY", "AAPL", 10, 100, "chase"),
                 T("2026-06-10", "SELL", "AAPL", 5, 90, "chase"), T("2026-01-10", "BUY", "F", 100, 12, "webull")});
  auto rows = pnl_by_ticker(b, {{"AAPL", 110}, {"F", 10}}, 2026, false, false);
  CHECK(rows.size() == 2);
  if(rows.size() == 2) {
    CHECK(rows[0].ticker == "AAPL" && near(rows[0].realized(), 2400 - 50) && near(rows[0].realized_options, 2400));
    CHECK(near(rows[0].open_shares, 5) && near(rows[0].unrealized, 50));
    CHECK(rows[1].ticker == "F" && near(rows[1].unrealized, -200) && near(rows[1].realized(), 0));
  }
  auto by = pnl_by_ticker(b, {}, 2026, true, false);
  CHECK(by.size() == 3);   // AAPL chase, AAPL webull, F webull
  CHECK(pnl_csv(rows, 2026).find("AAPL,,2350.00") != std::string::npos);
}

TEST(harvest_by_risk_order_trim_and_wash) {
  Settings s;
  s.ira_accounts.insert("chase_ira");
  // realized +5,000 (NVDA); open losers: LOSS1 (EPS -2), LOSS2 (EPS -1, two lots), BLOCK (an IRA buy 10 days ago), WIN (a gain)
  Book b = book({T("2026-02-10", "BUY", "NVDA", 100, 100, "webull"), T("2026-07-15", "SELL", "NVDA", 100, 150, "webull"),
                 T("2026-03-01", "BUY", "LOSS1", 100, 50, "webull"), T("2026-03-02", "BUY", "LOSS2", 100, 40, "chase"),
                 T("2026-04-02", "BUY", "LOSS2", 100, 30, "chase"), T("2026-03-03", "BUY", "BLOCK", 100, 20, "webull"),
                 T("2026-12-08", "BUY", "BLOCK", 10, 9, "chase_ira"), T("2026-03-04", "BUY", "WIN", 10, 10, "chase")},
                s);
  std::map<std::string, double> px = {{"LOSS1", 20}, {"LOSS2", 10}, {"BLOCK", 10}, {"WIN", 30}};
  RiskOptions o;
  o.target_net = -2500;
  o.eps = {{"LOSS1", -2}, {"LOSS2", -1}, {"BLOCK", -5}, {"WIN", 3}};
  RiskPlan p = harvest_by_risk(b, s, px, D("2026-12-18"), 2026, o, {});
  CHECK_NEAR(p.realized_net, 5000);
  CHECK_NEAR(p.need, 7500);
  CHECK(p.deadline == D("2026-12-31"));
  CHECK(p.picks.size() == 2);
  if(p.picks.size() == 2) {
    // LOSS1 first (EPS -2): all of it, -3,000
    CHECK(p.picks[0].symbol == "LOSS1" && p.picks[0].full && near(p.picks[0].gain, -3000) && near(p.picks[0].cash, 2000));
    // LOSS2 (EPS -1) is trimmed by FIFO to the 4,500 still needed: 100 x -30 (the 40 lot) + 75 x -20 (the 30 lot)
    CHECK(p.picks[1].symbol == "LOSS2" && !p.picks[1].full && near(p.picks[1].qty, 175) && near(p.picks[1].gain, -4500));
    CHECK(p.picks[1].safe_rebuy == D("2027-01-18"));
  }
  CHECK_NEAR(p.net_after, -2500);
  // BLOCK is held back by the IRA buy (permanent), WIN by its gain
  bool block = false, win = false;
  for(const auto &k : p.skipped) {
    if(k.symbol == "BLOCK" && k.why.find("PERMANENTLY") != std::string::npos && k.free_day == D("2027-01-08")) block = true;
    if(k.symbol == "WIN" && k.why.find("gain") != std::string::npos) win = true;
  }
  CHECK(block && win);
  // the IRA's own lot is never a pick
  for(const auto &k : p.picks) CHECK(k.account != "chase_ira");
  // the target already met: nothing to sell
  o.target_net = 6000;
  CHECK(harvest_by_risk(b, s, px, D("2026-12-18"), 2026, o, {}).picks.empty());
}

TEST(harvest_by_risk_ira_buy_sold_since_still_holds) {
  // the IRA bought 10 days ago and sold since: the buy is in the window, so the loss sale is still held back
  Settings s;
  s.ira_accounts.insert("chase_ira");
  Book b = book({T("2026-02-10", "BUY", "NVDA", 100, 100, "chase"), T("2026-07-15", "SELL", "NVDA", 100, 150, "chase"),
                 T("2026-10-05", "BUY", "WUL", 600, 13, "chase"), T("2026-12-10", "BUY", "WUL", 500, 12, "chase_ira"),
                 T("2026-12-18", "SELL", "WUL", 500, 11, "chase_ira")},
                s);
  RiskOptions o;
  o.target_net = 0;
  RiskPlan p = harvest_by_risk(b, s, {{"WUL", 10}}, D("2026-12-21"), 2026, o, {});
  CHECK(p.picks.empty());
  CHECK(p.skipped.size() == 1 && p.skipped[0].why.find("PERMANENTLY") != std::string::npos &&
        p.skipped[0].why.find("sold since") != std::string::npos && p.skipped[0].free_day == D("2027-01-10"));
  // 31 days after the IRA buy it can be sold
  p = harvest_by_risk(b, s, {{"WUL", 10}}, D("2027-01-10"), 2026, o, {});
  CHECK(p.picks.size() == 1);
}

TEST(harvest_by_risk_same_position_recent_buy) {
  // a buy 5 days ago in the same position: selling all of it is fine, a trim would wash
  Book b = book({T("2026-02-10", "BUY", "NVDA", 100, 100), T("2026-07-15", "SELL", "NVDA", 100, 120), T("2026-03-01", "BUY", "P", 100, 10),
                 T("2026-12-13", "BUY", "P", 100, 6)});
  RiskOptions o;
  o.target_net = 0;   // need 2,000: P all -> -1,000 + -100 = -1,100 (a full sale, no wash)
  RiskPlan p = harvest_by_risk(b, Settings(), {{"P", 5}}, D("2026-12-18"), 2026, o, {});
  CHECK(p.picks.size() == 1 && p.picks[0].full && near(p.picks[0].gain, -600));
  o.target_net = 1900;   // need 100: a trim of the older lot would leave the new one: held back
  p = harvest_by_risk(b, Settings(), {{"P", 5}}, D("2026-12-18"), 2026, o, {});
  CHECK(p.picks.empty() && p.skipped.size() == 1 && p.skipped[0].why.find("whole position") != std::string::npos);
}

TEST(chase_transactions_export_layout) {
  // the layout of J.P. Morgan Self-Directed Investing's "account transactions" CSV (December 2026), made-up rows
  const std::string dir = (std::filesystem::temp_directory_path() / "ott_test_tax_chase2").u8string();
  std::filesystem::create_directories(dir);
  {
    std::ofstream f(dir + "/tx.csv", std::ios::binary);
    f << "\xEF\xBB\xBF" "Trade Date,Post Date,Settlement Date,Account Name,Account Number,Account Type,Type,Description,Cusip,Ticker,"
         "Security Type,Local Currency,Price USD,Price Local,Quantity,G/L Short USD,G/L Short Local,G/L Long USDs,G/L Long Local,"
         "Amount USD,Amount Local,Income USD,Income Local,Balance,Commissions USD,Commissions Local,Tran Code,Tran Code Description,"
         "Broker,Check Number,Tax Withheld\n"
         "\"12/11/2026\",\"12/11/2026\",\"12/11/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"BNK\",\"BANKLINK ACH PUSH 0000\",\"\",\"\","
         "\"Other\",\"USD\",\"0\",\"0\",\"0\",\"\",\"\",\"\",\"\",\"-15000\",\"-15000\",\"\",\"\",\"\",\"\",\"\",\"0\",\"BNK\",\"\",\"\",\"\"\n"
         "\"12/7/2026\",\"12/7/2026\",\"12/7/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"WDL\",\"J P MORGAN DEPOSIT SWEEP INTRA-DAY WITHDRWAL\","
         "\"\",\"QAJDS\",\"Money Market\",\"USD\",\"0\",\"0\",\"-5640\",\"\",\"\",\"\",\"\",\"5640\",\"5640\",\"\",\"\",\"\",\"\",\"\",\"0\",\"WDL\",\"\",\"\",\"\"\n"
         "\"12/4/2026\",\"12/4/2026\",\"12/7/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"Buy\",\"MARA HOLDINGS INC COMMON STOCK UNSOLICITED\","
         "\"565788106\",\"MARA\",\"Stock\",\"USD\",\"5.64\",\"5.64\",\"1000\",\"\",\"\",\"\",\"\",\"-5640\",\"-5640\",\"\",\"\",\"\",\"\",\"\",\"0\",\"Buy\",\"\",\"\",\"\"\n"
         "\"11/30/2026\",\"11/30/2026\",\"12/1/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"Sell\",\"SOME CO COMMON STOCK\","
         "\"000000000\",\"ANT\",\"Stock\",\"USD\",\"99.74\",\"99.74\",\"-100\",\"\",\"\",\"\",\"\",\"9973.83\",\"9973.83\",\"\",\"\",\"\",\"\",\"\",\"0\",\"Sell\",\"\",\"\",\"\"\n"
         "\"11/17/2026\",\"11/17/2026\",\"11/17/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"STK SPLT\",\"SELECTQUOTE REVERSE SPLIT\","
         "\"\",\"SLQT\",\"Stock\",\"USD\",\"0\",\"0\",\"-950\",\"\",\"\",\"\",\"\",\"0\",\"0\",\"\",\"\",\"\",\"\",\"\",\"0\",\"STK SPLT\",\"\",\"\",\"\"\n"
         "\"10/1/2026\",\"10/1/2026\",\"10/1/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"Reinvest\",\"DEPOSIT SWEEP REINVEST\","
         "\"\",\"QAJDS\",\"Money Market\",\"USD\",\"1\",\"1\",\"3.2\",\"\",\"\",\"\",\"\",\"-3.2\",\"-3.2\",\"\",\"\",\"\",\"\",\"\",\"0\",\"Reinvest\",\"\",\"\",\"\"\n"
         "\"9/1/2026\",\"9/1/2026\",\"9/1/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"Dividend\",\"MICRON DIVIDEND\","
         "\"\",\"MU\",\"Stock\",\"USD\",\"0\",\"0\",\"0\",\"\",\"\",\"\",\"\",\"1.5\",\"1.5\",\"1.5\",\"\",\"\",\"\",\"\",\"0\",\"Dividend\",\"\",\"\",\"\"\n"
         "\"8/3/2026\",\"8/3/2026\",\"8/4/2026\",\"X Brokerage\",\"...0000\",\"Brokerage\",\"Buy\",\"SOME CITY GO BOND 4% 2030\","
         "\"111111111\",\"\",\"Municipal Bond\",\"USD\",\"101.2\",\"101.2\",\"10000\",\"\",\"\",\"\",\"\",\"-10120\",\"-10120\",\"\",\"\",\"\",\"\",\"\",\"0\",\"Buy\",\"\",\"\",\"\"\n";
  }
  CHECK(chase_file_kind(dir + "/tx.csv") == "activity");
  std::vector<Trade> tr;
  ImportReport rep;
  std::string err;
  CHECK(read_chase_activity(dir + "/tx.csv", "chase", tr, rep, &err));
  CHECK(tr.size() == 2 && rep.rows == 8);
  if(tr.size() == 2) {   // newest first in the file: read oldest first
    CHECK(tr[1].symbol == "MARA" && tr[1].action == "BUY" && near(tr[1].qty, 1000) && near(tr[1].price, 5.64) && near(tr[1].fees, 0));
    CHECK(tr[0].symbol == "ANT" && tr[0].action == "SELL" && near(tr[0].qty, 100) && near(tr[0].fees, 0.17));   // the fee is in the amount
  }
  bool split = false, bond = false;
  for(const auto &n : rep.notes) {
    if(n.find("SLQT") != std::string::npos && n.find("split") != std::string::npos) split = true;
    if(n.find("bond") != std::string::npos) bond = true;
  }
  CHECK(split && bond);
  CHECK(rep.skipped_types["Dividend"] == 1 && rep.skipped_types["WDL (money market)"] == 1 && rep.skipped_types["Reinvest (money market)"] == 1);
  std::filesystem::remove_all(dir);
}

TEST(sale_before_the_history_then_a_buy) {
  // shares bought before the trades start are sold, then bought again: the new buy is an open lot, not a cover of a
  // short that never was, and the unmatched sale is flagged once
  Book b = book({T("2026-01-02", "SELL", "RIOT", 1000, 12), T("2026-03-01", "BUY", "RIOT", 500, 10)});
  double open = 0;
  for(const Lot &l : b.lots)
    if(l.qty > 0 && !l.is_short) open += l.qty;
  CHECK_NEAR(open, 500);
  CHECK(b.sales.empty() && b.flags.size() == 1);
}

TEST(chase_same_day_round_trip) {
  // newest first, no time of day: a buy and a sell of the same shares on one day are a round trip, buy first
  const std::string dir = (std::filesystem::temp_directory_path() / "ott_test_tax_chase3").u8string();
  std::filesystem::create_directories(dir);
  {
    std::ofstream f(dir + "/tx.csv");
    f << "Trade Date,Type,Description,Ticker,Security Type,Price USD,Quantity,Amount USD\n"
         "6/2/2026,Sell,PALANTIR,PLTR,Stock,165,-500,82500\n"
         "6/1/2026,Buy,PALANTIR,PLTR,Stock,159.79,1000,-159790\n"
         "6/1/2026,Sell,PALANTIR,PLTR,Stock,161,-1000,161000\n"
         "5/1/2026,Buy,PALANTIR,PLTR,Stock,150,1000,-150000\n";
  }
  std::vector<Trade> tr;
  ImportReport rep;
  std::string err;
  CHECK(read_chase_activity(dir + "/tx.csv", "chase", tr, rep, &err) && tr.size() == 4);
  if(tr.size() == 4) CHECK(tr[0].action == "BUY" && tr[1].action == "SELL" && tr[2].action == "BUY" && tr[3].action == "SELL");
  // the 6/1 sell closes the 5/1 lot (FIFO; it held 1000), so the 6/1 buy stays the order the file gave (bottom row first)
  Book b = book(tr);
  CHECK(b.flags.empty());
  // a same-day round trip on shares not held before: the buy is moved ahead of the sell
  {
    std::ofstream f(dir + "/tx2.csv");
    f << "Trade Date,Type,Description,Ticker,Security Type,Price USD,Quantity,Amount USD\n"
         "5/11/2026,Buy,JOBY,JOBY,Stock,11,10000,-110000\n"
         "5/11/2026,Sell,JOBY,JOBY,Stock,11.5,-9000,103500\n";
  }
  tr.clear();
  CHECK(read_chase_activity(dir + "/tx2.csv", "chase", tr, rep, &err) && tr.size() == 2);
  if(tr.size() == 2) CHECK(tr[0].action == "BUY" && tr[1].action == "SELL");
  Book c = book(tr);
  CHECK(c.flags.empty() && c.sales.size() == 1 && near(year_totals(c, 2026).st, 4500));
  std::filesystem::remove_all(dir);
}

int main(int argc, char **argv) {
  g_data = argc > 1 ? argv[1] : "../../data";
  return ooa_test::run_all();
}
