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
// broker.h: the brokers (PLAN section 4.1; phase 5 paper, phase 6 live): one interface over Alpaca (stocks, short
// sales, options), Schwab (stocks, options), Webull (stocks, options) and Coinbase (crypto spot and futures), from
// OSA's C++ brokers (osa_trader/broker_*.h) and OCA's Coinbase client, rebuilt on DataReel's HTTPS client so they run
// on Linux and Windows alike.
//
// Safety, in the code (not in a setting):
//   - every host is fixed here by broker and mode; a paper key never reaches a live host
//   - a Broker is made for one mode; a live Broker is read-only unless the caller says the live gate passed
//     (risk_gate.h: the live switch for this broker and asset, the limits, the typed confirmation)
//   - keys come only through the key reader (`ott keys` / drsecrets, never a file, an argument or the environment),
//     go out as headers or a signature, and are wiped after the request; error texts never carry them
//   - a broker with no paper account (Schwab, Coinbase) refuses paper mode instead of falling back to live
//
// Transport: TlsTransport is the network (gxsHTTPClient::Request: GET, POST, PUT, PATCH, DELETE);
// RecordedTransport answers from a file of recorded answers and sends nothing (the tests, `ott broker --recorded`).
// ----------------------------------------------------------- //
#ifndef OTT_BROKER_BROKER_H
#define OTT_BROKER_BROKER_H

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

namespace ott::broker {

using Headers = std::vector<std::pair<std::string, std::string>>;

struct Request {
  std::string method = "GET", url, body, content_type;
  Headers headers;
};

struct Response {
  int status = 0;            // 0: no response
  std::string body, error, location;   // location: the Location header (Schwab's new order id)
  bool ok() const { return status >= 200 && status < 300; }
};

class Transport {
public:
  virtual ~Transport() = default;
  virtual Response send(const Request &r) = 0;
};

// The network (DataReel 7.5's gxsHTTPClient; TLS with the certificate and host name checked)
class TlsTransport : public Transport {
public:
  Response send(const Request &r) override;
};

// Recorded answers: a JSON file {"answers": [{"method": "GET", "path": "/v2/account", "status": 200, "body": {...}}, ...]}
// matched by method and the URL's path (the first match not used yet, then the last match again); a request with no
// answer gets status 0 ("no recorded answer"). Every request is kept (headers with a key are kept as "<redacted>").
class RecordedTransport : public Transport {
public:
  bool load(const std::string &path, std::string &error);
  bool load_json(const nlohmann::json &answers, std::string &error);
  Response send(const Request &r) override;
  const std::vector<Request> &sent() const { return sent_; }

private:
  struct Answer {
    std::string method, path, location;
    int status = 200;
    std::string body;
    bool used = false;
  };
  std::vector<Answer> answers_;
  std::vector<Request> sent_;
};

// The key reader: (record, field) -> value (`ott keys`, drsecrets)
using KeyReader = std::function<bool(const std::string &record, const std::string &field, std::string &value)>;

struct Leg {
  std::string symbol, side, intent;   // side buy / sell; intent open / close
  int ratio = 1;
};

struct Order {
  std::string client_id;          // ours (ott-...)
  std::string symbol;
  std::string asset = "stock";    // stock, option, crypto_spot, crypto_future
  std::string side;               // buy, sell
  std::string intent;             // open, close ("" = the broker decides): a short is sell + open, a cover buy + close
  std::string type = "limit";     // market, limit, stop, stop_limit, trailing_stop
  double qty = 0, limit = 0, stop = 0;
  std::string tif = "day";        // day, gtc, ioc, fok
  bool extended = false;          // extended hours (limit orders only)
  std::vector<Leg> legs;          // a multi-leg option order (2 to 4 legs; qty: the combos)
  double leverage = 0;            // crypto futures
  // Phase 7: the order classes. bracket: an entry with its exits (take_profit and stop_loss, one cancels the other
  // once the entry fills); oco: an exit pair on a position held (a limit at take_profit, a stop at stop_loss, one
  // cancels the other). trailing_stop: the stop follows the price by trail_percent or trail_price.
  std::string order_class;        // "" (simple), bracket, oco
  double take_profit = 0, stop_loss = 0;
  double trail_percent = 0, trail_price = 0;
};

struct OrderState {
  std::string id, client_id, symbol, side, type, status, submitted;
  double qty = 0, filled_qty = 0, avg_price = 0, limit = 0, stop = 0;
};

// One filled order (or the filled part of one), for the tax tools: `ott broker fills|pnl` (12/18/2026)
struct Fill {
  std::string time;               // the fill time as the broker gives it (UTC ISO 8601)
  std::string order_id, symbol;   // symbol: the stock, or the option's OCC symbol
  std::string asset = "stock";    // stock, option
  std::string underlying;         // an option's stock
  std::string side;               // buy, sell, short
  std::string intent;             // the broker's position intent when it gives one (BUY_TO_CLOSE ...)
  double qty = 0, price = 0;      // price: per share (an option's per share of the contract)
  double multiplier = 1, fees = 0;
};

struct Account {
  std::string id, type, currency = "USD", status;   // type: cash, margin
  double cash = 0, equity = 0, buying_power = 0;
  double day_pl = 0;                 // today's change in equity where the broker says (Alpaca), else 0
  bool pattern_day_trader = false;
  int day_trades = 0;
};

struct Position {
  std::string symbol, asset;
  double qty = 0, avg_price = 0, market_value = 0, unrealized = 0;   // qty < 0: short
};

struct Result {
  bool ok = true;
  std::string error, code;   // code: auth, reject, rate, infra, config, refused
  int status = 0;
  static Result good() { return {}; }
  static Result fail(const std::string &e, const std::string &c, int st = 0) {
    Result r;
    r.ok = false;
    r.error = e;
    r.code = c;
    r.status = st;
    return r;
  }
};

// The order class's own checks, the same at every broker: the prices on the right sides, one trail
Result check_order_class(const Order &o);

struct BrokerInfo {
  const char *name, *title;
  std::vector<std::string> assets;
  bool paper;                     // has a paper account OTT can use
  const char *keys;               // the `ott keys` records it reads
  const char *how;
};

const std::vector<BrokerInfo> &brokers();
const BrokerInfo *broker_info(const std::string &name);

class Broker {
public:
  Broker(std::string mode, KeyReader keys, Transport &t) : mode_(std::move(mode)), keys_(std::move(keys)), t_(t) {}
  virtual ~Broker() = default;
  virtual std::string name() const = 0;
  const std::string &mode() const { return mode_; }
  // A live Broker writes only after the caller's live gate passed (risk_gate.h); paper always may
  void allow_live_writes(bool yes) { live_writes_ = yes; }
  bool writable() const { return mode_ == "paper" || live_writes_; }
  // Recorded answers (--recorded): no key is read and nothing is signed
  void recorded(bool yes) { recorded_ = yes; }

  virtual Result account(Account &out) = 0;
  virtual Result positions(std::vector<Position> &out) = 0;
  virtual Result orders(std::vector<OrderState> &out, bool open_only) = 0;
  // The request place() would send, built and checked but not sent (the preview; the tests)
  virtual Result place_request(const Order &o, Request &out) = 0;
  virtual Result place(const Order &o, OrderState &out) = 0;
  virtual Result cancel(const std::string &order_id) = 0;
  virtual Result replace(const std::string &order_id, double qty, double limit, double stop, OrderState &out) = 0;
  // The filled orders between two UTC times (YYYY-MM-DDTHH:MM:SS.000Z), oldest first; notes: orders that need a look
  // (multi-leg option fills with no per-leg price). A read: never sends an order.
  virtual Result fills(const std::string &from_utc, const std::string &to_utc, std::vector<Fill> &out, std::vector<std::string> &notes) {
    (void)from_utc, (void)to_utc, (void)out, (void)notes;
    return Result::fail(name() + ": the fill history is not built for this broker yet (export its trades as CSV: ott tax import)", "config");
  }

  // A watch list named name with these stock symbols: made when the account has none by that name, else the symbols
  // are added to it. id: its id; added: the symbols sent. A write to the account (not an order): writable() first.
  virtual Result watchlist(const std::string &name, const std::vector<std::string> &symbols, std::string &id, bool &made) {
    (void)name, (void)symbols, (void)id, (void)made;
    return Result::fail(this->name() + ": watch lists are not built for this broker", "config");
  }

  // Every request sent (for the report; never with a key)
  int requests() const { return requests_; }

protected:
  // Send with the key headers added by sign(); retried once on no answer or 429 / 5xx for reads only
  Response send(Request r, bool read);
  virtual Result sign(Request &r) = 0;   // add the key headers / signature
  Result refuse_write(const std::string &what) const;
  Result from(const Response &r, const std::string &what) const;   // an error answer as a Result
  bool key(const std::string &record, const std::string &field, std::string &value) const;

  std::string mode_;
  KeyReader keys_;
  Transport &t_;
  bool live_writes_ = false, recorded_ = false;
  int requests_ = 0;
};

// A broker by name for a mode (paper, live); nullptr + error when there is none or it has no such mode
std::unique_ptr<Broker> make_broker(const std::string &name, const std::string &mode, KeyReader keys, Transport &t,
                                    std::string &error);

// Our client order id: ott-<YYYYMMDDHHMMSS>-<6 hex>
std::string new_client_id();

// Schwab's option symbol: AAPL260116C00200000 -> "AAPL  260116C00200000" (schwab.cpp)
std::string schwab_symbol(const std::string &occ);
// Webull's option legs (webull.cpp): an OCC symbol's fields, and the option_strategy of a set of legs
struct WebullLeg {
  std::string underlying, expiry, strike, side;   // expiry YYYY-MM-DD, strike "200.00", side buy / sell
  bool call = true;
  double strike_value = 0;
};
bool webull_option_leg(const std::string &occ, WebullLeg &out);
std::string webull_strategy(const std::vector<WebullLeg> &legs);

// Webull's request signature (webull.cpp; exposed for the tests): %-quote as urllib.parse.quote(s, safe=''), and the
// base64 HMAC-SHA256 of the sorted sign params (string_to_sign: the quoted text signed)
std::string webull_quote(const std::string &s);
std::string webull_signature(const std::string &path, std::vector<std::pair<std::string, std::string>> sign, const std::string &body,
                             const std::string &secret, std::string *string_to_sign);

nlohmann::ordered_json account_json(const Account &a);
nlohmann::ordered_json position_json(const Position &p);
nlohmann::ordered_json order_state_json(const OrderState &o);
nlohmann::ordered_json order_json(const Order &o);
// The request as JSON for a preview: method, URL, body; the headers' names only (a value may be a key)
nlohmann::ordered_json request_json(const Request &r);

}  // namespace ott::broker

#endif  // OTT_BROKER_BROKER_H
