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
// The watchers (`ott watch ...`; docs/manager.md): what turns market data into the manager's events. Each takes
// data already fetched (a screen, a products snapshot, bars, filings, headlines, earnings dates, positions) and
// returns the events, so the tests run them on fixed data. The CLI fetches; the manager routes.
//
// The thresholds: <data>/manager/watch.json (missing: the defaults below), for example
//   {"gainer_pct": 10, "gainer_min_price": 1, "gainer_min_volume": 500000, "gainer_top": 10,
//    "crypto_pct": 8, "crypto_min_volume_usd": 5000000, "crypto_top": 10,
//    "move_pct": 3, "move_minutes": 15, "volume_x": 3,
//    "news_max_age_minutes": 180, "news_per_symbol": 3, "position_loss_pct": 5, "position_gain_pct": 10,
//    "expiry_days": 2, "liquidation_pct": 10, "earnings_days": 3,
//    "iv_jump_points": 5, "iv_jump_pct": 20, "iv_min_days": 7,
//    "flow_volume_oi_x": 2, "flow_min_volume": 500, "flow_min_premium": 100000, "flow_top": 3}
// ----------------------------------------------------------- //
#ifndef OTT_MANAGER_WATCHERS_H
#define OTT_MANAGER_WATCHERS_H

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "alert_router.h"
#include "sources.h"

namespace ott {
namespace mgr {

struct WatchSettings {
  double gainer_pct = 10;              // the screen's movers: |change| at least this (and each further step of it)
  double gainer_min_price = 1;
  double gainer_min_volume = 500000;
  int gainer_top = 10;
  double crypto_pct = 8;               // Coinbase's 24-hour movers
  double crypto_min_volume_usd = 5e6;
  int crypto_top = 10;
  double move_pct = 3;                 // a watched symbol's move over move_minutes (5-minute bars)
  int move_minutes = 15;
  double volume_x = 3;                 // a 5-minute bar's volume at least this many times the last 20 bars' average
  int news_max_age_min = 180;          // headlines newer than this
  int news_per_symbol = 3;             // headlines a symbol a run sent (the rest logged)
  double position_loss_pct = 5;        // a position's unrealized loss / gain against its cost
  double position_gain_pct = 10;
  int expiry_days = 2;                 // options expiring within this many days
  double liquidation_pct = 10;         // a leveraged crypto position's mark within this % of its liquidation price
  int earnings_days = 3;
  double iv_jump_points = 5;           // the at-the-money IV against the day's first reading: this many points
  double iv_jump_pct = 20;             // ... or this % of it (either one)
  int iv_min_days = 7;                 // the at-the-money IV of the first expiry at least this many days out
  double flow_volume_oi_x = 2;         // unusual options flow: a contract's volume at least this times its open interest
  double flow_min_volume = 500;        // ... and at least this many contracts
  double flow_min_premium = 100000;    // ... and at least this much premium (volume x mid x 100)
  int flow_top = 3;                    // the biggest few a symbol a run
};
bool load_watch_settings(const std::string &path, WatchSettings &w, std::string *error);
json watch_settings_json(const WatchSettings &w);

// The Nasdaq screen (Ticker, Company, Price, Change (a fraction), Volume, Market_Cap, ...): the biggest movers up and
// down. One alert a symbol a day for each step of gainer_pct (10%, 20%, 30%, ...). Normal priority (the desktop);
// high (the phone too) for the watched symbols.
std::vector<Event> gainer_events(const data::Table &screen, const WatchSettings &w, const std::string &day,
                                 const std::set<std::string> &watched = {});

// Coinbase's products snapshot (the market_products JSON): USD pairs moving crypto_pct in 24 hours (high: watched)
std::vector<Event> crypto_mover_events(const std::string &products_json, const WatchSettings &w, const std::string &day,
                                       const std::set<std::string> &watched = {});

// One watched symbol's 5-minute bars (oldest first): a move of move_pct over move_minutes, a volume spike. Only bars
// that closed by now count.
std::vector<Event> bar_events(const std::string &symbol, const std::vector<data::Bar> &bars, const WatchSettings &w,
                              std::int64_t now);

// SEC filings of one symbol (filed, form, report_date, accession, url) filed on day or the day before: offerings and
// 8-Ks high, reports normal, insider forms low
std::vector<Event> filing_events(const std::string &symbol, const data::Table &filings, const std::string &day,
                                 const std::string &prev_day);
std::string filing_priority(const std::string &form);

// Headlines (time (UTC epoch seconds), symbol, title, link, source) newer than news_max_age_min. One that names
// the stock (its ticker as a word, or its company name from names_of) is normal, and high when it names a halt, an
// offering, an FDA decision, a buyout, bankruptcy, a guidance change or a rating change; the newest news_per_symbol
// of a run are sent, the rest and the market headlines that do not name it are low (logged only).
std::vector<Event> news_events(const data::Table &news, const WatchSettings &w, std::int64_t now,
                               const std::map<std::string, std::string> &names_of = {});

// Earnings dates (date, symbol, hour, ...) within earnings_days of today for the symbols given; held ones reporting
// today or tomorrow are high
std::vector<Event> earnings_events(const data::Table &earnings, const std::set<std::string> &watched,
                                   const std::set<std::string> &held, const WatchSettings &w, const std::string &today);

// Nasdaq's trade halts today (halt_date, halt_time, symbol, name, market, reason, resume_date, resume_quote_time,
// resume_trade_time): each halt once (normal; high for watched and held symbols) and its resumption once. The
// reason codes are named (T1 news pending, LUDP volatility pause, H10 SEC suspension, ...).
std::vector<Event> halt_events(const data::Table &halts, const std::set<std::string> &watched, const std::string &day);
std::string halt_reason(const std::string &code);

// The at-the-money implied volatility (percent points) of an option chain (data::option_chain_columns()): the mean of
// the call and put IV at the strike nearest the underlying, of the first expiry at least min_days after today; 0 when
// the chain has none. expiry: the expiry used.
double atm_iv(const data::Table &chain, const std::string &today, int min_days, std::string *expiry = nullptr);
// An IV jump: now against the day's first reading (base), once a day each way (high for held symbols)
std::vector<Event> iv_events(const std::string &symbol, double iv_now, double iv_base, const WatchSettings &w, const std::string &day,
                             bool held = false);
// Unusual options flow in a chain: contracts trading flow_volume_oi_x their open interest with flow_min_volume and
// flow_min_premium; the biggest flow_top by premium, once a day each (high for held symbols)
std::vector<Event> flow_events(const std::string &symbol, const data::Table &chain, const WatchSettings &w, const std::string &day,
                               bool held = false);

// One open virtual position, in dollars
struct PositionInfo {
  std::string symbol;                  // AAPL, BTC-USD, BTC-PERP, or the OCC option symbol
  std::string kind;                    // stock, option, spot, perpetual, dated
  double qty = 0;                      // negative: short
  double cost = 0;                     // the cost basis (its size, positive)
  double unrealized = 0;
  double mark = 0;
  double liq_price = 0;                // leveraged crypto
  std::string expiry;                  // options: YYYY-MM-DD
  bool short_option_itm = false;       // a short option in the money (assignment risk)
};
std::vector<Event> position_events(const std::vector<PositionInfo> &pos, const WatchSettings &w, const std::string &today);

// A company's short name for matching headlines: "NVIDIA Corporation Common Stock" -> "NVIDIA", "Apple Inc." ->
// "Apple" (the name up to its first legal or share-class word)
std::string short_company_name(const std::string &name);

// A tab-separated table with a header line (the jobs' ref/*.tsv)
data::Table read_tsv(const std::string &path);
// Whole days from a to b (YYYY-MM-DD; a large number when either is not a date)
int days_between(const std::string &a, const std::string &b);
// The day before (YYYY-MM-DD)
std::string previous_day(const std::string &day);

}  // namespace mgr
}  // namespace ott

#endif  // OTT_MANAGER_WATCHERS_H
