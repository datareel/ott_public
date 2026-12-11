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
// ott_review: the review tools (PLAN section 6). trades.h: the round trips and what works, from the journal (OSA's
// osa_trades, OCA's oca_trades). A round trip is a symbol's position from flat back to flat (a flip closes one and
// opens the next); its P&L is the realized gain less every fee paid on it. The buckets: net by day, by symbol, by
// instrument (stock, option, crypto spot, crypto future), by direction, by the hour it opened (Eastern), by tag.
// ----------------------------------------------------------- //
#ifndef OTT_REVIEW_TRADES_H
#define OTT_REVIEW_TRADES_H

#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace ott::review {

struct Fill {
  std::string time;     // Eastern, 2026-12-09T10:31:00
  long long ts = 0;     // the journal's order key
  std::string symbol, kind, tag;   // kind: stock, option, crypto_spot, crypto_future
  double qty = 0;       // signed: + adds long / covers, - sells / shorts
  double price = 0, fee = 0, realized = 0, multiplier = 1;
  std::string order_id;
};

struct RoundTrip {
  std::string symbol, kind, direction, tag;   // direction: long, short
  std::string opened, closed;                 // closed "" while open
  double size = 0;                            // the largest position held (shares, contracts, coins)
  double entry = 0, exit = 0;                 // average prices
  double gross = 0, fees = 0, net = 0;
  int fills = 0;
  double minutes = 0;                         // opened -> closed
  bool open = true;
};

struct Bucket {
  std::string key;
  int trades = 0, wins = 0, losses = 0;
  double net = 0, won = 0, lost = 0;   // lost <= 0
};

struct Summary {
  int trades = 0, wins = 0, losses = 0, open = 0;
  double net = 0, won = 0, lost = 0, fees = 0, best = 0, worst = 0, max_drawdown = 0;
  double win_rate() const { return trades ? 100.0 * wins / trades : 0; }
  double avg_win() const { return wins ? won / wins : 0; }
  double avg_loss() const { return losses ? lost / losses : 0; }
  double profit_factor() const { return lost < 0 ? won / -lost : 0; }   // 0: no losses yet
  double expectancy() const { return trades ? net / trades : 0; }
};

struct TradeBook {
  std::vector<Fill> fills;
  std::vector<RoundTrip> trips;   // closed and open, in the order they opened
  Summary summary;                // the closed trips
  std::vector<Bucket> by_day, by_symbol, by_kind, by_direction, by_hour, by_tag;
};

// The fills of `ott journal --json` entries (the stock and option fills, and the crypto ones marked crypto_fill)
std::vector<Fill> fills_from_journal(const nlohmann::ordered_json &entries);
std::vector<Fill> fills_from_journal(const nlohmann::json &entries);

// The round trips and the buckets; day = "" for every day, else only the trips closed (or still open) that day
TradeBook build_trades(const std::vector<Fill> &fills, const std::string &day = "");

// ott_trades/1
nlohmann::ordered_json trades_json(const TradeBook &b, const std::string &day);

}  // namespace ott::review

#endif  // OTT_REVIEW_TRADES_H
