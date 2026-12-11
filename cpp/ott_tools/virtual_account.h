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
// The virtual account: OOA's session engine (trading/session.h) replayed over the quote store with the orders the
// person entered. The books are never edited: virtual/journal.jsonl is rebuilt from the store, orders.csv and
// cancels.csv on every order, so the same inputs always give the same books, byte for byte.
//
//   Ticket          one order as the person typed it: action buy / sell / short / cover, a symbol (stock or OCC
//                   option), quantity, optional limit and stop, time in force
//   to_submit()     the ticket as the engine's order: buy -> BTO (BTC when the position is short), sell -> STC,
//                   short -> STO, cover -> BTC. A sell larger than the long position, or a buy larger than a short
//                   one, is refused (open the other side with short / buy on its own ticket).
//   replay()        the session over the store and the orders up to `until`; `after` reads the finished session
//   append_order()  writes one order to orders.csv; orders keep time order (an order's id is its line number)
//
// Every quantity is whole units: shares or contracts. Crypto (fractional coins, futures) is its own account:
// crypto_account.h.
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_VIRTUAL_ACCOUNT_H
#define OTT_TOOLS_VIRTUAL_ACCOUNT_H

#include <cstdint>
#include <functional>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "chain_store.h"
#include "session.h"
#include "workspace.h"

namespace ott {

struct Ticket {
  std::string action;       // buy, sell, short, cover
  std::string symbol;
  std::int64_t qty = 0;
  Price limit = 0;          // 0: market
  Price stop = 0;           // > 0: a stop (stop limit with a limit); options only
  std::string tif;          // DAY or GTC ("": DAY, crypto GTC)
  std::string tag;
};

struct OrderLog {
  std::vector<std::pair<Timestamp, ooa::OrderSubmit>> orders;
  std::vector<std::pair<Timestamp, std::uint64_t>> cancels;
  Timestamp last_time() const;   // INT64_MIN when empty
};

// orders.csv and cancels.csv (missing files: empty)
bool load_order_log(const Workspace &ws, OrderLog &out, std::string *error);

// The engine's order for a ticket, given the current signed position in its instrument ("" when ok, else why)
std::string to_submit(const Ticket &t, std::int64_t position, ooa::OrderSubmit &out);

// A multi-leg option order (OOA's COMBO): legs "BTO:AAPL270115C00200000*1|STO:AAPL270115C00210000*1", qty combos,
// net the limit per combo (debit > 0, credit < 0, 0 = market). "" when ok, else why.
std::string combo_submit(const std::string &legs, std::int64_t qty, Price net, const std::string &tif,
                         const std::string &tag, ooa::OrderSubmit &out);

// One orders.csv row (the OOA orders script format; a stock or crypto order's symbol is S:<ticker>)
std::string order_row(Timestamp ts, const ooa::OrderSubmit &o);

bool append_order(const Workspace &ws, Timestamp ts, const ooa::OrderSubmit &o, std::string *error);
bool append_cancel(const Workspace &ws, Timestamp ts, std::uint64_t order_id, std::string *error);

// The settings as the engine's configuration
ooa::SessionConfig session_config(const AccountSettings &s);

// Replay the store (rows in time order) and the log up to `until`; the journal goes to `journal`. false (and why)
// when there is nothing to replay. after() runs on the finished session (single threaded: no lock needed).
bool replay(const std::vector<ooa::MarketRecord> &rows, const OrderLog &log, const AccountSettings &settings,
            Timestamp until, std::ostream &journal, const std::function<void(ooa::Session &)> &after,
            std::string *error);

// The instrument name of a symbol in the books: S:<ticker> or O:<compact OCC>
std::string instrument_of(const std::string &symbol);

}  // namespace ott

#endif  // OTT_TOOLS_VIRTUAL_ACCOUNT_H
