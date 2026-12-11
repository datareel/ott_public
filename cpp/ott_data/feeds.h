// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// The real time feeds (docs/data_sources.md "Real time feeds"): quotes as they change, read only.
//   coinbase_ws   Coinbase Exchange's public WebSocket ticker (crypto pairs; no key): bid, ask, the last trade and
//                 its side, the 24 h volume
//   alpaca_ws     Alpaca's IEX WebSocket (stocks; the alpaca_paper data key from `ott keys`): quotes and trades.
//                 Alpaca's free plan allows ONE market data connection an account: a second one (another program
//                 on the same key) is refused with "connection limit exceeded", and the feed then stops
//   option poll   the option chain (the router's option_chain order: Cboe delayed, yfinance ...) every N seconds
//                 for the underlyings asked; never faster than every 15 s
// The parsers here are pure (the tests feed them recorded messages); feed_cmd.cpp runs the connections and writes
// the quote store.
// ----------------------------------------------------------- //
#ifndef OTT_DATA_FEEDS_H
#define OTT_DATA_FEEDS_H

#include <cstdint>
#include <string>
#include <vector>

#include "sources.h"

namespace ott {
namespace data {

struct FeedQuote {
  std::string symbol;            // AAPL, BTC-USD, or an OCC option symbol
  bool option = false;
  std::int64_t t_ns = 0;         // the exchange's time, UTC ns
  double bid = 0, ask = 0, last = 0;    // 0: not in this message
  double bid_size = -1, ask_size = -1, last_size = -1, volume = -1, open_interest = -1;
  char aggressor = 0;            // the last trade: 'B' a buyer took the ask, 'S' a seller hit the bid, 0 unknown
};

// Coinbase Exchange (wss://ws-feed.exchange.coinbase.com): the subscribe message, and a message's ticks.
// status: "subscribed", "error: ..." or "" (other messages)
std::string coinbase_subscribe(const std::vector<std::string> &pairs);
bool parse_coinbase_message(const std::string &msg, std::vector<FeedQuote> &out, std::string &status);

// Alpaca (wss://stream.data.alpaca.markets/v2/iex): the auth message (holds the key: send it, wipe it, never log
// it), the subscribe message, and a message's quotes ("q") and trades ("t").
// status: "connected", "authenticated", "subscribed", "error: CODE MSG" or ""
std::string alpaca_auth(const std::string &key_id, const std::string &secret);
std::string alpaca_subscribe(const std::vector<std::string> &symbols);
bool parse_alpaca_message(const std::string &msg, std::vector<FeedQuote> &out, std::string &status);

// An option_chain table's rows as quotes (t_ns: when it was read)
std::vector<FeedQuote> chain_quotes(const Table &chain, std::int64_t t_ns);

// The latest quote a symbol has, merged (a trade keeps the last bid / ask; a quote keeps the last trade)
void merge_quote(FeedQuote &into, const FeedQuote &q);

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_FEEDS_H
