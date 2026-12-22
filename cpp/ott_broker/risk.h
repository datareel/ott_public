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
// ----------------------------------------------------------- //
// risk.h: the switches and the risk gate every broker write passes (PLAN sections 7 and 8).
//
// Switches (<data>/trading/brokers.json, schema ott_brokers/1): one per broker, mode (paper, live) and asset (stock,
// short, option, crypto_spot, crypto_future); every one starts off. A paper switch turns on with `ott broker enable`; a
// live switch also needs the typed confirmation "LIVE <broker> <asset>", and a live broker sends nothing at all
// (not even a read) while every one of its live switches is off.
//
// Limits (<data>/trading/risk.json, schema ott_risk/1): per mode. A live order must name its planned stop
// (--risk-stop) so that its loss is known before it is sent; the gate refuses any order past a limit, and stops
// every new opening order for the day once the day's realized loss reaches max_loss_day. Throttles against a runaway
// loop (a script, a data glitch): max_orders_minute counts every order sent to the broker and mode in the last 60
// seconds (closes too), max_orders_day the opening orders sent today. The kill switch: `ott broker halt` turns
// every switch off at once (no confirmation needed to stop).
// ----------------------------------------------------------- //
#ifndef OTT_BROKER_RISK_H
#define OTT_BROKER_RISK_H

#include <map>
#include <string>
#include <vector>

#include "broker.h"

namespace ott::broker {

const std::vector<std::string> &asset_names();   // stock, short, option, crypto_spot, crypto_future
// The switch an order needs: "short" for a stock sold to open (a short has its own switch), else its asset
std::string switch_asset(const Order &o);
std::string live_phrase(const std::string &broker, const std::string &asset);   // "LIVE alpaca stock"

struct Switches {
  // [broker][mode][asset]: on; missing = off
  std::map<std::string, std::map<std::string, std::map<std::string, bool>>> on;
  std::map<std::string, std::string> changed;   // "broker/mode/asset" -> when it last changed (Eastern ISO)

  bool is_on(const std::string &broker, const std::string &mode, const std::string &asset) const;
  bool any_on(const std::string &broker, const std::string &mode) const;
};

std::string switches_path(const std::string &data);
bool load_switches(const std::string &data, Switches &s, std::string &error);   // a missing file: all off
bool save_switches(const std::string &data, const Switches &s, std::string &error);
nlohmann::ordered_json switches_json(const Switches &s);

// Turn a switch on or off (checked: a known broker, mode and asset; the broker trades that asset there; live on
// needs confirm == live_phrase()). Saves the file.
bool set_switch(const std::string &data, const std::string &broker, const std::string &mode, const std::string &asset, bool on,
                const std::string &confirm, std::string &error);

struct Limits {
  double max_order_value = 0;     // qty * price (options: * 100) per order
  double max_loss_trade = 0;      // qty * |price - risk stop| (options: * 100)
  double max_loss_day = 0;        // the day's realized loss that stops new opening orders
  int max_open_positions = 0;
  double max_position_pct = 0;    // one order's value as a % of the account's equity
  double max_contracts = 0;       // options contracts / futures contracts per order
  bool require_stop = true;       // an order must name its risk stop
  int max_orders_minute = 0;      // orders and replaces sent in the last 60 seconds (every order, closes too)
  int max_orders_day = 0;         // opening orders sent today
};

struct RiskSettings {
  Limits paper, live;
  const Limits &of(const std::string &mode) const { return mode == "live" ? live : paper; }
  Limits &of(const std::string &mode) { return mode == "live" ? live : paper; }
};

RiskSettings default_risk();
std::string risk_path(const std::string &data);
bool load_risk(const std::string &data, RiskSettings &r, std::string &error);   // a missing file: default_risk()
bool save_risk(const std::string &data, const RiskSettings &r, std::string &error);
nlohmann::ordered_json risk_json(const RiskSettings &r);
// key=value for `ott broker risk set` (max_order_value=500 ...); false and error on a bad key or value
bool set_limit(Limits &l, const std::string &key, const std::string &value, std::string &error);

struct GateInput {
  std::string broker, mode;
  Order order;
  double price = 0;       // the order's price: the limit, else the caller's quote
  double risk_stop = 0;   // the planned stop (0: none)
  Account account;
  std::vector<Position> positions;
  double day_loss = 0;    // today's realized loss (>= 0)
  int orders_minute = 0;  // orders sent to this broker and mode in the last 60 seconds (the broker log)
  int orders_day = 0;     // opening orders sent to this broker and mode today
  std::vector<OrderState> open_orders;   // the account's open orders (closes already waiting count against a position)
  bool have_open_orders = false;         // false: the broker could not list them (each close is held to the position)
  // The owner's typed reason to send this one order past the two throttles (max_orders_minute, max_orders_day):
  // `--override-limits "REASON"`. Every other rule (the switch, the order value, the stop, the losses) still holds.
  std::string override_reason;
};

// The order says it is an exit: --intent close, or an oco / trailing stop not named an opening order. The gate takes
// it as a close only when close_reduces() agrees.
bool closing_order(const Order &o);
// True when the order lowers a position the account holds: the same symbol (every leg of a combo), the other side (a
// sell against a long, a buy against a short) and no more than the position less the closes already waiting at the
// broker. why: the reason when it does not.
bool close_reduces(const GateInput &in, std::string &why);

struct GateResult {
  bool ok = true;
  bool closing = false;                // taken as a close: closing_order() and close_reduces() (the limits pass it)
  std::vector<std::string> problems;   // each refused rule, in words
  double value = 0, loss = 0;          // the order's value and its loss to the risk stop
  bool throttle_overridden = false;    // a throttle would have refused it; override_reason let it pass
};

// Every rule, in order: the switch, the keys' source (a shared paper account takes no orders), the limits. A cancel
// or a closing order passes the limits (it lowers the risk) but not the switch or the throttle. A "close" that does
// not lower a held position is held to every limit, as an opening order.
GateResult check_gate(const GateInput &in, const Switches &s, const RiskSettings &r);
nlohmann::ordered_json gate_json(const GateResult &g);

}  // namespace ott::broker

#endif  // OTT_BROKER_RISK_H
