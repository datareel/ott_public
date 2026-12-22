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
// OTT's tax tools (ott tax; docs/PLAN.md section 7, docs/tax.md). Planning estimates only, not tax advice: the
// broker's 1099-B / 1099-DA and a tax professional have the final word. Every recommendation is a sale the person
// places by hand.
//
//   trades -> build_book()   lots, closed lots (Form 8949 rows), wash sale adjustments, flags
//   tables + profile + totals -> estimate()     federal (brackets, 0/15/20%, NIIT), state, loss limit, carryforward
//   book + prices -> harvest()                  lots to sell or trim for a loss to offset the year's gains
//   book + symbol + day -> wash_guard()         "buying now makes the loss on <sale> a wash sale; first safe day"
//
// The year's tables (brackets, rates, limits) live in data/tax/<year>/federal.json, so a law change is a data
// change. No DataReel here: the standard library and nlohmann/json only (it builds into ott and its tests alone).
// ----------------------------------------------------------- //
#ifndef OTT_TAX_TAX_H
#define OTT_TAX_TAX_H

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace ott {
namespace tax {

// ---- days (a civil day count, 1970-01-01 = 0) ----
using Day = std::int64_t;
Day days_from_civil(int y, int m, int d);
void civil_from_days(Day z, int &y, int &m, int &d);
int year_of(Day d);
// "YYYY-MM-DD" (any time after it is ignored: "2026-12-09T16:00:00") or "MM/DD/YYYY"
bool parse_date(const std::string &s, Day &out);
std::string date_text(Day d);
// The same day n years on (Feb 29 -> Feb 28)
Day add_years(Day d, int n);
// Held more than one year: the holding period starts the day after the purchase, so a sale on the one-year
// anniversary is still short term and the day after it is long term
bool is_long_term(Day hold_start, Day sold);
// The first day a lot held since hold_start is long term
Day long_term_day(Day hold_start);

// ---- what a trade is ----
enum class Kind { Stock, Option, Crypto, Sec1256 };
const char *kind_name(Kind k);
bool parse_kind(const std::string &s, Kind &k);   // stock|etf|option|crypto|1256 (future, index_option)

// An option's underlying and right from an OCC symbol ("AAPL270115C00200000", "SPXW 261218P05000000"); false if
// the symbol is not an option symbol
bool occ_parts(const std::string &symbol, std::string &underlying, char &right);

struct Trade {
  Day date = 0;
  int seq = 0;                // the order the trades happened in (set by the loader: file order within a day)
  std::string account = "default";
  std::string symbol;
  std::string action;         // BUY SELL SHORT COVER EXPIRE (BTO STC STO BTC are read as these)
  double qty = 0;             // shares, contracts or coins (always positive)
  double price = 0;           // per share / coin; per share of an option (the multiplier makes the contract)
  double fees = 0;            // the whole trade's commission and fees
  double multiplier = 1;      // 100 for a standard option
  Kind kind = Kind::Stock;
  std::string underlying;     // an option's stock (from the OCC symbol when empty)
  int lot = 0;                // a sale's specific lot (0: the lot method)
  std::string source;         // where the trade came from (file:line, virtual journal)
};

// Trades CSV: header "date,account,symbol,action,qty,price,fees,kind[,multiplier,underlying,lot]"
bool read_trades_csv(const std::string &path, std::vector<Trade> &out, std::string *error);
bool write_trades_csv(const std::string &path, const std::vector<Trade> &trades, std::string *error);
// The virtual trader's fills (<data>/virtual/journal.jsonl, crypto_journal.jsonl) as trades in account
// "virtual" / "virtual-crypto"; options that expired worthless close at 0; exercises and assignments are listed
// in notes (enter the stock side by hand)
bool read_virtual_journal(const std::string &path, bool crypto, std::vector<Trade> &out, std::vector<std::string> &notes,
                          std::string *error);

// ---- the books ----
struct Settings {
  std::string method = "fifo";              // fifo lifo hifo lofo (a trade's lot column overrides)
  bool crypto_wash = false;                 // spot crypto is property: no wash sale rule under 2026 law
  std::set<std::string> ira_accounts;       // a replacement bought here makes the loss permanently disallowed
  std::map<std::string, std::string> identical;   // symbol -> group: substantially identical (share classes)
  std::map<std::string, std::string> similar;     // symbol -> group: possibly identical (same index funds): flagged
  std::map<int, std::map<std::string, double>> marks;   // year -> symbol -> year-end price (Section 1256)
};

struct Lot {
  int id = 0;
  int trade_seq = 0;
  std::string account, symbol, underlying;
  Kind kind = Kind::Stock;
  bool is_short = false;
  Day opened = 0;
  Day hold_start = 0;       // opened, moved back by a wash sale's carried holding period
  double qty = 0;           // open now
  double orig_qty = 0;
  double basis_ps = 0;      // per unit, dollars, fees in: a long's cost, a short's proceeds (wash adjusted)
  double wash_ps = 0;       // the disallowed loss per unit carried in (in basis_ps already)
  double mult = 1;
  double repl_left = 0;     // units not yet used as a wash sale replacement
  int split_from = 0;
  bool ira = false;         // held in an IRA account (Settings::ira_accounts): its sales are not taxable
};

struct Sale {
  int lot_id = 0;
  std::string account, symbol, underlying;
  Kind kind = Kind::Stock;
  bool is_short = false;
  double qty = 0;
  Day acquired = 0, sold = 0, hold_start = 0;
  double proceeds = 0, cost = 0;
  double adjustment = 0;     // a disallowed wash sale loss, added back (Form 8949 column g)
  std::string code;          // W, or "1256", "1256 MTM"
  bool long_term = false;
  bool permanent = false;    // the loss went to an IRA replacement: never recovered
  bool ira = false;          // sold in an IRA account: not taxable, left out of the totals
  bool superseded = false;   // the broker's realized gain / loss file covers this account and year (realized.csv)
  std::string source;        // where a sale from realized.csv came from (file:line)
  double gain() const { return proceeds - cost + adjustment; }
};

struct WashEvent {
  std::size_t sale = 0;      // index in Book::sales
  int replacement_lot = 0;
  std::string replacement_account, replacement_symbol;
  Day replacement_day = 0;
  double qty = 0, disallowed = 0;
  bool permanent = false;
};

struct Flag {
  Day day = 0;
  std::string symbol, text;
};

struct Book {
  std::vector<Lot> lots;          // every lot (closed ones at qty 0)
  std::vector<Sale> sales;        // every closed lot piece, in order
  std::vector<WashEvent> washes;
  std::vector<Flag> flags;        // possible wash sales, straddles, constructive sales, unmatched sales
};

bool build_book(std::vector<Trade> trades, const Settings &s, Book &out, std::string *error);

// The same group for wash sales (identical map, else the symbol; an option is its own symbol)
std::string wash_group(const Settings &s, const std::string &symbol);

// ---- the year's totals ----
struct Totals {
  double st = 0, lt = 0, s1256 = 0;           // gains after wash adjustments
  double st_proceeds = 0, st_cost = 0, st_adj = 0, lt_proceeds = 0, lt_cost = 0, lt_adj = 0;
  double wash_disallowed = 0, wash_permanent = 0;
  int sales = 0;
};
// IRA sales and superseded sales are left out
Totals year_totals(const Book &b, int year, const std::string &account = "");

// ---- the tables and the estimate ----
struct Tables {
  int year = 0;
  std::string source, checked;
  std::map<std::string, std::vector<std::pair<double, double>>> brackets;   // status -> (upper limit, rate)
  std::map<std::string, double> standard_deduction, ltcg_zero_max, ltcg_15_max, niit_threshold, loss_limit;
  double niit_rate = 0.038, rate_15 = 0.15, rate_20 = 0.20, sec1256_lt = 0.60;
};
bool load_tables(const std::string &path, Tables &t, std::string *error);
bool valid_status(const std::string &s);   // single mfj mfs hoh

struct Profile {
  int year = 2026;
  std::string status = "single";
  double other_income = 0;             // ordinary income outside OTT: wages, interest, ordinary dividends
  double qualified_dividends = 0;
  double other_investment_income = 0;  // interest and the like, for the NIIT (already in other_income)
  double other_st = 0, other_lt = 0;   // gains / losses from accounts OTT does not track
  double st_carryforward = 0, lt_carryforward = 0;   // losses carried in (positive numbers)
  double deductions = -1;              // itemized total; -1: the standard deduction
  double state_rate = 0;               // the state's rate on the gains (0.05 = 5%)
  std::string box_st = "A", box_lt = "D", box_crypto_st = "G", box_crypto_lt = "J";   // Form 8949 boxes
  Settings settings;
};
// profile.json (missing file: the defaults); the settings' identical / similar groups come from replacements
bool load_profile(const std::string &path, Profile &p, std::string *error);
bool save_profile(const std::string &path, const Profile &p, std::string *error);

struct Estimate {
  double st = 0, lt = 0;               // net short / long term after netting and carryforwards
  double net = 0;                      // net capital gain (loss below 0)
  double loss_deduction = 0;           // the loss taken against ordinary income (up to the limit)
  double carry_st = 0, carry_lt = 0;   // losses carried to next year
  double agi = 0, taxable = 0, preferential = 0, ordinary_taxable = 0;
  double ordinary_tax = 0, gains_tax = 0, regular_tax = 0, niit = 0, state = 0, total = 0;
  double at0 = 0, at15 = 0, at20 = 0;  // long-term gains and qualified dividends at each rate
  double zero_room = 0;                // more long-term gain that would still be taxed at 0%
  double without_trades = 0;           // the total with OTT's trades left out
  double trades_tax = 0;               // total - without_trades: what the trades cost (below 0: saved)
  double marginal_st = 0, marginal_lt = 0;   // the tax on one more dollar of each
};
Estimate estimate(const Tables &t, const Profile &p, const Totals &g);
// Ordinary income tax on taxable income from the brackets
double bracket_tax(const Tables &t, const std::string &status, double taxable);
// Section 475(f) mark-to-market what-if: every gain ordinary, no wash sale adjustments, no loss limit
double trader_whatif_total(const Tables &t, const Profile &p, const Totals &g);

// ---- tax-loss harvesting ----
struct HarvestPick {
  int lot_id = 0;
  std::string account, symbol;
  Kind kind = Kind::Stock;
  bool is_short = false;
  double qty = 0, lot_qty = 0, price = 0, loss = 0;   // loss below 0
  bool long_term = false;
  Day safe_rebuy = 0;            // the first day a buy back is not a wash sale (sale day + 31)
  bool wash_exempt = false;      // spot crypto (crypto_wash off): buy back at once
  std::vector<std::string> replacements;   // not substantially identical, to keep the exposure
  std::string note;
};
struct HarvestBlocked {
  int lot_id = 0;
  std::string symbol, why;
  double loss = 0;
  Day free_day = 0;
};
struct HarvestPlan {
  std::string mode;             // st, all, amount
  double target = 0;            // the loss wanted
  double realized_st = 0, realized_lt = 0, realized_1256 = 0;
  std::vector<HarvestPick> picks;
  std::vector<HarvestBlocked> blocked;
  double total_loss = 0, tax_before = 0, tax_after = 0;
  std::vector<std::string> gain_notes;   // lots about to turn long term, room at 0%
};
// mode: "st" (offset the net short-term gain), "all" (offset every net gain plus the loss limit), "amount"
HarvestPlan harvest(const Book &b, const Tables &t, const Profile &p, const std::map<std::string, double> &prices, Day today,
                    const std::string &mode, double amount, const std::map<std::string, std::vector<std::string>> &replacements);

// ---- the wash sale guard ----
struct GuardLine {
  std::string kind;     // "loss_sale" (a recent loss a buy would wash), "open_loss" (a buy blocks harvesting), "flag"
  std::string text;
  Day safe_day = 0;
  double amount = 0;
};
std::vector<GuardLine> wash_guard(const Book &b, const Settings &s, const std::string &symbol, Day day,
                                  const std::map<std::string, double> &prices);

// ---- open lots today ----
struct OpenView {
  const Lot *lot = nullptr;
  bool priced = false;
  double price = 0, value = 0, gain = 0;
  bool long_term = false;
  Day long_term_on = 0;
};
std::vector<OpenView> open_lots(const Book &b, const std::map<std::string, double> &prices, Day today);

// Which open lots a sale of qty would close under each method, and the gain each way
struct MethodRow {
  std::string method;
  std::vector<std::pair<int, double>> lots;   // lot id, qty
  double gain_st = 0, gain_lt = 0;
};
std::vector<MethodRow> compare_methods(const Book &b, const std::string &account, const std::string &symbol, double qty,
                                       double price, Day day);

// ---- reports ----
// Form 8949 rows (and Form 6781 rows for Section 1256) as CSV text for one year
std::string form8949_csv(const Book &b, const Profile &p, int year);

// prices file: "symbol,price" lines
bool read_prices(const std::string &path, std::map<std::string, double> &out, std::string *error);
// replacements.json: {"identical": [[...]], "similar": [[...]], "replacements": {"SPY": ["VTI", ...]}}
bool load_replacements(const std::string &path, Settings &s, std::map<std::string, std::vector<std::string>> &repl,
                       std::string *error);


// ---- broker exports, P&L by ticker, harvest by risk (12/18/2026) ----
// realized.csv (<data>/tax/realized.csv): a broker's own realized gain / loss rows, for accounts whose trade
// history OTT does not have in full (the buys were before the activity file starts). Header:
// account,symbol,underlying,kind,qty,acquired,sold,proceeds,cost,wash_adj,term
struct RealizedRow {
  std::string account, symbol, underlying;
  Kind kind = Kind::Stock;
  double qty = 0, proceeds = 0, cost = 0, adjustment = 0;   // adjustment: a disallowed wash sale loss (positive)
  Day acquired = 0, sold = 0;
  bool long_term = false;
  std::string source;
};
bool read_realized_csv(const std::string &path, std::vector<RealizedRow> &out, std::string *error);
bool write_realized_csv(const std::string &path, const std::vector<RealizedRow> &rows, std::string *error);
// The rows become sales; the sales built from trades in the same account and year are marked superseded (the
// broker's file wins), so nothing is counted twice. Returns the number of trade sales superseded.
int apply_realized(Book &b, const Settings &s, const std::vector<RealizedRow> &rows);

// J.P. Morgan Self-Directed Investing (Chase) CSV exports. There is no public retail API: download the account's
// activity (trade history) and its realized gain / loss from the web site, one file per account. The columns are
// found by name (several spellings are read); rows that are not trades (dividends, interest, contributions,
// transfers) are skipped and counted.
struct ImportReport {
  std::string format;            // activity, realized
  int rows = 0, used = 0, skipped = 0;
  std::map<std::string, int> skipped_types;   // the type -> count of rows that are not trades
  std::vector<std::string> notes;             // rows that need a look (option rows not understood, assignments)
};
// "activity", "realized" or "" from the file's header
std::string chase_file_kind(const std::string &path);
bool read_chase_activity(const std::string &path, const std::string &account, std::vector<Trade> &out, ImportReport &rep,
                         std::string *error);
bool read_chase_realized(const std::string &path, const std::string &account, std::vector<RealizedRow> &out, ImportReport &rep,
                         std::string *error);
// An OCC symbol from its parts (AAPL, 2027-01-15, 'C', 200 -> AAPL270115C00200000)
std::string occ_symbol(const std::string &underlying, Day expiry, char right, double strike);

// Realized (this year) and unrealized (open lots at prices) by ticker; an option counts under its underlying
struct PnlRow {
  std::string ticker, account;   // account empty: every account together
  double realized_st = 0, realized_lt = 0, realized_1256 = 0, wash_adj = 0;
  double realized_options = 0;   // the part of the realized total from options
  int sales = 0;
  double open_shares = 0;        // shares (or coins) held; options are in open_contracts
  double open_contracts = 0;
  double cost = 0, value = 0, unrealized = 0;
  int unpriced = 0;              // open lots with no price (their value and gain are left out)
  double realized() const { return realized_st + realized_lt + realized_1256; }
};
// IRA accounts are left out unless include_ira (then their rows are their own, never in the taxable total)
std::vector<PnlRow> pnl_by_ticker(const Book &b, const std::map<std::string, double> &prices, int year, bool by_account,
                                  bool include_ira);
std::string pnl_csv(const std::vector<PnlRow> &rows, int year);

// Tax-loss harvest by risk: walk the open positions from the weakest earnings per share (EPS) to the strongest and
// sell or trim the ones at a loss until the year's net realized gain (every taxable account together) reaches the
// target (-3000: the most a net loss can take against ordinary income). The broker's lot method decides which lots
// a trim closes. Wash sales: a buy of the same security in the last 30 days that the sale does not close (in any
// account; an IRA buy makes the loss permanently disallowed) keeps the position out until its window closes.
struct RiskOptions {
  double target_net = -3000;
  std::map<std::string, double> eps;   // ticker (an option: its underlying) -> EPS
  bool missing_first = false;          // positions with no EPS first (default: last)
  bool include_gains = false;          // sell positions at a gain too, in the same order (their gain adds to the loss needed)
};
struct RiskPick {
  int rank = 0;
  std::string account, symbol, ticker;
  Kind kind = Kind::Stock;
  bool is_short = false, full = false, has_eps = false;
  double eps = 0;
  double qty = 0, position_qty = 0, price = 0, mult = 1;
  double gain = 0;          // what the sale books (below 0: a loss)
  double cash = 0;          // what the sale brings in (a cover spends)
  double st = 0, lt = 0;    // the gain split by term
  std::vector<std::pair<int, double>> lots;   // lot id, qty closed
  Day safe_rebuy = 0;       // the first day a buy back is not a wash sale (0: none needed)
  std::vector<std::string> replacements, notes;
};
struct RiskSkip {
  std::string account, symbol, ticker, why;
  bool has_eps = false;
  double eps = 0, gain = 0, value = 0;
  Day free_day = 0;         // a wash sale window that closes (0: none)
};
struct RiskPlan {
  int year = 0;
  Day today = 0, deadline = 0;      // deadline: the year's last weekday (the trade date counts)
  std::string method;
  double realized_st = 0, realized_lt = 0, realized_1256 = 0, realized_net = 0;
  double target_net = 0, need = 0;  // need: the loss wanted (realized_net - target_net)
  double booked = 0, cash = 0, net_after = 0;
  std::vector<RiskPick> picks;
  std::vector<RiskSkip> skipped;    // blocked by a wash sale, at a gain, no price, an IRA, Section 1256
  std::vector<RiskSkip> not_needed; // positions at a loss left after the target was reached
  std::vector<std::string> warnings;
};
RiskPlan harvest_by_risk(const Book &b, const Settings &s, const std::map<std::string, double> &prices, Day today, int year,
                         const RiskOptions &o, const std::map<std::string, std::vector<std::string>> &replacements);
// The last weekday of a year (holidays aside: Dec 31 is never a market holiday)
Day last_weekday(int year);

}  // namespace tax
}  // namespace ott

#endif  // OTT_TAX_TAX_H
