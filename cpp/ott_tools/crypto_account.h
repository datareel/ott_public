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
// The virtual crypto account (docs/PLAN.md section 1: crypto spot, futures long and short), a separate account as a
// Coinbase account is separate from a stock broker's. Like the stock account it is a replay: the quote store's
// crypto prints with the orders in virtual/crypto_orders.csv and virtual/crypto_cancels.csv give the books and
// virtual/crypto_journal.jsonl, the same bytes every time.
//
//   symbols      spot pairs BTC-USD (fractional coins); perpetual futures BTC-PERP; dated futures BTC-20261226
//                (cash settled at the mark at 4:00 PM ET on that date). A future's mark is its own print in the
//                store, else its coin's spot pair (BTC-PERP and BTC-20261226 follow BTC-USD).
//   quantities   coins to 8 decimals (Qty: 1e-8 units); money in Price units (1/10,000 dollar), exact
//   fills        market: buys at the ask, sells at the bid (no quote: the last print +/- max(1 tick, 0.05%), as OOA's
//                stock fills); limit: when the ask (buy) / bid (sell) reaches the limit, at that ask / bid. A fill
//                when the order is entered pays the taker fee, a later fill of a resting limit the maker fee.
//   spot         buy needs the cash (notional + fee); sell needs the coins; no spot short (use a future)
//   futures      isolated margin: initial margin = notional / leverage, taken from cash into the position;
//                maintenance rate = maint_fraction / leverage; liquidation price (long)
//                (entry x qty - margin) / (qty x (1 - m)), (short) (entry x qty + margin) / (qty x (1 + m)). When the
//                mark reaches it the position closes there and its remaining margin is the liquidation fee (the
//                whole initial margin is lost). Perpetuals pay funding every 8 hours (00:00, 08:00, 16:00 UTC):
//                qty x mark x rate, longs pay shorts when the rate is positive, from the position's margin (the
//                liquidation price moves with it). Dated futures settle at the expiry mark.
//   actions      buy (spot buy; future: open / add long, or cover a short), sell (spot sell; future: reduce a
//                long), short (future: open / add short), cover (future: reduce a short)
// ----------------------------------------------------------- //
#ifndef OTT_TOOLS_CRYPTO_ACCOUNT_H
#define OTT_TOOLS_CRYPTO_ACCOUNT_H

#include <cstdint>
#include <deque>
#include <map>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "json_writer.h"
#include "market_data.h"
#include "workspace.h"

namespace ott {

using ooa::MarketRecord;
using ooa::Price;
using ooa::Timestamp;

using Qty = std::int64_t;                 // coins in 1e-8 units
constexpr Qty kQtyScale = 100000000LL;

// "0.5" -> 50000000; false when malformed, negative or finer than 1e-8
bool parse_qty(const std::string &text, Qty &out);
std::string qty_text(Qty q);              // 50000000 -> "0.5"
// qty x price: exact Price units, rounded half away from zero
Price notional(Qty q, Price px);

enum class CryptoKind { Spot, Perpetual, Dated, NotCrypto };
CryptoKind crypto_kind(const std::string &symbol, ooa::Date *expiry = nullptr);
// The spot pair a future follows (BTC-PERP -> BTC-USD); a pair is its own
std::string spot_pair_of(const std::string &symbol);

struct CryptoConfig {
  Price starting_cash = 100000LL * 10000;   // $100,000
  double taker_fee = 0.006;                 // spot, of the notional (Coinbase Advanced's first tier)
  double maker_fee = 0.004;
  double futures_fee = 0.0005;              // futures, of the notional
  double funding_rate = 0.0001;             // perpetuals, per 8 hours (0.01%), unless funding_rates has the symbol
  std::map<std::string, double> funding_rates;
  int max_leverage = 20;
  double maint_fraction = 0.5;              // maintenance rate = maint_fraction / leverage
};

struct CryptoOrder {
  std::uint64_t id = 0;
  Timestamp ts = 0;
  std::string action;          // buy, sell, short, cover
  std::string symbol;
  Qty qty = 0;
  Price limit = 0;             // 0: market
  int leverage = 1;            // futures
  std::string tif = "GTC";     // GTC or IOC (an IOC limit that does not fill at once is cancelled)
  std::string tag;
  // the outcome
  std::string state = "new";   // accepted, filled, rejected, cancelled
  Qty filled = 0;
  Price avg_price = 0;
  Price fee = 0;
  std::string reason;
};

struct CryptoLot {
  Qty qty = 0;
  Price price = 0;
  Timestamp ts = 0;
};

struct FuturePosition {
  Qty qty = 0;                 // signed: + long, - short
  Price entry = 0;             // average entry
  int leverage = 1;
  Price margin = 0;            // isolated margin held
  Price liq_price = 0;
  Price funding_paid = 0;      // the funding so far (+ paid, - received)
};

struct CryptoPositionView {
  std::string symbol;
  std::string kind;            // spot, perpetual, dated
  Qty qty = 0;
  Price avg_price = 0;
  Price mark = 0;
  Price value = 0;             // spot: qty x mark; future: margin + unrealized
  Price unrealized = 0;
  int leverage = 0;
  Price margin = 0, liq_price = 0, funding_paid = 0;
};

struct CryptoSummary {
  Price cash = 0, equity = 0, realized = 0, unrealized = 0, fees = 0, funding = 0, margin = 0;
};

class CryptoSession {
public:
  CryptoSession(CryptoConfig cfg, std::ostream &journal);
  // Replay: every crypto print (rows in time order; other rows are ignored), the orders and cancels, to `until`
  void run(const std::vector<MarketRecord> &rows, std::vector<CryptoOrder> orders,
           const std::vector<std::pair<Timestamp, std::uint64_t>> &cancels, Timestamp until);
  // What an order would do now ("" when it would be accepted; the estimated price and fee)
  std::string preview(const CryptoOrder &o, Price &est_price, Price &est_fee, Price &margin) const;

  CryptoSummary summary() const;
  std::vector<CryptoPositionView> positions() const;
  const std::vector<CryptoOrder> &orders() const { return orders_; }
  const CryptoOrder *order(std::uint64_t id) const;
  Qty spot_qty(const std::string &symbol) const;
  Qty future_qty(const std::string &symbol) const;
  Timestamp now() const { return now_; }
  // Invariant failures (cash + spot basis + margins == starting cash + realized - fees - funding)
  const std::vector<std::string> &violations() const { return violations_; }

private:
  struct Quote {
    Price bid = 0, ask = 0, last = 0;
  };
  void on_print(const MarketRecord &r);
  void on_order(CryptoOrder &o, bool at_entry);
  void work_resting();
  bool price_for(const std::string &symbol, bool buy, Price &out) const;
  Price mark_of(const std::string &symbol) const;
  std::string validate(const CryptoOrder &o, Price px, Price fee) const;
  void fill(CryptoOrder &o, Price px, bool taker);
  void fill_spot(CryptoOrder &o, Price px, Price fee);
  void fill_future(CryptoOrder &o, Price px, Price fee);
  Price liquidation_price(const FuturePosition &p) const;
  void check_liquidations();
  void funding_until(Timestamp t);
  void settle_dated(Timestamp t);
  void snapshot(const char *event);
  void check();
  void journal(const char *event, const ooa::JsonObj &f);

  CryptoConfig cfg_;
  std::ostream &out_;
  Timestamp now_ = 0;
  Price cash_ = 0, realized_ = 0, fees_ = 0, funding_ = 0;
  std::map<std::string, Quote> quotes_;
  std::map<std::string, std::deque<CryptoLot>> spot_;
  std::map<std::string, FuturePosition> futures_;
  std::vector<CryptoOrder> orders_;
  Timestamp next_funding_ = 0;
  std::vector<std::string> violations_;
};

// The crypto order log: virtual/crypto_orders.csv (time,id,action,symbol,qty,limit,leverage,tif,tag) and
// virtual/crypto_cancels.csv (time,id); missing files are empty
bool load_crypto_log(const Workspace &ws, std::vector<CryptoOrder> &orders,
                     std::vector<std::pair<Timestamp, std::uint64_t>> &cancels, std::string *error);
bool append_crypto_order(const Workspace &ws, const CryptoOrder &o, std::string *error);
bool append_crypto_cancel(const Workspace &ws, Timestamp ts, std::uint64_t id, std::string *error);

}  // namespace ott

#endif  // OTT_TOOLS_CRYPTO_ACCOUNT_H
