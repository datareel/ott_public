// ----------------------------------------------------------- //
// C++ Header File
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
// What the ott command shows from market records: the kind of a symbol, bars and a text chart, the movers screen.
//
//   classify()       an OCC option symbol (AAPL270115C00200000), a crypto pair (BTC-USD: has a '-') or a stock
//   make_bars()      OHLC bars of one symbol (an underlying's last print; an option's mid, else its last) by
//                    interval: 1m 5m 15m 30m 1h 4h (UTC-aligned), 1d (the US Eastern date)
//   text_chart()     the bars as a text chart: each column one bar, '|' its range, 'o' its close
//   screen_moves()   every underlying's last print at `at` against its previous close (the last print before the
//                    Eastern day began; the day's first print when there is none): gainers / losers
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_MARKET_VIEWS_H
#define OTT_TOOLS_MARKET_VIEWS_H

#include <cstdint>
#include <string>
#include <vector>

#include "market_data.h"
#include "occ.h"

namespace ott {

using ooa::MarketRecord;
using ooa::Price;
using ooa::Timestamp;

enum class AssetKind { Stock, Crypto, Option };
const char *to_string(AssetKind k);
// occ (when given) is set for an option
AssetKind classify(const std::string &symbol, ooa::OccSymbol *occ = nullptr);

struct Bar {
  Timestamp start = 0;
  Price open = 0, high = 0, low = 0, close = 0;
  std::int64_t prints = 0;
};

// "1m" -> 60 ... "1d" -> 86400; false when not one of 1m 5m 15m 30m 1h 4h 1d
bool parse_interval(const std::string &text, std::int64_t &seconds);
// The price a record gives for its symbol (0: none): an underlying's last (else bid/ask mid), an option's mid
// (else its last)
Price record_price(const MarketRecord &r);
// rows in time order; symbol: a ticker / pair, or an OCC symbol in either form
std::vector<Bar> make_bars(const std::vector<MarketRecord> &rows, const std::string &symbol, std::int64_t seconds);
std::string text_chart(const std::vector<Bar> &bars, int height = 12);

struct MoveRow {
  std::string symbol;
  Price prev_close = 0;
  bool prev_is_open = false;   // no earlier day: prev_close is the day's first print
  Price last = 0;
  Timestamp last_ts = 0;
  double change_pct = 0;
};

// rows in time order; the day is the Eastern date of `at`; min_price drops symbols whose last is below it
std::vector<MoveRow> screen_moves(const std::vector<MarketRecord> &rows, Timestamp at, bool gainers, Price min_price);

}  // namespace ott

#endif  // OTT_TOOLS_MARKET_VIEWS_H
