// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/10/2026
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
// ott: the Open Trading Tools command line (virtual trading; broker paper and live trading through ott broker; docs/cli.md has every option).
//
//   ott quote SYMBOL [--at TIME]                       last quote of a stock, crypto pair or OCC option
//   ott chart SYMBOL [--1m|--5m|--15m|--30m|--1h|--4h|--1d] [--bars N] [--height H] [--at TIME]
//   ott screen gainers|losers [--limit N] [--min-price P] [--at TIME]
//   ott chain TICKER [--exp YYYY-MM-DD] [--rate R] [--at TIME]    the chain with IV and delta
//   ott price OCC [--spot S] [--vol V] [--rate R] [--yield Q] [--at TIME]   BSM and binomial price and Greeks
//   ott order buy|sell|short|cover SYMBOL QTY [--limit P] [--stop P] [--tif DAY|GTC] [--tag T] [--at TIME]
//             [--mode virtual] [--yes]                 preview, confirm, then enter the order
//   ott order cancel ID [--yes] | ott order list       cancel a working order; list every order
//   ott positions                                      the account and the open positions
//   ott account [init [--cash N] [--type cash|margin|portfolio] [--per-contract P] [--per-share P] [--reset]]
//   ott journal [today|YYYY-MM-DD|all] [--events all]  orders, fills and settlements
//   ott alert add SYMBOL --above P|--below P | list | rm ID | check [--at TIME]
//   ott watch gainers [--crypto]|prices|news|positions|earnings|wash [--events FILE]   the manager's watchers
//   ott manager start|stop|status|ensure|run|run-now JOB|pause JOB|resume JOB|reload|test|jobs|init|service
//   ott alerts list|follow|rules|mute WHAT|unmute WHAT|test   the event log and the alert rules (docs/manager.md)
//   ott data synth --out FILE.csv [--underlying SYN --spot 100 --vol 0.3 --days 5 --seed 1 --start DATE]
//   ott data import --csv FILE | span                  fill the quote store; its first / last time
//   ott docs [--path]                                  open the bundled manual (docs/html) in the browser
//   ott version | help
//
// Every command takes --data-dir DIR (else $OTT_DATA, else ~/ott_data) and --db DIR (a quote store to read in
// place of <data>/store). TIME: Eastern "2026-12-08T09:30:00", UTC "...Z", a date, or integer ns; the default is
// the store's last record time ("now" in the data).
// Exit 0 on success, 1 on a usage or data error, 2 when a replay saw an invariant violation, 3 when an order was
// not confirmed.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <chrono>
#include <functional>
#include <optional>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iomanip>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "alerts.h"
#include "manager_cmd.h"
#include "settings_cmd.h"
#include "review_cmd.h"
#include "broker_cmd.h"
#include "tax_more_cmd.h"
#include "feed_cmd.h"
#include "market_clock.h"
#include "alert_router.h"
#include "watchers.h"
#include "binomial.h"
#include "bsm.h"
#include "calendar.h"
#include "chain_store.h"
#include "clock.h"
#include "contract.h"
#include "crypto_account.h"
#include "inputs.h"
#include "iv.h"
#include "json_writer.h"
#include "keystore.h"
#include "unlock.h"
#include "drsecrets.h"
#include "bar_cache.h"
#include "sources.h"
#include "jobs.h"
#include "technicals.h"
#include "cip_market.h"
#include "sip_inputs.h"
#include "sip_run.h"
#include "tam_run.h"
#include "fam_run.h"
#include "cone_run.h"
#include "hold_cone.h"
#include "patterns_run.h"
#include "options_plan.h"
#include "news_run.h"
#include "tax.h"
#include "trades.h"
#include "picks.h"
#include "cip_signals.h"
#include "market_views.h"
#include "nlohmann/json.hpp"
#include "platform.h"
#include "short_rules.h"
#include "utils.h"
#include "virtual_account.h"
#include "workspace.h"

#ifndef OTT_VERSION
#define OTT_VERSION "unknown"
#endif

using namespace ott;

namespace {

struct Args {
  std::string cmd;
  std::vector<std::string> pos;
  std::map<std::string, std::string> opt;
  bool has(const std::string &k) const { return opt.count(k) > 0; }
  std::string get(const std::string &k, const std::string &d = "") const {
    auto it = opt.find(k);
    return it == opt.end() ? d : it->second;
  }
};

// Flags that never take a value (so "--yes SPY" keeps SPY as a word)
bool is_switch(const std::string &k) {
  static const char *s[] = {"yes", "reset", "locate", "rsa-key", "refresh", "no-cache", "1m", "5m", "15m", "30m", "1h", "4h", "1d", "help", "no-book", "save", "virtual", "fetch", "replace", "all", "crypto", "json", "force", "general-rules", "no-daily", "chain", "hot", "preview", "quotes", "cache-only", "rerun", "record", "extended", "print", "no-store", "path", "smartcard", "no-kms", "by-account", "include-gains", "missing-first", "fetch-eps", "no-positions"};
  for(const char *x : s)
    if(k == x) return true;
  return false;
}

Args parse_args(int argc, char **argv) {
  Args a;
  // The command is the first word; options may come before it (ott --data-dir DIR positions)
  for(int i = 1; i < argc; i++) {
    std::string s = argv[i];
    if(a.cmd.empty() && (s.rfind("--", 0) != 0 || s == "--help" || s == "--version")) {
      a.cmd = s;
    } else if(s.rfind("--", 0) == 0 && s.size() > 2) {
      std::string k = s.substr(2);
      auto eq = k.find('=');
      if(eq != std::string::npos) a.opt[k.substr(0, eq)] = k.substr(eq + 1);
      else if(!is_switch(k) && i + 1 < argc && std::string(argv[i + 1]).rfind("--", 0) != 0) a.opt[k] = argv[++i];
      else a.opt[k] = "1";
    } else {
      a.pos.push_back(s);
    }
  }
  return a;
}

int usage(std::ostream &o = std::cerr) {
  o << "usage: ott quote|chart|screen|chain|price|order|positions|account|journal|trades|alert|borrow|data|util|keys|sources|fetch|jobs|technicals|cip|scan|plan|tax|watch|watchlist|settings|manager|alerts|feed|review|replay|compare|broker|docs|version [options]\n"
       "  ott quote SPY            ott chart BTC-USD --1m       ott screen gainers\n"
       "  ott chain AAPL --exp 2027-01-15                       ott price AAPL270115C00200000\n"
       "  ott order buy SPY 10 --limit 600                      ott positions\n"
       "  ott order short GME 100 --limit 25 --locate           ott order buy BTC-USD 0.25\n"
       "  ott order short BTC-PERP 0.5 --leverage 5             ott order combo 'BTO:OCC*1|STO:OCC*1' 1 --limit 1.20\n"
       "  ott journal today        ott alert add NVDA --above 200   ott docs  (the manual in your browser; --path prints where)\n"
       "  ott trades all           (the round trips: net by day, symbol, instrument, hour, tag; win rate, profit factor)\n"
       "  ott scan sip --record    ott review label             ott review scoreboard   ott replay 2026-12-09  (docs/review.md)\n"
       "  ott compare --period week  (your trades next to OSA's, OCA's and OOA's virtual and paper trades, by strategy and period)\n"
       "  ott broker list          ott broker account alpaca    ott broker order alpaca --symbol F --side buy --qty 1 --limit 11 --risk-stop 10.5 --preview  (docs/brokers.md)\n"
       "  ott journal note \"took the gap too early\" --kind lesson --symbol SPY   ott journal export all --csv j.csv\n"
       "  ott util --list          ott util average_down --held 100 --avg 20 --add 100 --price 14\n"
       "  ott keys init            ott keys set alpaca_paper     ott keys list\n"
       "  ott sources list         ott sources test coinbase     ott fetch bars BTC-USD --days 30\n"
       "  ott feed run --pairs BTC-USD,ETH-USD --print           ott feed status  (the real time feeds into the quote store)\n"
       "  ott jobs list            OTT_STANDALONE=1 ott jobs due  (the standalone data jobs)\n"
       "  ott settings list        ott settings history alerts   ott settings restore alerts STAMP  (the settings files)\n"
       "  ott watchlist --quotes   ott watchlist add NVDA AMD --list tech   ott watchlist lists  (the watch lists)\n"
       "  ott technicals BTC-USD --interval 1h      ott technicals AAPL  (OCA's CIP indicators)\n"
       "  ott cip SOL-USD          (OCA's coins in play score, direction, plan and reasons for one pair)\n"
       "  ott scan cip             (OCA's whole coins in play run: the day trade top 10, candidates, gainers)\n"
       "  ott scan sip             (OSA's stocks in play run on the free Nasdaq screen: day trades, shorts, swings)\n"
       "  ott scan sip NVDA AMD    (the same run on the stocks you name)\n"
       "  ott scan swing           (OSA's TAM swing plans: entry, average-down levels, stop, sell points with dates)\n"
       "  ott scan long            (OSA's FAM long holds: fundamentals score, accumulation zone, sell points with dates)\n"
       "  ott plan NVDA            (one stock: OSA's day trade view and swing plan)\n"
       "  ott cone NVDA --t1 190 --stop 178  (OSA's SIP forecast cone: the price range 5 to 60 minutes out)\n"
       "  ott patterns NVDA [--patterns-dir DIR]  (OSA's candlestick and chart patterns: 1, 5, 15 minute and daily)\n"
       "  ott options NVDA          (OOA's options plan: the flow read, the lean, defined risk ideas at the bid / ask)\n"
       "  ott news NVDA --hot       (OSA's news ratings: explode ... dumped, the rule, the hot list test)\n"
       "  ott tax report           ott tax estimate      ott tax harvest --fetch      ott tax wash NVDA  (taxes)\n"
       "  ott fetch products       ott fetch book BTC-USD      ott fetch fear-greed      ott fetch news NVDA\n"
       "  ott fetch chain AAPL     ott fetch short-interest GME ott fetch facts AAPL --concept Revenues\n"
       "  ott fetch fomc           ott fetch halts             ott fetch coins --top 20  ott fetch bls CUUR0000SA0\n"
       "  ott manager start        ott manager status          ott alerts follow  (the process manager: scans, news,\n"
       "                           alerts to the desktop and phone; ott watch gainers|prices|news|positions runs one watcher)\n"
       "  orders: virtual (ott order); the brokers: ott broker (paper; live off until you turn it on); every option: docs/cli.md\n";
  return 1;
}

// Money for the screen: at least two decimals (ooa::money_text gives the exact shortest form: 0.2, 600)
std::string px(Price p) {
  std::string s = ooa::money_text(p);
  auto dot = s.find('.');
  if(dot == std::string::npos) return s + ".00";
  if(s.size() - dot == 2) s += "0";
  return s;
}

// OCA's rows print as Python's json.dumps does (NaN, Infinity): JSON for --json has null there
std::string py_to_json(const std::string &in) {
  std::string out;
  out.reserve(in.size());
  bool str = false;
  for(std::size_t i = 0; i < in.size(); i++) {
    char c = in[i];
    if(str) {
      out += c;
      if(c == '\\' && i + 1 < in.size()) out += in[++i];
      else if(c == '"') str = false;
      continue;
    }
    if(c == '"') str = true;
    if(in.compare(i, 3, "NaN") == 0) { out += "null"; i += 2; continue; }
    if(in.compare(i, 9, "-Infinity") == 0) { out += "null"; i += 8; continue; }
    if(in.compare(i, 8, "Infinity") == 0) { out += "null"; i += 7; continue; }
    out += c;
  }
  return out;
}

// Money for JSON (--json): dollars
double dollars(Price p) { return static_cast<double>(p) / ooa::kPriceScale; }

int fail(const std::string &why) {
  std::cerr << "ott: " << why << "\n";
  return 1;
}

std::string upper(std::string s) {
  for(char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

// The data folder, the store and the rows ------------------------------------------------------------------------

struct Ctx {
  Workspace ws;
  std::string db;
  ooa::ChainStore store;
  bool store_open = false;
  std::vector<ooa::MarketRecord> rows;   // loaded on demand
  bool rows_loaded = false;
};

bool open_ctx(const Args &a, Ctx &c, std::string &err) {
  c.ws.root = resolve_data_dir(a.get("data-dir"));
  c.db = a.has("db") ? a.get("db") : c.ws.store_dir();
  if(!std::filesystem::exists(c.db)) return true;   // no store yet: commands that need one say so
  if(!c.store.open(c.db, false, &err)) return false;
  c.store_open = true;
  return true;
}

bool need_store(Ctx &c, std::string &err) {
  if(c.store_open) return true;
  err = "no quote store at " + c.db + " (import quotes with: ott data import --csv FILE)";
  return false;
}

const std::vector<ooa::MarketRecord> &rows_of(Ctx &c) {
  if(!c.rows_loaded && c.store_open) c.rows = c.store.range(INT64_MIN, INT64_MAX);
  c.rows_loaded = true;
  return c.rows;
}

Timestamp data_now(Ctx &c) {
  Timestamp f, l;
  if(c.store_open && c.store.time_span(f, l)) return l;
  return ooa::SimClock::system_wall();
}

bool at_opt(const Args &a, Ctx &c, Timestamp &out) {
  if(!a.has("at")) {
    out = data_now(c);
    return true;
  }
  return ooa::parse_time(a.get("at"), out);
}

bool money_opt(const Args &a, const char *k, Price &out) {
  if(!a.has(k)) return true;
  return ooa::parse_money(a.get(k), out) && out > 0;
}

// quote -----------------------------------------------------------------------------------------------------------

void print_record(const ooa::MarketRecord &r) {
  if(r.kind == ooa::MarketRecord::Kind::Option)
    std::printf("%s  %s  bid %s x %lld  ask %s x %lld  last %s  vol %lld  oi %lld\n", ooa::eastern_iso(r.ts).c_str(),
                r.contract.to_compact().c_str(), px(r.bid).c_str(), (long long)r.bid_size, px(r.ask).c_str(),
                (long long)r.ask_size, px(r.last).c_str(), (long long)r.volume, (long long)r.open_interest);
  else if(r.bid > 0 && r.ask > 0)
    std::printf("%s  %s  last %s  bid %s  ask %s\n", ooa::eastern_iso(r.ts).c_str(), r.underlying.c_str(),
                px(r.last).c_str(), px(r.bid).c_str(), px(r.ask).c_str());
  else
    std::printf("%s  %s  last %s\n", ooa::eastern_iso(r.ts).c_str(), r.underlying.c_str(), px(r.last).c_str());
}

std::optional<ooa::MarketRecord> latest(Ctx &c, const std::string &symbol, Timestamp at) {
  ooa::OccSymbol occ;
  if(classify(symbol, &occ) == AssetKind::Option) return c.store.quote_at(occ, at);
  return c.store.underlying_at(symbol, at);
}

int cmd_quote(const Args &a, Ctx &c) {
  std::string err;
  if(a.pos.empty()) return fail("quote needs SYMBOL");
  if(!need_store(c, err)) return fail(err);
  Timestamp at;
  if(!at_opt(a, c, at)) return fail("bad --at");
  int rc = 0;
  for(const std::string &p : a.pos) {
    std::string sym = upper(p);
    auto r = latest(c, sym, at);
    if(!r) {
      std::cerr << "ott: no quote for " << sym << "\n";
      rc = 1;
      continue;
    }
    print_record(*r);
  }
  return rc;
}

// chart -----------------------------------------------------------------------------------------------------------

int cmd_chart(const Args &a, Ctx &c) {
  std::string err;
  if(a.pos.empty()) return fail("chart needs SYMBOL");
  if(!need_store(c, err)) return fail(err);
  std::string interval = a.get("interval", "5m");
  for(const auto &kv : a.opt)   // --1m ... --1d (an interval flag such as --7m is refused below)
    if(!kv.first.empty() && std::isdigit(static_cast<unsigned char>(kv.first[0]))) interval = kv.first;
  std::int64_t secs;
  if(!parse_interval(interval, secs)) return fail("interval must be 1m 5m 15m 30m 1h 4h or 1d");
  Timestamp at;
  if(!at_opt(a, c, at)) return fail("bad --at");
  std::string sym = upper(a.pos[0]);
  std::vector<ooa::MarketRecord> rows;
  for(const auto &r : rows_of(c))
    if(r.ts <= at) rows.push_back(r);
  std::vector<Bar> bars = make_bars(rows, sym, secs);
  if(bars.empty()) return fail("no prices for " + sym);
  int n = std::atoi(a.get("bars", "60").c_str());
  if(n > 0 && static_cast<std::size_t>(n) < bars.size()) bars.erase(bars.begin(), bars.end() - n);
  if(a.has("json")) {   // as fetch bars --json (ott_bars/1); the volume is the number of prints in the bar
    nlohmann::ordered_json out = {{"schema", "ott_bars/1"}, {"symbol", sym}, {"interval", interval}, {"source", "store"},
                                  {"bars", nlohmann::ordered_json::array()}};
    for(const auto &b : bars)
      out["bars"].push_back({b.start / 1000000000LL, dollars(b.open), dollars(b.high), dollars(b.low), dollars(b.close), b.prints});
    std::cout << out.dump() << "\n";
    return 0;
  }
  std::cout << sym << "  " << interval << " bars: " << bars.size() << ", " << ooa::eastern_iso(bars.front().start)
            << " .. " << ooa::eastern_iso(bars.back().start) << " ET\n";
  std::cout << text_chart(bars, std::atoi(a.get("height", "12").c_str()));
  const Bar &b = bars.back();
  std::cout << "last bar  open " << px(b.open) << "  high " << px(b.high) << "  low " << px(b.low)
            << "  close " << px(b.close) << "  (" << b.prints << " prints)\n";
  return 0;
}

// screen ----------------------------------------------------------------------------------------------------------

int cmd_screen(const Args &a, Ctx &c) {
  std::string err;
  std::string which = a.pos.empty() ? "gainers" : a.pos[0];
  if(which != "gainers" && which != "losers") return fail("screen gainers|losers");
  if(!need_store(c, err)) return fail(err);
  Timestamp at;
  if(!at_opt(a, c, at)) return fail("bad --at");
  Price min_price = 0;
  if(a.has("min-price") && !ooa::parse_money(a.get("min-price"), min_price)) return fail("bad --min-price");
  auto rows = screen_moves(rows_of(c), at, which == "gainers", min_price);
  std::size_t limit = static_cast<std::size_t>(std::max(1, std::atoi(a.get("limit", "20").c_str())));
  std::cout << which << " on " << ooa::date_text(ooa::utc_to_eastern_date(at)) << " (as of " << ooa::eastern_iso(at) << " ET)\n";
  if(rows.empty()) std::cout << "  none\n";
  for(std::size_t i = 0; i < rows.size() && i < limit; i++) {
    const MoveRow &m = rows[i];
    std::printf("  %-10s %+8.2f%%  last %12s  %s %12s\n", m.symbol.c_str(), m.change_pct, px(m.last).c_str(),
                m.prev_is_open ? "open " : "close", px(m.prev_close).c_str());
  }
  return 0;
}

// chain and price -------------------------------------------------------------------------------------------------

struct Implied {
  bool ok = false;
  double iv = 0;
  ooa::pricing::Greeks g;
};

Implied implied(const ooa::MarketRecord &q, double spot, double t, double rate) {
  Implied out;
  if(q.bid <= 0 || q.ask <= 0 || spot <= 0 || t <= 0) return out;
  ooa::pricing::BsmInputs in{spot, q.contract.strike_milli / 1000.0, t, rate, 0, 0, q.contract.right};
  auto iv = ooa::pricing::bsm_implied_vol((q.bid + q.ask) / 20000.0, in);
  if(iv.status != ooa::pricing::IvStatus::Ok) return out;
  in.sigma = iv.sigma;
  out.ok = true;
  out.iv = iv.sigma;
  out.g = ooa::pricing::bsm_greeks(in);
  return out;
}

std::string pct(const Implied &i) {
  if(!i.ok) return "-";
  char b[16];
  std::snprintf(b, sizeof(b), "%.1f%%", i.iv * 100);
  return b;
}
std::string dlt(const Implied &i) {
  if(!i.ok) return "-";
  char b[16];
  std::snprintf(b, sizeof(b), "%+.2f", i.g.delta);
  return b;
}

int cmd_chain(const Args &a, Ctx &c) {
  std::string err;
  if(a.pos.empty()) return fail("chain needs TICKER");
  if(!need_store(c, err)) return fail(err);
  Timestamp at;
  if(!at_opt(a, c, at)) return fail("bad --at");
  std::string ticker = upper(a.pos[0]);
  ooa::Date exp;
  bool by_exp = a.has("exp");
  if(by_exp && !ooa::parse_date(a.get("exp"), exp)) return fail("bad --exp (YYYY-MM-DD)");
  double rate = std::atof(a.get("rate", "0.04").c_str());
  auto u = c.store.underlying_at(ticker, at);
  double spot = u ? record_price(*u) / 10000.0 : 0;
  auto rows = c.store.chain_at(ticker, at);
  std::map<ooa::Date, std::map<std::int64_t, std::pair<const ooa::MarketRecord *, const ooa::MarketRecord *>>> grid;
  for(const auto &r : rows) {
    if(by_exp && !(r.contract.expiry == exp)) continue;
    auto &cell = grid[r.contract.expiry][r.contract.strike_milli];
    (r.contract.right == ooa::OptionRight::Call ? cell.first : cell.second) = &r;
  }
  if(grid.empty()) return fail("no contracts for " + ticker + (by_exp ? " expiring " + a.get("exp") : ""));
  std::cout << ticker << "  spot " << (u ? px(record_price(*u)) : std::string("-")) << "  as of "
            << ooa::eastern_iso(at) << " ET  (IV and delta: Black-Scholes on the mid, rate " << rate << ")\n";
  for(const auto &e : grid) {
    ooa::OccSymbol any = (e.second.begin()->second.first ? e.second.begin()->second.first : e.second.begin()->second.second)->contract;
    double t = ooa::pricing::years_to_expiry(at, ooa::default_contract(any));
    std::cout << "\nexpiry " << ooa::date_text(e.first) << "  (" << static_cast<int>(t * 365 + 0.5) << " days)\n";
    std::printf("  %9s %9s %7s %6s | %9s | %9s %9s %7s %6s\n", "call bid", "call ask", "iv", "delta", "strike", "put bid",
                "put ask", "iv", "delta");
    for(const auto &k : e.second) {
      const auto *cq = k.second.first, *pq = k.second.second;
      Implied ci = cq ? implied(*cq, spot, t, rate) : Implied(), pi = pq ? implied(*pq, spot, t, rate) : Implied();
      std::printf("  %9s %9s %7s %6s | %9s | %9s %9s %7s %6s\n", cq ? px(cq->bid).c_str() : "-",
                  cq ? px(cq->ask).c_str() : "-", pct(ci).c_str(), dlt(ci).c_str(),
                  px(k.first * 10).c_str(), pq ? px(pq->bid).c_str() : "-",
                  pq ? px(pq->ask).c_str() : "-", pct(pi).c_str(), dlt(pi).c_str());
    }
  }
  return 0;
}

void print_greeks(const char *name, const ooa::pricing::Greeks &g) {
  std::printf("  %-22s price %10.4f  delta %+.4f  gamma %.5f  theta/day %+.4f  vega/pt %.4f  rho/pt %+.4f\n", name, g.price,
              g.delta, g.gamma, g.theta_per_day, g.vega_per_point, g.rho_per_point);
}

int cmd_price(const Args &a, Ctx &c) {
  if(a.pos.empty()) return fail("price needs an OCC symbol (AAPL270115C00200000)");
  std::string err;
  auto occ = ooa::parse_occ(upper(a.pos[0]), &err);
  if(!occ) return fail("bad OCC symbol " + a.pos[0] + ": " + err);
  ooa::Contract k = ooa::default_contract(*occ);
  Timestamp at;
  if(!at_opt(a, c, at)) return fail("bad --at");
  double rate = std::atof(a.get("rate", "0.04").c_str());
  double q = std::atof(a.get("yield", "0").c_str());
  double spot = std::atof(a.get("spot", "0").c_str());
  std::string spot_from = "--spot";
  std::optional<ooa::MarketRecord> quote;
  if(c.store_open) {
    quote = c.store.quote_at(*occ, at);
    if(spot <= 0)
      if(auto u = c.store.underlying_at(k.underlying, at)) {
        spot = record_price(*u) / 10000.0;
        spot_from = "the store at " + ooa::eastern_iso(u->ts) + " ET";
      }
  }
  if(spot <= 0) return fail("no price for " + k.underlying + ": give --spot");
  double t = ooa::pricing::years_to_expiry(at, k);
  if(t <= 0) return fail(occ->to_compact() + " has expired at " + ooa::eastern_iso(at) + " ET");
  ooa::pricing::BsmInputs in{spot, occ->strike_milli / 1000.0, t, rate, q, 0, occ->right};
  double vol = std::atof(a.get("vol", "0").c_str());
  std::string vol_from = "--vol";
  if(vol <= 0 && quote && quote->bid > 0 && quote->ask > 0) {
    auto iv = ooa::pricing::bsm_implied_vol((quote->bid + quote->ask) / 20000.0, in);
    if(iv.status == ooa::pricing::IvStatus::Ok) {
      vol = iv.sigma;
      vol_from = "implied by the quote's mid";
    }
  }
  if(vol <= 0) {
    vol = 0.30;
    vol_from = "the default (no two-sided quote: give --vol)";
  }
  in.sigma = vol;
  std::cout << occ->to_compact() << "  " << ooa::to_string(k.exercise) << " " << ooa::to_string(k.settlement) << ", x"
            << k.multiplier << ", " << ooa::date_text(occ->expiry) << " (" << t * 365 << " days)\n";
  std::printf("  spot %.4f (%s), vol %.2f%% (%s), rate %.4f, yield %.4f\n", spot, spot_from.c_str(), vol * 100,
              vol_from.c_str(), rate, q);
  if(quote) std::printf("  quote: bid %s  ask %s  (%s ET)\n", px(quote->bid).c_str(), px(quote->ask).c_str(),
                        ooa::eastern_iso(quote->ts).c_str());
  print_greeks("Black-Scholes", ooa::pricing::bsm_greeks(in));
  ooa::pricing::TreeInputs ti;
  ti.spot = spot;
  ti.strike = in.strike;
  ti.t = t;
  ti.r = rate;
  ti.q = q;
  ti.sigma = vol;
  ti.right = occ->right;
  ti.american = k.exercise == ooa::ExerciseStyle::American;
  print_greeks(ti.american ? "binomial (American, LR)" : "binomial (European, LR)", ooa::pricing::binomial_greeks(ti));
  return 0;
}

// The virtual account ---------------------------------------------------------------------------------------------

bool mode_ok(const Args &a, std::string &err) {
  std::string m = a.get("mode", "virtual");
  if(m == "virtual") return true;
  if(m == "paper" || m == "live")
    err = "--mode " + m + ": ott order is virtual only; paper and live orders go through ott broker order (docs/brokers.md)";
  else
    err = "--mode must be virtual (paper and live come in later phases)";
  return false;
}

// The account settings with the borrow table's rates (borrow.csv)
bool load_account(Ctx &c, AccountSettings &st, std::map<std::string, BorrowEntry> &borrow, std::string &err) {
  if(!load_settings(c.ws, st, &err)) return false;
  if(!load_borrow(c.ws.borrow_csv(), borrow, &err)) return false;
  for(const auto &kv : borrow)
    if(kv.second.status != "none" && kv.second.annual_rate > 0) st.borrow_rates[kv.first] = kv.second.annual_rate;
  return true;
}

CryptoConfig crypto_config(const AccountSettings &st) {
  CryptoConfig cc;
  cc.starting_cash = st.crypto_cash;
  return cc;
}

Timestamp crypto_last_time(const std::vector<CryptoOrder> &orders, const std::vector<std::pair<Timestamp, std::uint64_t>> &cancels) {
  Timestamp t = INT64_MIN;
  for(const auto &o : orders) t = std::max(t, o.ts);
  for(const auto &x : cancels) t = std::max(t, x.first);
  return t;
}

// Rebuild virtual/crypto_journal.jsonl (only when the crypto account has orders); after() reads the session.
// -1: no crypto orders
int rebuild_crypto(Ctx &c, const std::function<void(CryptoSession &)> &after) {
  std::string err;
  AccountSettings st;
  if(!load_settings(c.ws, st, &err)) return fail(err);
  std::vector<CryptoOrder> orders;
  std::vector<std::pair<Timestamp, std::uint64_t>> cancels;
  if(!load_crypto_log(c.ws, orders, cancels, &err)) return fail(err);
  if(orders.empty()) return -1;
  const Timestamp now = std::max(data_now(c), crypto_last_time(orders, cancels));
  std::ostringstream journal;
  CryptoSession s(crypto_config(st), journal);
  s.run(rows_of(c), orders, cancels, now);
  for(const auto &v : s.violations()) std::cerr << "invariant violation: " << v << "\n";
  if(after) after(s);
  if(!write_file_atomic(c.ws.crypto_journal(), journal.str(), &err)) return fail(err);
  return s.violations().empty() ? 0 : 2;
}

// Rebuild virtual/journal.jsonl from the store and the order log; after() reads the session
int rebuild(Ctx &c, const std::function<void(ooa::Session &)> &after) {
  std::string err;
  AccountSettings st;
  std::map<std::string, BorrowEntry> borrow;
  if(!load_account(c, st, borrow, err)) return fail(err);
  OrderLog log;
  if(!load_order_log(c.ws, log, &err)) return fail(err);
  if(!ensure_dirs(c.ws, &err)) return fail(err);
  std::ostringstream journal;
  bool violations = false;
  // The books stand at "now": the later of the data's last record and the last order (a replay to the end of time
  // would also run future expiries)
  const Timestamp now = std::max(data_now(c), log.last_time());
  if(!replay(rows_of(c), log, st, now, journal, [&](ooa::Session &s) {
       violations = !s.violations().empty();
       for(const auto &v : s.violations()) std::cerr << "invariant violation: " << v << "\n";
       if(after) after(s);
     }, &err))
    return fail(err);
  if(!write_file_atomic(c.ws.journal(), journal.str(), &err)) return fail(err);
  return violations ? 2 : 0;
}

bool confirmed(const Args &a, const std::string &question) {
  if(a.has("yes")) return true;
  if(!platform::stdin_is_terminal()) {
    std::cerr << "ott: not confirmed (no terminal: add --yes to place it)\n";
    return false;
  }
  std::cout << question << " [y/N] " << std::flush;
  std::string ans;
  std::getline(std::cin, ans);
  return ans == "y" || ans == "Y" || ans == "yes";
}

void print_preview(const ooa::OrderPreview &p, const ooa::OrderSubmit &o, Timestamp at) {
  std::cout << "preview (virtual) at " << ooa::eastern_iso(at) << " ET\n";
  std::cout << "  " << o.intent << " " << o.quantity << " "
            << (!o.legs.empty() ? std::to_string(o.legs.size()) + "-leg combo" : o.stock.empty() ? o.contract.to_compact() : o.stock) << "  "
            << o.type << (o.limit ? " " + px(o.limit) : "") << (o.stop ? (o.type == "stop" ? " " : " stop ") + px(o.stop) : "") << "  "
            << o.tif << "\n";
  for(const auto &l : p.legs)
    std::cout << "  leg " << l.intent << " " << l.qty << " " << l.contract.to_compact() << "  est " << px(l.price)
              << "  (bid " << px(l.bid) << " / ask " << px(l.ask) << ")\n";
  if(p.ok) {
    std::cout << "  est price " << px(p.net) << "  fees " << px(p.fees) << "  cash change "
              << px(p.cash_change) << "\n  buying power " << px(p.bp_before) << " -> "
              << px(p.bp_after) << "\n";
  } else {
    std::cout << "  would be rejected: " << p.reason << "\n";
  }
}

// crypto orders (crypto_account.h): ids C1, C2, ... (their own log) -----------------------------------------------

std::string crypto_id(std::uint64_t id) { return "C" + std::to_string(id); }

void print_crypto_order(const CryptoOrder &o) {
  std::printf("  %-5s %-5s %12s %-14s %-8s %3dx %-3s %-9s filled %s avg %s%s%s\n", crypto_id(o.id).c_str(), o.action.c_str(),
              qty_text(o.qty).c_str(), o.symbol.c_str(), o.limit ? px(o.limit).c_str() : "market", o.leverage, o.tif.c_str(),
              o.state.c_str(), qty_text(o.filled).c_str(), px(o.avg_price).c_str(), o.reason.empty() ? "" : "  ", o.reason.c_str());
}

// Orders and previews as JSON (--json; the order ticket window): money in dollars
nlohmann::ordered_json order_json(const ooa::Order &o) {
  const double scale = static_cast<double>(ooa::kPriceScale);
  nlohmann::ordered_json legs = nlohmann::ordered_json::array();
  for(const auto &l : o.legs) legs.push_back({{"contract", l.contract.to_compact()}, {"intent", ooa::to_string(l.intent)}, {"ratio", l.ratio}});
  return {{"id", std::to_string(o.id)}, {"kind", o.combo() ? "combo" : o.is_stock() ? "stock" : "option"},
          {"intent", o.combo() ? "COMBO" : ooa::to_string(o.intent)}, {"quantity", o.quantity},
          {"symbol", o.is_stock() ? o.stock : o.combo() ? std::to_string(o.legs.size()) + "-leg combo" : o.contract.to_compact()},
          {"type", ooa::to_string(o.type)}, {"limit", o.limit / scale}, {"stop", o.stop / scale}, {"tif", o.tif}, {"tag", o.tag},
          {"state", ooa::to_string(o.state)}, {"filled", o.filled}, {"avg_price", o.average_price() / scale},
          {"fees", o.fees / scale}, {"created", ooa::eastern_iso(o.created)}, {"reason", o.reason}, {"legs", legs}};
}

nlohmann::ordered_json crypto_order_json(const CryptoOrder &o) {
  const double scale = static_cast<double>(ooa::kPriceScale);
  return {{"id", crypto_id(o.id)}, {"kind", "crypto"}, {"intent", o.action}, {"quantity", static_cast<double>(o.qty) / 1e8},
          {"symbol", o.symbol}, {"type", o.limit ? "limit" : "market"}, {"limit", o.limit / scale}, {"leverage", o.leverage},
          {"tif", o.tif}, {"tag", o.tag}, {"state", o.state}, {"filled", static_cast<double>(o.filled) / 1e8},
          {"avg_price", o.avg_price / scale}, {"fees", o.fee / scale}, {"created", ooa::eastern_iso(o.ts)}, {"reason", o.reason}};
}

int cmd_crypto_order(const Args &a, Ctx &c, const std::string &action) {
  std::string err;
  AccountSettings st;
  if(!load_settings(c.ws, st, &err)) return fail(err);
  std::vector<CryptoOrder> orders;
  std::vector<std::pair<Timestamp, std::uint64_t>> cancels;
  if(!load_crypto_log(c.ws, orders, cancels, &err)) return fail(err);
  Timestamp at = std::max(data_now(c), crypto_last_time(orders, cancels)) + 1;
  if(a.has("at") && !ooa::parse_time(a.get("at"), at)) return fail("bad --at");
  if(at < crypto_last_time(orders, cancels))
    return fail("--at is before the last crypto order (" + ooa::eastern_iso(crypto_last_time(orders, cancels)) + " ET)");

  if(action == "cancel") {
    std::uint64_t id = std::strtoull(a.pos[1].c_str() + 1, nullptr, 10);
    std::ostringstream sink;
    CryptoSession s(crypto_config(st), sink);
    s.run(rows_of(c), orders, cancels, at);
    const CryptoOrder *o = s.order(id);
    if(!o) return fail("no order " + crypto_id(id));
    if(o->state != "accepted") return fail("order " + crypto_id(id) + " is not working (" + o->state + ")");
    if(!confirmed(a, "cancel " + crypto_id(id) + " " + o->action + " " + qty_text(o->qty) + " " + o->symbol + "?")) return 3;
    if(!append_crypto_cancel(c.ws, at, id, &err)) return fail(err);
    return rebuild_crypto(c, [&](CryptoSession &x) {
      const CryptoOrder *y = x.order(id);
      std::cout << "order " << crypto_id(id) << " " << (y ? y->state : "?") << "\n";
    });
  }

  CryptoOrder o;
  o.id = orders.size() + 1;
  o.ts = at;
  o.action = action;
  o.symbol = upper(a.pos[1]);
  if(!parse_qty(a.pos[2], o.qty) || o.qty <= 0) return fail("quantity must be above 0, to 8 decimals (" + a.pos[2] + ")");
  if(!money_opt(a, "limit", o.limit)) return fail("bad --limit");
  if(a.has("stop")) return fail("stop orders are for options in this phase (crypto: market or limit)");
  bool future = crypto_kind(o.symbol) != CryptoKind::Spot;
  if(a.has("leverage")) {
    if(!future) return fail("--leverage is for futures (BTC-PERP, BTC-YYYYMMDD); spot is 1x");
    char *end = nullptr;
    long lv = std::strtol(a.get("leverage").c_str(), &end, 10);
    if(!end || *end || lv < 1 || lv > 1000) return fail("bad --leverage");
    o.leverage = static_cast<int>(lv);
  } else if(future) {
    // adding to or reducing a position keeps its leverage
    std::ostringstream sink;
    CryptoSession s(crypto_config(st), sink);
    s.run(rows_of(c), orders, cancels, at);
    for(const auto &p : s.positions())
      if(p.symbol == o.symbol) o.leverage = p.leverage;
  }
  o.tif = upper(a.get("tif", "GTC"));
  if(o.tif != "GTC" && o.tif != "IOC") return fail("crypto time in force must be GTC or IOC");
  o.tag = a.get("tag");

  std::ostringstream sink;
  CryptoSession s(crypto_config(st), sink);
  s.run(rows_of(c), orders, cancels, at);
  Price est = 0, fee = 0, margin = 0;
  std::string why = s.preview(o, est, fee, margin);
  if(a.has("preview") && a.has("json")) {   // the ticket's preview: nothing placed
    nlohmann::ordered_json j = {{"schema", "ott_preview/1"}, {"kind", "crypto"}, {"time", ooa::eastern_iso(at)}, {"ok", why.empty()},
                                {"reason", why}, {"order", crypto_order_json(o)}, {"est_price", dollars(est)},
                                {"notional", est > 0 ? dollars(notional(o.qty, est)) : 0.0}, {"fees", dollars(fee)},
                                {"margin", dollars(margin)}, {"cash", dollars(s.summary().cash)}};
    std::cout << j.dump(1) << "\n";
    return why.empty() ? 0 : 1;
  }
  std::cout << "preview (virtual crypto) at " << ooa::eastern_iso(at) << " ET\n";
  std::cout << "  " << o.action << " " << qty_text(o.qty) << " " << o.symbol << "  " << (o.limit ? "limit " + px(o.limit) : "market")
            << "  " << o.tif << (future ? "  " + std::to_string(o.leverage) + "x" : "") << "\n";
  if(est > 0) {
    std::cout << "  est price " << px(est) << "  notional " << px(notional(o.qty, est)) << "  fee " << px(fee);
    if(margin) std::cout << "  initial margin " << px(margin);
    std::cout << "\n  crypto cash " << px(s.summary().cash) << "\n";
  }
  if(!why.empty()) {
    std::cout << "  would be rejected: " << why << "\n";
    return fail("order not entered: " + why);
  }
  if(a.has("preview")) return 0;
  if(!confirmed(a, "place this virtual crypto order?")) return 3;
  if(!append_crypto_order(c.ws, o, &err)) return fail(err);
  return rebuild_crypto(c, [&](CryptoSession &x) {
    const CryptoOrder *y = x.order(o.id);
    std::cout << "order " << crypto_id(o.id) << " " << (y ? y->state : "?");
    if(y && y->filled) std::cout << ": filled " << qty_text(y->filled) << " at " << px(y->avg_price) << ", fee " << px(y->fee);
    if(y && !y->reason.empty()) std::cout << " (" << y->reason << ")";
    std::cout << "\n";
    for(const auto &p : x.positions())
      if(p.symbol == o.symbol && p.liq_price)
        std::cout << "  " << p.symbol << " " << qty_text(p.qty) << " at " << px(p.avg_price) << ", " << p.leverage
                  << "x, margin " << px(p.margin) << ", liquidation price " << px(p.liq_price) << "\n";
  });
}

int cmd_order(const Args &a, Ctx &c) {
  std::string err;
  if(!mode_ok(a, err)) return fail(err);
  std::string action = a.pos.empty() ? "" : a.pos[0];
  if(action == "list" && a.has("json")) {
    nlohmann::ordered_json out = {{"schema", "ott_orders/1"}, {"orders", nlohmann::ordered_json::array()}};
    int rc = rebuild(c, [&](ooa::Session &s) {
      for(const auto &kv : s.orders()) out["orders"].push_back(order_json(kv.second));
    });
    if(rc != 0 && rc != 2) return rc;
    int rc2 = rebuild_crypto(c, [&](CryptoSession &s) {
      for(const CryptoOrder &o : s.orders()) out["orders"].push_back(crypto_order_json(o));
    });
    if(rc2 != -1 && rc2 != 0 && rc2 != 2) return rc2;
    std::cout << out.dump(1) << "\n";
    return rc2 > 0 ? rc2 : rc;
  }
  if(action == "list") {
    int rc = rebuild(c, [&](ooa::Session &s) {
      if(s.orders().empty()) std::cout << "no stock or option orders\n";
      for(const auto &kv : s.orders()) {
        const ooa::Order &o = kv.second;
        std::printf("  #%-4llu %-5s %6lld %-22s %-10s %-6s %-15s filled %lld avg %s%s%s\n", (unsigned long long)o.id,
                    o.combo() ? "COMBO" : ooa::to_string(o.intent), (long long)o.quantity,
                    (o.is_stock() ? o.stock : (o.combo() ? std::to_string(o.legs.size()) + "-leg combo" : o.contract.to_compact())).c_str(),
                    ooa::to_string(o.type), o.tif.c_str(), ooa::to_string(o.state), (long long)o.filled,
                    px(o.average_price()).c_str(), o.reason.empty() ? "" : "  ", o.reason.c_str());
      }
    });
    if(rc != 0 && rc != 2) return rc;
    int rc2 = rebuild_crypto(c, [&](CryptoSession &s) {
      for(const CryptoOrder &o : s.orders()) print_crypto_order(o);
    });
    if(rc2 == -1) return rc;
    return rc2 ? rc2 : rc;
  }
  if(!need_store(c, err)) return fail(err);
  if(!ensure_dirs(c.ws, &err)) return fail(err);
  if(action == "cancel" && a.pos.size() >= 2 && (a.pos[1][0] == 'C' || a.pos[1][0] == 'c')) return cmd_crypto_order(a, c, action);
  if((action == "buy" || action == "sell" || action == "short" || action == "cover") && a.pos.size() >= 3 &&
     classify(upper(a.pos[1])) == AssetKind::Crypto)
    return cmd_crypto_order(a, c, action);
  AccountSettings st;
  std::map<std::string, BorrowEntry> borrow;
  if(!load_account(c, st, borrow, err)) return fail(err);
  OrderLog log;
  if(!load_order_log(c.ws, log, &err)) return fail(err);
  // The order's time: --at, else just after the latest of the data and the earlier orders
  Timestamp at = std::max(data_now(c), log.last_time()) + 1;
  if(a.has("at") && !ooa::parse_time(a.get("at"), at)) return fail("bad --at");
  if(at < log.last_time()) return fail("--at is before the last order (" + ooa::eastern_iso(log.last_time()) + " ET): orders keep time order");

  if(action == "cancel") {
    if(a.pos.size() < 2) return fail("order cancel ID (crypto: order cancel C<ID>)");
    std::uint64_t id = std::strtoull(a.pos[1].c_str(), nullptr, 10);
    bool working = false;
    std::string what;
    std::ostringstream sink;
    if(!replay(rows_of(c), log, st, at, sink, [&](ooa::Session &s) {
         const ooa::Order *o = s.order(id);
         if(o) {
           working = ooa::working(o->state);
           what = std::string(ooa::to_string(o->intent)) + " " + std::to_string(o->quantity) + " " +
                  (o->is_stock() ? o->stock : o->contract.to_compact()) + " (" + ooa::to_string(o->state) + ")";
         }
       }, &err))
      return fail(err);
    if(what.empty()) return fail("no order #" + std::to_string(id));
    if(!working) return fail("order #" + std::to_string(id) + " is not working: " + what);
    if(!confirmed(a, "cancel #" + std::to_string(id) + " " + what + "?")) return 3;
    if(!append_cancel(c.ws, at, id, &err)) return fail(err);
    int rc = rebuild(c, [&](ooa::Session &s) {
      const ooa::Order *o = s.order(id);
      std::cout << "order #" << id << " " << (o ? ooa::to_string(o->state) : "?") << "\n";
    });
    return rc;
  }

  ooa::OrderSubmit o;
  if(action == "combo") {
    if(a.pos.size() < 3) return fail("order combo 'BTO:OCC*1|STO:OCC*1' QTY [--limit NET] (NET: debit > 0, credit < 0)");
    char *end = nullptr;
    std::int64_t qty = std::strtoll(a.pos[2].c_str(), &end, 10);
    if(!end || *end) return fail("quantity must be a whole number of combos (" + a.pos[2] + ")");
    Price net = 0;
    if(a.has("limit") && (!ooa::parse_money(a.get("limit"), net) || net == 0)) return fail("bad --limit (debit > 0, credit < 0)");
    std::string why = combo_submit(a.pos[1], qty, net, upper(a.get("tif")), a.get("tag"), o);
    if(!why.empty()) return fail(why);
  } else {
    if(a.pos.size() < 3)
      return fail("order buy|sell|short|cover SYMBOL QTY [--limit P] (or: order combo LEGS QTY, order cancel ID, order list)");
    Ticket t;
    t.action = action;
    t.symbol = upper(a.pos[1]);
    char *end = nullptr;
    t.qty = std::strtoll(a.pos[2].c_str(), &end, 10);
    if(!end || *end) return fail("quantity must be a whole number (" + a.pos[2] + ")");
    if(!money_opt(a, "limit", t.limit)) return fail("bad --limit");
    if(!money_opt(a, "stop", t.stop)) return fail("bad --stop");
    t.tif = upper(a.get("tif"));
    t.tag = a.get("tag");
    std::string why;
    std::ostringstream sink;
    if(!replay(rows_of(c), log, st, at, sink, [&](ooa::Session &s) {
         why = to_submit(t, s.ledger().position(instrument_of(t.symbol)), o);
       }, &err))
      return fail(err);
    if(!why.empty()) return fail(why);
    // The short sale rules: borrow / locate, SSR (short_rules.h)
    if(o.intent == "STO" && !o.stock.empty()) {
      Price bid = 0;
      if(auto r = latest(c, o.stock, at)) bid = r->bid;
      BorrowEntry b = borrow_of(borrow, o.stock);
      why = check_short_sale(b, ssr_state(rows_of(c), o.stock, at), o.limit, bid, a.has("locate"));
      if(!why.empty()) return fail(why);
      double rate = b.annual_rate > 0 ? b.annual_rate : st.borrow_rate;
      std::printf("borrow: %s (%s), fee %.2f%% a year on the short value, charged at each close\n", o.stock.c_str(),
                  b.status == "htb" ? "hard to borrow, located" : "easy to borrow", rate * 100);
      o.decision.emplace_back("borrow", b.status);
      if(a.has("locate")) o.decision.emplace_back("locate", "confirmed");
    }
  }

  ooa::OrderPreview pv;
  std::ostringstream sink;
  if(!replay(rows_of(c), log, st, at, sink, [&](ooa::Session &s) { pv = s.preview(o); }, &err)) return fail(err);
  if(a.has("preview") && a.has("json")) {   // the ticket's preview: nothing placed
    nlohmann::ordered_json legs = nlohmann::ordered_json::array(), curve = nlohmann::ordered_json::array();
    for(const auto &l : pv.legs)
      legs.push_back({{"contract", l.contract.to_compact()}, {"intent", l.intent}, {"qty", l.qty}, {"price", dollars(l.price)},
                      {"bid", dollars(l.bid)}, {"ask", dollars(l.ask)}});
    for(const auto &pt : pv.payoff.curve) curve.push_back({pt.first, pt.second});
    auto greeks = [](const ooa::BookGreeks &g) {
      return nlohmann::ordered_json{{"delta", g.delta}, {"gamma", g.gamma}, {"theta", g.theta}, {"vega", g.vega}};
    };
    nlohmann::ordered_json spec_legs = nlohmann::ordered_json::array();
    for(const auto &l : o.legs) spec_legs.push_back({{"contract", l.contract.to_compact()}, {"intent", l.intent}, {"ratio", l.ratio}});
    nlohmann::ordered_json shown = {{"intent", o.legs.empty() ? o.intent : "COMBO"}, {"quantity", o.quantity},
                                    {"symbol", !o.stock.empty() ? o.stock : o.legs.empty() ? o.contract.to_compact() : std::to_string(o.legs.size()) + "-leg combo"},
                                    {"type", o.type}, {"limit", dollars(o.limit)}, {"stop", dollars(o.stop)}, {"tif", o.tif},
                                    {"tag", o.tag}, {"legs", spec_legs}};
    nlohmann::ordered_json j = {{"schema", "ott_preview/1"}, {"kind", o.legs.empty() ? (o.stock.empty() ? "option" : "stock") : "combo"},
                                {"time", ooa::eastern_iso(at)}, {"ok", pv.ok}, {"reason", pv.reason}, {"order", shown},
                                {"legs", legs}, {"net", dollars(pv.net)}, {"fees", dollars(pv.fees)},
                                {"cash_change", dollars(pv.cash_change)}, {"bp_before", dollars(pv.bp_before)},
                                {"bp_after", dollars(pv.bp_after)}, {"requirement_before", dollars(pv.requirement_before)},
                                {"requirement_after", dollars(pv.requirement_after)}, {"greeks_before", greeks(pv.greeks_before)},
                                {"greeks_after", greeks(pv.greeks_after)},
                                {"payoff", {{"max_profit", pv.payoff.max_profit}, {"max_loss", pv.payoff.max_loss},
                                            {"unbounded_profit", pv.payoff.unbounded_profit}, {"unbounded_loss", pv.payoff.unbounded_loss},
                                            {"breakevens", pv.payoff.breakevens}, {"curve", curve}}}};
    std::cout << j.dump(1) << "\n";
    return pv.ok ? 0 : 1;
  }
  print_preview(pv, o, at);
  if(!pv.ok) return fail("order not entered: " + pv.reason);
  if(a.has("preview")) return 0;
  if(!confirmed(a, "place this virtual order?")) return 3;
  if(!append_order(c.ws, at, o, &err)) return fail(err);
  const std::uint64_t id = log.orders.size() + 1;
  return rebuild(c, [&](ooa::Session &s) {
    const ooa::Order *x = s.order(id);
    if(!x) {
      std::cout << "order #" << id << " entered\n";
      return;
    }
    std::cout << "order #" << id << " " << ooa::to_string(x->state);
    if(x->filled) std::cout << ": filled " << x->filled << " at " << px(x->average_price());
    if(!x->reason.empty()) std::cout << " (" << x->reason << ")";
    std::cout << "\n";
  });
}

void print_account(const ooa::AccountSummary &acc, const std::vector<ooa::PositionView> &pos, Timestamp now) {
  std::cout << "virtual " << acc.type << " account, as of " << ooa::eastern_iso(now) << " ET\n";
  std::printf("  cash %s  buying power %s  equity %s\n", px(acc.cash).c_str(), px(acc.buying_power).c_str(),
              px(acc.equity).c_str());
  std::printf("  realized %s  unrealized %s  fees %s%s\n", px(acc.realized).c_str(), px(acc.unrealized).c_str(),
              px(acc.fees).c_str(), acc.model_marks ? "  (some marks are model prices)" : "");
  if(pos.empty()) {
    std::cout << "  no open positions\n";
    return;
  }
  std::printf("  %-26s %8s %12s %12s %-6s %14s %12s\n", "instrument", "qty", "basis", "mark", "from", "value", "unrealized");
  for(const auto &p : pos)
    std::printf("  %-26s %8lld %12s %12s %-6s %14s %12s\n", p.instrument.c_str(), (long long)p.qty, px(p.basis).c_str(),
                px(p.mark.price).c_str(), p.mark.source.c_str(), px(p.market_value).c_str(),
                px(p.unrealized).c_str());
}

void print_crypto_account(CryptoSession &s) {
  CryptoSummary m = s.summary();
  std::cout << "virtual crypto account, as of " << ooa::eastern_iso(s.now()) << " ET\n";
  std::printf("  cash %s  equity %s  margin held %s\n", px(m.cash).c_str(), px(m.equity).c_str(), px(m.margin).c_str());
  std::printf("  realized %s  unrealized %s  fees %s  funding %s\n", px(m.realized).c_str(), px(m.unrealized).c_str(),
              px(m.fees).c_str(), px(m.funding).c_str());
  auto pos = s.positions();
  if(pos.empty()) {
    std::cout << "  no open positions\n";
    return;
  }
  std::printf("  %-14s %-9s %14s %12s %12s %5s %12s %12s %12s\n", "symbol", "kind", "qty", "avg", "mark", "lev", "margin",
              "liq price", "unrealized");
  for(const auto &p : pos)
    std::printf("  %-14s %-9s %14s %12s %12s %5s %12s %12s %12s\n", p.symbol.c_str(), p.kind.c_str(), qty_text(p.qty).c_str(),
                px(p.avg_price).c_str(), px(p.mark).c_str(), p.leverage ? (std::to_string(p.leverage) + "x").c_str() : "",
                p.leverage ? px(p.margin).c_str() : "", p.liq_price ? px(p.liq_price).c_str() : "", px(p.unrealized).c_str());
}

// The accounts as JSON (--json; the windows read this): money in dollars (dollars() is with px())

nlohmann::ordered_json account_json(const ooa::AccountSummary &acc, const std::vector<ooa::PositionView> &pos, Timestamp now) {
  nlohmann::ordered_json j = {{"time", ooa::eastern_iso(now)}, {"type", acc.type}, {"cash", dollars(acc.cash)},
                              {"collateral", dollars(acc.collateral)}, {"reserved", dollars(acc.reserved)},
                              {"buying_power", dollars(acc.buying_power)}, {"long_option_value", dollars(acc.long_option_value)},
                              {"initial_requirement", dollars(acc.initial_requirement)},
                              {"maintenance_requirement", dollars(acc.maintenance_requirement)}, {"excess", dollars(acc.excess)},
                              {"margin_call", acc.margin_call}, {"market_value", dollars(acc.market_value)},
                              {"equity", dollars(acc.equity)}, {"realized", dollars(acc.realized)},
                              {"unrealized", dollars(acc.unrealized)}, {"fees", dollars(acc.fees)},
                              {"model_marks", acc.model_marks}, {"positions", nlohmann::ordered_json::array()}};
  for(const auto &p : pos)
    j["positions"].push_back({{"instrument", p.instrument}, {"qty", p.qty}, {"multiplier", p.multiplier},
                              {"basis", dollars(p.basis)}, {"mark", dollars(p.mark.price)}, {"mark_source", p.mark.source},
                              {"market_value", dollars(p.market_value)}, {"unrealized", dollars(p.unrealized)}});
  return j;
}

nlohmann::ordered_json crypto_account_json(CryptoSession &s) {
  CryptoSummary m = s.summary();
  nlohmann::ordered_json j = {{"time", ooa::eastern_iso(s.now())}, {"cash", dollars(m.cash)}, {"equity", dollars(m.equity)},
                              {"margin", dollars(m.margin)}, {"realized", dollars(m.realized)},
                              {"unrealized", dollars(m.unrealized)}, {"fees", dollars(m.fees)}, {"funding", dollars(m.funding)},
                              {"positions", nlohmann::ordered_json::array()}};
  for(const auto &p : s.positions())
    j["positions"].push_back({{"symbol", p.symbol}, {"kind", p.kind}, {"qty", static_cast<double>(p.qty) / 1e8},
                              {"avg_price", dollars(p.avg_price)}, {"mark", dollars(p.mark)}, {"value", dollars(p.value)},
                              {"unrealized", dollars(p.unrealized)}, {"leverage", p.leverage}, {"margin", dollars(p.margin)},
                              {"liq_price", dollars(p.liq_price)}, {"funding_paid", dollars(p.funding_paid)}});
  return j;
}

int cmd_positions(const Args &a, Ctx &c) {
  if(a.has("json")) {
    nlohmann::ordered_json out = {{"schema", "ott_positions/1"}, {"stock", nullptr}, {"crypto", nullptr}};
    int rc = rebuild(c, [&](ooa::Session &s) { out["stock"] = account_json(s.account(), s.positions(), s.now()); });
    if(rc != 0 && rc != 2) return rc;
    int rc2 = rebuild_crypto(c, [&](CryptoSession &s) { out["crypto"] = crypto_account_json(s); });
    if(rc2 != -1 && rc2 != 0 && rc2 != 2) return rc2;
    std::cout << out.dump(1) << "\n";
    return rc2 > 0 ? rc2 : rc;
  }
  int rc = rebuild(c, [&](ooa::Session &s) { print_account(s.account(), s.positions(), s.now()); });
  if(rc != 0 && rc != 2) return rc;
  int rc2 = rebuild_crypto(c, [&](CryptoSession &s) { print_crypto_account(s); });
  if(rc2 == -1) return rc;
  return rc2 ? rc2 : rc;
}

int cmd_account(const Args &a, Ctx &c) {
  std::string err;
  if(a.pos.empty()) return cmd_positions(a, c);
  if(a.pos[0] != "init")
    return fail("account [init [--cash N] [--type cash|margin|portfolio] [--per-contract P] [--per-share P] [--borrow-rate R] "
                "[--crypto-cash N] [--reset]]");
  if(!ensure_dirs(c.ws, &err)) return fail(err);
  OrderLog log;
  if(!load_order_log(c.ws, log, &err)) return fail(err);
  std::vector<CryptoOrder> corders;
  std::vector<std::pair<Timestamp, std::uint64_t>> ccancels;
  if(!load_crypto_log(c.ws, corders, ccancels, &err)) return fail(err);
  if((!log.orders.empty() || !corders.empty()) && !a.has("reset"))
    return fail("the account has orders: --reset moves them aside (to a dated folder) and starts over");
  if(a.has("reset") && (std::filesystem::exists(c.ws.orders_csv()) || std::filesystem::exists(c.ws.cancels_csv()) ||
                        std::filesystem::exists(c.ws.crypto_orders_csv()))) {
    std::string stamp = ooa::eastern_iso(ooa::SimClock::system_wall());   // 2026-12-08T12:46:55
    for(char &ch : stamp)
      if(ch == '-' || ch == ':') ch = 0;
    stamp.erase(std::remove(stamp.begin(), stamp.end(), '\0'), stamp.end());
    std::replace(stamp.begin(), stamp.end(), 'T', '_');
    std::string dir = platform::path_join(c.ws.virtual_dir(), "reset_" + stamp);
    std::filesystem::create_directories(dir);
    for(const std::string &f : {c.ws.orders_csv(), c.ws.cancels_csv(), c.ws.journal(), c.ws.account_json(),
                                c.ws.crypto_orders_csv(), c.ws.crypto_cancels_csv(), c.ws.crypto_journal()})
      if(std::filesystem::exists(f)) std::filesystem::rename(f, platform::path_join(dir, std::filesystem::path(f).filename().string()));
    std::cout << "moved the old account to " << dir << "\n";
  }
  AccountSettings st;
  if(!load_settings(c.ws, st, &err)) return fail(err);
  if(a.has("cash") && (!ooa::parse_money(a.get("cash"), st.starting_cash) || st.starting_cash <= 0)) return fail("bad --cash");
  if(a.has("type")) st.type = a.get("type");
  if(st.type != "cash" && st.type != "margin" && st.type != "portfolio") return fail("--type must be cash, margin or portfolio (portfolio margin)");
  if(a.has("per-contract") && !ooa::parse_money(a.get("per-contract"), st.per_contract)) return fail("bad --per-contract");
  if(a.has("per-share") && !ooa::parse_money(a.get("per-share"), st.per_share)) return fail("bad --per-share");
  if(a.has("crypto-cash") && (!ooa::parse_money(a.get("crypto-cash"), st.crypto_cash) || st.crypto_cash <= 0))
    return fail("bad --crypto-cash");
  if(a.has("borrow-rate")) {
    char *end = nullptr;
    st.borrow_rate = std::strtod(a.get("borrow-rate").c_str(), &end);
    if(!end || *end || st.borrow_rate < 0 || st.borrow_rate > 5) return fail("--borrow-rate is an annual rate from 0 to 5 (0.03 = 3%)");
  }
  if(!save_settings(c.ws, st, &err)) return fail(err);
  std::printf("virtual %s account: starting cash %s, fees %s a contract, %s a share, borrow %.2f%% a year\n",
              st.type.c_str(), px(st.starting_cash).c_str(), px(st.per_contract).c_str(), px(st.per_share).c_str(),
              st.borrow_rate * 100);
  std::cout << "virtual crypto account: starting cash " << px(st.crypto_cash) << " (" << c.ws.account_json() << ")\n";
  return 0;
}

// The journal's notes: lessons, loss reviews, missed trades and plain notes (docs/review.md)
std::string notes_file(const std::string &root) {
  return platform::path_join(platform::path_join(root, "review"), "notes.jsonl");
}

// "today", "all" (""), or a YYYY-MM-DD day; false when it is none of them
bool journal_day(const std::string &which, std::string &day) {
  day.clear();
  if(which == "today") day = ooa::date_text(ooa::utc_to_eastern_date(ooa::SimClock::system_wall()));
  else if(which != "all") {
    ooa::Date d;
    if(!ooa::parse_date(which, d)) return false;
    day = ooa::date_text(d);
  }
  return true;
}

// The stock and crypto journals' entries in time order (crypto events marked crypto_), every day ("") or one
int journal_entries(Ctx &c, const std::string &day, bool all_events, std::vector<std::pair<long long, nlohmann::ordered_json>> &entries,
                    std::vector<std::pair<long long, std::string>> *lines) {
  int rc = rebuild(c, nullptr);
  if(rc != 0 && rc != 2) return rc;
  int rc2 = rebuild_crypto(c, nullptr);
  if(rc2 != -1 && rc2 != 0 && rc2 != 2) return rc2;
  if(rc2 == 2) rc = 2;
  for(int which_file = 0; which_file < 2; which_file++) {
    if(which_file == 1 && rc2 == -1) break;
    std::ifstream in(which_file == 0 ? c.ws.journal() : c.ws.crypto_journal());
    std::string line;
    while(std::getline(in, line)) {
      auto j = nlohmann::ordered_json::parse(line, nullptr, false);
      if(j.is_discarded()) continue;
      std::string ev = j.value("event", std::string()), time = j.value("time", std::string());
      if(!day.empty() && time.rfind(day, 0) != 0) continue;
      if(!all_events && (ev == "start" || ev == "snapshot" || ev == "end_of_day")) continue;
      if(lines) {
        std::string rest;
        for(auto it = j.begin(); it != j.end(); ++it) {
          if(it.key() == "time" || it.key() == "event" || it.key() == "ts" || it.key() == "decision" || it.key() == "positions") continue;
          rest += " " + it.key() + "=" + (it.value().is_string() ? it.value().get<std::string>() : it.value().dump());
        }
        lines->emplace_back(j.value("ts", 0LL), time + "  " + (which_file ? "crypto_" : "") + ev + rest);
      }
      if(which_file) j["event"] = "crypto_" + ev;
      entries.emplace_back(j.value("ts", 0LL), j);
    }
  }
  std::stable_sort(entries.begin(), entries.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
  if(lines) std::stable_sort(lines->begin(), lines->end(), [](const auto &x, const auto &y) { return x.first < y.first; });
  // the notes (ott journal note): merged in by their time
  const auto notes = ott::review::read_jsonl(notes_file(c.ws.root));
  if(!notes.empty()) {
    for(const auto &n : notes) {
      nlohmann::ordered_json j = nlohmann::ordered_json::parse(n.dump());
      std::string time = j.value("time", std::string());
      if(!day.empty() && time.rfind(day, 0) != 0) continue;
      if(lines) {
        std::string l = time + "  note kind=" + j.value("kind", std::string("note"));
        if(j.contains("symbol")) l += " symbol=" + j.value("symbol", std::string());
        l += " text=" + j.value("text", std::string());
        lines->emplace_back(0, l);
      }
      entries.emplace_back(0, j);
    }
    std::stable_sort(entries.begin(), entries.end(), [](const auto &x, const auto &y) {
      return x.second.value("time", std::string()) < y.second.value("time", std::string());
    });
    if(lines)
      std::stable_sort(lines->begin(), lines->end(), [](const auto &x, const auto &y) { return x.second.substr(0, 19) < y.second.substr(0, 19); });
  }
  return rc;
}

// CSV: a field quoted when it needs to be
std::string csv_field(const std::string &v) {
  if(v.find_first_of(",\"\n\r") == std::string::npos) return v;
  std::string o = "\"";
  for(char ch : v) o += ch == '"' ? std::string("\"\"") : std::string(1, ch);
  return o + "\"";
}
std::string json_text(const nlohmann::ordered_json &j, const char *k) {
  if(!j.contains(k) || j[k].is_null()) return "";
  return j[k].is_string() ? j[k].get<std::string>() : j[k].dump();
}

// trades: the round trips and what works (ott_review/trades.h; PLAN section 6)
int cmd_trades(const Args &a, Ctx &c) {
  std::string day;
  const bool exporting = !a.pos.empty() && a.pos[0] == "export";
  const std::size_t at = exporting ? 1 : 0;
  if(!journal_day(a.pos.size() > at ? a.pos[at] : "all", day))
    return fail("trades [today|YYYY-MM-DD|all] [--json]; trades export [DAY|all] --csv FILE");
  std::vector<std::pair<long long, nlohmann::ordered_json>> entries;
  int rc = journal_entries(c, "", false, entries, nullptr);   // every day: a trip may open before the day it closes
  if(rc != 0 && rc != 2) return rc;
  nlohmann::ordered_json all = nlohmann::ordered_json::array();
  for(auto &e : entries) all.push_back(std::move(e.second));
  const ott::review::TradeBook b = ott::review::build_trades(ott::review::fills_from_journal(all), day);
  if(exporting) {   // the round trips as CSV
    if(!a.has("csv")) return fail("trades export [DAY|all] --csv FILE");
    std::ofstream f(std::filesystem::u8path(a.get("csv")), std::ios::binary);
    f << "opened,closed,symbol,kind,direction,tag,size,entry,exit,gross,fees,net,fills,minutes,open\n";
    for(const auto &r : b.trips) {
      char nums[256];
      std::snprintf(nums, sizeof nums, "%.8g,%.6g,%.6g,%.2f,%.2f,%.2f,%d,%.0f,%s", r.size, r.entry, r.exit, r.gross, r.fees, r.net,
                    r.fills, r.minutes, r.open ? "yes" : "no");
      f << r.opened << "," << r.closed << "," << csv_field(r.symbol) << "," << r.kind << "," << r.direction << ","
        << csv_field(r.tag) << "," << nums << "\n";
    }
    if(!f) return fail("cannot write " + a.get("csv"));
    std::cout << "wrote " << b.trips.size() << " round trips to " << a.get("csv") << "\n";
    return rc;
  }
  if(a.has("json")) {
    std::cout << ott::review::trades_json(b, day).dump(1) << "\n";
    return rc;
  }
  auto money = [](double v) {
    char t[64];
    std::snprintf(t, sizeof t, "%s$%.2f", v < 0 ? "-" : "", std::fabs(v));
    return std::string(t);
  };
  auto qty = [](double q) {
    char t[64];
    std::snprintf(t, sizeof t, "%.8g", q);
    return std::string(t);
  };
  const auto &m = b.summary;
  std::printf("%-16s  %-22s %-13s %-5s %10s %10s %10s %11s %8s\n", "opened", "symbol", "kind", "dir", "size", "entry", "exit", "net", "minutes");
  for(const auto &r : b.trips) {
    char ex[32] = "open", mins[32] = "-";
    if(!r.open) {
      std::snprintf(ex, sizeof ex, "%.2f", r.exit);
      std::snprintf(mins, sizeof mins, "%.0f", r.minutes);
    }
    std::printf("%-16s  %-22s %-13s %-5s %10s %10.2f %10s %11s %8s\n", r.opened.substr(0, 16).c_str(), r.symbol.c_str(), r.kind.c_str(),
                r.direction.c_str(), qty(r.size).c_str(), r.entry, ex, r.open ? "-" : money(r.net).c_str(), mins);
  }
  if(b.trips.empty()) std::cout << "no round trips" << (day.empty() ? "" : " on " + day) << "\n";
  char pf[32];
  std::snprintf(pf, sizeof pf, "%.2f", m.profit_factor());
  std::printf("%d closed (%d won, %d lost), %d open; net %s, fees %s; win rate %.0f%%, average win %s, average loss %s, "
              "profit factor %s, worst drawdown %s\n", m.trades, m.wins, m.losses, m.open, money(m.net).c_str(), money(m.fees).c_str(),
              m.win_rate(), money(m.avg_win()).c_str(), money(m.avg_loss()).c_str(),
              m.losses == 0 ? "n/a (no losing trip)" : pf, money(m.max_drawdown).c_str());
  return rc;
}

int cmd_journal(const Args &a, Ctx &c) {
  if(!a.pos.empty() && a.pos[0] == "note") {   // a note, lesson, loss review or missed trade, kept with the journal
    static const std::set<std::string> kinds = {"note", "lesson", "loss_review", "missed"};
    std::string text;
    for(std::size_t i = 1; i < a.pos.size(); i++) text += (text.empty() ? "" : " ") + a.pos[i];
    if(a.has("text")) text = a.get("text");
    const std::string kind = a.get("kind", "note");
    if(text.empty() || !kinds.count(kind))
      return fail("journal note TEXT [--kind note|lesson|loss_review|missed] [--symbol SYM] [--at YYYY-MM-DDTHH:MM]");
    std::int64_t t = ooa::SimClock::system_wall() / 1000000000LL;
    if(a.has("at") && !ott::review::eastern_seconds(a.get("at"), t)) return fail("bad --at (YYYY-MM-DDTHH:MM, Eastern)");
    nlohmann::ordered_json j = {{"time", ott::review::eastern_text(t)}, {"event", "note"}, {"kind", kind}};
    if(a.has("symbol")) j["symbol"] = upper(a.get("symbol"));
    j["text"] = text;
    std::string err, why = write_guard(c.ws.root);
    if(!why.empty()) return fail(why);
    if(!ott::review::append_jsonl(notes_file(c.ws.root), {j}, err)) return fail(err);
    std::cout << "noted (" << kind << ") at " << j["time"].get<std::string>() << "\n";
    return 0;
  }
  if(!a.pos.empty() && a.pos[0] == "export") {   // the journal as CSV
    std::string day;
    if(!journal_day(a.pos.size() > 1 ? a.pos[1] : "all", day) || !a.has("csv"))
      return fail("journal export [DAY|all] --csv FILE");
    std::vector<std::pair<long long, nlohmann::ordered_json>> entries;
    int rc = journal_entries(c, day, false, entries, nullptr);
    if(rc != 0 && rc != 2) return rc;
    std::ofstream f(std::filesystem::u8path(a.get("csv")), std::ios::binary);
    f << "time,event,symbol,intent,qty,price,fee,realized,order_id,tag,kind,text\n";
    for(const auto &e : entries) {
      const auto &j = e.second;
      std::string intent = json_text(j, "intent");
      if(intent.empty()) intent = json_text(j, "action");
      std::string text = json_text(j, "text");
      if(text.empty()) text = json_text(j, "reason");
      f << csv_field(json_text(j, "time")) << "," << csv_field(json_text(j, "event")) << "," << csv_field(json_text(j, "symbol")) << ","
        << csv_field(intent) << "," << csv_field(json_text(j, "qty")) << "," << csv_field(json_text(j, "price")) << ","
        << csv_field(json_text(j, "fee")) << "," << csv_field(json_text(j, "realized")) << "," << csv_field(json_text(j, "order_id"))
        << "," << csv_field(json_text(j, "tag")) << "," << csv_field(json_text(j, "kind")) << "," << csv_field(text) << "\n";
    }
    if(!f) return fail("cannot write " + a.get("csv"));
    std::cout << "wrote " << entries.size() << " journal entries to " << a.get("csv") << "\n";
    return rc;
  }
  std::string which = a.pos.empty() ? "today" : a.pos[0];
  std::string day;
  if(!journal_day(which, day)) return fail("journal today|YYYY-MM-DD|all");
  std::vector<std::pair<long long, std::string>> lines;
  std::vector<std::pair<long long, nlohmann::ordered_json>> entries;   // --json
  int rc = journal_entries(c, day, a.get("events") == "all", entries, &lines);
  if(rc != 0 && rc != 2) return rc;
  if(a.has("json")) {
    nlohmann::ordered_json out = {{"schema", "ott_journal/1"}, {"day", day}, {"entries", nlohmann::ordered_json::array()}};
    for(auto &e : entries) out["entries"].push_back(std::move(e.second));
    std::cout << out.dump(1) << "\n";
    return rc;
  }
  for(const auto &l : lines) std::cout << l.second << "\n";
  std::size_t n = lines.size();
  if(n == 0) std::cout << "no journal entries" << (day.empty() ? "" : " on " + day) << "\n";
  return rc;
}

// borrow: the borrow / locate table (short_rules.h) ----------------------------------------------------------------

int cmd_borrow(const Args &a, Ctx &c) {
  std::string err;
  std::map<std::string, BorrowEntry> table;
  if(!load_borrow(c.ws.borrow_csv(), table, &err)) return fail(err);
  std::string what = a.pos.empty() ? "list" : a.pos[0];
  if(what == "list") {
    AccountSettings st;
    if(!load_settings(c.ws, st, &err)) return fail(err);
    std::printf("general (easy to borrow) rate %.2f%% a year; symbols not listed are easy to borrow\n", st.borrow_rate * 100);
    for(const auto &kv : table)
      std::printf("  %-8s %-4s %8.2f%%\n", kv.first.c_str(), kv.second.status.c_str(),
                  (kv.second.annual_rate > 0 ? kv.second.annual_rate : st.borrow_rate) * 100);
    return 0;
  }
  if(what == "set" && a.pos.size() == 3) {
    BorrowEntry e;
    e.symbol = upper(a.pos[1]);
    e.status = a.pos[2];
    if(e.status != "etb" && e.status != "htb" && e.status != "none") return fail("status must be etb, htb or none");
    if(a.has("rate")) {
      char *end = nullptr;
      e.annual_rate = std::strtod(a.get("rate").c_str(), &end);
      if(!end || *end || e.annual_rate < 0 || e.annual_rate > 50) return fail("--rate is an annual rate (0.25 = 25%)");
    }
    if(e.status == "htb" && e.annual_rate <= 0) return fail("a hard to borrow symbol needs its --rate (0.25 = 25% a year)");
    table[e.symbol] = e;
    if(!save_borrow(c.ws.borrow_csv(), table, &err)) return fail(err);
    if(e.annual_rate > 0) std::printf("%s: %s at %.2f%% a year\n", e.symbol.c_str(), e.status.c_str(), e.annual_rate * 100);
    else std::printf("%s: %s\n", e.symbol.c_str(), e.status.c_str());
    return 0;
  }
  if(what == "rm" && a.pos.size() == 2) {
    if(!table.erase(upper(a.pos[1]))) return fail(upper(a.pos[1]) + " is not in the borrow table");
    if(!save_borrow(c.ws.borrow_csv(), table, &err)) return fail(err);
    std::cout << "removed " << upper(a.pos[1]) << "\n";
    return 0;
  }
  return fail("borrow [list] | borrow set SYMBOL etb|htb|none [--rate R] | borrow rm SYMBOL");
}

// keys: the standalone API key database (keystore.h) -------------------------------------------------------------

// The keys database's path: --keys-db, $OTT_KEYS_DB, else <data>/keys/ott_keys.ehd
std::string keys_db_path(const Args &a) {
  if(a.has("keys-db")) return a.get("keys-db");
  std::string e = platform::env("OTT_KEYS_DB");
  if(!e.empty()) return e;
  return platform::path_join(platform::path_join(resolve_data_dir(a.get("data-dir")), "keys"), "ott_keys.ehd");
}

// One line of standard input with no terminal (a script's password or fields)
bool stdin_line(std::string &line) {
  if(!std::getline(std::cin, line)) return false;
  if(!line.empty() && line.back() == '\r') line.pop_back();
  return true;
}

int cmd_keys_drsecrets(const Args &a);

// A smart card (--smartcard: the PIN asked with no echo, or the first line of standard input), an unlock command
// (--unlock-command "PROGRAM ARGS": its first line of output is the password), or the saved KMS / vault settings
// (<keys folder>/ott_keys_unlock.json, `ott keys kms setup`; only when use_saved and not --no-kms). 1 = auth is set,
// 0 = none of these (ask for the password), -1 = an error (err says why; never a value)
int external_unlock(const Args &a, keys::Auth &auth, bool use_saved, const std::string &keys_folder, std::string &err) {
  if(a.has("smartcard")) {
    auth.method = keys::Auth::Method::SmartCard;
    auth.smartcard_slot = a.get("smartcard-slot");
    auth.smartcard_cert_id = a.get("smartcard-cert-id");
    auth.smartcard_provider = a.get("smartcard-provider");
    std::string pin;
    bool got = platform::stdin_is_terminal() ? platform::read_hidden("smart card PIN: ", pin) : stdin_line(pin);
    if(!got || pin.empty()) {
      err = "no smart card PIN (with no terminal the PIN is the first line of standard input)";
      return -1;
    }
    auth.password = pin;
    platform::wipe(pin);
    return 1;
  }
  keys::UnlockConfig c;
  bool have = false;
  if(a.has("unlock-command")) {
    c.provider = "command";
    c.command = keys::split_command(a.get("unlock-command"));
    have = true;
  } else if(use_saved && !a.has("no-kms")) {
    have = keys::load_unlock_config(keys_folder, c, err);
    if(!err.empty()) return -1;
  }
  if(!have) return 0;
  std::string pw;
  if(!keys::unlock_fetch(c, keys_folder, pw, err)) {
    err = c.provider + " unlock: " + err + (a.has("unlock-command") ? "" : " (--no-kms asks for the password instead)");
    return -1;
  }
  auth.method = keys::Auth::Method::Password;
  auth.password = pw;
  platform::wipe(pw);
  return 1;
}

int cmd_keys_kms(const Args &a, keys::KeyStore &ks, const std::string &db, std::string &typed);
std::string join(const std::vector<std::string> &v, const char *sep);
int cmd_keys_records(const Args &a, const std::string &what, keys::KeyStore &ks);

int cmd_keys(const Args &a) {
  const std::string what = a.pos.empty() ? "list" : a.pos[0];
  if(what == "drsecrets") return cmd_keys_drsecrets(a);
  const std::string db = keys_db_path(a);
  std::string why = write_guard(std::filesystem::u8path(db).parent_path().u8string());
  if(!why.empty()) return fail(why + " (the shared node's keys stay in drsecrets)");
  if(what == "path") {
    std::cout << db << "\n";
    return 0;
  }
  keys::Auth auth;
  int methods = 0;
  if(a.has("key-file")) {
    auth.method = keys::Auth::Method::KeyFile;
    auth.file = a.get("key-file");
    methods++;
  }
  if(a.has("password-file")) {
    auth.method = keys::Auth::Method::PasswordFile;
    auth.file = a.get("password-file");
    methods++;
  }
  if(a.has("rsa-key")) {
    auth.method = keys::Auth::Method::Rsa;
    auth.rsa_passphrase_file = a.get("rsa-passphrase-file");
    methods++;
  }
  if(a.has("smartcard")) methods++;
  if(a.has("unlock-command")) methods++;
  if(methods > 1)
    return fail("give one of --key-file, --password-file, --rsa-key, --smartcard, --unlock-command (or none: the password)");
  const std::string kms_sub = what == "kms" ? (a.pos.size() > 1 ? a.pos[1] : "status") : "";
  const std::string keys_folder = std::filesystem::u8path(db).parent_path().u8string();
  if(what == "kms" && (kms_sub == "status" || kms_sub == "remove" || kms_sub == "providers")) {
    keys::KeyStore none(db, keys::Auth{}, a.get("epdb-auth-tool"));
    std::string empty;
    return cmd_keys_kms(a, none, db, empty);
  }
  keys::KeyStore ks(db, auth, a.get("epdb-auth-tool"));
  if(!ks.tool_found()) return fail("epdb_auth_tool not found (" + ks.tool() + "): install EPDB, or give --epdb-auth-tool PATH");
  const bool tty = platform::stdin_is_terminal();
  const bool exists = std::filesystem::exists(std::filesystem::u8path(db));
  const bool creating = what == "init";
  if(!creating && !exists) return fail("no keys database at " + db + " (make one with: ott keys init)");
  // A smart card, an unlock command or the saved KMS / vault settings first (not for a new database, and not for
  // kms setup, which stores the password the person types)
  bool external = false;
  std::string typed;   // kms setup: the typed password, wiped at the end
  if(creating && (a.has("smartcard") || a.has("unlock-command")))
    return fail("a new keys database is made with a password or --key-file; add a smart card after: ott keys smartcard add");
  if(!creating && !(what == "kms" && kms_sub == "setup")) {
    std::string err;
    int x = external_unlock(a, auth, methods == 0, keys_folder, err);
    if(x < 0) return fail(err);
    if(x > 0) {
      ks = keys::KeyStore(db, auth, a.get("epdb-auth-tool"));
      auth.wipe();
      external = true;
    }
  }
  // The password: asked with no echo at a terminal, else the first line of standard input
  if(!external && auth.method == keys::Auth::Method::Password) {
    std::string pw;
    if(tty) {
      if(!platform::read_hidden(creating ? "the new keys database's password: " : "keys database password: ", pw))
        return fail("no password");
      if(creating) {
        std::string again;
        platform::read_hidden("the same password again: ", again);
        bool same = again == pw;
        platform::wipe(again);
        if(!same) {
          platform::wipe(pw);
          return fail("the passwords differ: nothing made");
        }
      }
    } else if(!stdin_line(pw)) {
      return fail("no password (with no terminal the password is the first line of standard input)");
    }
    if(creating && pw.size() < 8) {
      platform::wipe(pw);
      return fail("the password must be at least 8 characters (EPDB's rule)");
    }
    if(pw.empty()) return fail("an empty password");
    auth.password = pw;
    if(what == "kms") typed = pw;
    platform::wipe(pw);
    ks = keys::KeyStore(db, auth, a.get("epdb-auth-tool"));
    auth.wipe();
  }
  auto bad = [&](const keys::Result &r) { return fail(r.error + (r.code == 2 ? " (the database stays locked)" : "")); };

  if(what == "kms") {
    int rc = cmd_keys_kms(a, ks, db, typed);
    platform::wipe(typed);
    return rc;
  }
  if(what == "smartcard") {   // smartcard add: the card in the reader gets access to the database
    if(a.pos.size() < 2 || a.pos[1] != "add")
      return fail("keys smartcard add [--smartcard-cert-id ID] [--smartcard-slot N] [--smartcard-provider MODULE]");
    keys::Result r = ks.add_smartcard(a.get("smartcard-cert-id"), a.get("smartcard-slot"), a.get("smartcard-provider"));
    if(!r.ok) return bad(r);
    std::cout << "the smart card has access to " << db << " (unlock with: ott keys --smartcard list)\n";
    return 0;
  }
  if(what == "init") {
    keys::Result r = ks.create();
    if(!r.ok) return bad(r);
    std::cout << "made the keys database " << db
              << (auth.method == keys::Auth::Method::KeyFile ? " (unlocked by the key file " + auth.file + ")" : "") << "\n";
    return 0;
  }
  return cmd_keys_records(a, what, ks);
}

// kms: the keys database's password from a KMS, a vault or a command (unlock.h). setup stores the password the person
// typed (checked against the database first), reads it back and compares, then saves the settings.
int cmd_keys_kms(const Args &a, keys::KeyStore &ks, const std::string &db, std::string &typed) {
  const std::string sub = a.pos.size() > 1 ? a.pos[1] : "status";
  const std::string folder = std::filesystem::u8path(db).parent_path().u8string();
  const std::string cfg_path = keys::unlock_config_path(folder);
  if(sub == "providers") {
    for(const auto &p : keys::unlock_providers()) std::printf("  %-8s %s\n", p.first.c_str(), p.second.c_str());
    return 0;
  }
  keys::UnlockConfig c;
  std::string err;
  const bool have = keys::load_unlock_config(folder, c, err);
  if(sub == "status") {
    if(!err.empty()) return fail(err);
    if(!have) {
      std::cout << "no KMS or vault unlock: the keys database asks for its password (the default; EPDB needs no other "
                   "service). Set one up with: ott keys kms setup --provider aws|gcp|azure|vault|command ...\n";
      return 0;
    }
    const std::string tool = keys::unlock_tool(c);
    std::cout << "settings:  " << cfg_path << "\nprovider:  " << c.provider << "\n";
    if(!c.key.empty()) std::cout << "key:       " << c.key << "\n";
    if(!c.region.empty()) std::cout << "region:    " << c.region << "\n";
    if(!c.profile.empty()) std::cout << "profile:   " << c.profile << "\n";
    if(!c.vault_name.empty()) std::cout << "vault:     " << c.vault_name << ", secret " << c.secret << "\n";
    if(!c.path.empty()) std::cout << "path:      " << c.path << ", field " << (c.field.empty() ? "password" : c.field) << "\n";
    if(!c.command.empty()) std::cout << "command:   " << join(c.command, " ") << "\n";
    std::cout << "tool:      " << tool << (platform::find_program(tool).empty() ? " (NOT FOUND)" : " (found)") << "\n";
    return 0;
  }
  if(sub == "remove") {
    // a damaged or refused settings file can be removed too (it would stop every key read until it is gone)
    std::error_code xc;
    if(!have && !std::filesystem::exists(std::filesystem::u8path(cfg_path), xc))
      return fail("no KMS or vault unlock to remove");
    if(!confirmed(a, "remove the " + (c.provider.empty() ? std::string("KMS or vault") : c.provider) + " unlock settings (" +
                         cfg_path + ")?"))
      return 3;
    std::error_code ec;
    std::filesystem::remove(std::filesystem::u8path(cfg_path), ec);
    if(ec) return fail("cannot remove " + cfg_path);
    std::cout << "removed " << cfg_path << ": the keys database asks for its password again";
    if(c.provider == "azure" || c.provider == "vault")
      std::cout << " (the password is still in the " << c.provider << " secret: remove it there if you want)";
    std::cout << "\n";
    return 0;
  }
  if(sub == "test") {   // cmd_keys opened ks through the saved settings
    if(!have) return fail(err.empty() ? "no KMS or vault unlock set up (ott keys kms setup)" : err);
    std::vector<std::string> names;
    keys::Result r = ks.list(names);
    if(!r.ok) return fail(r.error);
    std::cout << c.provider << " unlocked " << db << " (" << names.size() << " keys)\n";
    return 0;
  }
  if(sub != "setup")
    return fail("keys kms setup|status|test|remove|providers (setup: --provider aws|gcp|azure|vault|command ...)");
  if(typed.empty()) return fail("kms setup stores the database password: type it (not a key file, RSA key or smart card)");
  keys::UnlockConfig n;
  n.provider = a.get("provider");
  n.key = a.has("key-id") ? a.get("key-id") : a.get("key");
  n.region = a.get("region");
  n.profile = a.get("profile");
  n.vault_name = a.get("vault");
  n.secret = a.get("secret");
  n.path = a.get("kv-path");
  n.field = a.get("field");
  n.tool = a.get("tool");
  if(a.has("unlock-command")) n.command = keys::split_command(a.get("unlock-command"));
  if(!keys::check_unlock_config(n, err)) return fail(err);
  if(platform::find_program(keys::unlock_tool(n)).empty())
    return fail(keys::unlock_tool(n) + " not found: install it and sign in first (or give --tool PATH)");
  // the typed password must open the database before it is stored anywhere
  std::vector<std::string> names;
  keys::Result r = ks.list(names);
  if(!r.ok) return fail(r.error + " (nothing stored)");
  if(!keys::unlock_store(n, folder, typed, err)) return fail(n.provider + ": " + err + " (nothing saved)");
  std::string back;
  if(!keys::unlock_fetch(n, folder, back, err)) return fail(n.provider + " stored it but reading it back failed: " + err + " (nothing saved)");
  bool same = back == typed;
  platform::wipe(back);
  if(!same)
    return fail(n.provider + (n.provider == "command" ? "'s output is not the database password" : " gave back another value") +
                " (nothing saved)");
  if(!keys::save_unlock_config(folder, n, err)) return fail(err);
  std::cout << "the keys database's password now comes from " << n.provider << " (" << cfg_path << ")\n"
            << "ott keys and every command that reads a key unlock through it; --no-kms asks for the password instead\n";
  return 0;
}

// list, info, set, rm, check on an open keys database
int cmd_keys_records(const Args &a, const std::string &what, keys::KeyStore &ks) {
  const std::string db = ks.db();
  const bool tty = platform::stdin_is_terminal();
  auto bad = [&](const keys::Result &r) { return fail(r.error + (r.code == 2 ? " (the database stays locked)" : "")); };
  if(what == "list") {
    std::vector<std::string> names;
    keys::Result r = ks.list(names);
    if(!r.ok) return bad(r);
    if(names.empty()) std::cout << "no keys in " << db << "\n";
    for(const std::string &n : names) std::cout << n << "\n";
    return 0;
  }
  if(what == "info") {
    std::string json;
    keys::Result r = ks.info(json);
    if(!r.ok) return bad(r);
    auto j = nlohmann::json::parse(json, nullptr, false);
    if(j.is_discarded()) return fail("epdb_auth_tool --db-info gave no JSON");
    std::cout << db << ": EPDB format " << j.value("format", 0) << ", " << j.value("records", 0) << " keys, "
              << (j.contains("users") && j["users"].is_array() ? j["users"].size() : 0) << " RSA / smart card users, key generation "
              << j.value("key_generation", 0) << "\n";
    return 0;
  }
  if(what == "set") {
    if(a.pos.size() != 2) return fail("keys set NAME [--fields username,password,...] [--from-cdp FILE]");
    const std::string name = a.pos[1];
    if(!keys::valid_name(name)) return fail("a key name is 1 to 64 letters, digits, '_', '-', '.' or '/'");
    std::vector<std::pair<std::string, std::string>> fields;
    auto clear_fields = [&]() {
      for(auto &f : fields) platform::wipe(f.second);
    };
    if(a.has("from-cdp")) {
      // a Coinbase CDP key file: the key name as username, the PEM private key as password (never shown)
      std::string kn, pem, err;
      if(!keys::read_cdp_key_file(a.get("from-cdp"), kn, pem, err)) return fail(err);
      fields.emplace_back("username", kn);
      fields.emplace_back("password", pem);
      platform::wipe(kn);
      platform::wipe(pem);
    } else if(tty) {
      // asked one at a time, no echo; an empty answer leaves the field as it is
      std::string list = a.get("fields", "username,password");
      std::stringstream ls(list);
      std::string f;
      while(std::getline(ls, f, ',')) {
        if(std::find(keys::field_names().begin(), keys::field_names().end(), f) == keys::field_names().end()) {
          clear_fields();
          return fail("no field " + f);
        }
        std::string label = f == "username" ? "API key id (username)" : f == "password" ? "API secret (password)" : f;
        std::string v;
        if(!platform::read_hidden(name + " " + label + ": ", v)) {
          clear_fields();
          return fail("no input");
        }
        if(!v.empty()) fields.emplace_back(f, v);
        platform::wipe(v);
      }
    } else {
      // field=value lines on standard input (after the password line when the password unlocks)
      std::string line;
      while(stdin_line(line)) {
        if(line.empty() || line[0] == '#') continue;
        auto eq = line.find('=');
        if(eq == std::string::npos) {
          platform::wipe(line);
          clear_fields();
          return fail("standard input: expected field=value lines (the value is never shown)");
        }
        fields.emplace_back(line.substr(0, eq), line.substr(eq + 1));
        platform::wipe(line);
      }
    }
    if(fields.empty()) return fail("no fields given: nothing changed");
    std::string names;
    for(const auto &f : fields) names += (names.empty() ? "" : ", ") + f.first;
    keys::Result r = ks.set(name, fields);
    clear_fields();
    if(!r.ok) return bad(r);
    std::cout << "saved " << name << " (" << names << ")\n";
    return 0;
  }
  if(what == "rm") {
    if(a.pos.size() != 2) return fail("keys rm NAME");
    if(!confirmed(a, "remove the key " + a.pos[1] + " from " + db + "?")) return 3;
    keys::Result r = ks.remove(a.pos[1]);
    if(!r.ok) return bad(r);
    std::cout << "removed " << a.pos[1] << "\n";
    return 0;
  }
  if(what == "check") {
    // Which keys are there and which of their fields hold a value (the values stay in memory and are wiped)
    std::vector<std::string> names;
    keys::Result r = ks.list(names);
    if(!r.ok) return bad(r);
    std::vector<std::string> want(a.pos.begin() + 1, a.pos.end());
    if(want.empty()) want = names;
    int missing = 0;
    for(const std::string &n : want) {
      if(std::find(names.begin(), names.end(), n) == names.end()) {
        std::cout << n << "  missing\n";
        missing++;
        continue;
      }
      std::string line = n + " ";
      for(const char *f : {"username", "password"}) {
        std::string v;
        keys::Result g = ks.get(n, f, v);
        line += std::string(" ") + f + (g.ok && !v.empty() ? " set" : " empty");
        platform::wipe(v);
      }
      std::cout << line << "\n";
    }
    return missing ? 3 : 0;
  }
  return fail("keys init|list|set NAME|rm NAME|check [NAME...]|info|path|kms ...|smartcard add "
              "[--keys-db FILE] [--key-file FILE | --password-file FILE | --rsa-key [--rsa-passphrase-file FILE] | "
              "--smartcard [--smartcard-slot N] [--smartcard-cert-id ID] [--smartcard-provider MODULE] | "
              "--unlock-command \"PROGRAM ARGS\"] [--no-kms]");
}

// sources and fetch: the data sources (ott_data/sources.h) -------------------------------------------------------

std::string sources_dir(const Args &a) { return platform::path_join(resolve_data_dir(a.get("data-dir")), "sources"); }

std::string join(const std::vector<std::string> &v, const char *sep) {
  std::string o;
  for(const auto &x : v) o += (o.empty() ? "" : sep) + x;
  return o;
}

std::vector<std::string> split_list(const std::string &s) {
  std::vector<std::string> v;
  std::stringstream ss(s);
  std::string x;
  while(std::getline(ss, x, ','))
    if(!x.empty()) v.push_back(x);
  return v;
}

// The repo's python/ folder (the yfinance bridge) from the program's own path: cpp/bin/ott -> python/, or an
// installed bin/ott -> share/ott/python ($OTT_PYTHON_DIR wins)
std::string python_dir(const char *argv0) {
  std::string self = argv0 ? argv0 : "";
  if(self.find('/') == std::string::npos && self.find('\\') == std::string::npos) self = platform::find_program(self);
  if(self.empty()) return "";
  std::error_code ec;
  std::filesystem::path bin = std::filesystem::absolute(std::filesystem::u8path(self), ec).parent_path();
  for(const auto &c : {bin / ".." / ".." / "python", bin / ".." / "python", bin / ".." / "share" / "ott" / "python"})
    if(std::filesystem::exists(c / "ott_yahoo" / "yahoo_child.py", ec)) return std::filesystem::weakly_canonical(c, ec).u8string();
  return "";
}

// The keyed sources' key reader: `ott keys`, opened the first time a keyed source asks (the database password asked
// with no echo, or --key-file / --password-file / --rsa-key as for `ott keys`); values stay in memory
// The unlock method the flags give (none: the password, asked when needed)
int auth_from_flags(const Args &a, keys::Auth &auth) {
  int methods = 0;
  if(a.has("key-file")) {
    auth.method = keys::Auth::Method::KeyFile;
    auth.file = a.get("key-file");
    methods++;
  }
  if(a.has("password-file")) {
    auth.method = keys::Auth::Method::PasswordFile;
    auth.file = a.get("password-file");
    methods++;
  }
  if(a.has("rsa-key")) {
    auth.method = keys::Auth::Method::Rsa;
    auth.rsa_passphrase_file = a.get("rsa-passphrase-file");
    methods++;
  }
  return methods;
}

std::string keys_dir(const Args &a) {
  return platform::path_join(resolve_data_dir(a.get("data-dir")), "keys");
}

// The keys: OTT's own keys database first, then the drsecrets copy, when <data>/keys/drsecrets.json (or
// $OTT_DRSECRETS) is there, for a key OTT's own database does not hold (keys/drsecrets.h: view and data keys only,
// through drsecrets' record titles). Each is opened on its first request; a value stays in the caller's memory only.
// origin, when given, records for each record served whether it came from the drsecrets copy.
data::KeyReader key_reader(const Args &a, std::shared_ptr<std::map<std::string, bool>> origin = nullptr) {
  struct State {
    bool tried_own = false, tried_drs = false, drs = false;
    keys::DrsSettings ds;
    std::unique_ptr<keys::KeyStore> own, shared;
  };
  auto st = std::make_shared<State>();
  // Opens one database: drs picks the drsecrets copy (its master key file when set) or OTT's own (the saved unlock,
  // else the password prompt)
  auto open_db = [a](const std::string &db, bool drs, const keys::DrsSettings &ds) -> std::unique_ptr<keys::KeyStore> {
    if(db.empty() || !std::filesystem::exists(std::filesystem::u8path(db))) return nullptr;
    keys::Auth auth;
    if(auth_from_flags(a, auth) == 0) {
      if(drs && !ds.master_key.empty()) {   // drsecrets' master mode: epdb_auth_tool --key
        auth.method = keys::Auth::Method::KeyFile;
        auth.file = ds.master_key;
      } else {
        std::string err;
        int x = external_unlock(a, auth, !drs, std::filesystem::u8path(db).parent_path().u8string(), err);
        if(x < 0) {
          std::cerr << "ott: " << err << "\n";
          return nullptr;
        }
        if(x == 0) {
          std::string pw;
          const std::string prompt = drs ? "drsecrets database password: " : "keys database password: ";
          bool got = platform::stdin_is_terminal() ? platform::read_hidden(prompt, pw) : stdin_line(pw);
          if(!got || pw.empty()) return nullptr;
          auth.password = pw;
          platform::wipe(pw);
        }
      }
    }
    std::unique_ptr<keys::KeyStore> ks(new keys::KeyStore(db, auth, a.get("epdb-auth-tool")));
    auth.wipe();
    return ks;
  };
  return [a, st, open_db, origin](const std::string &record, const std::string &field, std::string &value) {
    value.clear();
    if(!st->tried_own) {
      st->tried_own = true;
      std::string err;
      st->drs = keys::drsecrets_settings(keys_dir(a), st->ds, err);
      if(!err.empty()) std::cerr << "ott: " << err << "\n";
      st->own = open_db(keys_db_path(a), false, st->ds);
    }
    if(st->own) {
      keys::Result r = st->own->get(record, field, value);
      if(r.ok) {   // OTT's own record: it answers for all its fields (an empty one is empty, not looked up elsewhere)
        if(origin && !value.empty()) (*origin)[record] = false;
        return !value.empty();
      }
      platform::wipe(value);
      value.clear();
    }
    if(!st->drs) return false;
    if(!st->tried_drs) {
      st->tried_drs = true;
      st->shared = open_db(st->ds.database, true, st->ds);
    }
    if(!st->shared) return false;
    std::string rec, fld, why;
    if(!keys::drsecrets_lookup(st->ds, record, field, rec, fld, why)) {
      std::cerr << "ott: drsecrets: " << why << "\n";
      return false;
    }
    keys::Result r = st->shared->get(rec, fld, value);
    if(r.ok && origin) (*origin)[record] = true;
    return r.ok;
  };
}

// keys drsecrets: the drsecrets copy's settings, files and map (no value is read)
int cmd_keys_drsecrets(const Args &a) {
  keys::DrsSettings s;
  std::string err;
  const std::string dir = keys_dir(a);
  bool have = keys::drsecrets_settings(dir, s, err);
  if(!err.empty()) return fail(err);
  auto exists = [](const std::string &p) { return !p.empty() && std::filesystem::exists(std::filesystem::u8path(p)); };
  const std::string sub = a.pos.size() > 1 ? a.pos[1] : "status";
  if(sub == "status") {
    if(!have) {
      std::cout << "no drsecrets settings (" << platform::path_join(dir, "drsecrets.json") << "): ott keys reads "
                << keys_db_path(a) << "\n"
                << "to read a drsecrets copy, write that file: {\"master_key\": \"/path/of/the/master/key/file\", "
                   "\"alpaca_paper\": \"<name>\"}\n";
    } else {
      std::string ehx = s.database.size() > 4 ? s.database.substr(0, s.database.size() - 4) + ".ehx" : "";
      std::cout << "settings:   " << s.file << "\n"
                << "database:   " << s.database << (exists(s.database) ? " (present)" : " (MISSING)") << ", index "
                << (exists(ehx) ? "present" : "MISSING") << "\n"
                << "unlock:     " << (s.master_key.empty() ? std::string("password (or --key-file / --password-file / --rsa-key)")
                                                             : "master key file " + s.master_key + (exists(s.master_key) ? " (present)" : " (MISSING)"))
                << "\n"
                << "alpaca:     " << (s.alpaca_paper.empty() ? std::string("no alpaca_paper set (Alpaca data off)") : "alpaca/paper/" + s.alpaca_paper) << "\n";
    }
    std::cout << "\nthe keys OTT reads (view and data only):\n";
    for(const auto &e : keys::drsecrets_map())
      std::printf("  %-13s %-9s <- %-18s %-9s %s\n", e.ott.c_str(), e.field.c_str(),
                  (e.record == "alpaca/paper/*" && !s.alpaca_paper.empty() ? "alpaca/paper/" + s.alpaca_paper : e.record).c_str(),
                  e.drs_field.c_str(), e.what.c_str());
    std::cout << "never read (trade, live, mail): ";
    for(std::size_t i = 0; i < keys::drsecrets_blocked().size(); i++) std::cout << (i ? ", " : "") << keys::drsecrets_blocked()[i];
    std::cout << "\n";
    return 0;
  }
  if(sub == "list") {   // the record titles, each marked; no field is read
    if(!have) return fail("no drsecrets settings (ott keys drsecrets)");
    keys::Auth auth;
    if(auth_from_flags(a, auth) == 0) {
      if(s.master_key.empty()) return fail("no master_key in " + s.file + ": give --key-file / --password-file / --rsa-key");
      auth.method = keys::Auth::Method::KeyFile;
      auth.file = s.master_key;
    }
    keys::KeyStore ks(s.database, auth, a.get("epdb-auth-tool"));
    std::vector<std::string> names;
    keys::Result r = ks.list(names);
    if(!r.ok) return fail(r.error);
    for(const auto &n : names) {
      bool data = false;
      for(const auto &e : keys::drsecrets_map())
        if(e.record == n || (e.record == "alpaca/paper/*" && n == "alpaca/paper/" + s.alpaca_paper)) data = true;
      std::cout << (keys::drsecrets_is_blocked(n) ? "never  " : data ? "data   " : "unused ") << n << "\n";
    }
    return 0;
  }
  return fail("keys drsecrets [status|list]   (the drsecrets copy is read only: change keys with drsecrets.sh)");
}

int cmd_sources(const Args &a) {
  const std::string what = a.pos.empty() ? "list" : a.pos[0];
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  if(what == "list") {
    for(const auto &p : src.all()) {
      const auto &c = p->config();
      std::cout << c.name << (c.enabled ? "" : " (off)") << "  [" << c.kind << "] " << c.title << "\n"
                << "    " << join(c.caps, " ") << "; " << join(c.assets, " ") << "; one request every "
                << c.polite.min_interval_ms << " ms, " << c.polite.retries << " retries"
                << (c.key.empty() ? "" : "; key: ott keys record " + c.key) << "\n";
    }
    std::cout << "settings: " << src.dir() << "/<name>.json; order: " << src.dir() << "/order.json\n";
    return 0;
  }
  if(what == "show") {
    if(a.pos.size() != 2) return fail("sources show NAME");
    data::Provider *p = src.find(a.pos[1]);
    if(!p) return fail("no source " + a.pos[1]);
    std::cout << data::config_json(p->config());
    return 0;
  }
  if(what == "order") {
    if(a.has("set") || a.has("reset")) {
      if(a.pos.size() != 2) return fail("sources order CAPABILITY --set NAME,NAME,... | --reset");
      std::string why = write_guard(src.dir());
      if(!why.empty()) return fail(why);
      if(!src.set_order(a.pos[1], a.has("reset") ? std::vector<std::string>() : split_list(a.get("set")), err))
        return fail(err);
    }
    std::vector<std::string> caps = a.pos.size() > 1 ? std::vector<std::string>{a.pos[1]} : src.capabilities();
    for(const auto &cap : caps) {
      std::vector<std::string> names;
      for(data::Provider *p : src.order(cap)) names.push_back(p->config().name + (p->config().enabled ? "" : " (off)"));
      if(names.empty()) return fail("no source has " + cap + " (" + join(src.capabilities(), ", ") + ")");
      std::cout << cap << ": " << join(names, ", ") << (src.order_overridden(cap) ? "  (order.json)" : "") << "\n";
    }
    return 0;
  }
  if(what == "test") {
    src.set_keys(key_reader(a));
    // one small read-only request to each source named (default: every source that is on)
    data::TlsTransport net;
    data::Http http(net);
    int bad = 0;
    std::vector<std::string> names(a.pos.begin() + 1, a.pos.end());
    if(names.empty())
      for(const auto &p : src.all())
        if(p->config().enabled) names.push_back(p->config().name);
    for(const auto &n : names) {
      data::Provider *p = src.find(n);
      if(!p) {
        std::cout << n << "  FAIL no such source\n";
        bad++;
        continue;
      }
      std::string said;
      data::Status st = p->test(http, said);
      std::cout << n << "  " << (st.ok ? "ok    " + said : "FAIL  " + st.error) << "\n";
      if(!st.ok) bad++;
    }
    return bad ? 1 : 0;
  }
  return fail("sources list|show NAME|order [CAPABILITY] [--set NAME,... | --reset]|test [NAME...]");
}

int cmd_fetch(const Args &a) {
  const std::string what = a.pos.empty() ? "" : a.pos[0];
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::FetchNote note;
  if(what == "bars") {
    if(a.pos.size() != 2) return fail("fetch bars SYMBOL [--interval 1d] [--days N | --from DATE [--to DATE]]");
    data::BarRequest r;
    r.symbol = a.pos[1];
    r.interval = a.get("interval", "1d");
    const std::int64_t sec = data::interval_seconds(r.interval);
    if(!sec) return fail("--interval: 1m 5m 15m 1h 6h 1d");
    const std::int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    r.to = now;
    if(a.has("to") && !data::parse_date(a.get("to"), r.to)) return fail("--to: YYYY-MM-DD");
    if(a.has("from")) {
      if(!data::parse_date(a.get("from"), r.from)) return fail("--from: YYYY-MM-DD");
    } else {
      int days = std::atoi(a.get("days", sec >= 86400 ? "30" : "2").c_str());
      if(days <= 0) return fail("--days: a number of days");
      r.from = (sec >= 86400 ? (now / 86400) * 86400 : now) - static_cast<std::int64_t>(days) * 86400;
    }
    data::BarCache cache;
    std::string cache_dir = platform::path_join(platform::path_join(resolve_data_dir(a.get("data-dir")), "cache"), "bars");
    if(!a.has("no-cache")) {
      std::string why = write_guard(cache_dir);
      if(!why.empty()) return fail(why);
      if(!cache.open(cache_dir, true, &err)) return fail(err);
    }
    data::Router rt(src, http, a.has("no-cache") ? nullptr : &cache);
    std::vector<data::Bar> bars;
    data::Status st = rt.bars(r, bars, note, a.get("source"), a.has("refresh"));
    if(!st.ok) return fail(st.error);
    if(a.has("json")) {
      nlohmann::ordered_json out = {{"schema", "ott_bars/1"}, {"symbol", r.symbol}, {"interval", r.interval},
                                    {"source", note.source}, {"bars", nlohmann::ordered_json::array()}};
      for(const auto &b : bars) out["bars"].push_back({b.t, b.o, b.h, b.l, b.c, b.v});   // [time (s UTC), o, h, l, c, v]
      std::cout << out.dump() << "\n";
      return 0;
    }
    bool csv = a.get("format") == "csv";
    std::cout << (csv ? "time,open,high,low,close,volume\n" : "");
    char line[256];
    for(const auto &b : bars) {
      std::string t = data::iso_utc(b.t);
      if(sec >= 86400) t = t.substr(0, 10);
      std::snprintf(line, sizeof(line), csv ? "%s,%.10g,%.10g,%.10g,%.10g,%.10g\n" : "%-20s %12.6g %12.6g %12.6g %12.6g %14.10g\n",
                    t.c_str(), b.o, b.h, b.l, b.c, b.v);
      std::cout << line;
    }
    std::cerr << r.symbol << " " << r.interval << ": " << bars.size() << " bars from " << note.source << " (" << note.fetched
              << " fetched)" << (note.tried.empty() ? "" : "; tried: " + join(note.tried, "; ")) << "\n";
    return 0;
  }
  if(what == "products" || what == "book" || what == "fear-greed") {
    // Coinbase's market snapshot and order book through OCA's own client (ott_scans/cip_market.h)
    data::Router rt(src, http);
    const std::int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    scans::LiveCipSource live(rt, {a.has("quote") ? a.get("quote") : std::string("USD")}, now);
    std::vector<oca::py::Row> rows;
    try {
      if(what == "products") rows = live.products();
      else if(what == "book") {
        if(a.pos.size() != 2) return fail("fetch book PAIR (BTC-USD)");
        std::string pid = a.pos[1], e;
        std::transform(pid.begin(), pid.end(), pid.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        oca::py::Row b;
        if(!live.book(pid, b, e)) return fail(pid + " book: " + e);
        rows.push_back(b);
      } else {
        oca::py::Row f;
        if(!live.fear_greed(f)) return fail("fear & greed: no answer");
        rows.push_back(f);
      }
    } catch(const std::exception &e) {
      return fail(what + ": " + e.what());
    }
    if(rows.empty()) return fail(what + ": no rows");
    std::vector<std::string> cols;
    for(const auto &kv : rows[0].kv) cols.push_back(kv.first);
    std::cout << join(cols, "\t") << "\n";
    for(const auto &r : rows) {
      std::vector<std::string> f;
      for(const auto &c : cols) {
        const oca::py::Value *v = r.get(c);
        f.push_back(!v ? "" : v->kind == oca::py::Value::STR ? v->s : v->dump());
      }
      std::cout << join(f, "\t") << "\n";
    }
    std::cerr << what << ": " << rows.size() << " rows\n";
    return 0;
  }
  static const std::map<std::string, std::string> caps = {
      {"symbols", "symbols"}, {"filings", "filings"}, {"short-volume", "short_volume"}, {"short_volume", "short_volume"},
      {"rates", "rates"}, {"series", "series"}, {"earnings", "earnings"}, {"news", "news"},
      {"facts", "company_facts"}, {"short-interest", "short_interest"}, {"chain", "option_chain"},
      {"coins", "crypto_markets"}, {"bls", "bls_series"}, {"bea", "bea_table"}, {"census", "census_series"},
      {"fomc", "fomc_calendar"}, {"bea-calendar", "bea_calendar"}, {"census-calendar", "census_calendar"},
      {"rss", "rss"}, {"halts", "halts"}};
  auto it = caps.find(what);
  if(it == caps.end())
    return fail("fetch bars SYMBOL | symbols | filings SYMBOL | facts SYMBOL [--concept C] | short-volume [--date D] "
                "[--symbol S] | short-interest SYMBOL | short-interest --date D | rates [--year Y] | series ID | "
                "bls ID | bea TABLE [--frequency Q] [--year LAST5] | census DATASET [--category C] [--data-type T] | "
                "earnings [--from D --to D] | news SYMBOL | chain SYMBOL [--expiry D] | coins [--top N] | fomc | "
                "bea-calendar | census-calendar | rss --feed NAME | rss --url URL | halts | products [--quote USD] | "
                "book PAIR | fear-greed [--source NAME]");
  std::map<std::string, std::string> args;
  if(a.pos.size() > 1) args["symbol"] = a.pos[1];
  for(const char *k : {"date", "symbol", "year", "limit", "from", "to", "concept", "expiry", "top", "vs", "frequency",
                       "category", "adjusted", "feed", "url"})
    if(a.has(k)) args[k] = a.get(k);
  if(a.has("data-type")) args["data_type"] = a.get("data-type");
  const std::string &cp = it->second;
  if((cp == "filings" || cp == "company_facts" || cp == "option_chain") && !args.count("symbol"))
    return fail("fetch " + what + " SYMBOL");
  if(cp == "news" && !args.count("symbol")) return fail("fetch news SYMBOL [--source yahoo_news|finnhub|tiingo|massive|alphavantage]");
  if((cp == "series" || cp == "bls_series") && !args.count("symbol"))
    return fail("fetch " + what + " ID (series: DGS10, CPIAUCSL; bls: CUUR0000SA0, LNS14000000) [--limit N]");
  if(cp == "bea_table" && !args.count("symbol")) return fail("fetch bea TABLE (T10101, ...) [--frequency Q|A|M] [--year LAST5]");
  if(cp == "census_series" && !args.count("symbol")) return fail("fetch census DATASET (eits/marts, ...) [--category 44X72] [--data-type SM] [--adjusted yes]");
  if(cp == "short_interest" && !args.count("symbol") && !args.count("date")) return fail("fetch short-interest SYMBOL | --date SETTLEMENT_DATE");
  if(cp == "rss" && !args.count("feed") && !args.count("url")) return fail("fetch rss --feed nasdaq_halts|sec_press|fed_press|prnewswire | --url URL [--symbol S]");
  data::Table t;
  data::Router rt(src, http);
  data::Status st = rt.table(it->second, args, t, note, a.get("source"));
  if(!st.ok) return fail(st.error);
  if(a.has("json")) {
    nlohmann::ordered_json out = {{"schema", "ott_table/1"}, {"table", it->second}, {"source", note.source},
                                  {"columns", t.columns}, {"rows", t.rows}};
    std::cout << out.dump() << "\n";
    return 0;
  }
  std::cout << join(t.columns, "\t") << "\n";
  for(const auto &row : t.rows) std::cout << join(row, "\t") << "\n";
  std::cerr << it->second << ": " << t.rows.size() << " rows from " << note.source
            << (note.tried.empty() ? "" : "; tried: " + join(note.tried, "; ")) << "\n";
  return 0;
}

// jobs: the standalone data jobs (ott_data/jobs.h) ---------------------------------------------------------------

int cmd_jobs(const Args &a) {
  const std::string what = a.pos.empty() ? "list" : a.pos[0];
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  data::TlsTransport net;
  data::Http http(net);
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  if(what == "list") {
    data::Jobs jobs(root, src, http, nullptr);
    if(!jobs.load(err)) return fail(err);
    std::cout << (data::standalone() ? "standalone (OTT_STANDALONE=1): the jobs run here\n"
                                     : "shared node: the jobs do not run (OSA / OCA / OOA's data is read instead; "
                                       "OTT_STANDALONE=1 runs them)\n");
    for(const auto &j : jobs.list()) {
      const data::JobState &st = jobs.state(j.name);
      char win[64];
      std::snprintf(win, sizeof(win), "%02d:%02d-%02d:%02d ET%s", j.start_min / 60, j.start_min % 60, j.end_min / 60,
                    j.end_min % 60, j.weekdays ? " weekdays" : "");
      std::cout << j.name << (j.enabled ? "" : " (off)") << "  " << j.what << "\n    "
                << (j.every_minutes >= 1440 ? std::string("once a day") : "every " + std::to_string(j.every_minutes) + " min")
                << ", " << win << "; last run "
                << (st.last_run ? ooa::eastern_iso(st.last_run * ooa::kNsPerSecond) + " ET " + (st.ok ? "ok" : "FAILED") +
                                      ": " + st.note
                                : std::string("never"))
                << (jobs.due(j, now) ? "; due now" : "") << "\n";
    }
    return 0;
  }
  if(what != "run" && what != "due") return fail("jobs list | run NAME... | run all | due");
  if(!data::standalone())
    return fail("this is a shared node: OTT reads OSA / OCA / OOA's data and runs no feeds of its own "
                "(set OTT_STANDALONE=1 on a node without them)");
  std::string why = write_guard(root);
  if(!why.empty()) return fail(why);
  std::string jobs_dir = platform::path_join(root, "jobs");
  if(!platform::make_private_dir(jobs_dir, &err)) return fail(err);
  platform::FileLock lock;
  if(!lock.acquire(platform::path_join(jobs_dir, "jobs.lock"), false, &err))
    return fail("another ott jobs is running (" + jobs_dir + "/jobs.lock)" + (err.empty() ? "" : ": " + err));
  src.set_keys(key_reader(a));
  data::BarCache cache;
  if(!cache.open(platform::path_join(platform::path_join(root, "cache"), "bars"), true, &err)) return fail(err);
  data::Jobs jobs(root, src, http, &cache);
  if(!jobs.load(err)) return fail(err);
  std::vector<std::string> names;
  if(what == "due") {
    for(const auto &j : jobs.list())
      if(jobs.due(j, now)) names.push_back(j.name);
    if(names.empty()) std::cout << "nothing due\n";
  } else if(a.pos.size() == 2 && a.pos[1] == "all") {
    for(const auto &j : jobs.list())
      if(j.enabled) names.push_back(j.name);
  } else {
    names.assign(a.pos.begin() + 1, a.pos.end());
    if(names.empty()) return fail("jobs run NAME... | run all");
  }
  int bad = 0;
  for(const auto &n : names) {
    data::JobState st = jobs.run(n, now);
    std::cout << n << "  " << (st.ok ? "ok    " : "FAIL  ") << st.note << "\n";
    if(!st.ok) bad++;
  }
  return bad ? 1 : 0;
}

// technicals: OCA's CIP indicators on bars from the data sources (ott_scans/technicals.h) ------------------------

int cmd_technicals(const Args &a) {
  if(a.pos.size() != 1) return fail("technicals SYMBOL [--interval 1h] [--days N] [--bars 5] [--source NAME]");
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarRequest r;
  r.symbol = a.pos[0];
  std::transform(r.symbol.begin(), r.symbol.end(), r.symbol.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  r.interval = a.get("interval", "1h");
  const std::int64_t sec = data::interval_seconds(r.interval);
  if(!sec) return fail("--interval: 1m 5m 15m 1h 6h 1d");
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  // enough bars for SMA 200 by default: 300 bars of the interval (calendar days for stocks' gaps)
  int days = std::atoi(a.get("days", sec >= 86400 ? "450" : sec >= 3600 ? "60" : "5").c_str());
  if(days <= 0) return fail("--days: a number of days");
  r.to = now;
  r.from = (sec >= 86400 ? (now / 86400) * 86400 : now) - static_cast<std::int64_t>(days) * 86400;
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  if(!a.has("no-cache")) {
    std::string why = write_guard(cache_dir);
    if(!why.empty()) return fail(why);
    if(!cache.open(cache_dir, true, &err)) return fail(err);
  }
  data::Router rt(src, http, a.has("no-cache") ? nullptr : &cache);
  std::vector<data::Bar> bars;
  data::FetchNote note;
  data::Status st = rt.bars(r, bars, note, a.get("source"));
  if(!st.ok) return fail(st.error);
  if(bars.empty()) return fail("no bars for " + r.symbol);
  oca::cip::Frame f = scans::technicals(bars, sec < 86400);
  int show = std::max(1, std::atoi(a.get("bars", "5").c_str()));
  auto v = [](double x, int prec) {
    if(x != x) return std::string("-");
    char b[32];
    std::snprintf(b, sizeof(b), "%.*f", prec, x);
    return std::string(b);
  };
  std::cout << r.symbol << " " << r.interval << ": " << bars.size() << " bars from " << note.source
            << " (OCA CIP indicators; VWAP " << (sec < 86400 ? "by Eastern day" : "rolling 20 bars") << ")\n";
  std::printf("%-20s %10s %10s %10s %10s %10s %10s %10s %3s %9s %9s %6s %6s %6s %6s %9s\n", "bar (ET)", "close", "sma50",
              "sma200", "ema9", "ema20", "vwap", "psar", "sar", "macd", "signal", "rsi14", "adx14", "+di", "-di", "atr14");
  std::cout.flush();
  for(std::size_t i = f.size() > static_cast<std::size_t>(show) ? f.size() - show : 0; i < f.size(); i++) {
    std::string t = ooa::eastern_iso(f.time[i] * ooa::kNsPerSecond);
    if(sec >= 86400) t = data::iso_utc(f.time[i]).substr(0, 10);
    std::printf("%-20s %10s %10s %10s %10s %10s %10s %10s %3s %9s %9s %6s %6s %6s %6s %9s\n", t.c_str(), v(f.close[i], 2).c_str(),
                v(f.sma50[i], 2).c_str(), v(f.sma200[i], 2).c_str(), v(f.ema9[i], 2).c_str(), v(f.ema20[i], 2).c_str(),
                v(f.vwap[i], 2).c_str(), v(f.psar[i], 2).c_str(), f.sar_trend[i] > 0 ? "up" : "dn", v(f.macd[i], 3).c_str(),
                v(f.macd_signal[i], 3).c_str(), v(f.rsi14[i], 1).c_str(), v(f.adx14[i], 1).c_str(), v(f.plus_di[i], 1).c_str(),
                v(f.minus_di[i], 1).c_str(), v(f.atr14[i], 3).c_str());
  }
  std::fflush(stdout);
  return 0;
}

// cip: OCA's coins in play for one pair (ott_scans/cip_signals.h) ------------------------------------------------

int cmd_cip(const Args &a) {
  if(a.pos.size() != 1) return fail("cip PAIR (BTC-USD, SOL-USD, ...) [--source NAME] [--json]");
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  oca::cip::Settings st;
  data::BarRequest r;
  r.symbol = a.pos[0];
  std::transform(r.symbol.begin(), r.symbol.end(), r.symbol.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  r.interval = "1h";
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  r.to = now;
  r.from = now - static_cast<std::int64_t>(st.hourly_days) * 86400;   // CIP's 30 days of hourly bars
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  std::vector<data::Bar> bars;
  data::FetchNote note;
  data::Status fs_ = rt.bars(r, bars, note, a.get("source"));
  if(!fs_.ok) return fail(fs_.error);
  if(static_cast<int>(bars.size()) < st.min_bars)
    return fail("only " + std::to_string(bars.size()) + " hourly bars, CIP needs at least " + std::to_string(st.min_bars));
  oca::cip::Frame h;
  for(const auto &b : bars) {
    h.time.push_back(b.t);
    h.open.push_back(b.o);
    h.high.push_back(b.h);
    h.low.push_back(b.l);
    h.close.push_back(b.c);
    h.volume.push_back(b.v);
  }
  scans::CipCoin c = scans::cip_signals(r.symbol, h, oca::py::Row(), st, now);
  if(a.has("json")) {
    std::cout << py_to_json(c.row.dumps()) << "\n";
    return 0;
  }
  std::cout << r.symbol << ": " << bars.size() << " hourly bars from " << note.source
            << " (OCA coins in play: activity up to 60, setup up to 40)\n";
  for(const auto &kv : c.row.kv) {
    if(kv.first == "Peak_Status") continue;
    std::string v = kv.second.kind == oca::py::Value::STR ? kv.second.s : kv.second.dump();
    std::printf("  %-24s %s\n", kv.first.c_str(), v.c_str());
  }
  std::cout << "  peak hours: " << c.status.state << " (" << c.status.window.start << " to " << c.status.window.end << " ET)\n";
  std::fflush(stdout);
  return 0;
}

// scan cip: OCA's whole coins in play run (ott_scans/cip_run.h) -------------------------------------------------

std::string cell(const oca::py::Row &r, const char *k) {
  const oca::py::Value *v = r.get(k);
  if(!v || v->kind == oca::py::Value::NUL) return "";
  if(v->kind == oca::py::Value::STR) return v->s;
  if(v->kind == oca::py::Value::FLOAT) {
    if(std::isnan(v->f)) return "";
    char b[32];
    std::snprintf(b, sizeof(b), "%.6g", v->f);
    return b;
  }
  return v->dump();
}

std::string pct(const oca::py::Row &r, const char *k) {
  double x = r.f(k);
  if(std::isnan(x)) return "";
  char b[32];
  std::snprintf(b, sizeof(b), "%+.1f%%", x * 100);
  return b;
}

// scan sip: OSA's stocks in play run (ott_scans/sip_run.h) on a run inputs folder --------------------------------

std::string jcell(const siprun::Row &r, const char *k) {
  auto it = r.find(k);
  if(it == r.end() || it->is_null()) return "";
  if(it->is_string()) return it->get<std::string>();
  if(it->is_boolean()) return it->get<bool>() ? "True" : "False";
  if(it->is_number()) {
    double x = it->get<double>();
    if(std::isnan(x)) return "";
    char b[32];
    std::snprintf(b, sizeof(b), "%.6g", x);
    return b;
  }
  return it->dump();
}

void sip_list(const char *title, const std::vector<siprun::Row> &rows) {
  std::cout << title << " (" << rows.size() << "):\n";
  if(rows.empty()) {
    std::cout << "  none\n";
    return;
  }
  std::printf("  %-3s %-7s %5s %-8s %-9s %-11s %9s %9s %9s %9s %9s  %s\n", "#", "ticker", "score", "dir", "risk", "entry",
              "buy", "add", "stop", "target 1", "target 2", "window");
  int i = 0;
  for(const auto &r : rows) {
    std::string rank = jcell(r, "DT_Rank");
    if(rank.empty()) rank = std::to_string(i + 1);
    i++;
    std::printf("  %-3s %-7s %5s %-8s %-9s %-11s %9s %9s %9s %9s %9s  %s\n", rank.c_str(), jcell(r, "Ticker").c_str(),
                jcell(r, "Day_Trade_Score").c_str(), jcell(r, "Direction").c_str(), jcell(r, "Collapse_Risk").c_str(),
                jcell(r, "Entry_Style").c_str(), jcell(r, "Buy_Start").c_str(), jcell(r, "Add_Price").c_str(),
                jcell(r, "Stop_Exit").c_str(), jcell(r, "Sell_Target_1").c_str(), jcell(r, "Sell_Target_2").c_str(),
                jcell(r, "Entry_Window").c_str());
  }
}

// The manager's events (--events FILE; ott_manager/alert_router.h) -------------------------------------------

std::int64_t wall_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int put_events(const Args &a, const std::vector<mgr::Event> &ev, const std::string &what) {
  if(a.has("events")) {
    std::string err;
    if(!ev.empty() && !mgr::write_events(a.get("events"), ev, &err)) return fail(err);
    std::cout << what << ": " << ev.size() << " event(s)\n";
    return 0;
  }
  if(ev.empty()) std::cout << what << ": nothing to report\n";
  for(const auto &e : ev)
    std::cout << "[" << e.priority << "] " << e.title << (e.text.empty() ? "" : " -- " + e.text)
              << (e.link.empty() ? "" : "  [" + e.link + "]") << "\n";
  return 0;
}

// The scans' hits as events (--events): one alert a symbol a day each
std::vector<mgr::Event> sip_hit_events(const scans::SipRunResult &r) {
  std::vector<mgr::Event> v;
  for(const auto &x : r.daytrade) {
    mgr::Event e;
    e.kind = "scan_hit";
    e.symbol = jcell(x, "Ticker");
    e.key = "sip:" + e.symbol + ":day:" + r.session_day;
    e.title = e.symbol + " day trade " + jcell(x, "Direction") + " (SIP " + jcell(x, "Day_Trade_Score") + ")";
    e.text = "buy " + jcell(x, "Buy_Start") + ", add " + jcell(x, "Add_Price") + ", stop " + jcell(x, "Stop_Exit") + ", targets " +
             jcell(x, "Sell_Target_1") + " / " + jcell(x, "Sell_Target_2") + "; " + jcell(x, "Entry_Window") + "; risk " +
             jcell(x, "Collapse_Risk");
    e.link = "ott plan " + e.symbol;
    e.cooldown_min = 24 * 60;
    v.push_back(e);
  }
  for(const auto &x : r.shorts) {
    mgr::Event e;
    e.kind = "scan_hit";
    e.symbol = jcell(x, "Ticker");
    e.key = "sip:" + e.symbol + ":short:" + r.session_day;
    e.title = e.symbol + " short day trade (SIP short " + jcell(x, "Short_Score") + ")";
    e.text = "short " + jcell(x, "Short_Entry") + ", add " + jcell(x, "Short_Add") + ", stop " + jcell(x, "Stop_Cover") +
             ", cover " + jcell(x, "Cover_Target_1") + " / " + jcell(x, "Cover_Target_2") + "; squeeze risk " +
             jcell(x, "Squeeze_Risk") + (jcell(x, "Short_Warnings").empty() ? "" : "; " + jcell(x, "Short_Warnings"));
    e.link = "ott plan " + e.symbol;
    e.cooldown_min = 24 * 60;
    v.push_back(e);
  }
  return v;
}

// --json answers: printed, or kept in the sink when one command calls another (plan: sip + swing)
nlohmann::ordered_json *g_json_sink = nullptr;
int emit_json(nlohmann::ordered_json j) {
  if(g_json_sink) *g_json_sink = std::move(j);
  else std::cout << j.dump(1) << "\n";
  return 0;
}

int cmd_scan_sip(const Args &a) {
  std::ostream &info = a.has("json") ? std::cerr : std::cout;   // --json: stdout is the JSON alone
  if(a.has("help"))
    return fail("scan sip [TICKER ...] [--candidates N] [--gainers N] [--source NAME] [--save] [--top N]  |  "
                "scan sip --inputs DIR [--save] [--top N]  (OSA's stocks in play run: on OSA's free Nasdaq screen, on "
                "the named stocks, or on a run inputs folder; docs/scans.md)");
  std::string dir = a.get("inputs");
  const std::string root = resolve_data_dir(a.get("data-dir"));
  if(dir.empty()) {
    // gather the inputs folder from OTT's bar sources (sip_inputs.h)
    data::Sources src(sources_dir(a));
    std::string err;
    if(!src.load(err)) return fail(err);
    src.set_keys(key_reader(a));
    data::TlsTransport net;
    data::Http http(net);
    data::BarCache cache;
    std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
    std::string why = write_guard(cache_dir);
    if(!why.empty()) return fail(why);
    if(!cache.open(cache_dir, true, &err)) return fail(err);
    data::Router rt(src, http, &cache);
    const std::string only = a.get("source");
    scans::SipBarsFn bars = [&](const std::string &sym, const std::string &iv, std::int64_t from, std::int64_t to,
                                std::vector<data::Bar> &out, std::string &used, std::string &w) {
      data::BarRequest q;
      q.symbol = sym;
      q.interval = iv;
      q.from = from;
      q.to = to;
      data::FetchNote n;
      data::Status st = rt.bars(q, out, n, only);
      used = n.source;
      for(const auto &t : n.tried) w += (w.empty() ? "" : "; ") + t;
      if(!st.ok && w.empty()) w = st.error;
      return st.ok;
    };
    std::vector<std::string> tickers;
    for(std::size_t i = 1; i < a.pos.size(); i++) {
      std::string t = a.pos[i];
      std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
      tickers.push_back(t);
    }
    nlohmann::ordered_json settings = scans::sip_default_settings();
    if(a.has("candidates")) settings["candidates"] = std::max(1, std::atoi(a.get("candidates").c_str()));
    std::map<std::string, nlohmann::ordered_json> extra;
    if(tickers.empty()) {
      // OSA's free screen: the Nasdaq screener, OSA's pre-screen, the best candidates and the biggest gainers
      data::Table screen;
      data::FetchNote sn;
      data::Status st = rt.table("stock_screener", {}, screen, sn);
      if(!st.ok) return fail("sip: the Nasdaq screen: " + st.error);
      const int gainers = a.has("gainers") ? std::max(0, std::atoi(a.get("gainers").c_str())) : 20;
      tickers = scans::sip_screen_pick(screen, settings, extra, gainers);
      info << "screen: " << screen.rows.size() << " stocks from " << sn.source << "; " << tickers.size()
                << " picked by OSA's pre-screen (best " << settings["candidates"].get<int>() << " + up to " << gainers
                << " gainers); reading their bars...\n";
      if(tickers.empty()) return fail("sip: no stock passed OSA's pre-screen");
    }
    const std::int64_t now =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    scans::SipGatherResult g = scans::sip_gather(tickers, now, settings, bars, extra.empty() ? nullptr : &extra);
    for(const auto &f : g.failed) std::cerr << "sip: " << f.first << ": " << f.second << "\n";
    if(!g.ok) return fail("sip: " + g.error);
    nlohmann::json meta = nlohmann::json::parse(g.files["meta.json"]);
    dir = platform::path_join(platform::path_join(platform::path_join(platform::path_join(root, "scans"), "sip"), "inputs"),
                              meta["stamp"].get<std::string>());
    why = write_guard(dir);
    if(!why.empty()) return fail(why);
    if(!scans::sip_write_inputs(g, dir, why)) return fail(why);
    info << "inputs: " << g.screened.size() << " of " << tickers.size() << " stocks pass OSA's pre-screen; "
              << "the run inputs folder " << dir << "\n";
  }
  scans::SipRunResult r = scans::sip_run(dir);
  if(!r.ok) return fail("sip: " + r.error);
  if(a.has("json") || a.has("record")) {   // OSA's rows as they are (the same keys as its rows.jsonl and CSV reports)
    nlohmann::ordered_json out = {{"schema", "ott_scan_sip/1"}, {"session_day", r.session_day}, {"label", r.label},
                                  {"phase", r.phase}, {"inputs", dir}, {"selected", r.selection.symbols.size()},
                                  {"daytrade", r.daytrade}, {"session", r.session}, {"shorts", r.shorts},
                                  {"scored", r.scored}, {"failed", r.failed}, {"log", r.log}};
    std::stable_sort(out["scored"].begin(), out["scored"].end(), [](const nlohmann::ordered_json &x, const nlohmann::ordered_json &y) {
      return x.value("SIP_Score", 0.0) > y.value("SIP_Score", 0.0);
    });
    if(a.has("record"))   // keep the picks for the scoreboard (docs/review.md)
      if(int rc = cli::record_scan(out, root, a.has("json"))) return rc;
    if(a.has("json")) return emit_json(std::move(out));
  }
  std::cout << "Stocks in play, session " << r.session_day << " (" << r.label << ", phase " << r.phase << "): "
            << r.selection.symbols.size() << " selected, " << r.scored.size() << " scored, " << r.failed.size()
            << " failed\n\n";
  sip_list("Day trades (OSA's day list)", r.daytrade);
  if(r.phase != "regular") {   // in regular hours the session list is the day list
    std::cout << "\n";
    sip_list("This session's list", r.session);
  }
  std::cout << "\nShort day trades (" << r.shorts.size() << "; sell short at the entry, cover at the targets):\n";
  if(r.shorts.empty()) std::cout << "  none\n";
  else
    std::printf("  %-3s %-7s %5s %-8s %-9s %9s %9s %9s %9s %9s  %s\n", "#", "ticker", "score", "dir", "squeeze", "short",
                "add", "stop", "cover 1", "cover 2", "warnings");
  for(const auto &x : r.shorts)
    std::printf("  %-3s %-7s %5s %-8s %-9s %9s %9s %9s %9s %9s  %s\n", jcell(x, "ST_Rank").c_str(), jcell(x, "Ticker").c_str(),
                jcell(x, "Short_Score").c_str(), jcell(x, "Direction").c_str(), jcell(x, "Squeeze_Risk").c_str(),
                jcell(x, "Short_Entry").c_str(), jcell(x, "Short_Add").c_str(), jcell(x, "Stop_Cover").c_str(),
                jcell(x, "Cover_Target_1").c_str(), jcell(x, "Cover_Target_2").c_str(), jcell(x, "Short_Warnings").c_str());
  std::vector<siprun::Row> best = r.scored;
  std::stable_sort(best.begin(), best.end(), [](const siprun::Row &x, const siprun::Row &y) {
    double a1 = x.value("SIP_Score", 0.0), b1 = y.value("SIP_Score", 0.0);
    return a1 > b1;
  });
  const int top = a.has("top") ? std::max(1, std::atoi(a.get("top").c_str())) : 15;
  std::cout << "\nScored, best first (OSA's SIP score; the entry, stop and target 1 of its plan):\n";
  std::printf("  %-7s %5s %-12s %-8s %-5s %9s %8s %6s %9s %9s %9s  %s\n", "ticker", "score", "action", "dir", "side",
              "close", "change", "rvol", "entry", "stop", "target 1", "reasons");
  int n = 0;
  for(const auto &x : best) {
    if(n++ >= top) break;
    std::string ch = jcell(x, "Change");
    if(!ch.empty()) {
      char b[32];
      std::snprintf(b, sizeof(b), "%+.1f%%", x["Change"].get<double>() * 100);
      ch = b;
    }
    std::printf("  %-7s %5s %-12s %-8s %-5s %9s %8s %6s %9s %9s %9s  %s\n", jcell(x, "Ticker").c_str(),
                jcell(x, "SIP_Score").c_str(), jcell(x, "Action").c_str(), jcell(x, "Direction").c_str(),
                jcell(x, "Side").c_str(), jcell(x, "Close").c_str(), ch.c_str(), jcell(x, "RVOL").c_str(),
                jcell(x, "Entry").c_str(), jcell(x, "Stop").c_str(), jcell(x, "Target_1").c_str(),
                jcell(x, "Reasons").c_str());
  }
  for(auto it = r.failed.begin(); it != r.failed.end(); ++it)
    std::cout << "failed: " << it.key() << ": " << (it->is_string() ? it->get<std::string>() : it->dump()) << "\n";
  for(const auto &m : r.log) std::cout << m << "\n";
  if(a.has("save")) {
    std::string stamp = r.session_day + "_" + r.phase;
    std::string out = platform::path_join(platform::path_join(platform::path_join(root, "scans"), "sip"), stamp);
    std::string why = write_guard(out);
    if(!why.empty()) return fail(why);
    for(const auto &kv : r.files) {
      std::filesystem::path p = std::filesystem::u8path(out) / std::filesystem::u8path(kv.first);
      std::error_code ec;
      std::filesystem::create_directories(p.parent_path(), ec);
      std::ofstream f(p, std::ios::binary);
      f << kv.second;
      if(!f) return fail("cannot write " + p.u8string());
    }
    std::cout << "\nsaved " << r.files.size() << " files (OSA's stage and report files) to " << out << "\n";
  }
  if(a.has("events"))
    if(int rc = put_events(a, sip_hit_events(r), "scan sip")) return rc;
  std::cout << "Not financial advice: OSA's method on the inputs given; you decide and place every trade.\n";
  return 0;
}

// scan swing: OSA's TAM swing trade model (ott_scans/tam_run.h) on OTT's daily bars ----------------------------------

std::string hx(const hold::J &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return "";
  const auto &v = j[k];
  if(v.is_string()) return v.get<std::string>();
  if(v.is_number()) {
    char b[32];
    std::snprintf(b, sizeof(b), "%.2f", v.get<double>());
    return b;
  }
  return v.dump();
}

// OSA's TAM / FAM class cone of each plan (hold_cone.h): the model fitted on this scan's own daily bars (the pool's,
// SPY left out), then each plan's cone from its last close; ticker -> the cone (an object), for the plan lines
std::map<std::string, hold::J> hold_cones(const std::string &cls, const std::map<std::string, hold::DailyBars> &daily,
                                          const std::vector<scans::TamPick> &picks, std::int64_t now, int *stocks) {
  namespace hc = scans::holdcone;
  std::map<std::string, std::vector<hc::DayBar>> bars;
  for(const auto &kv : daily) {
    if(kv.first == "SPY") continue;
    auto &v = bars[kv.first];
    const auto &b = kv.second;
    for(std::size_t i = 0; i < b.c.size(); i++) v.push_back({hold::day_iso(b.day[i]), b.o[i], b.h[i], b.l[i], b.c[i], b.v[i]});
  }
  hold::J model = hc::fit(bars, cls, hold::day_iso(hold::et_day((hold::Ts)now * hold::US)));
  if(stocks) *stocks = model["stocks"].get<int>();
  auto f = [](double x) {
    char b[48];
    std::snprintf(b, sizeof b, "%.17g", x);
    return std::string(b);
  };
  std::vector<hc::PlanRow> rows;
  for(const auto &p : picks) {
    if(!p.plan.is_object()) continue;
    hc::PlanRow r = {{"Ticker", p.ticker}, {"Status", hx(p.plan, "status")}};
    if(p.row.contains("Price") && p.row["Price"].is_number()) r["Price"] = f(p.row["Price"].get<double>());
    for(const auto &k : std::vector<std::pair<const char *, const char *>>{{"entry_low", "Entry_Low"}, {"entry_high", "Entry_High"}, {"stop", "Stop"}})
      if(p.plan.contains(k.first) && p.plan[k.first].is_number()) r[k.second] = f(p.plan[k.first].get<double>());
    int i = 0;
    for(const auto &t : p.plan["targets"]) {
      if(++i > 3) break;
      const std::string key = "Sell_" + std::to_string(i);
      if(t["price"].is_number()) r[key] = f(t["price"].get<double>());
      if(!t["hit"].is_null()) r[key + "_Hit"] = "1";
    }
    rows.push_back(r);
  }
  std::map<std::string, hold::J> out;
  for(const auto &c : hc::evaluate(bars, cls, model, rows)) out[c["ticker"].get<std::string>()] = c;
  return out;
}

// One line of a plan's cone: the 80% range at each horizon (trading days) and the odds of Sell 1 before the stop
std::string hold_cone_line(const hold::J &c) {
  std::string s = "cone (80% of outcomes):";
  std::vector<std::pair<int, hold::J>> hz;
  for(auto it = c["horizons"].begin(); it != c["horizons"].end(); ++it) hz.push_back({std::atoi(it.key().c_str()), it.value()});
  std::sort(hz.begin(), hz.end(), [](const auto &x, const auto &y) { return x.first < y.first; });
  char b[96];
  bool first = true;
  for(const auto &h : hz) {
    std::snprintf(b, sizeof b, "%s %dd %.2f-%.2f", first ? "" : ",", h.first, h.second["q10"].get<double>(), h.second["q90"].get<double>());
    s += b;
    first = false;
  }
  if(hz.empty()) s += " no cell with enough samples";
  if(c["p_t1_first"].is_number()) {
    std::snprintf(b, sizeof b, "; Sell 1 before the stop %.0f%%", c["p_t1_first"].get<double>() * 100);
    s += b;
  }
  return s;
}

// TAM / FAM scan results as JSON (--json): the context, then each stock's analysis row, plan, warnings and cone
nlohmann::ordered_json hold_json(const char *schema, const scans::TamScanResult &r, const std::map<std::string, hold::J> &cones) {
  auto oj = [](const hold::J &j) { return nlohmann::ordered_json::parse(j.dump()); };
  nlohmann::ordered_json out = {{"schema", schema}, {"context", oj(r.context)}, {"picks", nlohmann::ordered_json::array()}};
  for(const auto &p : r.picks) {
    nlohmann::ordered_json w = nlohmann::ordered_json::array();
    for(const auto &x : p.warnings) w.push_back({{"code", x.code}, {"level", x.level}, {"text", x.text}});
    out["picks"].push_back({{"ticker", p.ticker}, {"row", oj(p.row)}, {"plan", oj(p.plan)}, {"warnings", w},
                            {"error", p.error}, {"cone", cones.count(p.ticker) ? oj(cones.at(p.ticker)) : nlohmann::ordered_json()}});
  }
  return out;
}

int cmd_scan_swing(const Args &a) {
  if(a.has("help"))
    return fail("scan swing [TICKER ...] [--pool N] [--source NAME] [--top N]  (OSA's TAM swing trade model: with no "
                "tickers, the Nasdaq screen's most traded stocks; docs/scans.md)");
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  const std::string only = a.get("source");
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  const hold::Ts now_us = (hold::Ts)now * hold::US;
  std::vector<std::string> tickers;
  for(std::size_t i = 1; i < a.pos.size(); i++) {
    std::string t = a.pos[i];
    std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    tickers.push_back(t);
  }
  if(tickers.empty()) {
    // TAM's pool (osa_hold TamSettings): $10 and up, $2B market cap, $20M traded today, by dollar volume
    data::Table screen;
    data::FetchNote sn;
    data::Status st = rt.table("stock_screener", {}, screen, sn);
    if(!st.ok) return fail("swing: the Nasdaq screen: " + st.error);
    const int pool = a.has("pool") ? std::max(1, std::atoi(a.get("pool").c_str())) : 60;
    std::vector<std::pair<double, std::string>> ranked;
    for(const auto &r : screen.rows) {
      if(r.size() < 6 || r[2].empty() || r[4].empty()) continue;
      double px = std::atof(r[2].c_str()), vol = std::atof(r[4].c_str()), cap = r[5].empty() ? 0 : std::atof(r[5].c_str());
      if(px < 10 || cap < 2e9 || px * vol < 20e6) continue;
      ranked.push_back({px * vol, r[0]});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
    for(std::size_t i = 0; i < ranked.size() && (int)i < pool; i++) tickers.push_back(ranked[i].second);
    (a.has("json") ? std::cerr : std::cout) << "screen: " << screen.rows.size() << " stocks; TAM's pool ($10+, $2B+ market cap, $20M+ traded): "
              << ranked.size() << ", the " << tickers.size() << " most traded analyzed\n";
  }
  std::map<std::string, hold::DailyBars> seen;   // the daily bars read (the class cone's model)
  hold::Model::DailyFn daily = [&](const std::string &sym, int history) -> std::pair<hold::DailyBars, double> {
    data::BarRequest q;
    q.symbol = sym;
    q.interval = "1d";
    q.to = now + 60;
    q.from = now - (std::int64_t)(history * 1.5 + 10) * 86400;
    std::vector<data::Bar> out;
    data::FetchNote n;
    data::Status st = rt.bars(q, out, n, only);
    if(!st.ok || out.empty()) throw hold::DataError("no daily bars" + (st.error.empty() ? std::string() : ": " + st.error));
    hold::DailyBars b;
    const std::int64_t today = hold::et_day(now_us);
    const bool open = now_us < hold::close_at(today);
    for(const auto &x : out) {
      std::int64_t day = hold::et_day((hold::Ts)(x.t + 6 * 3600) * hold::US);
      if(open && day >= today) continue;   // closed bars only (TAM's rule); today's price below
      b.day.push_back(day);
      b.o.push_back(x.o);
      b.h.push_back(x.h);
      b.l.push_back(x.l);
      b.c.push_back(x.c);
      b.v.push_back(x.v);
    }
    if(b.c.empty()) throw hold::DataError("no closed daily bars");
    seen[sym] = b;
    return {b, out.back().c};
  };
  scans::TamScanResult r = scans::tam_scan(tickers, daily, now_us, root);
  int cone_stocks = 0;
  const std::map<std::string, hold::J> cones = hold_cones("tam", seen, r.picks, now, &cone_stocks);
  if(a.has("record"))   // keep the picks for the scoreboard (docs/review.md)
    if(int rc = cli::record_scan(hold_json("ott_scan_swing/1", r, cones), root, a.has("json"))) return rc;
  if(a.has("json")) return emit_json(hold_json("ott_scan_swing/1", r, cones));
  const hold::J &spy = r.context.contains("spy") ? r.context["spy"] : hold::J();
  if(spy.is_object())
    std::printf("SPY %.2f: 50 day %.2f, 200 day %.2f, 30 days %+.1f%%, 90 days %+.1f%%\n\n", spy["close"].get<double>(),
                spy["sma50"].get<double>(), spy["sma200"].get<double>(), spy["ret30"].get<double>() * 100,
                spy["ret90"].get<double>() * 100);
  int plans = 0;
  std::cout << "Swing plans (OSA TAM: BUY or PULLBACK; days to months):\n";
  for(const auto &p : r.picks) {
    if(!p.plan.is_object()) continue;
    plans++;
    const auto &pl = p.plan;
    std::cout << "\n  " << p.ticker << "  " << hx(p.row, "Rating") << "  score " << hx(p.row, "Score") << "  price "
              << hx(p.row, "Price") << "  "
              << (hx(pl, "status") == "OPEN" ? "in the buy zone now" : hx(pl, "status") == "WAITING" ? "waiting for the buy zone" : hx(pl, "status") + ": " + hx(pl, "close_reason"))
              << "\n";
    std::cout << "    buy " << hx(pl, "entry_low") << " - " << hx(pl, "entry_high") << " by " << hx(pl, "entry_by") << "\n";
    for(const auto &ad : pl["adds"]) std::cout << "    " << ad["label"].get<std::string>() << " " << hx(ad, "price") << "\n";
    std::cout << "    stop " << hx(pl, "stop") << "  (" << hx(pl, "stop_text") << ")\n";
    for(const auto &t : pl["targets"])
      std::cout << "    " << t["label"].get<std::string>() << " " << hx(t, "price") << " (sell " << hx(t, "part")
                << " of the position) by about " << hx(t, "eta") << "\n";
    if(!hx(pl, "time_stop_text").empty()) std::cout << "    " << hx(pl, "time_stop_text") << "\n";
    if(cones.count(p.ticker)) std::cout << "    " << hold_cone_line(cones.at(p.ticker)) << "\n";
    std::cout << "    why: " << hx(p.row, "Reasons") << "\n";
    for(const auto &w : p.warnings) std::cout << "    warning " << w.level << ": " << w.text << "\n";
  }
  if(!plans) std::cout << "  none today\n";
  else if(cone_stocks) std::cout << "  (the cones: OSA's class cone model fitted on the " << cone_stocks << " stocks' daily bars of this scan)\n";
  const int top = a.has("top") ? std::max(1, std::atoi(a.get("top").c_str())) : 20;
  std::cout << "\nEvery stock, best score first:\n";
  std::printf("  %-7s %5s %-9s %10s  %s\n", "ticker", "score", "rating", "price", "no plan because / reasons");
  int n = 0;
  for(const auto &p : r.picks) {
    if(n++ >= top) break;
    if(!p.error.empty()) {
      std::printf("  %-7s %5s %-9s %10s  %s\n", p.ticker.c_str(), "", "", "", p.error.c_str());
      continue;
    }
    std::string why2 = hx(p.row, "No_Plan");
    if(why2.empty()) why2 = hx(p.row, "Reasons");
    std::printf("  %-7s %5s %-9s %10s  %s\n", p.ticker.c_str(), hx(p.row, "Score").c_str(), hx(p.row, "Rating").c_str(),
                hx(p.row, "Price").c_str(), why2.c_str());
  }
  if(a.has("events")) {
    std::vector<mgr::Event> ev;
    const std::string day = mgr::market_time(now).day();
    for(const auto &p : r.picks) {
      if(!p.plan.is_object()) continue;
      const std::string st = hx(p.plan, "status");
      if(st != "OPEN" && st != "WAITING") continue;
      mgr::Event e;
      e.kind = "scan_hit";
      e.symbol = p.ticker;
      e.key = "swing:" + p.ticker + ":" + st + ":" + day;
      e.title = p.ticker + " swing " + hx(p.row, "Rating") + (st == "OPEN" ? ": in the buy zone" : ": waiting for the buy zone");
      e.text = "buy " + hx(p.plan, "entry_low") + " - " + hx(p.plan, "entry_high") + ", stop " + hx(p.plan, "stop") + "; score " +
               hx(p.row, "Score");
      e.link = "ott plan " + p.ticker;
      e.priority = st == "OPEN" ? "normal" : "low";
      e.cooldown_min = 24 * 60;
      ev.push_back(e);
    }
    if(int rc = put_events(a, ev, "scan swing")) return rc;
  }
  std::cout << "Not financial advice: OSA's TAM rules on public market data; you decide and place every trade.\n";
  return 0;
}

// scan long: OSA's FAM long hold model (ott_scans/fam_run.h) on OTT's daily bars and the company fundamentals -----------
int cmd_scan_long(const Args &a) {
  std::ostream &info = a.has("json") ? std::cerr : std::cout;   // --json: stdout is the JSON alone
  if(a.has("help"))
    return fail("scan long [TICKER ...] [--pool N] [--source NAME] [--top N] [--no-elite] [--refresh]  (OSA's FAM long hold "
                "model: with no tickers, the Nasdaq screen's largest companies; docs/scans.md)");
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  data::KeyReader keys = key_reader(a);
  src.set_keys(keys);
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  const std::string cache_root = platform::path_join(root, "cache");
  std::string cache_dir = platform::path_join(cache_root, "bars");
  const std::string fund_dir = platform::path_join(platform::path_join(cache_root, "fam"), "fundamentals");
  for(const auto &d : {cache_dir, fund_dir}) {
    std::string why = write_guard(d);
    if(!why.empty()) return fail(why);
  }
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  const std::string only = a.get("source");
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  const hold::Ts now_us = (hold::Ts)now * hold::US;
  std::vector<std::string> tickers;
  std::map<std::string, hold::J> snaps;
  for(std::size_t i = 1; i < a.pos.size(); i++) {
    std::string t = a.pos[i];
    std::transform(t.begin(), t.end(), t.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    tickers.push_back(t);
  }
  if(tickers.empty()) {
    // FAM's pool (osa_hold FamSettings): $5 and up, $10B market cap, $10M traded today, the largest by market cap
    data::Table screen;
    data::FetchNote sn;
    data::Status st = rt.table("stock_screener", {}, screen, sn);
    if(!st.ok) return fail("long: the Nasdaq screen: " + st.error);
    const int pool = a.has("pool") ? std::max(1, std::atoi(a.get("pool").c_str())) : 120;
    struct Row {
      double cap, dv;
      std::vector<std::string> r;
    };
    std::vector<Row> ranked;
    for(const auto &r : screen.rows) {
      if(r.size() < 7 || r[2].empty() || r[4].empty() || r[5].empty()) continue;
      double px = std::atof(r[2].c_str()), vol = std::atof(r[4].c_str()), cap = std::atof(r[5].c_str());
      if(px < 5 || cap < 10e9 || px * vol < 10e6) continue;
      ranked.push_back({cap, px * vol, r});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const Row &x, const Row &y) { return x.cap > y.cap; });
    for(std::size_t i = 0; i < ranked.size() && (int)i < pool; i++) {
      const auto &r = ranked[i].r;
      tickers.push_back(r[0]);
      hold::J sj = hold::J::object();
      sj["Pool_Rank"] = (long long)i + 1;
      sj["Dollar_Volume"] = ranked[i].dv;
      sj["Market_Cap"] = ranked[i].cap;
      sj["Name"] = r[1];
      sj["Sector"] = r[6];
      snaps[r[0]] = sj;
    }
    info << "screen: " << screen.rows.size() << " stocks; FAM's pool ($5+, $10B+ market cap, $10M+ traded): "
              << ranked.size() << ", the " << tickers.size() << " largest analyzed\n";
  }
  std::map<std::string, hold::DailyBars> seen;   // the daily bars read (the class cone's model)
  hold::Model::DailyFn daily = [&](const std::string &sym, int history) -> std::pair<hold::DailyBars, double> {
    data::BarRequest q;
    q.symbol = sym;
    q.interval = "1d";
    q.to = now + 60;
    q.from = now - (std::int64_t)(history * 1.5 + 10) * 86400;
    std::vector<data::Bar> out;
    data::FetchNote n;
    data::Status st = rt.bars(q, out, n, only);
    if(!st.ok || out.empty()) throw hold::DataError("no daily bars" + (st.error.empty() ? std::string() : ": " + st.error));
    hold::DailyBars b;
    const std::int64_t today = hold::et_day(now_us);
    const bool open = now_us < hold::close_at(today);
    for(const auto &x : out) {
      std::int64_t day = hold::et_day((hold::Ts)(x.t + 6 * 3600) * hold::US);
      if(open && day >= today) continue;   // closed bars only; today's price below
      b.day.push_back(day);
      b.o.push_back(x.o);
      b.h.push_back(x.h);
      b.l.push_back(x.l);
      b.c.push_back(x.c);
      b.v.push_back(x.v);
    }
    if(b.c.empty()) throw hold::DataError("no closed daily bars");
    seen[sym] = b;
    return {b, out.back().c};
  };
  // The fundamentals reader's network: OTT's HTTPS layer, rate limited a host at a time; the URL in a message has no query
  osafetch::http_get_fn() = [&](const std::string &url, const std::vector<std::string> &headers, double timeout) -> std::string {
    std::vector<std::pair<std::string, std::string>> hs;
    for(const auto &h : headers) {
      auto c = h.find(':');
      if(c == std::string::npos) continue;
      std::string k = h.substr(0, c), v = h.substr(c + 1);
      while(!v.empty() && v[0] == ' ') v.erase(0, 1);
      if(k == "User-Agent") continue;   // OTT's own User-Agent
      hs.push_back({k, v});
    }
    data::Politeness p;
    p.timeout_s = std::max(5, (int)timeout);
    p.retries = 1;
    p.min_interval_ms = 2000;
    const std::string host = url.find("finviz.com") != std::string::npos ? "finviz" : "nasdaq";
    data::HttpResponse r = http.get(host, p, url, hs);
    if(!r.ok())
      throw osafetch::FetchError(data::url_for_messages(url) + ": " + (r.status ? "HTTP " + std::to_string(r.status) : r.error));
    return r.body;
  };
  hold::famfund::Reader reader;
  std::string py = platform::find_program("python3");
  if(py.empty()) py = platform::find_program("python");
  const std::string pydir = data::get_python_dir();
  hold::yahoo_serve_script() = pydir.empty() ? "" : platform::path_join(platform::path_join(pydir, "ott_yahoo"), "ticker_serve.py");
  reader.py = py;
  reader.log = [](const std::string &level, const std::string &, const std::string &msg) {
    if(level != "INFO") std::cerr << "ott: " << msg << "\n";
  };
  if(!a.has("no-elite"))
    reader.finviz_token = [keys]() {
      std::string v;
      return keys("finviz", "password", v) ? v : std::string();
    };
  const hold::famfund::Day today = (hold::famfund::Day)hold::et_day(now_us);
  int read = 0;
  std::vector<std::string> want = tickers;
  info << "company fundamentals: the cache (" << fund_dir << ", 72 hours), else Yahoo"
            << (a.has("no-elite") ? "" : " (and Finviz Elite when `ott keys` has finviz)") << " ...\n" << std::flush;
  auto funds = scans::fam_fundamentals(want, reader, std::filesystem::u8path(fund_dir), a.has("refresh") ? -1.0 : 72.0, today,
                                       hold::iso(now_us), &read);
  reader.stop();
  osafetch::http_get_fn() = nullptr;
  info << "  " << (tickers.size() - read) << " from the cache, " << read << " read\n";
  scans::TamScanResult r = scans::fam_scan(tickers, daily, now_us, funds, snaps);
  int cone_stocks = 0;
  const std::map<std::string, hold::J> cones = hold_cones("fam", seen, r.picks, now, &cone_stocks);
  if(a.has("record"))   // keep the picks for the scoreboard (docs/review.md)
    if(int rc = cli::record_scan(hold_json("ott_scan_long/1", r, cones), root, a.has("json"))) return rc;
  if(a.has("json")) return emit_json(hold_json("ott_scan_long/1", r, cones));
  const hold::J &spy = r.context.contains("spy") ? r.context["spy"] : hold::J();
  if(spy.is_object() && spy["sma200"].is_number())
    std::printf("SPY %.2f: 200 day %.2f, a year %+.1f%%\n\n", spy["close"].get<double>(), spy["sma200"].get<double>(),
                spy["ret1y"].is_number() ? spy["ret1y"].get<double>() * 100 : 0.0);
  int plans = 0;
  std::cout << "Long hold plans (OSA FAM: BUY or ACCUMULATE; months to years):\n";
  for(const auto &p : r.picks) {
    if(!p.plan.is_object()) continue;
    plans++;
    const auto &pl = p.plan;
    std::cout << "\n  " << p.ticker << "  " << hx(p.row, "Rating") << "  score " << hx(p.row, "Score") << "  price "
              << hx(p.row, "Price") << "  fundamentals " << hx(p.row, "Fund_Score") << "  "
              << (hx(pl, "status") == "OPEN" ? "in the accumulation zone now" : hx(pl, "status") == "WAITING" ? "waiting for the accumulation zone" : hx(pl, "status") + ": " + hx(pl, "close_reason"))
              << "\n";
    std::cout << "    buy " << hx(pl, "entry_low") << " - " << hx(pl, "entry_high") << " by " << hx(pl, "entry_by") << "\n";
    for(const auto &ad : pl["adds"]) std::cout << "    " << ad["label"].get<std::string>() << " " << hx(ad, "price") << "\n";
    std::cout << "    stop " << hx(pl, "stop") << "  (" << hx(pl, "stop_text") << ")\n";
    for(const auto &t : pl["targets"])
      std::cout << "    " << t["label"].get<std::string>() << " " << hx(t, "price") << " (sell " << hx(t, "part")
                << " of the position) by about " << hx(t, "eta") << "\n";
    if(!hx(pl, "time_stop_text").empty()) std::cout << "    " << hx(pl, "time_stop_text") << "\n";
    if(cones.count(p.ticker)) std::cout << "    " << hold_cone_line(cones.at(p.ticker)) << "\n";
    std::cout << "    why: " << hx(p.row, "Reasons") << "\n";
    for(const auto &w : p.warnings) std::cout << "    warning " << w.level << ": " << w.text << "\n";
  }
  if(!plans) std::cout << "  none today\n";
  else if(cone_stocks) std::cout << "  (the cones: OSA's class cone model fitted on the " << cone_stocks << " stocks' daily bars of this scan)\n";
  const int top = a.has("top") ? std::max(1, std::atoi(a.get("top").c_str())) : 20;
  std::cout << "\nEvery stock, best score first:\n";
  std::printf("  %-7s %5s %-10s %10s  %s\n", "ticker", "score", "rating", "price", "no plan because / reasons");
  int n = 0;
  for(const auto &p : r.picks) {
    if(n++ >= top) break;
    if(!p.error.empty()) {
      std::printf("  %-7s %5s %-10s %10s  %s\n", p.ticker.c_str(), "", "", "", p.error.c_str());
      continue;
    }
    std::string why2 = hx(p.row, "No_Plan");
    if(why2.empty()) why2 = hx(p.row, "Reasons");
    std::printf("  %-7s %5s %-10s %10s  %s\n", p.ticker.c_str(), hx(p.row, "Score").c_str(), hx(p.row, "Rating").c_str(),
                hx(p.row, "Price").c_str(), why2.c_str());
  }
  if(a.has("events")) {
    std::vector<mgr::Event> ev;
    const std::string day = mgr::market_time(now).day();
    for(const auto &p : r.picks) {
      if(!p.plan.is_object()) continue;
      const std::string st = hx(p.plan, "status");
      if(st != "OPEN" && st != "WAITING") continue;
      mgr::Event e;
      e.kind = "scan_hit";
      e.symbol = p.ticker;
      e.key = "long:" + p.ticker + ":" + st + ":" + day;
      e.title = p.ticker + " long hold " + hx(p.row, "Rating") + (st == "OPEN" ? ": in the accumulation zone" : ": waiting for the zone");
      e.text = "buy " + hx(p.plan, "entry_low") + " - " + hx(p.plan, "entry_high") + ", stop " + hx(p.plan, "stop") + "; score " +
               hx(p.row, "Score");
      e.link = "ott scan long " + p.ticker;
      e.priority = "low";
      e.cooldown_min = 24 * 60;
      ev.push_back(e);
    }
    if(int rc = put_events(a, ev, "scan long")) return rc;
  }
  std::cout << "Not financial advice: OSA's FAM rules on public market data; you decide and place every trade.\n";
  return 0;
}

// plan SYM: the plans OTT's ported methods give one stock: OSA's SIP (the day trade view) and OSA's TAM (the swing plan)
int cmd_plan(const Args &a) {
  if(a.pos.empty() || a.has("help"))
    return fail("plan SYMBOL [--source NAME]  (OSA's day trade view (SIP) and swing plan (TAM) for one stock; "
                "the crypto plan: ott cip PAIR)");
  std::string sym = a.pos[0];
  std::transform(sym.begin(), sym.end(), sym.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  Args b = a;
  b.pos = {"sip", sym};
  b.opt["top"] = "3";
  if(a.has("json")) {   // {"symbol", "sip": scan sip's answer or null, "swing": scan swing's, "errors"}
    nlohmann::ordered_json out = {{"schema", "ott_plan/1"}, {"symbol", sym}, {"sip", nullptr}, {"swing", nullptr}};
    nlohmann::ordered_json got;
    g_json_sink = &got;
    int r1 = cmd_scan_sip(b);
    if(r1 == 0) out["sip"] = got;
    got = nullptr;
    b.pos = {"swing", sym};
    int r2 = cmd_scan_swing(b);
    if(r2 == 0) out["swing"] = got;
    g_json_sink = nullptr;
    std::cout << out.dump(1) << "\n";
    return r1 == 0 || r2 == 0 ? 0 : 1;
  }
  std::cout << "== " << sym << ": the day trade view (OSA's stocks in play run)\n";
  int r1 = cmd_scan_sip(b);
  b.pos = {"swing", sym};
  std::cout << "\n== " << sym << ": the swing plan (OSA's TAM)\n";
  int r2 = cmd_scan_swing(b);
  return r1 == 0 || r2 == 0 ? 0 : 1;
}

// cone SYM: OSA's SIP forecast cone (ott_scans/cone_run.h) on OTT's 5 minute bars -------------------------------
int cmd_cone(const Args &a) {
  if(a.pos.empty() || a.has("help"))
    return fail("cone SYMBOL [--buy P] [--t1 P] [--t2 P] [--t3 P] [--stop P] [--atr-pct N] [--score N] [--model F "
                "[--calibration F]] [--day YYYY-MM-DD --at HH:MM] [--source NAME] [--json]  (OSA's SIP forecast cone: "
                "the price range 5 to 60 minutes out; docs/scans.md)");
  std::string sym = a.pos[0];
  std::transform(sym.begin(), sym.end(), sym.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  // now, or a past moment (--day and --at, US Eastern)
  std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  if(a.has("day") || a.has("at")) {
    std::int64_t d = hold::et_day((hold::Ts)now * hold::US);
    if(a.has("day") && !hold::parse_day(a.get("day"), d)) return fail("cone: --day YYYY-MM-DD");
    int H = 0, M = 0;
    if(!a.has("at") || std::sscanf(a.get("at").c_str(), "%d:%d", &H, &M) != 2 || H < 0 || H > 23 || M < 0 || M > 59)
      return fail("cone: --at HH:MM (US Eastern) with --day");
    now = hold::from_wall(d, H, M) / hold::US;
  }
  const hold::Wall w = hold::wall((hold::Ts)now * hold::US);
  const std::string day = hold::day_iso(w.day);
  const int now_min = w.H * 60 + w.M;
  if(now_min < 240 || now_min >= 1200) return fail("cone: " + day + " " + cone::hhmm(now_min) + " ET is outside 4:00-20:00 ET (use --day and --at for a past moment)");
  const std::string session = scans::cone_session(now_min);
  cone::BarMap bars;
  for(const std::string &t : {sym, std::string("SPY")}) {
    data::BarRequest q;
    q.symbol = t;
    q.interval = "5m";
    q.from = now - 5 * 86400;
    q.to = now + 60;
    std::vector<data::Bar> out;
    data::FetchNote n;
    data::Status st = rt.bars(q, out, n, a.get("source"));
    if(!st.ok || out.empty()) {
      if(t == sym) return fail("cone: no 5 minute bars for " + sym + (st.error.empty() ? "" : ": " + st.error));
      continue;
    }
    std::vector<scans::ConeInBar> in;
    for(const auto &x : out) in.push_back({x.t, x.o, x.h, x.l, x.c, x.v});
    bars[t] = scans::cone_bars(in, now);
  }
  cone::Row row = {{"Ticker", sym}};
  for(const auto &kv : std::vector<std::pair<const char *, const char *>>{{"buy", "Buy_Start"}, {"t1", "Sell_Target_1"},
                                                                         {"t2", "Sell_Target_2"}, {"t3", "Sell_Target_3"},
                                                                         {"stop", "Stop_Exit"}, {"atr-pct", "ATR_Pct"},
                                                                         {"score", "Day_Trade_Score"}})
    if(a.has(kv.first)) row[kv.second] = a.get(kv.first);
  cone::Model model;
  if(a.has("model")) {
    model = cone::load_model(a.get("model"), a.get("calibration"), day);
    if(!model.ok) std::cerr << "ott: " << a.get("model") << ": not a usable forecast model (format, or fit over 7 days before " << day << "): the baseline cone\n";
  }
  scans::ConeRun r = scans::cone_run({row}, bars, model, day, now_min, session);
  if(r.forecasts.empty()) return fail("cone: " + sym + ": " + (r.skipped.empty() ? std::string("no cone") : r.skipped[0].second));
  const cone::Forecast &f = r.forecasts[0];
  if(a.has("json")) {
    std::cout << cone::to_json(f).dump(1) << "\n";
    return 0;
  }
  std::printf("%s forecast cone (OSA SIP, %s): from %.4g at %s ET (the %s session), 5 minute volatility %.2f%%\n", sym.c_str(),
              f.baseline ? "baseline: the normal quantiles of its own volatility" : ("model " + r.version).c_str(),
              f.origin_price, f.origin_time.c_str(), session.c_str(), f.sigma_5m * 100);
  std::printf("  %-7s %10s %10s %10s %10s %10s %8s\n", "minutes", "10%", "25%", "median", "75%", "90%", "P(up)");
  for(int i = 0; i < cone::N_H; i++) {
    const auto &h = f.hz[i];
    if(h.cut) continue;
    std::printf("  %-7d %10.4g %10.4g %10.4g %10.4g %10.4g %7.0f%%\n", h.h, h.q[0], h.q[1], h.q[2], h.q[3], h.q[4], h.p_up * 100);
  }
  if(!f.last_horizon) std::printf("  no horizon fits before the session ends\n");
  if(cone::isnum(f.worst_dip_pct)) std::printf("  worst dip to expect in the next %d minutes: %.2f%%\n", f.window_min, f.worst_dip_pct);
  if(cone::isnum(f.p_t1_first)) std::printf("  odds Sell 1 comes before the stop: %.0f%%\n", f.p_t1_first * 100);
  if(cone::isnum(f.p_new_high)) std::printf("  odds of a new high of the day: %.0f%%\n", f.p_new_high * 100);
  if(cone::isnum(f.t1) || cone::isnum(f.stop)) {
    std::string lv;
    char b[64];
    for(const auto &x : std::vector<std::pair<const char *, double>>{{"buy", f.buy_start}, {"Sell 1", f.t1}, {"stop", f.stop}})
      if(cone::isnum(x.second)) {
        std::snprintf(b, sizeof(b), "%s%s %.4g", lv.empty() ? "" : ", ", x.first, x.second);
        lv += b;
      }
    std::printf("  levels: %s\n", lv.c_str());
  }
  std::cout << "Not financial advice: OSA's cone on public market data; a range of outcomes, not a promise.\n";
  return 0;
}

// ott news [SYMBOL ...]: the latest headlines rated by OSA's news rules and tested against OSA's hot list
// (cpp/ott_scans/news_run.h); no symbol: the watch list's and the holdings' stocks
std::vector<std::string> watchlist_of(const std::string &root);
std::set<std::string> held_symbols(const std::string &root);
int cmd_news(const Args &a) {
  if(a.has("help"))
    return fail("news [SYMBOL ...] [--hours N] [--limit N] [--hot] [--all] [--source NAME] [--json]  (OSA's news rating of "
                "the latest headlines about each company (--all: those that only mention it too): explode, up_lot, up_little, down_little, down_lot, dumped, with the rule, its confidence and "
                "the catalyst tags; --hot: only what passes OSA's hot list test (a hot rating about the company, fresh, "
                "liquid); no symbol: the watch list and holdings; docs/scans.md)");
  const std::string root = resolve_data_dir(a.get("data-dir"));
  std::vector<std::string> syms;
  for(auto s : a.pos) {
    s = upper(s);
    if(!data::is_crypto_pair(s) && std::find(syms.begin(), syms.end(), s) == syms.end()) syms.push_back(s);
  }
  if(syms.empty()) {
    for(const auto &s : watchlist_of(root))
      if(!data::is_crypto_pair(s)) syms.push_back(s);
    for(const auto &s : held_symbols(root))
      if(!data::is_crypto_pair(s) && s.find('-') == std::string::npos && s.size() <= 6 &&
         std::find(syms.begin(), syms.end(), s) == syms.end())
        syms.push_back(s);
  }
  if(syms.empty())
    return fail("news: name a stock (ott news NVDA), or put stocks on the watch list (" + platform::path_join(root, "watchlist.txt") + ")");
  const double hours = a.has("hours") ? std::max(1.0, std::atof(a.get("hours").c_str())) : 48.0;
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  const double now = static_cast<double>(platform::wall_clock_ns()) / 1e9;
  osan::Companies co(root);   // <data>/manager/names.tsv (the gainers job writes it)
  std::vector<std::string> apis;
  if(a.has("source")) apis.push_back(a.get("source"));
  else apis = {"yahoo_news", "finnhub"};
  nlohmann::json out = {{"schema", "ott_news/1"}, {"time", osan::iso(now)}, {"hours", hours}, {"symbols", nlohmann::json::array()}};
  int problems = 0;
  for(const auto &sym : syms) {
    std::vector<osan::ojson> items;
    std::vector<std::string> used;
    for(const auto &api : apis) {
      data::Table t;
      data::FetchNote n;
      data::Status st = rt.table("news", {{"symbol", sym}}, t, n, api);
      if(st.ok) {
        scans::add_news_rows(items, n.source.empty() ? api : n.source, t.columns, t.rows, now);
        used.push_back(n.source.empty() ? api : n.source);
      } else if(!st.unsupported && a.has("source")) {
        std::cerr << "news: " << sym << " " << api << ": " << st.error << "\n";
        problems++;
      }
    }
    // this stock's items of the last --hours, newest first
    std::vector<osan::ojson> mine;
    for(auto &it : items) {
      auto t = osan::parse_iso(it.value("time", ""));
      if(t && now - *t <= hours * 3600) mine.push_back(it);
    }
    std::stable_sort(mine.begin(), mine.end(), [](const osan::ojson &x, const osan::ojson &y) {
      return x.value("time", "") > y.value("time", "");
    });
    scans::rate_news(mine, co);
    // the hot list test needs the price and the 3 month average volume: the daily bars, only when an item could be hot
    scans::NewsFacts facts;
    bool want_facts = false;
    for(const auto &it : mine) {
      std::string r = it.value("rating", "");
      want_facts = want_facts || r == "explode" || r == "up_lot" || r == "down_lot" || r == "dumped" || r == "up_little";
    }
    if(want_facts) {
      data::BarRequest q;
      q.symbol = sym;
      q.interval = "1d";
      q.from = static_cast<std::int64_t>(now) - 120 * 86400;
      q.to = static_cast<std::int64_t>(now) + 60;
      std::vector<data::Bar> d1;
      data::FetchNote n;
      if(rt.bars(q, d1, n, "").ok && !d1.empty()) {
        facts.price = d1.back().c;
        double sum = 0;
        int k = 0;
        for(auto it = d1.rbegin(); it != d1.rend() && k < 63; ++it, ++k) sum += it->v;
        if(k) facts.avg_volume = sum / k;
      }
    }
    nlohmann::json sj = {{"symbol", sym}, {"company", co.company(sym)}, {"sources", used}, {"price", facts.price >= 0 ? nlohmann::json(facts.price) : nlohmann::json()},
                         {"avg_volume", facts.avg_volume >= 0 ? nlohmann::json(facts.avg_volume) : nlohmann::json()}, {"items", nlohmann::json::array()}};
    const int limit = a.has("limit") ? std::max(1, std::atoi(a.get("limit").c_str())) : 20;
    int mentions = 0;
    for(const auto &it : mine) {
      bool about = false;
      for(const auto &x : it["subjects"]) about = about || (x.is_string() && x.get<std::string>() == sym);
      if(!about && !a.has("all")) {   // only mentioned (a roundup, another company's story): --all shows them
        mentions++;
        continue;
      }
      if(static_cast<int>(sj["items"].size()) >= limit) break;
      nlohmann::json j = nlohmann::json::parse(osan::dumps_item(it));
      nlohmann::json h = scans::news_hot(it, sym, co, facts, now);
      osan::RateFor rf = osan::rate_for(it, sym, co.company(sym));
      j["for_symbol"] = {{"rating", rf.rating}, {"rule", rf.rule}, {"conf", nlohmann::json::parse(rf.conf.dump())}, {"score", scans::news_score(rf.rating)}};
      j["hot"] = h;
      if(a.has("hot") && !h.value("hot", false)) continue;
      sj["items"].push_back(j);
    }
    sj["only_mentioned"] = mentions;
    out["symbols"].push_back(sj);
  }
  if(a.has("json")) {
    std::cout << out.dump(2) << "\n";
    return problems && problems == static_cast<int>(syms.size()) ? 1 : 0;
  }
  std::cout << "OSA's news rating (" << (a.has("hot") ? "the hot list test, " : "") << "the last " << hours << " hours), "
            << ooa::eastern_iso(static_cast<ooa::Timestamp>(now) * ooa::kNsPerSecond).substr(0, 16) << " ET\n";
  for(const auto &sj : out["symbols"]) {
    std::string sym = sj["symbol"].get<std::string>(), name = sj["company"].get<std::string>();
    std::cout << "\n" << sym << (name.empty() ? "" : " (" + name + ")") << ": " << sj["items"].size() << (a.has("hot") ? " hot" : "")
              << " item" << (sj["items"].size() == 1 ? "" : "s");
    if(!sj["sources"].empty()) {
      std::cout << " from ";
      for(std::size_t i = 0; i < sj["sources"].size(); i++) std::cout << (i ? ", " : "") << sj["sources"][i].get<std::string>();
    } else {
      std::cout << " (no news source answered)";
    }
    if(sj["only_mentioned"].get<int>() > 0) std::cout << "; " << sj["only_mentioned"].get<int>() << " only mention it (--all shows them)";
    std::cout << "\n";
    for(const auto &j : sj["items"]) {
      auto t = osan::parse_iso(j.value("time", ""));
      std::string when = t ? ooa::eastern_iso(static_cast<ooa::Timestamp>(*t) * ooa::kNsPerSecond).substr(5, 11) : "?";
      std::replace(when.begin(), when.end(), 'T', ' ');
      const auto &fs = j["for_symbol"];
      char conf[16] = "";
      if(fs["conf"].is_number()) std::snprintf(conf, sizeof conf, " %.2f", fs["conf"].get<double>());
      std::string tags;
      for(const auto &g : j["tags"]) tags += (tags.empty() ? "" : ", ") + g.get<std::string>();
      std::cout << "  " << when << "  " << std::left << std::setw(11) << fs["rating"].get<std::string>() << std::right << " "
                << fs["rule"].get<std::string>() << conf << (tags.empty() ? "" : "  [" + tags + "]") << "\n"
                << "      " << j.value("title", "") << (j.value("publisher", "").empty() ? "" : "  (" + j.value("publisher", "") + ")") << "\n";
      const auto &h = j["hot"];
      if(h.value("hot", false))
        std::cout << "      HOT" << (h["entry"].value("react", false) ? " (a reaction watch until " + h["entry"].value("react_until", "") + ")" : "")
                  << ": check it now (ott plan " << sym << ", ott patterns " << sym << ")\n";
      else if(fs["score"].get<int>() >= 2 || fs["score"].get<int>() <= -2)
        std::cout << "      not hot: " << h.value("why", "") << "\n";
    }
  }
  std::cout << "\nNot financial advice: OSA's rules on public headlines; a rating is a guess at the move, read the story.\n";
  return problems && problems == static_cast<int>(syms.size()) ? 1 : 0;
}

// ott options SYMBOL: OOA's options reads and its rules' plan for one stock (cpp/ott_scans/options_plan.h)
int cmd_options(const Args &a) {
  if(a.pos.empty() || a.has("help"))
    return fail("options SYMBOL [--days N] [--expiries N] [--strikes N] [--chain] [--source NAME] [--json]  (OOA's options "
                "plan: the flow read, who is buying, the history and today's session, the near-the-money chain, the lean "
                "and defined risk ideas priced at the bid / ask; docs/scans.md)");
  std::string sym = a.pos[0];
  std::transform(sym.begin(), sym.end(), sym.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  if(data::is_crypto_pair(sym)) return fail("options: stock, ETF and index options only");
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  scans::OptionsPlanSettings st;
  if(a.has("days")) st.chain_days = st.idea_max_days = std::max(1, std::atoi(a.get("days").c_str()));
  if(a.has("expiries")) st.chain_expiries = std::max(1, std::atoi(a.get("expiries").c_str()));
  if(a.has("strikes")) st.chain_strikes = std::max(1, std::atoi(a.get("strikes").c_str()));
  // the chain: every expiry in one answer (Cboe), else one expiry an answer (yfinance): the coming Fridays too
  data::Table chain;
  data::FetchNote cn;
  data::Status cs = rt.table("option_chain", {{"symbol", sym}}, chain, cn, a.get("source"));
  if(!cs.ok) return fail("options: no option chain for " + sym + (cs.error.empty() ? "" : ": " + cs.error));
  std::size_t ecol = 0, ucol = 0;
  for(std::size_t i = 0; i < chain.columns.size(); i++) {
    if(chain.columns[i] == "expiry") ecol = i;
    if(chain.columns[i] == "underlying_price") ucol = i;
  }
  std::set<std::string> have;
  for(const auto &r : chain.rows)
    if(ecol < r.size()) have.insert(r[ecol]);
  if(have.size() < 3) {
    const std::int64_t today = hold::et_day((hold::Ts)now * hold::US);
    for(std::int64_t d = today + 1; d <= today + st.chain_days && have.size() < (std::size_t)st.chain_expiries + 2; d++) {
      if((d + 4) % 7 != 5) continue;   // Fridays (day 0 = 1970-01-01, a Thursday)
      const std::string e = hold::day_iso(d);
      if(have.count(e)) continue;
      data::Table more;
      data::FetchNote mn;
      if(!rt.table("option_chain", {{"symbol", sym}, {"expiry", e}}, more, mn, cn.source).ok) continue;
      for(auto &r : more.rows) {
        if(ecol < r.size() && r[ecol] != e) continue;   // an answer for another expiry (the nearest one)
        chain.rows.push_back(r);
      }
      have.insert(e);
    }
  }
  scans::OptionsPlanInput in;
  in.symbol = sym;
  in.now = (ooa::Timestamp)now * ooa::kNsPerSecond;
  in.quotes = scans::quotes_from_rows(chain.columns, chain.rows);
  if(in.quotes.empty()) return fail("options: " + sym + ": the chain has no options (" + cn.source + ")");
  // the bars: daily (a year and more; the days before today) and today's 5 minute bars
  auto fetch = [&](const std::string &interval, std::int64_t from, std::vector<data::Bar> &bars) {
    data::BarRequest q;
    q.symbol = sym;
    q.interval = interval;
    q.from = from;
    q.to = now + 60;
    data::FetchNote n;
    return rt.bars(q, bars, n, "").ok;
  };
  std::vector<data::Bar> d1, m5;
  fetch("1d", now - 420 * 86400, d1);
  fetch("5m", now - 5 * 86400, m5);
  const std::int64_t today = hold::et_day((hold::Ts)now * hold::US);
  for(const auto &b : d1) {
    std::int64_t day = hold::et_day((hold::Ts)(b.t + 6 * 3600) * hold::US);
    if(day >= today) continue;
    in.bars.daily[hold::day_iso(day)] = ooa::OsaFeedBar{b.o, b.h, b.l, b.c, b.v};
  }
  for(const auto &b : m5)
    if(b.t <= now) in.bars.minutes[b.t] = ooa::OsaFeedBar{b.o, b.h, b.l, b.c, b.v};
  // the price: the last 5 minute close, else the chain's underlying price
  if(!m5.empty()) in.spot = m5.back().c;
  for(const auto &r : chain.rows)
    if(in.spot <= 0 && ucol < r.size() && !r[ucol].empty()) in.spot = std::atof(r[ucol].c_str());
  if(in.spot <= 0 && !d1.empty()) in.spot = d1.back().c;
  if(in.spot <= 0) return fail("options: no price for " + sym);
  // FINRA's latest short interest
  {
    data::Table si;
    data::FetchNote sn;
    if(rt.table("short_interest", {{"symbol", sym}}, si, sn, "").ok && !si.rows.empty()) {
      const auto &r = si.rows.back();
      auto num = [](const std::string &v) { return v.empty() ? nlohmann::json() : nlohmann::json(std::atof(v.c_str())); };
      if(r.size() >= 9)
        in.short_interest = {{"settlement_date", r[0]}, {"short_interest", num(r[4])}, {"change_pct", num(r[6])},
                             {"days_to_cover", num(r[8])}, {"source", "FINRA consolidated short interest (twice a month)"}};
    }
  }
  nlohmann::json p = scans::options_plan(in, st);
  p["chain_source"] = cn.source;
  if(a.has("json")) {
    std::cout << p.dump(1) << "\n";
    return 0;
  }
  auto num = [](const nlohmann::json &x, const char *f = "%.2f") {
    if(!x.is_number()) return std::string("-");
    char b[40];
    std::snprintf(b, sizeof b, f, x.get<double>());
    return std::string(b);
  };
  std::printf("%s options plan (OOA's reads and rules) %s ET, price %.2f; chain from %s (%zu options)\n", sym.c_str(),
              p.value("time", "").substr(0, 16).c_str(), in.spot, cn.source.c_str(), in.quotes.size());
  const auto &h = p["history"];
  if(h.is_object())
    std::printf("  history  5d %s%%  20d %s%%  60d %s%%  streak %d  20 day range %s-%s  RSI %s  SMA 50 %s  SMA 200 %s\n",
                num(h["change_5d_pct"]).c_str(), num(h["change_20d_pct"]).c_str(), num(h["change_60d_pct"]).c_str(),
                h.value("streak_days", 0), num(h["low_20d"]).c_str(), num(h["high_20d"]).c_str(), num(h["rsi_14"]).c_str(),
                num(h["sma_50"]).c_str(), num(h["sma_200"]).c_str());
  const auto &t = p["intraday"];
  if(t.is_object())
    std::printf("  today    %s%% (open %s%%), last 30m %s%%, VWAP %s (%s%%), range %s-%s at %s%%\n", num(t["change_today_pct"]).c_str(),
                num(t["from_open_pct"]).c_str(), num(t["change_30m_pct"]).c_str(), num(t["vwap"]).c_str(), num(t["vs_vwap_pct"]).c_str(),
                num(t["low"]).c_str(), num(t["high"]).c_str(), num(t["range_position_pct"], "%.0f").c_str());
  if(p["short_interest"].is_object())
    std::printf("  short    %s shares, %s days to cover (FINRA, %s)\n", num(p["short_interest"]["short_interest"], "%.0f").c_str(),
                num(p["short_interest"]["days_to_cover"]).c_str(), p["short_interest"].value("settlement_date", "").c_str());
  const auto &r = p["read"];
  std::printf("  flow     calls %lld  puts %lld  (calls / puts %s, %s); 7 days: %s; busiest %s / %s\n",
              (long long)r.value("call_volume", 0LL), (long long)r.value("put_volume", 0LL), num(r["call_put_ratio"]).c_str(),
              r.value("tag", "").c_str(), r.value("near_tag", "").c_str(), r.value("top_call", "").c_str(), r.value("top_put", "").c_str());
  const auto &fs2 = p["flow_side"];
  std::printf("  side     calls bought %s%%, puts bought %s%% (at the ask vs at the bid)", num(fs2["calls_bought_pct"], "%.0f").c_str(),
              num(fs2["puts_bought_pct"], "%.0f").c_str());
  for(const auto &x : fs2.value("tags", nlohmann::json::array())) std::printf("  %s", x.get<std::string>().c_str());
  std::printf("\n  lean     %s (score %d)\n", p["lean"].value("lean", "").c_str(), p["lean"].value("score", 0));
  for(const auto &v : p["lean"]["votes"]) std::printf("           %-4s %s\n", v.value("vote", "").c_str(), v.value("why", "").c_str());
  if(p["flow_signal"].is_object())
    std::printf("  OOA flow rule: %s -> buy %s at %s (sell +50%% / -50%%, or 1 day before expiry)\n", p["flow_signal"].value("signal", "").c_str(),
                p["flow_signal"].value("buy", "").c_str(), num(p["flow_signal"]["ask"]).c_str());
  else
    std::printf("  OOA flow rule: no signal (it needs heavy calls or heavy puts on both reads)\n");
  if(a.has("chain")) {
    std::printf("  %-22s %4s %8s %8s %8s %7s %7s %6s %6s\n", "contract", "days", "strike", "bid", "ask", "OI", "volume", "IV", "delta");
    for(const auto &c : p["chain"])
      std::printf("  %-22s %4lld %8.2f %8.2f %8.2f %7lld %7lld %6s %6s\n", c.value("symbol", "").c_str(), (long long)c.value("days", 0LL),
                  c.value("strike", 0.0), c.value("bid", 0.0), c.value("ask", 0.0), (long long)c.value("open_interest", -1LL),
                  (long long)c.value("volume", -1LL), c.contains("iv") ? num(nlohmann::json(c["iv"].get<double>() * 100.0), "%.0f%%").c_str() : "-",
                  c.contains("delta") ? num(c["delta"]).c_str() : "-");
  }
  if(p["ideas"].empty()) std::printf("  ideas    none (no expiry with priced strikes %d-%d days out)\n", st.idea_min_days, st.idea_max_days);
  else std::printf("  ideas (expiry %s; per contract; buy at the ask, sell at the bid; * = the lean's side):\n", p["ideas"][0].value("expiry", "").c_str());
  for(const auto &i : p["ideas"]) {
    std::string legs;
    for(const auto &l : i["legs"]) legs += (legs.empty() ? "" : ", ") + l.value("intent", "") + " " + l.value("symbol", "") + " " + num(l["price"]);
    std::string be;
    for(const auto &b : i["breakevens"]) be += (be.empty() ? "" : " / ") + num(b);
    const auto &mg = i["max_gain"];
    std::printf("  %s %-24s %-7s %s %8s  max loss %8s  max gain %9s  break-even %s%s\n", i.value("favored", false) ? "*" : " ",
                i.value("method", "").c_str(), i.value("lean", "").c_str(), i.value("net_kind", "").c_str(),
                num(nlohmann::json(std::fabs(i.value("net", 0.0)))).c_str(), num(i["max_loss"], "%.0f").c_str(),
                mg.is_string() ? mg.get<std::string>().c_str() : num(mg, "%.0f").c_str(), be.c_str(),
                i.value("liquidity", "") == "ok" ? "" : ("  [" + i.value("liquidity", "") + "]").c_str());
    std::printf("      %s\n", legs.c_str());
  }
  std::cout << p.value("note", "") << "\n";
  return 0;
}

// ott patterns SYMBOL: OSA's candlestick and chart patterns on the day's 1, 5 and 15 minute bars and the daily bars
int cmd_patterns(const Args &a) {
  if(a.pos.empty() || a.has("help"))
    return fail("patterns SYMBOL [--day YYYY-MM-DD --at HH:MM] [--tf 1m,5m,15m] [--lookback N | --all] [--patterns-dir DIR] "
                "[--general-rules] [--no-daily] [--source NAME] [--json]  (OSA's pattern detectors and their back test "
                "verdicts; docs/scans.md)");
  std::string sym = a.pos[0];
  std::transform(sym.begin(), sym.end(), sym.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  const bool past = a.has("day") || a.has("at");
  if(past) {
    std::int64_t d = hold::et_day((hold::Ts)now * hold::US);
    if(a.has("day") && !hold::parse_day(a.get("day"), d)) return fail("patterns: --day YYYY-MM-DD");
    int H = 20, M = 0;
    if(a.has("at") && (std::sscanf(a.get("at").c_str(), "%d:%d", &H, &M) != 2 || H < 0 || H > 23 || M < 0 || M > 59))
      return fail("patterns: --at HH:MM (US Eastern)");
    now = hold::from_wall(d, H, M) / hold::US;
  }
  const hold::Wall w = hold::wall((hold::Ts)now * hold::US);
  const std::string day = hold::day_iso(w.day);
  otr::J tfs = otr::J::array();
  {
    std::stringstream ss(a.get("tf", "1m,5m,15m"));
    std::string t;
    while(std::getline(ss, t, ','))
      if(!t.empty()) {
        if(t != "1m" && t != "5m" && t != "15m" && t != "30m" && t != "1h") return fail("patterns: --tf 1m 5m 15m 30m 1h (comma separated)");
        tfs.push_back(t);
      }
  }
  const int lookback = a.has("all") ? 100000 : a.has("lookback") ? std::max(1, std::atoi(a.get("lookback").c_str())) : 3;
  const std::string pdir = a.get("patterns-dir");
  otr::patterns::patterns_root_ref() = pdir;
  otr::patterns::general_rules_ref() = a.has("general-rules");
  auto fetch = [&](const std::string &interval, std::int64_t from, std::vector<scans::PatInBar> &bars) -> std::string {
    data::BarRequest q;
    q.symbol = sym;
    q.interval = interval;
    q.from = from;
    q.to = now + 60;
    std::vector<data::Bar> out;
    data::FetchNote n;
    data::Status st = rt.bars(q, out, n, a.get("source"));
    if(!st.ok) return st.error.empty() ? std::string("no bars") : st.error;
    for(const auto &x : out) bars.push_back({x.t, x.o, x.h, x.l, x.c, x.v});
    return "";
  };
  // the day's 1 minute bars, from 4:00 ET (the detectors resample them)
  std::vector<scans::PatInBar> m1;
  const std::int64_t day_start = hold::from_wall(w.day, 4, 0) / hold::US;
  std::string e1 = fetch("1m", day_start, m1);
  otr::Frame frame = scans::patterns_frame(m1, now);
  otr::Frame today;
  for(std::size_t i = 0; i < frame.size(); i++)
    if(frame.date(i) == day) today.push(frame.t[i], frame.o[i], frame.h[i], frame.l[i], frame.c[i], frame.v[i]);
  // the daily bars: the prior close / high / low for the gap patterns, and the daily detections
  std::vector<scans::PatInBar> d1;
  std::string ed = fetch("1d", now - 460 * 86400, d1);
  otr::patterns::Bars daily = scans::patterns_daily(d1, w.day);
  const long long dnum = (long long)std::floor(otr::iso_secs(day + "T00:00:00") / 86400.0);
  otr::Opt pc, ph, pl;
  for(std::size_t i = daily.size(); i-- > 0;)
    if(daily.day(i) < dnum) {
      pc = daily.c[i];
      ph = daily.h[i];
      pl = daily.l[i];
      break;
    }
  if(today.size() < 3 && daily.size() < 3)
    return fail("patterns: no bars for " + sym + " on " + day + (e1.empty() ? "" : " (1m: " + e1 + ")") + (ed.empty() ? "" : " (1d: " + ed + ")"));
  otr::J items = today.size() >= 3 ? otr::patterns::pattern_checks(sym, day, today, tfs, lookback, pc, ph, pl, pdir,
                                                                  past ? otr::iso_secs(scans::et_iso(now)) : std::numeric_limits<double>::quiet_NaN())
                                   : otr::J::array();
  otr::J candles = otr::patterns::candle_checks(today.tail(12));
  otr::J drecs = otr::J::array();
  if(!a.has("no-daily") && daily.size() >= 3) {
    // the daily bars up to the day before as the "prior day" when the day has no daily bar yet
    long long dd = daily.day(daily.size() - 1);
    for(const auto &r : otr::patterns::detect_frame(daily, "1d", dd, otr::Opt(), otr::Opt(), otr::Opt())) {
      drecs.push_back(otr::J{{"name", r.pattern}, {"direction", r.direction > 0 ? "long" : r.direction < 0 ? "short" : "neutral"},
                             {"time", r.time}, {"price", r.price}, {"level", r.level}, {"pattern_stop", r.stop},
                             {"pattern_target", r.target}, {"strength", r.strength}});
    }
  }
  if(a.has("json")) {
    std::cout << otr::J{{"symbol", sym}, {"day", day}, {"at", scans::et_iso(now)}, {"lookback", lookback}, {"intraday", items},
                        {"candles", candles}, {"daily", drecs}}.dump(1) << "\n";
    return 0;
  }
  const std::string span = lookback >= 100000 ? std::string("every bar") : "the last " + std::to_string(lookback) + " bar(s)";
  std::printf("%s patterns (OSA's detectors) %s, %d one minute bars to %s ET; %s of each time frame%s\n",
              sym.c_str(), day.c_str(), (int)today.size(), today.empty() ? "-" : today.t.back().substr(11, 5).c_str(),
              span.c_str(), pdir.empty() ? " (no patterns folder: every verdict UNTESTED; --patterns-dir)" : "");
  if(!e1.empty()) std::printf("  1 minute bars: %s\n", e1.c_str());
  auto num = [](const otr::J &x) { return x.is_number() ? x.get<double>() : std::numeric_limits<double>::quiet_NaN(); };
  auto px = [&](const otr::J &x) {
    char b[32];
    double v = num(x);
    if(v != v) return std::string("-");
    std::snprintf(b, sizeof b, "%.4g", v);
    return std::string(b);
  };
  if(items.empty()) std::printf("  no intraday pattern in the last %d bar(s)\n", lookback);
  else {
    std::printf("  %-4s %-8s %-26s %-7s %-9s %6s %9s %9s %9s %9s  %s\n", "tf", "time", "pattern", "dir", "verdict", "score",
                "price", "level", "stop", "target", "phase");
    for(const auto &it : items) {
      const otr::J &stop = it.contains("stop") && !it["stop"].is_null() ? it["stop"] : it["pattern_stop"];
      const otr::J &tgt = it.contains("target") && !it["target"].is_null() ? it["target"] : it["pattern_target"];
      std::printf("  %-4s %-8s %-26s %-7s %-9s %6.2f %9s %9s %9s %9s  %s\n", it.value("tf", "").c_str(),
                  it.value("time", "").substr(11, 5).c_str(), it.value("name", "").c_str(), it.value("direction", "").c_str(),
                  it.value("verdict", "").c_str(), num(it["score"]), px(it["price"]).c_str(), px(it["level"]).c_str(),
                  px(stop).c_str(), px(tgt).c_str(), it.value("phase", "").c_str());
    }
  }
  std::printf("  candles (last 12 one minute bars): VWAP %s, hold %s, RVOL %s, higher lows %s\n", candles.value("vwap", "").c_str(),
              candles.value("hold", "").c_str(), candles.value("rvol", "").c_str(), candles.value("higher_lows", "").c_str());
  if(!a.has("no-daily")) {
    if(drecs.empty()) std::printf("  daily: no pattern on the last daily bar%s\n", ed.empty() ? "" : (" (" + ed + ")").c_str());
    for(const auto &r : drecs)
      std::printf("  daily %s %-26s %-7s price %s level %s stop %s target %s\n", r.value("time", "").substr(0, 10).c_str(),
                  r.value("name", "").c_str(), r.value("direction", "").c_str(), px(r["price"]).c_str(), px(r["level"]).c_str(),
                  px(r["pattern_stop"]).c_str(), px(r["pattern_target"]).c_str());
  }
  std::cout << "Not financial advice: OSA's pattern detectors on public market data; a pattern is a setup, not a promise.\n";
  return 0;
}

int cmd_scan(const Args &a) {
  const std::string what = a.pos.empty() ? "" : a.pos[0];
  if(what == "sip") return cmd_scan_sip(a);
  if(what == "swing") return cmd_scan_swing(a);
  if(what == "long") return cmd_scan_long(a);
  if(what != "cip")
    return fail("scan cip [PAIR ...] [--candidates N] [--no-book] [--source NAME] [--save] [--top N] [--json]  |  "
                "scan sip [TICKER ...] | --inputs DIR [--save] [--top N]  |  scan swing [TICKER ...] [--pool N]  |  scan long [TICKER ...] [--pool N]  (OCA's coins in play run; OSA's stocks in play run; OSA's TAM swing model; OSA's FAM long holds)");
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  oca::cip::Settings st;
  if(a.has("candidates")) st.candidates = std::max(0, std::atoi(a.get("candidates").c_str()));
  if(a.has("no-book")) st.book = false;
  std::vector<std::string> pairs;
  for(std::size_t i = 1; i < a.pos.size(); i++) {
    std::string p = a.pos[i];
    std::transform(p.begin(), p.end(), p.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    if(p.find('-') == std::string::npos) p += "-USD";
    pairs.push_back(p);
  }
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  scans::LiveCipSource live(rt, st.quotes, now, a.get("source"));
  scans::CipRunResult r = scans::cip_run(pairs, st, live, now, [](const std::string &m) { std::cerr << "cip: " << m << "\n"; });
  if(!r.analyzed) return fail("no coin could be analyzed");
  if(a.has("json") || a.has("record")) {   // OCA's rows with OCA's own keys (its CSV reports' columns)
    auto rows = [](const auto &v, bool coin) {
      nlohmann::ordered_json out = nlohmann::ordered_json::array();
      for(const auto &x : v) {
        const oca::py::Row *row;
        if constexpr(std::is_same_v<std::decay_t<decltype(x)>, oca::cip::Coin>) row = &x.r;
        else row = &x;
        (void)coin;
        out.push_back(nlohmann::ordered_json::parse(py_to_json(row->dumps()), nullptr, false));
      }
      return out;
    };
    nlohmann::ordered_json out = {{"schema", "ott_scan_cip/1"}, {"generated", r.generated}, {"universe", r.universe},
                                  {"analyzed", r.analyzed}, {"market_peak", r.market_peak}, {"failed", r.failed},
                                  {"daytrade", rows(r.daytrade, true)}, {"ranked", rows(r.ranked, true)},
                                  {"gainers", {{"1h", rows(r.gainers["1h"], false)}, {"4h", rows(r.gainers["4h"], false)},
                                               {"24h", rows(r.gainers["24h"], false)}}}};
    if(a.has("record"))   // keep the picks for the scoreboard (docs/review.md)
      if(int rc = cli::record_scan(out, root, a.has("json"))) return rc;
    if(a.has("json")) return emit_json(std::move(out));
  }
  const int top = a.has("top") ? std::max(1, std::atoi(a.get("top").c_str())) : 15;
  std::cout << "Coins in play " << r.generated << " ET: " << r.universe << " coins pass the screen, " << r.analyzed
            << " analyzed, " << r.failed.size() << " failed; market peak hours: " << r.market_peak << "\n\n";
  std::cout << "Day trade top " << r.daytrade.size() << " (OCA's day trade list; be out by " << st.flatten_time << " ET):\n";
  std::printf("  %-3s %-11s %5s %-9s %-10s %11s %11s %11s %11s %11s  %s\n", "#", "pair", "score", "risk", "entry", "buy",
              "add", "stop", "target 1", "target 2", "peak hours");
  for(const auto &c : r.daytrade)
    std::printf("  %-3s %-11s %5s %-9s %-10s %11s %11s %11s %11s %11s  %s\n", cell(c.r, "DT_Rank").c_str(),
                cell(c.r, "Product").c_str(), cell(c.r, "Day_Trade_Score").c_str(), cell(c.r, "Collapse_Risk").c_str(),
                cell(c.r, "Entry_Style").c_str(), cell(c.r, "Buy_Start").c_str(), cell(c.r, "Add_Price").c_str(),
                cell(c.r, "Stop_Exit").c_str(), cell(c.r, "Sell_Target_1").c_str(), cell(c.r, "Sell_Target_2").c_str(),
                cell(c.r, "Entry_Window").c_str());
  std::cout << "\nCandidates, best first (long and short; the swing plan):\n";
  std::printf("  %-11s %5s %-12s %-8s %-5s %11s %7s %7s %7s %11s %11s %11s  %s\n", "pair", "score", "action", "dir", "side",
              "close", "1h", "4h", "24h", "entry", "stop", "target 1", "reasons");
  int n = 0;
  for(const auto &c : r.ranked) {
    if(n++ >= top) break;
    std::printf("  %-11s %5s %-12s %-8s %-5s %11s %7s %7s %7s %11s %11s %11s  %s\n", cell(c.r, "Product").c_str(),
                cell(c.r, "CIP_Score").c_str(), cell(c.r, "Action").c_str(), cell(c.r, "Direction").c_str(),
                cell(c.r, "Side").c_str(), cell(c.r, "Close").c_str(), pct(c.r, "Change_1h").c_str(),
                pct(c.r, "Change_4h").c_str(), pct(c.r, "Change_24h").c_str(), cell(c.r, "Entry").c_str(),
                cell(c.r, "Stop").c_str(), cell(c.r, "Target_1").c_str(), cell(c.r, "Reasons").c_str());
  }
  for(const char *k : {"1h", "4h", "24h"}) {
    const auto &g = r.gainers[k];
    std::cout << "\nGainers " << k << ":";
    if(g.empty()) std::cout << " none";
    for(std::size_t i = 0; i < g.size() && i < 10; i++) std::cout << " " << cell(g[i], "Product") << " " << pct(g[i], "Change");
    std::cout << "\n";
  }
  for(const auto &f : r.failed) std::cout << "failed: " << f.first << ": " << f.second << "\n";
  if(a.has("save")) {
    std::string dir = platform::path_join(platform::path_join(platform::path_join(root, "scans"), "cip"), r.stamp);
    why = write_guard(dir);
    if(!why.empty()) return fail(why);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(dir), ec);
    for(const auto &kv : r.files) {
      std::ofstream f(std::filesystem::u8path(platform::path_join(dir, kv.first)), std::ios::binary);
      f << kv.second;
      if(!f) return fail("cannot write " + platform::path_join(dir, kv.first));
    }
    std::cout << "\nsaved " << r.files.size() << " files (OCA's report files) to " << dir << "\n";
  }
  if(a.has("events")) {
    std::vector<mgr::Event> ev;
    const std::string day = mgr::market_time(now).day();
    for(const auto &c : r.daytrade) {
      mgr::Event e;
      e.kind = "scan_hit";
      e.symbol = cell(c.r, "Product");
      e.key = "cip:" + e.symbol + ":" + day;
      e.title = e.symbol + " crypto day trade (CIP " + cell(c.r, "Day_Trade_Score") + ")";
      e.text = "buy " + cell(c.r, "Buy_Start") + ", add " + cell(c.r, "Add_Price") + ", stop " + cell(c.r, "Stop_Exit") +
               ", targets " + cell(c.r, "Sell_Target_1") + " / " + cell(c.r, "Sell_Target_2") + "; risk " +
               cell(c.r, "Collapse_Risk") + "; out by " + st.flatten_time + " ET";
      e.link = "ott cip " + e.symbol;
      e.cooldown_min = 24 * 60;
      ev.push_back(e);
    }
    if(int rc = put_events(a, ev, "scan cip")) return rc;
  }
  std::cout << "Not financial advice: OCA's method on public market data; you decide and place every trade.\n";
  return 0;
}

// watch: the manager's watchers (ott_manager/watchers.h; docs/manager.md) ---------------------------------------
// Each prints what it finds, or with --events FILE writes the events there for the manager to route.

bool watch_settings(const Args &a, mgr::WatchSettings &w) {
  std::string err;
  const std::string path = platform::path_join(platform::path_join(resolve_data_dir(a.get("data-dir")), "manager"), "watch.json");
  if(!mgr::load_watch_settings(path, w, &err)) {
    std::cerr << "ott: " << err << "\n";
    return false;
  }
  return true;
}

std::vector<std::string> watchlist_of(const std::string &root) {
  std::vector<std::string> out;
  std::ifstream f(std::filesystem::u8path(platform::path_join(root, "watchlist.txt")));
  std::string l;
  while(std::getline(f, l)) {
    auto h = l.find('#');
    if(h != std::string::npos) l = l.substr(0, h);
    l.erase(std::remove_if(l.begin(), l.end(), [](unsigned char ch) { return std::isspace(ch); }), l.end());
    l = upper(l);
    if(!l.empty() && std::find(out.begin(), out.end(), l) == out.end()) out.push_back(l);
  }
  return out;
}

// The symbols held in the tax records (<data>/tax/trades.csv: your real trades), for the news and earnings watchers
std::set<std::string> held_symbols(const std::string &root) {
  std::set<std::string> out;
  const std::string csv = platform::path_join(platform::path_join(root, "tax"), "trades.csv");
  std::error_code ec;
  if(!std::filesystem::exists(std::filesystem::u8path(csv), ec)) return out;
  std::vector<tax::Trade> trades;
  std::string err;
  tax::Book b;
  if(!tax::read_trades_csv(csv, trades, &err) || !tax::build_book(trades, tax::Settings(), b, &err)) return out;
  for(const auto &l : b.lots)
    if(l.qty > 1e-12) out.insert(l.underlying.empty() ? l.symbol : l.underlying);
  return out;
}

// watchlist: the watch lists (<data>/watchlist.txt is "default", the one the manager's watchers read; the others are
// <data>/watchlists/NAME.txt), with each symbol's last daily close, the change and the volume (--quotes)
std::string watchlist_file(const std::string &root, const std::string &name) {
  if(name.empty() || name == "default") return platform::path_join(root, "watchlist.txt");
  return platform::path_join(platform::path_join(root, "watchlists"), name + ".txt");
}

std::vector<std::string> watchlist_names(const std::string &root) {
  std::vector<std::string> out = {"default"};
  std::error_code ec;
  const auto dir = std::filesystem::u8path(platform::path_join(root, "watchlists"));
  if(std::filesystem::is_directory(dir, ec))
    for(const auto &e : std::filesystem::directory_iterator(dir, ec))
      if(e.path().extension() == ".txt" && e.path().stem().u8string() != "default") out.push_back(e.path().stem().u8string());
  std::sort(out.begin() + 1, out.end());
  return out;
}

int cmd_watchlist(const Args &a) {
  const std::string sub = a.pos.empty() ? "show" : a.pos[0];
  const std::string root = resolve_data_dir(a.get("data-dir")), name = a.get("list", "default");
  for(char ch : name)
    if(!std::isalnum(static_cast<unsigned char>(ch)) && ch != '_' && ch != '-') return fail("--list NAME: letters, digits, _ and - only");
  const std::string file = watchlist_file(root, name);
  std::string err;
  // the symbols of a list (as watchlist_of: comments and blanks dropped, upper case, no repeats)
  auto read_list = [&](const std::string &f) {
    std::vector<std::string> out;
    std::ifstream in(std::filesystem::u8path(f));
    std::string l;
    while(std::getline(in, l)) {
      auto h = l.find('#');
      if(h != std::string::npos) l = l.substr(0, h);
      l.erase(std::remove_if(l.begin(), l.end(), [](unsigned char ch) { return std::isspace(ch); }), l.end());
      l = upper(l);
      if(!l.empty() && std::find(out.begin(), out.end(), l) == out.end()) out.push_back(l);
    }
    return out;
  };
  if(sub == "lists") {
    if(a.has("json")) {
      nlohmann::ordered_json out = {{"schema", "ott_watchlists/1"}, {"lists", nlohmann::ordered_json::array()}};
      for(const auto &n : watchlist_names(root))
        out["lists"].push_back({{"name", n}, {"count", read_list(watchlist_file(root, n)).size()}, {"file", watchlist_file(root, n)}});
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    for(const auto &n : watchlist_names(root)) std::cout << n << "  (" << read_list(watchlist_file(root, n)).size() << ")  " << watchlist_file(root, n) << "\n";
    return 0;
  }
  if(sub == "add" || sub == "rm" || sub == "delete") {
    std::string why = write_guard(root);
    if(!why.empty()) return fail(why);
    std::vector<std::string> wl = read_list(file);
    if(sub == "delete") {
      if(name == "default") return fail("watchlist delete: the default list stays (rm its symbols instead)");
      std::error_code ec;
      if(!std::filesystem::remove(std::filesystem::u8path(file), ec)) return fail("no list " + name);
      std::cout << "deleted the " << name << " list\n";
      return 0;
    }
    if(a.pos.size() < 2) return fail("watchlist " + sub + " SYMBOL... [--list NAME]");
    for(std::size_t i = 1; i < a.pos.size(); i++) {
      std::string sym = upper(a.pos[i]);
      auto it = std::find(wl.begin(), wl.end(), sym);
      if(sub == "add" && it == wl.end()) wl.push_back(sym);
      if(sub == "rm" && it != wl.end()) wl.erase(it);
    }
    std::string text = "# OTT watch list" + std::string(name == "default" ? " (the manager's watchers read this one)" : ": " + name) + "\n";
    for(const auto &x : wl) text += x + "\n";
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(file).parent_path(), ec);
    if(!write_file_atomic(file, text, &err)) return fail(err);
    std::cout << name << ": " << wl.size() << " symbol(s)\n";
    return 0;
  }
  if(sub != "show") return fail("watchlist [show] [--list NAME] [--quotes] [--json] | add SYM... | rm SYM... | lists | delete --list NAME");
  const std::vector<std::string> wl = read_list(file);
  nlohmann::ordered_json out = {{"schema", "ott_watchlist/1"}, {"list", name}, {"file", file}, {"symbols", nlohmann::ordered_json::array()}};
  const bool quotes = a.has("quotes") || a.has("json");
  data::Sources src(sources_dir(a));
  std::unique_ptr<data::TlsTransport> net;
  std::unique_ptr<data::Http> http;
  data::BarCache cache;
  if(quotes && !wl.empty()) {
    if(!src.load(err)) return fail(err);
    src.set_keys(key_reader(a));
    net = std::make_unique<data::TlsTransport>();
    http = std::make_unique<data::Http>(*net);
    std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
    if(write_guard(cache_dir).empty()) cache.open(cache_dir, true, &err);
  }
  const std::int64_t now = wall_s();
  for(const auto &sym : wl) {
    nlohmann::ordered_json r = {{"symbol", sym}, {"crypto", data::is_crypto_pair(sym)}};
    if(quotes) {
      data::Router rt(src, *http, &cache);
      data::BarRequest q;
      q.symbol = sym;
      q.interval = "1d";
      q.from = now - 14 * 86400;
      q.to = now + 86400;
      std::vector<data::Bar> b;
      data::FetchNote note;
      data::Status st = rt.bars(q, b, note, a.get("source"), true);
      if(!st.ok || b.empty()) r["error"] = st.ok ? "no bars" : st.error;
      else {
        const data::Bar &l = b.back();
        r["time"] = data::iso_utc(l.t).substr(0, 10);
        r["last"] = l.c;
        r["volume"] = l.v;
        r["source"] = note.source;
        if(b.size() > 1 && b[b.size() - 2].c > 0) {
          r["prev_close"] = b[b.size() - 2].c;
          r["change_pct"] = (l.c / b[b.size() - 2].c - 1) * 100;
        }
        nlohmann::ordered_json closes = nlohmann::ordered_json::array();
        for(std::size_t i = b.size() > 10 ? b.size() - 10 : 0; i < b.size(); i++) closes.push_back(b[i].c);
        r["closes"] = closes;
      }
    }
    out["symbols"].push_back(r);
  }
  if(a.has("json")) {
    std::cout << out.dump(1) << "\n";
    return 0;
  }
  std::cout << name << " (" << file << "): " << wl.size() << " symbol(s)\n";
  for(const auto &r : out["symbols"]) {
    std::cout << "  " << r["symbol"].get<std::string>();
    if(r.contains("last")) std::printf("  %s  %+.2f%%  vol %.0f", px(static_cast<Price>(std::llround(r["last"].get<double>() * ooa::kPriceScale))).c_str(),
                                       r.value("change_pct", 0.0), r["volume"].get<double>());
    if(r.contains("error")) std::cout << "  (" << r["error"].get<std::string>() << ")";
    std::cout << "\n";
  }
  return 0;
}

int cmd_watch(const Args &a) {
  const std::string what = a.pos.empty() ? "" : a.pos[0];
  if(what != "gainers" && what != "prices" && what != "news" && what != "earnings" && what != "halts" && what != "options")
    return fail("watch gainers [--crypto] | prices | news | earnings | halts | options | positions | wash  [--events FILE]  (the "
                "process manager's watchers; docs/manager.md)");
  mgr::WatchSettings w;
  if(!watch_settings(a, w)) return 1;
  const std::string root = resolve_data_dir(a.get("data-dir"));
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) return fail(err);
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  const std::int64_t now = wall_s();
  const mgr::MarketTime mt = mgr::market_time(now);
  if(what == "gainers") {
    const std::vector<std::string> wl = watchlist_of(root);
    std::set<std::string> watched(wl.begin(), wl.end());
    for(const auto &h : held_symbols(root)) watched.insert(h);
    data::Router rt(src, http);
    data::FetchNote note;
    data::Table t;
    if(a.has("crypto")) {
      data::Status st = rt.table("market_products", {{"product_type", "SPOT"}}, t, note, a.get("source"));
      if(!st.ok) return fail("crypto movers: " + st.error);
      if(t.rows.empty() || t.rows[0].empty()) return fail("crypto movers: an empty answer");
      return put_events(a, mgr::crypto_mover_events(t.rows[0][0], w, mt.day(), watched), "crypto movers");
    }
    data::Status st = rt.table("stock_screener", {}, t, note, a.get("source"));
    if(!st.ok) return fail("gainers: the Nasdaq screen: " + st.error);
    // the company names for the news watcher's headline match (<data>/manager/names.tsv, once a day)
    const std::string names = platform::path_join(platform::path_join(root, "manager"), "names.tsv");
    std::error_code ec;
    auto age = std::filesystem::exists(std::filesystem::u8path(names), ec)
                   ? std::filesystem::file_time_type::clock::now() - std::filesystem::last_write_time(std::filesystem::u8path(names), ec)
                   : std::chrono::hours(48);
    if(age > std::chrono::hours(20) && write_guard(root).empty()) {
      std::string o = "symbol\tname\n";
      for(const auto &r : t.rows)
        if(r.size() > 1) {
          std::string n = mgr::short_company_name(r[1]);
          if(!n.empty()) o += r[0] + "\t" + n + "\n";
        }
      std::filesystem::create_directories(std::filesystem::u8path(platform::path_join(root, "manager")), ec);
      std::string werr;
      if(!write_file_atomic(names, o, &werr)) std::cerr << "watch gainers: " << werr << "\n";
    }
    return put_events(a, mgr::gainer_events(t, w, mt.day(), watched), "gainers (" + std::to_string(t.rows.size()) + " stocks screened)");
  }
  if(what == "halts") {   // Nasdaq's trade halts today: every one, the watched and held high
    const std::vector<std::string> wl = watchlist_of(root);
    std::set<std::string> watched(wl.begin(), wl.end());
    for(const auto &h : held_symbols(root)) watched.insert(h);
    data::Router rt(src, http);
    data::FetchNote note;
    data::Table t;
    data::Status st = rt.table("halts", {}, t, note, a.get("source"));
    if(!st.ok) return fail("halts: " + st.error);
    return put_events(a, mgr::halt_events(t, watched, mt.day()), "halts (" + std::to_string(t.rows.size()) + " today)");
  }
  if(what == "options") {   // the watch list's and the holdings' option chains: IV jumps, unusual flow
    std::set<std::string> syms, held;
    for(const auto &s : watchlist_of(root))
      if(!data::is_crypto_pair(s)) syms.insert(s);
    for(const auto &s : held_symbols(root))
      if(!data::is_crypto_pair(s) && s.find('-') == std::string::npos && s.size() <= 6) syms.insert(s), held.insert(s);
    if(a.has("symbol")) syms = {upper(a.get("symbol"))};
    if(syms.empty()) return put_events(a, {}, "options (no stocks on the watch list or held)");
    if(!(mt.trading_day && mt.session == mgr::Session::Regular) && !a.has("symbol"))
      return put_events(a, {}, "options (the market is closed)");
    // the day's first at-the-money IV of each symbol: <data>/manager/iv_base.json {"day", "iv": {SYM: points}}
    const std::string base_file = platform::path_join(platform::path_join(root, "manager"), "iv_base.json");
    nlohmann::json base = nlohmann::json::object();
    {
      std::ifstream f(base_file);
      if(f) base = nlohmann::json::parse(f, nullptr, false);
      if(!base.is_object() || base.value("day", "") != mt.day()) base = {{"day", mt.day()}, {"iv", nlohmann::json::object()}};
    }
    data::Router rt(src, http);
    std::vector<mgr::Event> ev;
    bool changed = false;
    for(const auto &sym : syms) {
      data::Table chain;
      data::FetchNote n;
      data::Status st = rt.table("option_chain", {{"symbol", sym}}, chain, n, a.get("source"));
      if(!st.ok) {
        std::cerr << "watch options: " << sym << ": " << st.error << "\n";
        continue;
      }
      std::string exp;
      const double iv = mgr::atm_iv(chain, mt.day(), w.iv_min_days, &exp);
      if(iv > 0) {
        if(!base["iv"].contains(sym)) base["iv"][sym] = iv, changed = true;
        auto e = mgr::iv_events(sym, iv, base["iv"][sym].get<double>(), w, mt.day(), held.count(sym) > 0);
        ev.insert(ev.end(), e.begin(), e.end());
      }
      auto f = mgr::flow_events(sym, chain, w, mt.day(), held.count(sym) > 0);
      ev.insert(ev.end(), f.begin(), f.end());
    }
    if(changed && write_guard(root).empty()) {
      std::error_code ec;
      std::filesystem::create_directories(std::filesystem::u8path(platform::path_join(root, "manager")), ec);
      std::string werr;
      if(!write_file_atomic(base_file, base.dump(1) + "\n", &werr)) std::cerr << "watch options: " << werr << "\n";
    }
    return put_events(a, ev, "options (" + std::to_string(syms.size()) + " stocks)");
  }
  if(what == "earnings") {
    std::vector<std::string> wl = watchlist_of(root);
    std::set<std::string> watched(wl.begin(), wl.end()), held = held_symbols(root);
    if(watched.empty() && held.empty()) return put_events(a, {}, "earnings (no watch list or holdings)");
    const std::string file = platform::path_join(platform::path_join(root, "ref"), "earnings.tsv");
    data::Table t = mgr::read_tsv(file);
    std::string from = "the jobs' " + file;
    if(t.rows.empty()) {   // no standalone data jobs: ask the source for the days needed
      data::Router rt(src, http);
      data::FetchNote note;
      std::int64_t to = now + static_cast<std::int64_t>(w.earnings_days + 1) * 86400;
      data::Status st = rt.table("earnings", {{"from", mt.day()}, {"to", data::iso_utc(to).substr(0, 10)}}, t, note);
      if(!st.ok) {
        std::cout << "earnings: no dates (" << st.error << "); the earnings dates need the finnhub key or the data jobs\n";
        return put_events(a, {}, "earnings");
      }
      from = note.source;
    }
    std::cout << "earnings dates from " << from << "\n";
    return put_events(a, mgr::earnings_events(t, watched, held, w, mt.day()), "earnings");
  }
  std::vector<std::string> wl = watchlist_of(root);
  data::BarCache cache;
  std::string cache_dir = platform::path_join(platform::path_join(root, "cache"), "bars");
  std::string why = write_guard(cache_dir);
  if(!why.empty()) return fail(why);
  if(!cache.open(cache_dir, true, &err)) return fail(err);
  data::Router rt(src, http, &cache);
  std::vector<mgr::Event> ev;
  int problems = 0;
  if(what == "prices") {
    const bool stock_hours = mt.trading_day && mt.session != mgr::Session::Closed;
    std::map<std::string, double> last;   // the latest close of each symbol read
    auto bars_of = [&](const std::string &sym, std::vector<data::Bar> &out) {
      data::BarRequest q;
      q.symbol = sym;
      q.interval = "5m";
      q.to = now + 60;
      q.from = now - 6 * 3600;
      data::FetchNote n;
      data::Status st = rt.bars(q, out, n, a.get("source"), true);
      if(!st.ok) {
        std::cerr << "watch prices: " << sym << ": " << st.error << "\n";
        problems++;
        return false;
      }
      if(!out.empty()) last[sym] = out.back().c;
      return true;
    };
    // the watch list: moves and volume spikes (stocks in the sessions, crypto any time)
    for(const auto &sym : wl) {
      if(!data::is_crypto_pair(sym) && !stock_hours) continue;
      std::vector<data::Bar> b;
      if(bars_of(sym, b)) {
        auto e = mgr::bar_events(sym, b, w, now);
        ev.insert(ev.end(), e.begin(), e.end());
      }
    }
    // the price alerts (ott alert add): checked on the latest price, fired once (as `ott alert check` does)
    Workspace ws;
    ws.root = root;
    std::vector<Alert> alerts;
    if(!load_alerts(ws.alerts_csv(), alerts, &err)) return fail(err);
    bool any = false;
    for(const auto &x : alerts) any = any || x.state == "active";
    if(any) {
      for(const auto &x : alerts) {
        if(x.state != "active" || last.count(x.symbol)) continue;
        if(!data::is_crypto_pair(x.symbol) && !stock_hours) continue;
        std::vector<data::Bar> b;
        bars_of(x.symbol, b);
      }
      platform::FileLock lock;
      if(!ensure_dirs(ws, &err)) return fail(err);
      if(!lock.acquire(ws.lock_file(), true, &err)) return fail(err);
      if(!load_alerts(ws.alerts_csv(), alerts, &err)) return fail(err);   // again, under the lock
      auto fired = check_alerts(alerts, [&](const std::string &sym, Price &p) {
        auto it = last.find(sym);
        if(it == last.end()) return false;
        p = static_cast<Price>(std::llround(it->second * ooa::kPriceScale));
        return true;
      }, ooa::SimClock::system_wall());
      if(!fired.empty() && !save_alerts(ws.alerts_csv(), alerts, &err)) return fail(err);
      for(std::size_t i : fired) {
        const Alert &x = alerts[i];
        mgr::Event e;
        e.kind = "price";
        e.symbol = x.symbol;
        e.key = "price:alert:" + std::to_string(x.id) + ":" + x.created;
        e.title = x.symbol + " " + x.op + " " + px(x.level) + " (now " + px(x.fired_price) + ")";
        e.text = "price alert #" + std::to_string(x.id) + " fired; it stays fired until removed (ott alert rm " + std::to_string(x.id) + ")";
        e.link = data::is_crypto_pair(x.symbol) ? "ott cip " + x.symbol : "ott plan " + x.symbol;
        e.priority = "high";
        e.cooldown_min = 7 * 24 * 60;
        ev.push_back(e);
      }
    }
    if(wl.empty() && !any) std::cout << "watch prices: no watch list (" << platform::path_join(root, "watchlist.txt")
                                     << ") and no price alerts (ott alert add)\n";
    int rc = put_events(a, ev, "prices");
    return rc ? rc : (problems && ev.empty() && problems >= static_cast<int>(wl.size()) && !wl.empty() ? 1 : 0);
  }
  // news: the watch list's and the holdings' stocks: SEC filings, Yahoo's headlines, Finnhub's company news (keyed)
  std::set<std::string> syms;
  for(const auto &s : wl)
    if(!data::is_crypto_pair(s)) syms.insert(s);
  for(const auto &s : held_symbols(root))
    if(!data::is_crypto_pair(s) && s.find('-') == std::string::npos && s.size() <= 6) syms.insert(s);
  if(syms.empty()) return put_events(a, {}, "news (no stocks on the watch list or held)");
  std::map<std::string, std::string> names_of;   // from the gainers job's names.tsv
  {
    data::Table nt = mgr::read_tsv(platform::path_join(platform::path_join(root, "manager"), "names.tsv"));
    for(const auto &r : nt.rows)
      if(r.size() > 1 && syms.count(r[0])) names_of[r[0]] = r[1];
  }
  const std::string prev = mgr::previous_day(mt.day());
  bool sec_off = false;
  for(const auto &sym : syms) {
    data::Table f;
    data::FetchNote n;
    if(!sec_off) {
      data::Status st = rt.table("filings", {{"symbol", sym}, {"limit", "10"}}, f, n, "sec_edgar");
      if(st.ok) {
        auto e = mgr::filing_events(sym, f, mt.day(), prev);
        ev.insert(ev.end(), e.begin(), e.end());
      } else if(st.unsupported || st.error.find("User-Agent") != std::string::npos) {
        std::cerr << "watch news: SEC filings off: " << st.error << "\n";
        sec_off = true;
      } else {
        std::cerr << "watch news: " << sym << " filings: " << st.error << "\n";
      }
    }
    data::Table all;
    all.columns = {"time", "symbol", "title", "link", "source"};
    for(const char *s : {"yahoo_news", "finnhub"}) {
      data::Table t;
      data::FetchNote n2;
      data::Status st = rt.table("news", {{"symbol", sym}}, t, n2, s);
      if(st.ok) all.rows.insert(all.rows.end(), t.rows.begin(), t.rows.end());
      else if(!st.unsupported) std::cerr << "watch news: " << sym << " " << s << ": " << st.error << "\n";
    }
    auto e = mgr::news_events(all, w, now, names_of);
    ev.insert(ev.end(), e.begin(), e.end());
  }
  return put_events(a, ev, "news (" + std::to_string(syms.size()) + " stocks)");
}

// watch positions: the virtual account's positions on the data's marks
int cmd_watch_positions(const Args &a, Ctx &c) {
  mgr::WatchSettings w;
  if(!watch_settings(a, w)) return 1;
  {
    std::string err;
    OrderLog log;
    std::vector<CryptoOrder> corders;
    std::vector<std::pair<Timestamp, std::uint64_t>> ccancels;
    if(!load_order_log(c.ws, log, &err) || !load_crypto_log(c.ws, corders, ccancels, &err)) return fail(err);
    if(log.orders.empty() && corders.empty()) return put_events(a, {}, "positions (no virtual orders yet)");
  }
  std::vector<mgr::PositionInfo> pos;
  std::string today;
  auto money = [](Price p) { return static_cast<double>(p) / ooa::kPriceScale; };
  int rc = 0;
  OrderLog olog;
  std::string oerr;
  if(load_order_log(c.ws, olog, &oerr) && !olog.orders.empty())
    rc = rebuild(c, [&](ooa::Session &s) {
    today = ooa::eastern_iso(s.now()).substr(0, 10);
    for(const auto &p : s.positions()) {
      mgr::PositionInfo x;
      x.qty = static_cast<double>(p.qty);
      x.cost = std::fabs(money(p.basis));
      x.unrealized = money(p.unrealized);
      x.mark = money(p.mark.price);
      x.symbol = p.instrument.size() > 2 ? p.instrument.substr(2) : p.instrument;
      x.kind = p.instrument.rfind("O:", 0) == 0 ? "option" : "stock";
      ooa::OccSymbol occ;
      if(x.kind == "option" && classify(x.symbol, &occ) == AssetKind::Option) {
        char d[16];
        std::snprintf(d, sizeof(d), "%04d-%02d-%02d", occ.expiry.year, occ.expiry.month, occ.expiry.day);
        x.expiry = d;
        if(p.qty < 0 && c.store_open) {
          auto u = c.store.underlying_at(occ.root, s.now());
          if(u) {
            const double spot = money(record_price(*u)), k = static_cast<double>(occ.strike_milli) / 1000.0;
            x.short_option_itm = occ.right == ooa::OptionRight::Call ? spot > k : spot < k;
          }
        }
      }
      pos.push_back(x);
    }
  });
  if(rc != 0 && rc != 2) return rc;
  int rc2 = rebuild_crypto(c, [&](CryptoSession &s) {
    if(today.empty()) today = ooa::eastern_iso(s.now()).substr(0, 10);
    for(const auto &p : s.positions()) {
      mgr::PositionInfo x;
      x.symbol = p.symbol;
      x.kind = p.kind;
      x.qty = static_cast<double>(p.qty) / 1e8;
      x.mark = money(p.mark);
      x.unrealized = money(p.unrealized);
      x.cost = std::fabs(x.qty * money(p.avg_price));
      if(p.leverage > 0 && x.cost > 0) x.cost /= p.leverage;   // a future's risk is its margin
      x.liq_price = money(p.liq_price);
      pos.push_back(x);
    }
  });
  if(rc2 != -1 && rc2 != 0 && rc2 != 2) return rc2;
  if(today.empty()) today = ooa::eastern_iso(ooa::SimClock::system_wall()).substr(0, 10);
  return put_events(a, mgr::position_events(pos, w, today), "positions (" + std::to_string(pos.size()) + " open)");
}

// alerts ----------------------------------------------------------------------------------------------------------

int cmd_alert(const Args &a, Ctx &c) {
  std::string err;
  std::string sub = a.pos.empty() ? "list" : a.pos[0];
  std::vector<Alert> alerts;
  if(!load_alerts(c.ws.alerts_csv(), alerts, &err)) return fail(err);
  auto show = [](const Alert &x) {
    std::printf("  #%-3d %-22s %-5s %12s  %-6s set %s%s%s\n", x.id, x.symbol.c_str(), x.op.c_str(), px(x.level).c_str(),
                x.state.c_str(), x.created.c_str(), x.state == "fired" ? (", fired " + x.fired_time + " at ").c_str() : "",
                x.state == "fired" ? px(x.fired_price).c_str() : "");
  };
  if(sub == "list" && a.has("json")) {
    nlohmann::ordered_json out = {{"schema", "ott_price_alerts/1"}, {"alerts", nlohmann::ordered_json::array()}};
    for(const Alert &x : alerts)
      out["alerts"].push_back({{"id", x.id}, {"symbol", x.symbol}, {"op", x.op}, {"level", dollars(x.level)}, {"state", x.state},
                               {"created", x.created}, {"fired_time", x.fired_time}, {"fired_price", dollars(x.fired_price)}});
    std::cout << out.dump(1) << "\n";
    return 0;
  }
  if(sub == "list") {
    if(alerts.empty()) std::cout << "no alerts\n";
    for(const Alert &x : alerts) show(x);
    return 0;
  }
  if(!ensure_dirs(c.ws, &err)) return fail(err);
  if(sub == "add") {
    if(a.pos.size() < 2 || a.has("above") == a.has("below")) return fail("alert add SYMBOL --above P|--below P");
    Alert x;
    x.id = next_alert_id(alerts);
    x.symbol = upper(a.pos[1]);
    x.op = a.has("above") ? "above" : "below";
    if(!ooa::parse_money(a.get(x.op), x.level) || x.level <= 0) return fail("bad --" + x.op + " price");
    x.created = ooa::eastern_iso(ooa::SimClock::system_wall());
    alerts.push_back(x);
    if(!save_alerts(c.ws.alerts_csv(), alerts, &err)) return fail(err);
    std::cout << "alert #" << x.id << ": " << x.symbol << " " << x.op << " " << px(x.level) << "\n";
    return 0;
  }
  if(sub == "rm") {
    if(a.pos.size() < 2) return fail("alert rm ID");
    int id = std::atoi(a.pos[1].c_str());
    auto it = std::find_if(alerts.begin(), alerts.end(), [&](const Alert &x) { return x.id == id; });
    if(it == alerts.end()) return fail("no alert #" + a.pos[1]);
    alerts.erase(it);
    if(!save_alerts(c.ws.alerts_csv(), alerts, &err)) return fail(err);
    std::cout << "removed alert #" << id << "\n";
    return 0;
  }
  if(sub == "check") {
    if(!need_store(c, err)) return fail(err);
    Timestamp at;
    if(!at_opt(a, c, at)) return fail("bad --at");
    auto fired = check_alerts(alerts, [&](const std::string &sym, Price &p) {
      auto r = latest(c, sym, at);
      if(!r) return false;
      p = record_price(*r);
      return true;
    }, at);
    if(!save_alerts(c.ws.alerts_csv(), alerts, &err)) return fail(err);
    std::cout << fired.size() << " alert(s) fired at " << ooa::eastern_iso(at) << " ET\n";
    for(std::size_t i : fired) show(alerts[i]);
    return 0;
  }
  return fail("alert add|list|rm|check");
}

// docs: the bundled manual (docs/html/index.html, PLAN.md phase 8), found from the program's own path as
// repo_data_dir: the source tree (cpp/bin/../../docs), a package (bin/../share/ott/docs) or a flat folder
std::string docs_index(const char *argv0) {
  std::string self = argv0 ? argv0 : "";
  if(self.find('/') == std::string::npos && self.find('\\') == std::string::npos) self = platform::find_program(self);
  if(self.empty()) return "";
  std::error_code ec;
  std::filesystem::path bin = std::filesystem::absolute(std::filesystem::u8path(self), ec).parent_path();
  for(const auto &c : {bin / ".." / ".." / "docs", bin / ".." / "share" / "ott" / "docs", bin / ".." / "docs"}) {
    std::filesystem::path f = c / "html" / "index.html";
    if(std::filesystem::exists(f, ec)) return std::filesystem::weakly_canonical(f, ec).u8string();
  }
  return "";
}

int cmd_docs(const Args &a, const char *argv0) {
  const std::string f = docs_index(argv0);
  if(f.empty()) {
    std::cerr << "ott docs: the manual (docs/html/index.html) is not next to this program; it is online at "
                 "https://ocacore.com/tools/docs/\n";
    return 1;
  }
  std::cout << f << "\n";
  if(a.has("path")) return 0;
  std::string err;
#ifdef _WIN32
  std::vector<std::string> open = {"explorer.exe", f};
  const std::string sink = "NUL";
#elif defined(__APPLE__)
  std::vector<std::string> open = {"open", f};
  const std::string sink = "/dev/null";
#else
  std::vector<std::string> open = {"xdg-open", f};
  const std::string sink = "/dev/null";
#endif
  long pid = 0;
  if(!platform::spawn_detached(open, sink, &pid, &err)) {
    std::cerr << "ott docs: cannot start " << open[0] << " (" << err << "); open the file above in a browser\n";
    return 1;
  }
  return 0;
}

// tax: lots, wash sales, the estimate, harvesting, the guard, Form 8949 (ott_tax/tax.h; docs/tax.md) ------------------

// The repo's reviewed data folder (data/tax) from the program's own path, as python_dir
std::string repo_data_dir(const char *argv0) {
  std::string self = argv0 ? argv0 : "";
  if(self.find('/') == std::string::npos && self.find('\\') == std::string::npos) self = platform::find_program(self);
  if(self.empty()) return "";
  std::error_code ec;
  std::filesystem::path bin = std::filesystem::absolute(std::filesystem::u8path(self), ec).parent_path();
  for(const auto &c : {bin / ".." / ".." / "data", bin / ".." / "data", bin / ".." / "share" / "ott" / "data"})
    if(std::filesystem::exists(c / "tax" / "replacements.json", ec)) return std::filesystem::weakly_canonical(c, ec).u8string();
#ifdef OTT_SOURCE_DATA
  // a build whose programs went elsewhere (-DOTT_BIN_DIR): the source tree's data folder
  if(std::filesystem::exists(std::filesystem::u8path(OTT_SOURCE_DATA) / "tax" / "replacements.json", ec))
    return std::filesystem::weakly_canonical(std::filesystem::u8path(OTT_SOURCE_DATA), ec).u8string();
#endif
  return "";
}

std::string money0(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%s$%.2f", v < 0 ? "-" : "", std::fabs(v));
  return b;
}
std::string qtxt(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.8f", q);
  std::string s = b;
  while(!s.empty() && s.back() == '0') s.pop_back();
  if(!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

struct TaxCtx {
  std::string root, dir, repo;
  tax::Profile profile;
  tax::Tables tables;
  std::map<std::string, std::vector<std::string>> replacements;
  std::vector<tax::Trade> trades;
  std::vector<std::string> notes;
  tax::Book book;
  std::map<std::string, double> prices;
  tax::Day today = 0;
  std::string trades_csv() const { return platform::path_join(dir, "trades.csv"); }
  std::string profile_json() const { return platform::path_join(dir, "profile.json"); }
};

// Last closes for the open lots with no price given (stocks, funds, crypto; options need --price)
void tax_fetch_prices(const Args &a, TaxCtx &t, const std::set<std::string> &want) {
  data::Sources src(sources_dir(a));
  std::string err;
  if(!src.load(err)) {
    std::cerr << "ott: prices: " << err << "\n";
    return;
  }
  src.set_keys(key_reader(a));
  data::TlsTransport net;
  data::Http http(net);
  data::Router rt(src, http);
  const std::int64_t now =
      std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  for(const std::string &sym : want) {
    std::string u;
    char r;
    if(tax::occ_parts(sym, u, r)) {
      std::cerr << "  " << sym << ": an option; give its price with --price " << sym << "=P\n";
      continue;
    }
    data::BarRequest q;
    q.symbol = sym;
    q.interval = "1d";
    q.to = now + 60;
    q.from = now - 10 * 86400;
    std::vector<data::Bar> out;
    data::FetchNote n;
    data::Status st = rt.bars(q, out, n, a.get("source"));
    if(st.ok && !out.empty()) t.prices[sym] = out.back().c;
    else std::cerr << "  " << sym << ": no price (" << st.error << ")\n";
  }
}

int tax_load(const Args &a, const char *argv0, TaxCtx &t, bool need_tables) {
  std::string err;
  t.root = resolve_data_dir(a.get("data-dir"));
  t.dir = platform::path_join(t.root, "tax");
  t.repo = repo_data_dir(argv0);
  if(!tax::load_profile(t.profile_json(), t.profile, &err)) return fail(err);
  if(a.has("year")) t.profile.year = std::atoi(a.get("year").c_str());
  if(a.has("status")) t.profile.status = a.get("status");
  if(a.has("method")) t.profile.settings.method = a.get("method");
  if(!tax::valid_status(t.profile.status)) return fail("tax: --status single|mfj|mfs|hoh");
  // the wash sale groups and replacements: the data folder's own copy first, else the repo's
  std::string rp = platform::path_join(t.dir, "replacements.json");
  std::error_code ec;
  if(!std::filesystem::exists(std::filesystem::u8path(rp), ec) && !t.repo.empty())
    rp = platform::path_join(platform::path_join(t.repo, "tax"), "replacements.json");
  if(std::filesystem::exists(std::filesystem::u8path(rp), ec) &&
     !tax::load_replacements(rp, t.profile.settings, t.replacements, &err))
    return fail(err);
  if(need_tables) {
    std::string tp = a.get("tables");
    const std::string y = std::to_string(t.profile.year);
    if(tp.empty()) {
      tp = platform::path_join(platform::path_join(t.dir, y), "federal.json");
      if(!std::filesystem::exists(std::filesystem::u8path(tp), ec) && !t.repo.empty())
        tp = platform::path_join(platform::path_join(platform::path_join(t.repo, "tax"), y), "federal.json");
    }
    if(!tax::load_tables(tp, t.tables, &err)) return fail(err + " (the " + y + " tables: data/tax/" + y + "/federal.json)");
  }
  // year-end prices for Section 1256 contracts: <data>/tax/marks.csv "year,symbol,price"
  {
    std::ifstream f(platform::path_join(t.dir, "marks.csv"));
    std::string line;
    while(std::getline(f, line)) {
      auto v = split_list(line);
      if(v.size() >= 3 && std::isdigit(static_cast<unsigned char>(v[0][0])))
        t.profile.settings.marks[std::atoi(v[0].c_str())][upper(v[1])] = std::atof(v[2].c_str());
    }
  }
  // the trades: <data>/tax/trades.csv (or --trades FILE), and with --virtual the virtual trader's journals
  std::string tf = a.has("trades") ? a.get("trades") : t.trades_csv();
  if(std::filesystem::exists(std::filesystem::u8path(tf), ec)) {
    if(!tax::read_trades_csv(tf, t.trades, &err)) return fail(err);
  } else if(a.has("trades")) {
    return fail("no " + tf);
  }
  if(a.has("virtual")) {
    Workspace ws;
    ws.root = t.root;
    for(int crypto = 0; crypto < 2; crypto++) {
      const std::string j = crypto ? ws.crypto_journal() : ws.journal();
      if(std::filesystem::exists(std::filesystem::u8path(j), ec) &&
         !tax::read_virtual_journal(j, crypto != 0, t.trades, t.notes, &err))
        return fail(err);
    }
  }
  if(!tax::build_book(t.trades, t.profile.settings, t.book, &err)) return fail(err);
  // a broker's own realized gain / loss rows (ott tax import-chase ... realized): they replace that account's sales
  if(!cli::tax_apply_realized(t.dir, t.profile.settings, t.book, err)) return fail(err);
  // today
  t.today = 0;
  if(a.has("date") && !tax::parse_date(a.get("date"), t.today)) return fail("bad --date (YYYY-MM-DD)");
  if(!t.today && !tax::parse_date(ooa::eastern_iso(ooa::SimClock::system_wall()), t.today))   // today, Eastern
    return fail("cannot read today's date");
  // prices: --prices FILE, --price SYM=P,SYM=P, then --fetch for the rest
  if(a.has("prices") && !tax::read_prices(a.get("prices"), t.prices, &err)) return fail(err);
  for(const std::string &kv : split_list(a.get("price"))) {
    auto eq = kv.find('=');
    if(eq == std::string::npos) {
      if(!a.pos.empty() && a.pos[0] == "methods") continue;   // methods' own --price P
      return fail("--price SYM=P[,SYM=P...]");
    }
    t.prices[upper(kv.substr(0, eq))] = std::atof(kv.substr(eq + 1).c_str());
  }
  if(a.has("fetch")) {
    std::set<std::string> want;
    for(const tax::Lot &l : t.book.lots)
      if(l.qty > 1e-9 && !t.prices.count(l.symbol)) want.insert(l.symbol);
    if(!want.empty()) tax_fetch_prices(a, t, want);
  }
  return 0;
}

void tax_flags(const TaxCtx &t, int year) {
  bool any = false;
  for(const tax::Flag &f : t.book.flags) {
    if(year && tax::year_of(f.day) != year) continue;
    if(!any) std::cout << "\nFlags (check these with your broker's statement):\n";
    any = true;
    std::cout << "  " << tax::date_text(f.day) << " " << f.symbol << ": " << f.text << "\n";
  }
  for(const std::string &n : t.notes) std::cout << "  note: " << n << "\n";
}

const char *kTaxDisclaimer = "Planning estimate only, not tax advice: your 1099-B / 1099-DA and a tax professional have the final word.\n";

int cmd_tax(const Args &a, const char *argv0) {
  const std::string sub = a.pos.empty() ? "help" : a.pos[0];
  if(sub == "help" || a.has("help")) {
    std::cout <<
        "usage: ott tax import FILE.csv [--replace]     trades in: date,account,symbol,action,qty,price,fees,kind\n"
        "       ott tax lots [--all] [--symbol S]       open lots: basis, gain today, days to long term\n"
        "       ott tax report [--year Y] [--account A] realized gains: short / long term, 1256, wash sales, flags\n"
        "       ott tax estimate [--year Y]             federal (brackets, 0/15/20%, NIIT), state, loss limit, carryforward\n"
        "       ott tax harvest [--mode st|all|amount] [--amount N]  lots to sell or trim for a loss; wash windows\n"
        "       ott tax wash SYMBOL                     the wash sale guard: is a buy today a wash sale? first safe day\n"
        "       ott tax wash --all [--events FILE]      every recent loss's wash window (the manager's wash job)\n"
        "       ott tax methods SYMBOL QTY --price P    the lots a sale closes under FIFO / LIFO / HIFO / LOFO\n"
        "       ott tax 8949 [--year Y] [--out FILE]    Form 8949 / 6781 rows as CSV (wash sale code W)\n"
        "       ott tax profile [--status S --other-income N --state-rate R ...]  the filing profile\n"
        "       ott tax import-chase FILE.csv --account chase|chase_ira [--ira]  a Chase activity or realized gain / loss CSV\n"
        "       ott tax pnl [--by-account] [--csv FILE]  realized this year and unrealized now, by ticker\n"
        "       ott tax harvest --rank eps [--target-net -3000] [--eps FILE | --eps-value SYM=X,.. | --fetch-eps]\n"
        "                                               sell or trim from the weakest EPS to a net realized target\n"
        "options: --virtual (add the virtual trader's fills)  --trades FILE  --tables FILE  --date YYYY-MM-DD\n"
        "         --prices FILE (symbol,price)  --price SYM=P,SYM=P  --fetch (last close from the data sources)\n"
        "         --method fifo|lifo|hifo|lofo  --status single|mfj|mfs|hoh  --data-dir DIR\n"
        << kTaxDisclaimer;
    return a.has("help") || sub == "help" ? 0 : 1;
  }
  std::string err;
  if(sub == "import") {
    if(a.pos.size() < 2) return fail("tax import FILE.csv [--replace]");
    TaxCtx t;
    t.root = resolve_data_dir(a.get("data-dir"));
    t.dir = platform::path_join(t.root, "tax");
    std::string why = write_guard(t.dir);
    if(!why.empty()) return fail(why);
    std::vector<tax::Trade> in, have;
    if(!tax::read_trades_csv(a.pos[1], in, &err)) return fail(err);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(t.dir), ec);
    if(!a.has("replace") && std::filesystem::exists(std::filesystem::u8path(t.trades_csv()), ec) &&
       !tax::read_trades_csv(t.trades_csv(), have, &err))
      return fail(err);
    // an exact repeat of a trade already there is skipped (the same file imported twice)
    auto key = [](const tax::Trade &x) {
      return tax::date_text(x.date) + "|" + x.account + "|" + x.symbol + "|" + x.action + "|" + qtxt(x.qty) + "|" +
             qtxt(x.price) + "|" + qtxt(x.fees);
    };
    std::multiset<std::string> seen;
    for(const auto &x : have) seen.insert(key(x));
    int added = 0, skipped = 0;
    for(const auto &x : in) {
      auto it = seen.find(key(x));
      if(it != seen.end()) {
        seen.erase(it);
        skipped++;
        continue;
      }
      have.push_back(x);
      added++;
    }
    std::stable_sort(have.begin(), have.end(), [](const tax::Trade &x, const tax::Trade &y) { return x.date < y.date; });
    if(!tax::write_trades_csv(t.trades_csv(), have, &err)) return fail(err);
    std::cout << "imported " << added << " trade(s)" << (skipped ? ", " + std::to_string(skipped) + " already there" : "")
              << "; " << t.trades_csv() << " now has " << have.size() << "\n";
    return 0;
  }
  if(sub == "profile") {
    TaxCtx t;
    t.root = resolve_data_dir(a.get("data-dir"));
    t.dir = platform::path_join(t.root, "tax");
    if(!tax::load_profile(t.profile_json(), t.profile, &err)) return fail(err);
    bool changed = false;
    auto setnum = [&](const char *k, double &v) {
      if(a.has(k)) v = std::atof(a.get(k).c_str()), changed = true;
    };
    if(a.has("status")) t.profile.status = a.get("status"), changed = true;
    if(a.has("year")) t.profile.year = std::atoi(a.get("year").c_str()), changed = true;
    if(a.has("method")) t.profile.settings.method = a.get("method"), changed = true;
    setnum("other-income", t.profile.other_income);
    setnum("qualified-dividends", t.profile.qualified_dividends);
    setnum("investment-income", t.profile.other_investment_income);
    setnum("other-st", t.profile.other_st);
    setnum("other-lt", t.profile.other_lt);
    setnum("st-carryforward", t.profile.st_carryforward);
    setnum("lt-carryforward", t.profile.lt_carryforward);
    setnum("itemized", t.profile.deductions);
    setnum("state-rate", t.profile.state_rate);
    if(a.has("ira")) {
      t.profile.settings.ira_accounts.clear();
      for(const auto &x : split_list(a.get("ira"))) t.profile.settings.ira_accounts.insert(x);
      changed = true;
    }
    if(a.has("crypto-wash")) t.profile.settings.crypto_wash = a.get("crypto-wash") == "on", changed = true;
    if(!tax::valid_status(t.profile.status)) return fail("--status single|mfj|mfs|hoh");
    if(changed) {
      std::string why = write_guard(t.dir);
      if(!why.empty()) return fail(why);
      std::error_code ec;
      std::filesystem::create_directories(std::filesystem::u8path(t.dir), ec);
      if(!tax::save_profile(t.profile_json(), t.profile, &err)) return fail(err);
      // read back through the checks
      if(!tax::load_profile(t.profile_json(), t.profile, &err)) return fail(err);
    }
    const tax::Profile &p = t.profile;
    std::cout << t.profile_json() << (changed ? " (saved)" : "") << "\n"
              << "  year " << p.year << ", filing status " << p.status << ", lot method " << p.settings.method << "\n"
              << "  other ordinary income " << money0(p.other_income) << ", qualified dividends " << money0(p.qualified_dividends)
              << ", other investment income " << money0(p.other_investment_income) << "\n"
              << "  gains outside OTT: short " << money0(p.other_st) << ", long " << money0(p.other_lt) << "\n"
              << "  losses carried in: short " << money0(p.st_carryforward) << ", long " << money0(p.lt_carryforward) << "\n"
              << "  deductions " << (p.deductions < 0 ? std::string("standard") : money0(p.deductions)) << ", state rate "
              << p.state_rate * 100 << "%\n"
              << "  IRA accounts:";
    for(const auto &x : p.settings.ira_accounts) std::cout << " " << x;
    std::cout << (p.settings.ira_accounts.empty() ? " none" : "") << "; wash sale rule on spot crypto "
              << (p.settings.crypto_wash ? "on" : "off (2026 law)") << "\n";
    return 0;
  }
  if(sub == "import-chase") {   // J.P. Morgan Self-Directed Investing exports (tax_more_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    return cli::tax_import_chase(m, resolve_data_dir(a.get("data-dir")));
  }
  TaxCtx t;
  const bool need_tables = sub == "estimate" || sub == "harvest" || sub == "report" || sub == "methods";
  if(int rc = tax_load(a, argv0, t, need_tables)) return rc;
  if(sub == "pnl" || (sub == "harvest" && (a.has("rank") || a.has("target-net")))) {   // year end (tax_more_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    cli::TaxView v;
    v.data_dir = t.root;
    v.tax_dir = t.dir;
    v.sources_dir = sources_dir(a);
    v.keys = key_reader(a);
    v.book = &t.book;
    v.profile = &t.profile;
    v.prices = &t.prices;
    v.replacements = &t.replacements;
    v.today = t.today;
    if(sub == "harvest" && a.has("rank") && a.get("rank") != "eps") return fail("--rank eps");
    return sub == "pnl" ? cli::tax_pnl(m, v) : cli::tax_harvest_risk(m, v);
  }
  const int year = t.profile.year;
  using ojs = nlohmann::ordered_json;
  if(sub == "lots") {
    auto views = tax::open_lots(t.book, t.prices, t.today);
    const std::string only = upper(a.get("symbol"));
    if(a.has("json")) {   // the Taxes window
      ojs out = {{"schema", "ott_tax_lots/1"}, {"today", tax::date_text(t.today)}, {"lots", ojs::array()}, {"closed", ojs::array()}};
      for(const auto &v : views) {
        const tax::Lot &l = *v.lot;
        if(!only.empty() && l.symbol != only) continue;
        ojs r = {{"id", l.id}, {"account", l.account}, {"symbol", l.symbol}, {"side", l.is_short ? "short" : "long"}, {"qty", l.qty},
                 {"opened", tax::date_text(l.opened)}, {"basis", l.basis_ps * l.qty}, {"sec1256", l.kind == tax::Kind::Sec1256},
                 {"long_term", v.long_term}, {"long_term_on", tax::date_text(v.long_term_on)}, {"wash_adj", l.wash_ps * l.qty},
                 {"priced", v.priced}};
        r["value"] = v.priced ? ojs(v.value) : ojs();
        r["gain"] = v.priced ? ojs(v.gain) : ojs();
        out["lots"].push_back(r);
      }
      for(const tax::Sale &x : t.book.sales)
        if(only.empty() || x.symbol == only)
          out["closed"].push_back({{"lot", x.lot_id}, {"account", x.account}, {"symbol", x.symbol}, {"qty", x.qty},
                                   {"acquired", tax::date_text(x.acquired)}, {"sold", tax::date_text(x.sold)}, {"gain", x.gain()},
                                   {"term", x.kind == tax::Kind::Sec1256 ? "1256" : x.long_term ? "long" : "short"}, {"wash", x.code == "W"}});
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    std::printf("%-5s %-12s %-22s %-6s %12s %-10s %12s %12s %12s  %s\n", "lot", "account", "symbol", "side", "qty", "opened",
                "basis", "value", "gain", "term");
    double tg = 0;
    for(const auto &v : views) {
      const tax::Lot &l = *v.lot;
      if(!only.empty() && l.symbol != only) continue;
      std::string term = l.kind == tax::Kind::Sec1256 ? "1256 (60/40)"
                         : l.is_short                 ? "short sale"
                         : v.long_term                ? "long"
                                                      : "short until " + tax::date_text(v.long_term_on);
      if(l.wash_ps > 0) term += ", wash +" + money0(l.wash_ps * l.qty);
      std::printf("%-5d %-12s %-22s %-6s %12s %-10s %12s %12s %12s  %s\n", l.id, l.account.c_str(), l.symbol.c_str(),
                  l.is_short ? "short" : "long", qtxt(l.qty).c_str(), tax::date_text(l.opened).c_str(),
                  money0(l.basis_ps * l.qty).c_str(), v.priced ? money0(v.value).c_str() : "-",
                  v.priced ? money0(v.gain).c_str() : "-", term.c_str());
      tg += v.gain;
    }
    if(views.empty()) std::cout << "no open lots (ott tax import FILE.csv, or --virtual)\n";
    else std::cout << "unrealized gain on the priced lots: " << money0(tg) << " (prices: --prices, --price, --fetch)\n";
    if(a.has("all")) {
      std::cout << "\nclosed lots:\n";
      for(const tax::Sale &s : t.book.sales)
        if(only.empty() || s.symbol == only)
          std::printf("  lot %-4d %-22s %10s  %s -> %s  gain %12s %s%s\n", s.lot_id, s.symbol.c_str(), qtxt(s.qty).c_str(),
                      tax::date_text(s.acquired).c_str(), tax::date_text(s.sold).c_str(), money0(s.gain()).c_str(),
                      s.kind == tax::Kind::Sec1256 ? "1256" : s.long_term ? "long" : "short", s.code == "W" ? " W" : "");
    }
    tax_flags(t, 0);
    return 0;
  }
  if(sub == "report") {
    tax::Totals g = tax::year_totals(t.book, year, a.get("account"));
    if(a.has("json")) {
      ojs out = {{"schema", "ott_tax_report/1"}, {"year", year}, {"account", a.get("account")}, {"sales", g.sales},
                 {"short", {{"proceeds", g.st_proceeds}, {"cost", g.st_cost}, {"wash_adj", g.st_adj}, {"gain", g.st}}},
                 {"long", {{"proceeds", g.lt_proceeds}, {"cost", g.lt_cost}, {"wash_adj", g.lt_adj}, {"gain", g.lt}}},
                 {"sec1256", g.s1256}, {"net", g.st + g.lt + g.s1256}, {"wash_disallowed", g.wash_disallowed},
                 {"by_account", ojs::object()}, {"washes", ojs::array()}, {"disclaimer", kTaxDisclaimer}};
      for(const auto &x : t.book.sales)
        if(tax::year_of(x.sold) == year) out["by_account"][x.account] = out["by_account"].value(x.account, 0.0) + x.gain();
      for(const auto &w : t.book.washes) {
        const tax::Sale &x = t.book.sales[w.sale];
        if(tax::year_of(x.sold) != year) continue;
        out["washes"].push_back({{"sold", tax::date_text(x.sold)}, {"symbol", x.symbol}, {"qty", w.qty}, {"lot", x.lot_id},
                                 {"disallowed", w.disallowed}, {"replacement_lot", w.replacement_lot},
                                 {"replacement_symbol", w.replacement_symbol}, {"replacement_day", tax::date_text(w.replacement_day)},
                                 {"replacement_account", w.replacement_account}, {"permanent", w.permanent}});
      }
      out["flags"] = ojs::array();
      for(const tax::Flag &f : t.book.flags)
        if(tax::year_of(f.day) == year) out["flags"].push_back({{"day", tax::date_text(f.day)}, {"symbol", f.symbol}, {"text", f.text}});
      out["notes"] = t.notes;
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    std::cout << "Realized " << year << (a.has("account") ? " (" + a.get("account") + ")" : "") << ": " << g.sales
              << " closed lot(s)\n";
    std::printf("  %-24s %14s %14s %12s %14s\n", "", "proceeds", "cost", "wash adj", "gain");
    std::printf("  %-24s %14s %14s %12s %14s\n", "short term (8949 part I)", money0(g.st_proceeds).c_str(),
                money0(g.st_cost).c_str(), money0(g.st_adj).c_str(), money0(g.st).c_str());
    std::printf("  %-24s %14s %14s %12s %14s\n", "long term (8949 part II)", money0(g.lt_proceeds).c_str(),
                money0(g.lt_cost).c_str(), money0(g.lt_adj).c_str(), money0(g.lt).c_str());
    std::printf("  %-24s %14s %14s %12s %14s  (60%% long %s / 40%% short %s)\n", "Section 1256 (6781)", "", "", "",
                money0(g.s1256).c_str(), money0(g.s1256 * t.tables.sec1256_lt).c_str(),
                money0(g.s1256 * (1 - t.tables.sec1256_lt)).c_str());
    std::cout << "  net: " << money0(g.st + g.lt + g.s1256) << "\n";
    // by account
    std::map<std::string, double> acct;
    for(const auto &s : t.book.sales)
      if(tax::year_of(s.sold) == year && !s.superseded) acct[s.account] += s.gain();
    if(acct.size() > 1)
      for(const auto &kv : acct)
        std::cout << "    " << kv.first << ": " << money0(kv.second)
                  << (t.profile.settings.ira_accounts.count(kv.first) ? "  (IRA: not taxable, not in the net)" : "") << "\n";
    bool head = false;
    for(const auto &w : t.book.washes) {
      const tax::Sale &s = t.book.sales[w.sale];
      if(tax::year_of(s.sold) != year) continue;
      if(!head) std::cout << "\nWash sales (loss disallowed now; added to the replacement's basis):\n";
      head = true;
      std::cout << "  " << tax::date_text(s.sold) << " sold " << qtxt(w.qty) << " " << s.symbol << " (lot #" << s.lot_id
                << "): " << money0(w.disallowed) << " -> lot #" << w.replacement_lot << " " << w.replacement_symbol
                << " bought " << tax::date_text(w.replacement_day) << " (" << w.replacement_account << ")"
                << (w.permanent ? "  PERMANENTLY lost (IRA)" : "") << "\n";
    }
    if(head) std::cout << "  total disallowed " << money0(g.wash_disallowed) << "\n";
    tax_flags(t, year);
    std::cout << kTaxDisclaimer;
    return 0;
  }
  if(sub == "estimate") {
    tax::Totals g = tax::year_totals(t.book, year);
    tax::Estimate e = tax::estimate(t.tables, t.profile, g);
    const tax::Profile &p = t.profile;
    if(a.has("json")) {
      ojs out = {{"schema", "ott_tax_estimate/1"}, {"year", year}, {"status", p.status}, {"trades_st", g.st}, {"trades_lt", g.lt},
                 {"trades_1256", g.s1256}, {"other_income", p.other_income}, {"st", e.st}, {"lt", e.lt}, {"net", e.net},
                 {"loss_deduction", e.loss_deduction}, {"carry_st", e.carry_st}, {"carry_lt", e.carry_lt}, {"agi", e.agi},
                 {"taxable", e.taxable}, {"ordinary_taxable", e.ordinary_taxable}, {"preferential", e.preferential},
                 {"at0", e.at0}, {"at15", e.at15}, {"at20", e.at20}, {"regular_tax", e.regular_tax}, {"niit", e.niit},
                 {"state", e.state}, {"total", e.total}, {"without_trades", e.without_trades}, {"trades_tax", e.trades_tax},
                 {"marginal_st", e.marginal_st}, {"marginal_lt", e.marginal_lt}, {"zero_room", e.zero_room},
                 {"wash_disallowed", g.wash_disallowed}, {"wash_permanent", g.wash_permanent},
                 {"trader_whatif_total", tax::trader_whatif_total(t.tables, p, g)}, {"disclaimer", kTaxDisclaimer}};
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    std::cout << "Tax estimate " << year << " (" << p.status << "; tables: " << t.tables.source.substr(0, 40) << "...)\n"
              << "  OTT trades: short " << money0(g.st) << ", long " << money0(g.lt) << ", 1256 " << money0(g.s1256)
              << "; other ordinary income " << money0(p.other_income) << "\n"
              << "  after netting and carryforwards: short " << money0(e.st) << ", long " << money0(e.lt) << ", net "
              << money0(e.net) << "\n";
    if(e.net < 0)
      std::cout << "  net loss: " << money0(e.loss_deduction) << " against ordinary income; carried to " << year + 1
                << ": short " << money0(e.carry_st) << ", long " << money0(e.carry_lt) << "\n";
    std::cout << "  AGI " << money0(e.agi) << ", taxable " << money0(e.taxable) << " (ordinary " << money0(e.ordinary_taxable)
              << ", long-term + qualified dividends " << money0(e.preferential) << ")\n"
              << "  long-term rates: 0% on " << money0(e.at0) << ", 15% on " << money0(e.at15) << ", 20% on "
              << money0(e.at20) << "\n"
              << "  federal income tax " << money0(e.regular_tax) << ", NIIT " << money0(e.niit) << ", state "
              << money0(e.state) << "\n"
              << "  total " << money0(e.total) << "; without OTT's trades " << money0(e.without_trades)
              << " -> the trades' tax " << money0(e.trades_tax) << "\n"
              << "  the next dollar: short term " << (int)std::lround(e.marginal_st * 1000) / 10.0 << "%, long term "
              << (int)std::lround(e.marginal_lt * 1000) / 10.0 << "%\n";
    if(e.zero_room > 1) std::cout << "  room at 0% for long-term gains: " << money0(e.zero_room) << "\n";
    if(g.wash_disallowed > 0)
      std::cout << "  wash sales disallowed this year: " << money0(g.wash_disallowed) << " (in the replacements' basis"
                << (g.wash_permanent > 0 ? "; " + money0(g.wash_permanent) + " lost to IRA buys" : "") << ")\n";
    std::cout << "  trader tax status what-if (475(f) mark-to-market: all ordinary, no wash sales, no $3,000 limit): total "
              << money0(tax::trader_whatif_total(t.tables, p, g)) << "\n"
              << kTaxDisclaimer;
    return 0;
  }
  if(sub == "harvest") {
    const std::string mode = a.get("mode", a.has("amount") ? "amount" : "all");
    if(mode != "st" && mode != "all" && mode != "amount") return fail("--mode st|all|amount");
    tax::HarvestPlan h = tax::harvest(t.book, t.tables, t.profile, t.prices, t.today, mode, std::atof(a.get("amount", "0").c_str()),
                                      t.replacements);
    if(a.has("json")) {
      ojs out = {{"schema", "ott_tax_harvest/1"}, {"today", tax::date_text(t.today)}, {"year", year}, {"mode", mode},
                 {"realized_st", h.realized_st}, {"realized_lt", h.realized_lt}, {"realized_1256", h.realized_1256},
                 {"target", h.target}, {"total_loss", h.total_loss}, {"tax_before", h.tax_before}, {"tax_after", h.tax_after},
                 {"priced", !t.prices.empty()}, {"picks", ojs::array()}, {"blocked", ojs::array()}, {"gain_notes", h.gain_notes},
                 {"disclaimer", kTaxDisclaimer}};
      for(const auto &pk : h.picks)
        out["picks"].push_back({{"lot", pk.lot_id}, {"symbol", pk.symbol}, {"account", pk.account}, {"qty", pk.qty},
                                {"lot_qty", pk.lot_qty}, {"short", pk.is_short}, {"price", pk.price}, {"loss", pk.loss},
                                {"long_term", pk.long_term}, {"note", pk.note}, {"replacements", pk.replacements}});
      for(const auto &b : h.blocked) out["blocked"].push_back({{"lot", b.lot_id}, {"symbol", b.symbol}, {"loss", b.loss}, {"why", b.why}});
      std::cout << out.dump(1) << "\n";
      return 0;
    }
    std::cout << "Tax-loss harvest " << tax::date_text(t.today) << " (" << year << "): realized short " << money0(h.realized_st)
              << ", long " << money0(h.realized_lt) << ", 1256 " << money0(h.realized_1256) << "\n"
              << "  goal (" << (mode == "st" ? "offset the net short-term gain" : mode == "all" ? "offset every net gain plus the loss limit" : "a dollar amount")
              << "): a loss of " << money0(h.target) << "\n";
    if(h.picks.empty()) std::cout << "  nothing to sell: no priced lot at a loss" << (h.target <= 0 ? " is needed" : "") << "\n";
    for(const auto &pk : h.picks) {
      std::cout << "  " << (pk.qty < pk.lot_qty - 1e-9 ? "TRIM " : "SELL ") << (pk.is_short ? "(cover) " : "") << qtxt(pk.qty)
                << (pk.qty < pk.lot_qty - 1e-9 ? " of " + qtxt(pk.lot_qty) : "") << " " << pk.symbol << " lot #" << pk.lot_id
                << " (" << pk.account << ") at about " << money0(pk.price) << ": loss " << money0(pk.loss) << " "
                << (pk.long_term ? "long term" : "short term") << "\n    " << pk.note;
      if(!pk.replacements.empty()) {
        std::cout << "; to keep the exposure:";
        for(const auto &r : pk.replacements) std::cout << " " << r;
      }
      std::cout << "\n";
    }
    for(const auto &b : h.blocked)
      std::cout << "  WAIT lot #" << b.lot_id << " " << b.symbol << " (" << money0(b.loss) << "): " << b.why << "\n";
    if(!h.picks.empty())
      std::cout << "  harvested " << money0(h.total_loss) << ": tax " << money0(h.tax_before) << " -> " << money0(h.tax_after)
                << " (saves about " << money0(h.tax_before - h.tax_after) << ")\n";
    if(!h.gain_notes.empty()) std::cout << "Gains:\n";
    for(const auto &n : h.gain_notes) std::cout << "  " << n << "\n";
    if(t.prices.empty()) std::cout << "  (no prices: --prices FILE, --price SYM=P or --fetch)\n";
    std::cout << "Every sale is yours to place by hand. " << kTaxDisclaimer;
    return 0;
  }
  if(sub == "wash" && a.pos.size() < 2 && a.has("all")) {
    // every symbol sold at a loss in the last 30 days: the window a buy would wash it, and the day it closes
    std::set<std::string> syms;
    for(const auto &x : t.book.sales)
      if(x.gain() < 0 && x.sold <= t.today && t.today - x.sold <= 30) syms.insert(x.symbol);
    std::vector<mgr::Event> ev;
    for(const auto &sym : syms)
      for(const auto &g : tax::wash_guard(t.book, t.profile.settings, sym, t.today, t.prices)) {
        if(g.kind != "loss_sale") continue;
        mgr::Event e;
        e.kind = "wash";
        e.symbol = sym;
        const std::string safe = g.safe_day ? tax::date_text(g.safe_day) : "";
        e.key = "wash:" + sym + ":" + safe;
        const int left = g.safe_day ? static_cast<int>(g.safe_day - t.today) : 0;
        e.title = left <= 1 ? sym + ": the wash sale window closes" + (left <= 0 ? " today" : " tomorrow") + " (buy from " + safe + ")"
                            : sym + ": a buy before " + safe + " washes a recent loss";
        e.text = g.text;
        e.link = "ott tax wash " + sym;
        e.priority = left <= 1 ? "normal" : "low";
        e.cooldown_min = left <= 1 ? 24 * 60 : 7 * 24 * 60;
        ev.push_back(e);
      }
    return put_events(a, ev, "wash sale windows (" + std::to_string(syms.size()) + " symbols with a loss in 30 days)");
  }
  if(sub == "wash") {
    if(a.pos.size() < 2) return fail("tax wash SYMBOL [--date D] | tax wash --all [--events FILE]");
    const std::string sym = upper(a.pos[1]);
    auto lines = tax::wash_guard(t.book, t.profile.settings, sym, t.today, t.prices);
    bool any = false;
    if(a.has("json")) {
      ojs out = {{"schema", "ott_tax_wash/1"}, {"symbol", sym}, {"today", tax::date_text(t.today)}, {"lines", ojs::array()}};
      for(const auto &g : lines) {
        out["lines"].push_back({{"kind", g.kind}, {"text", g.text}, {"safe_day", g.safe_day ? tax::date_text(g.safe_day) : ""}});
        any = any || g.kind == "loss_sale";
      }
      out["washes"] = any;
      std::cout << out.dump(1) << "\n";
      return any ? 3 : 0;
    }
    for(const auto &g : lines) {
      std::cout << (g.kind == "loss_sale" ? "WASH  " : g.kind == "open_loss" ? "NOTE  " : "CHECK ") << g.text << "\n";
      any = any || g.kind == "loss_sale";
    }
    if(lines.empty()) std::cout << "OK    buying " << sym << " on " << tax::date_text(t.today) << " washes no recent loss in OTT's records\n";
    std::cout << "      (any loss sale of " << sym << " in the next 30 days also washes against this buy)\n";
    return any ? 3 : 0;
  }
  if(sub == "methods") {
    if(a.pos.size() < 3 || !a.has("price")) return fail("tax methods SYMBOL QTY --price P [--account A]");
    const std::string sym = upper(a.pos[1]);
    double q = std::atof(a.pos[2].c_str()), p = 0;
    auto it = t.prices.find(sym);
    if(it != t.prices.end()) p = it->second;
    else p = std::atof(a.get("price").c_str());
    auto rows = tax::compare_methods(t.book, a.get("account"), sym, q, p, t.today);
    tax::Totals g = tax::year_totals(t.book, year);
    for(const auto &r : rows) {
      std::cout << "  " << r.method << ":";
      for(const auto &l : r.lots) std::cout << " lot #" << l.first << " x" << qtxt(l.second);
      std::cout << "  short " << money0(r.gain_st) << ", long " << money0(r.gain_lt);
      if(t.tables.year) {
        tax::Totals x = g;
        x.st += r.gain_st;
        x.lt += r.gain_lt;
        std::cout << ", tax " << money0(tax::estimate(t.tables, t.profile, x).total - tax::estimate(t.tables, t.profile, g).total);
      }
      std::cout << "\n";
    }
    return 0;
  }
  if(sub == "8949") {
    const std::string csv = tax::form8949_csv(t.book, t.profile, year);
    if(a.has("out")) {
      std::ofstream f(a.get("out"), std::ios::binary | std::ios::trunc);
      if(!(f << csv)) return fail("cannot write " + a.get("out"));
      std::cout << "wrote " << a.get("out") << "\n";
    } else {
      std::cout << csv;
    }
    return 0;
  }
  return fail("tax import|import-chase|lots|report|pnl|estimate|harvest|wash|methods|8949|profile (ott tax help)");
}

// data ------------------------------------------------------------------------------------------------------------

int cmd_data(const Args &a, Ctx &c) {
  std::string err;
  std::string sub = a.pos.empty() ? "span" : a.pos[0];
  if(sub == "synth") {
    if(!a.has("out")) return fail("data synth --out FILE.csv");
    ooa::SyntheticConfig cfg;
    cfg.seed = std::strtoull(a.get("seed", "1").c_str(), nullptr, 10);
    cfg.underlying = upper(a.get("underlying", "SYN"));
    cfg.spot = std::atof(a.get("spot", "100").c_str());
    cfg.vol = std::atof(a.get("vol", "0.3").c_str());
    cfg.days = std::atoi(a.get("days", "5").c_str());
    if(!ooa::parse_date(a.get("start", "2026-12-07"), cfg.start)) return fail("bad --start");
    if(a.has("strikes")) {
      cfg.strikes.clear();
      std::istringstream is(a.get("strikes"));
      std::string k;
      while(std::getline(is, k, ',')) cfg.strikes.push_back(std::atof(k.c_str()));
    }
    std::istringstream is(a.get("expiries", "2026-12-11,2026-12-18"));
    std::string e;
    while(std::getline(is, e, ',')) {
      ooa::Date d;
      if(!ooa::parse_date(e, d)) return fail("bad --expiries date " + e);
      cfg.expiries.push_back(d);
    }
    ooa::SyntheticSource src(cfg);
    std::ofstream out(a.get("out"));
    if(!out) return fail("cannot write " + a.get("out"));
    out << "# synthetic quotes (" << src.describe() << "): test data, not market data\n" << ooa::csv_header() << "\n";
    ooa::MarketRecord r;
    long n = 0;
    while(src.next(r)) {
      out << r.csv() << "\n";
      n++;
    }
    std::cout << "wrote " << n << " records to " << a.get("out") << "\n";
    return 0;
  }
  if(sub == "import") {
    if(!a.has("csv")) return fail("data import --csv FILE");
    if(!a.has("db")) {
      if(!ensure_dirs(c.ws, &err)) return fail(err);
    } else if(!(err = write_guard(c.db)).empty()) {
      return fail(err);
    }
    c.store.close();
    ooa::ChainStore st;
    if(!st.open(c.db, true, &err)) return fail(err);
    ooa::CsvReplaySource src(a.get("csv"));
    std::int64_t n = ooa::import_source(src, st, &err);
    if(n < 0) return fail(err);
    std::cout << "imported " << n << " records into " << c.db << " (store now " << st.count() << ")\n";
    return 0;
  }
  if(sub == "span") {
    if(!need_store(c, err)) return fail(err);
    Timestamp f, l;
    if(!c.store.time_span(f, l)) return fail("the store is empty");
    std::cout << c.db << ": " << ooa::eastern_iso(f) << " ET .. " << ooa::eastern_iso(l) << " ET (" << c.store.count()
              << " records)\n";
    return 0;
  }
  return fail("data synth|import|span");
}

}  // namespace

int main(int argc, char **argv) {
  platform::init_console();
  Args a = parse_args(argc, argv);
  if(a.cmd.empty() || a.cmd == "help" || a.cmd == "--help" || a.cmd == "-h") {
    usage(std::cout);
    return a.cmd.empty() ? 1 : 0;
  }
  if(a.cmd == "version" || a.cmd == "--version") {
    std::cout << "ott " << OTT_VERSION << " (virtual trading; broker paper and live through ott broker)\n";
    return 0;
  }
  if(a.cmd == "util") {   // the standalone utilities: no data folder, no store (utils.h)
    std::vector<std::string> rest;
    int at = 1;
    while(at < argc && std::string(argv[at]) != "util") at++;
    for(int i = at + 1; i < argc; i++) rest.push_back(argv[i]);
    return ott::utils::run_command(rest, std::cout, std::cerr, "ott util");
  }
  if(a.cmd == "keys") return cmd_keys(a);   // the key database: no store
  if(a.cmd == "docs") return cmd_docs(a, argv[0]);   // the bundled manual: no data folder
  if(a.cmd == "settings") {   // the settings files, checked, with a history (settings_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    return cli::settings_command(m, resolve_data_dir(a.get("data-dir")));
  }
  if(a.cmd == "manager" || a.cmd == "alerts") {   // the process manager (manager_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    const std::string data = resolve_data_dir(a.get("data-dir"));
    std::string why = write_guard(data);
    if(!why.empty()) return fail(why);
    if(a.cmd == "alerts") return cli::alerts_command(m, data);
    std::vector<std::string> flags;   // the key database's unlock options, passed on (paths, never a value)
    for(const char *k : {"key-file", "password-file", "rsa-passphrase-file", "keys-db", "epdb-auth-tool"})
      if(a.has(k)) {
        flags.push_back(std::string("--") + k);
        flags.push_back(a.get(k));
      }
    if(a.has("rsa-key")) flags.push_back("--rsa-key");
    data::set_python_dir(python_dir(argv[0]));
    return cli::manager_command(m, data, key_reader(a), flags);
  }
  if(a.cmd == "sources" || a.cmd == "fetch" || a.cmd == "jobs" || a.cmd == "technicals" || a.cmd == "cip" ||
      a.cmd == "scan" || a.cmd == "plan" || a.cmd == "cone" || a.cmd == "patterns" || a.cmd == "options" || a.cmd == "news" || a.cmd == "tax" || a.cmd == "watchlist" ||
      (a.cmd == "watch" && (a.pos.empty() || (a.pos[0] != "positions" && a.pos[0] != "wash")))) {
    data::set_python_dir(python_dir(argv[0]));   // the data sources: no store
    if(a.cmd == "technicals") return cmd_technicals(a);
    if(a.cmd == "cip") return cmd_cip(a);
    if(a.cmd == "scan") return cmd_scan(a);
    if(a.cmd == "plan") return cmd_plan(a);
    if(a.cmd == "cone") return cmd_cone(a);
    if(a.cmd == "patterns") return cmd_patterns(a);
    if(a.cmd == "options") return cmd_options(a);
    if(a.cmd == "news") return cmd_news(a);
    if(a.cmd == "tax") return cmd_tax(a, argv[0]);
    if(a.cmd == "watch") return cmd_watch(a);
    if(a.cmd == "watchlist") return cmd_watchlist(a);
    return a.cmd == "sources" ? cmd_sources(a) : a.cmd == "fetch" ? cmd_fetch(a) : cmd_jobs(a);
  }
  if(a.cmd == "watch" && a.pos[0] == "wash") {   // the tax records' wash sale windows (ott tax wash --all)
    Args t = a;
    t.cmd = "tax";
    t.pos = {"wash"};
    t.opt["all"] = "1";
    data::set_python_dir(python_dir(argv[0]));
    return cmd_tax(t, argv[0]);
  }
  Ctx c;
  std::string err;
  if(!open_ctx(a, c, err)) return fail(err);
  // Commands that write the data folder hold its lock, so two ott processes never write the account at once
  platform::FileLock lock;
  if(a.cmd == "order" || a.cmd == "positions" || a.cmd == "account" || a.cmd == "journal" || a.cmd == "trades" ||
     a.cmd == "review" || a.cmd == "replay" || a.cmd == "broker" ||
     a.cmd == "alert" || a.cmd == "data" || a.cmd == "borrow" || a.cmd == "watch") {
    if(!ensure_dirs(c.ws, &err)) return fail(err);
    if(!lock.acquire(c.ws.lock_file(), true, &err)) return fail(err);
  }
  if(a.cmd == "quote") return cmd_quote(a, c);
  if(a.cmd == "chart") return cmd_chart(a, c);
  if(a.cmd == "screen") return cmd_screen(a, c);
  if(a.cmd == "chain") return cmd_chain(a, c);
  if(a.cmd == "price") return cmd_price(a, c);
  if(a.cmd == "order") return cmd_order(a, c);
  if(a.cmd == "positions") return cmd_positions(a, c);
  if(a.cmd == "account") return cmd_account(a, c);
  if(a.cmd == "journal") return cmd_journal(a, c);
  if(a.cmd == "trades") return cmd_trades(a, c);
  if(a.cmd == "review" || a.cmd == "replay" || a.cmd == "compare") {   // picks, labels, scoreboard, replay, compare (review_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    if(a.cmd == "replay" || a.cmd == "compare") m.pos.insert(m.pos.begin(), a.cmd);
    data::set_python_dir(python_dir(argv[0]));
    return cli::review_command(m, c.ws.root, key_reader(a), [&](const std::string &day, nlohmann::ordered_json &out) {
      std::vector<std::pair<long long, nlohmann::ordered_json>> entries;
      namespace fs = std::filesystem;
      if(!fs::exists(fs::u8path(c.ws.orders_csv())) && !fs::exists(fs::u8path(c.ws.crypto_orders_csv())) &&
         !c.store_open) {   // no virtual trading yet: the notes alone
        for(const auto &n : ott::review::read_jsonl(notes_file(c.ws.root)))
          if(day.empty() || n.value("time", std::string()).rfind(day, 0) == 0) out.push_back(nlohmann::ordered_json::parse(n.dump()));
        return 0;
      }
      int rc = journal_entries(c, day, false, entries, nullptr);
      if(rc == 0 || rc == 2)
        for(auto &e : entries) out.push_back(std::move(e.second));
      return rc;
    });
  }
  if(a.cmd == "feed") {   // the real time feeds into the quote store (feed_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    std::string why = write_guard(c.ws.root), err;
    if(why.empty() && a.has("db")) why = write_guard(c.db);
    if(!why.empty()) return fail(why);
    if(!a.has("db") && !ensure_dirs(c.ws, &err)) return fail(err);
    c.store.close();
    return cli::feed_command(m, c.ws.root, sources_dir(a), c.db, key_reader(a));
  }
  if(a.cmd == "broker") {   // the broker accounts: reads, and writes behind the switches and the risk gate (broker_cmd.h)
    cli::CmdArgs m;
    m.pos = a.pos;
    m.opt = a.opt;
    keys::DrsSettings ds;
    std::string derr;
    const bool shared = keys::drsecrets_settings(keys_dir(a), ds, derr);
    auto origin = std::make_shared<std::map<std::string, bool>>();
    data::KeyReader keys = key_reader(a, origin);
    // a write goes only with OTT's own key: true when the record's key would come from the drsecrets copy
    auto from_drsecrets = [keys, origin](const std::string &record) {
      std::string v;
      const bool got = keys(record, "username", v);
      platform::wipe(v);
      auto it = origin->find(record);
      return !got || it == origin->end() || it->second;
    };
    return cli::broker_command(m, c.ws.root, keys, shared, from_drsecrets);
  }
  if(a.cmd == "alert") return cmd_alert(a, c);
  if(a.cmd == "data") return cmd_data(a, c);
  if(a.cmd == "borrow") return cmd_borrow(a, c);
  if(a.cmd == "watch") return cmd_watch_positions(a, c);
  return usage();
}
