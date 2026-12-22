// ----------------------------------------------------------- //
// C++ Source Code File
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
// risk.cpp: the switches and the risk gate (risk.h)
// ----------------------------------------------------------- //
#include "risk.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "calendar.h"
#include "clock.h"
#include "platform.h"

namespace ott::broker {

namespace {

using J = nlohmann::json;
using OJ = nlohmann::ordered_json;

std::string trading_dir(const std::string &data) { return platform::path_join(data, "trading"); }

bool read_json(const std::string &path, J &out, bool &missing, std::string &error) {
  missing = false;
  std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
  if(!f) {
    missing = true;
    return true;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  out = J::parse(ss.str(), nullptr, false);
  if(out.is_discarded() || !out.is_object()) {
    error = path + ": not a JSON object";
    return false;
  }
  return true;
}

bool write_json(const std::string &path, const OJ &j, std::string &error) {
  if(!platform::make_private_dir(std::filesystem::u8path(path).parent_path().u8string(), &error)) return false;
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(std::filesystem::u8path(tmp), std::ios::binary | std::ios::trunc);
    if(!f) {
      error = "cannot write " + tmp;
      return false;
    }
    f << j.dump(2) << "\n";
    if(!f) {
      error = "cannot write " + tmp;
      return false;
    }
  }
  return platform::replace_file(tmp, path, &error);
}

bool known_mode(const std::string &m) { return m == "paper" || m == "live"; }

bool trades_asset(const std::string &broker, const std::string &asset) {
  const BrokerInfo *b = broker_info(broker);
  if(!b) return false;
  for(const auto &a : b->assets)
    if(a == asset) return true;
  return false;
}

double mult(const std::string &asset) { return asset == "option" ? 100.0 : 1.0; }

OJ limits_json(const Limits &l) {
  return {{"max_order_value", l.max_order_value}, {"max_loss_trade", l.max_loss_trade}, {"max_loss_day", l.max_loss_day},
          {"max_open_positions", l.max_open_positions}, {"max_position_pct", l.max_position_pct},
          {"max_contracts", l.max_contracts}, {"require_stop", l.require_stop}, {"max_orders_minute", l.max_orders_minute},
          {"max_orders_day", l.max_orders_day}};
}

int count_limit(double v) {
  if(!std::isfinite(v) || v <= 0) return 0;
  if(v >= 2147483647.0) return 2147483647;
  return static_cast<int>(std::ceil(v));
}

void limits_from(const J &j, Limits &l) {
  if(!j.is_object()) return;
  auto d = [&](const char *k, double &v) {
    if(j.contains(k) && j[k].is_number()) v = j[k].get<double>();
  };
  d("max_order_value", l.max_order_value);
  d("max_loss_trade", l.max_loss_trade);
  d("max_loss_day", l.max_loss_day);
  d("max_position_pct", l.max_position_pct);
  d("max_contracts", l.max_contracts);
  // A count: a number, clamped to 0..INT_MAX and rounded up (0.5 is 1, not 0 = off; a huge value is not undefined)
  auto n = [&](const char *k, int &v) {
    if(j.contains(k) && j[k].is_number()) v = count_limit(j[k].get<double>());
  };
  n("max_open_positions", l.max_open_positions);
  if(j.contains("require_stop") && j["require_stop"].is_boolean()) l.require_stop = j["require_stop"].get<bool>();
  n("max_orders_minute", l.max_orders_minute);
  n("max_orders_day", l.max_orders_day);
}

std::string money(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "$%.2f", v);
  return b;
}

}  // namespace

const std::vector<std::string> &asset_names() {
  static const std::vector<std::string> a = {"stock", "short", "option", "crypto_spot", "crypto_future"};
  return a;
}

std::string switch_asset(const Order &o) {
  return o.asset == "stock" && o.side == "sell" && o.intent == "open" ? "short" : o.asset;
}

std::string live_phrase(const std::string &broker, const std::string &asset) { return "LIVE " + broker + " " + asset; }

bool Switches::is_on(const std::string &broker, const std::string &mode, const std::string &asset) const {
  auto b = on.find(broker);
  if(b == on.end()) return false;
  auto m = b->second.find(mode);
  if(m == b->second.end()) return false;
  auto a = m->second.find(asset);
  return a != m->second.end() && a->second;
}

bool Switches::any_on(const std::string &broker, const std::string &mode) const {
  for(const auto &a : asset_names())
    if(is_on(broker, mode, a)) return true;
  return false;
}

std::string switches_path(const std::string &data) { return platform::path_join(trading_dir(data), "brokers.json"); }
std::string risk_path(const std::string &data) { return platform::path_join(trading_dir(data), "risk.json"); }

bool load_switches(const std::string &data, Switches &s, std::string &error) {
  s = Switches();
  J j;
  bool missing = false;
  if(!read_json(switches_path(data), j, missing, error)) return false;
  if(missing) return true;
  if(j.contains("brokers") && j["brokers"].is_object())
    for(auto b = j["brokers"].begin(); b != j["brokers"].end(); ++b)
      for(const char *m : {"paper", "live"})
        if(b.value().contains(m) && b.value()[m].is_object())
          for(auto a = b.value()[m].begin(); a != b.value()[m].end(); ++a)
            if(a.value().is_boolean()) s.on[b.key()][m][a.key()] = a.value().get<bool>();
  if(j.contains("changed") && j["changed"].is_object())
    for(auto c = j["changed"].begin(); c != j["changed"].end(); ++c)
      if(c.value().is_string()) s.changed[c.key()] = c.value().get<std::string>();
  return true;
}

OJ switches_json(const Switches &s) {
  OJ b = OJ::object();
  for(const auto &info : brokers()) {
    OJ x = OJ::object();
    for(const char *m : {"paper", "live"}) {
      if(std::string(m) == "paper" && !info.paper) continue;
      OJ a = OJ::object();
      for(const auto &asset : info.assets) a[asset] = s.is_on(info.name, m, asset);
      x[m] = a;
    }
    b[info.name] = x;
  }
  OJ c = OJ::object();
  for(const auto &kv : s.changed) c[kv.first] = kv.second;
  return {{"schema", "ott_brokers/1"}, {"brokers", b}, {"changed", c}};
}

bool save_switches(const std::string &data, const Switches &s, std::string &error) {
  return write_json(switches_path(data), switches_json(s), error);
}

bool set_switch(const std::string &data, const std::string &broker, const std::string &mode, const std::string &asset, bool on,
                const std::string &confirm, std::string &error) {
  const BrokerInfo *b = broker_info(broker);
  if(!b) {
    error = "no broker " + broker + " (alpaca, schwab, webull, coinbase)";
    return false;
  }
  if(!known_mode(mode)) {
    error = "the mode is paper or live";
    return false;
  }
  if(mode == "paper" && !b->paper) {
    error = std::string(b->title) + " has no paper account OTT can use";
    return false;
  }
  if(!trades_asset(broker, asset)) {
    std::string list;
    for(const auto &a : b->assets) list += (list.empty() ? "" : ", ") + a;
    error = std::string(b->title) + " trades " + list + " here, not " + asset;
    return false;
  }
  if(on && mode == "live" && confirm != live_phrase(broker, asset)) {
    error = "turning live trading on needs the typed confirmation --confirm \"" + live_phrase(broker, asset) + "\"";
    return false;
  }
  Switches s;
  if(!load_switches(data, s, error)) return false;
  s.on[broker][mode][asset] = on;
  s.changed[broker + "/" + mode + "/" + asset] = ooa::eastern_iso(ooa::SimClock::system_wall()) + (on ? " on" : " off");
  return save_switches(data, s, error);
}

RiskSettings default_risk() {
  RiskSettings r;
  // Paper: room to practice; live: small, capital preservation first (raise them with ott broker risk set)
  r.paper = {25000, 500, 1500, 20, 25, 20, true, 30, 200};
  r.live = {1000, 50, 150, 3, 10, 2, true, 5, 20};
  return r;
}

bool load_risk(const std::string &data, RiskSettings &r, std::string &error) {
  r = default_risk();
  J j;
  bool missing = false;
  if(!read_json(risk_path(data), j, missing, error)) return false;
  if(missing) return true;
  if(j.contains("paper")) limits_from(j["paper"], r.paper);
  if(j.contains("live")) limits_from(j["live"], r.live);
  return true;
}

OJ risk_json(const RiskSettings &r) {
  return {{"schema", "ott_risk/1"}, {"paper", limits_json(r.paper)}, {"live", limits_json(r.live)}};
}

bool save_risk(const std::string &data, const RiskSettings &r, std::string &error) { return write_json(risk_path(data), risk_json(r), error); }

bool set_limit(Limits &l, const std::string &key, const std::string &value, std::string &error) {
  if(key == "require_stop") {
    if(value != "true" && value != "false") {
      error = "require_stop is true or false";
      return false;
    }
    l.require_stop = value == "true";
    return true;
  }
  char *end = nullptr;
  const double v = std::strtod(value.c_str(), &end);
  if(value.empty() || !end || *end || !std::isfinite(v) || v < 0) {
    error = key + ": a number 0 or above (0 turns the limit off)";
    return false;
  }
  if(key == "max_order_value") l.max_order_value = v;
  else if(key == "max_loss_trade") l.max_loss_trade = v;
  else if(key == "max_loss_day") l.max_loss_day = v;
  else if((key == "max_open_positions" || key == "max_orders_minute" || key == "max_orders_day") &&
          (v != std::floor(v) || v > 2147483647.0)) {
    error = key + ": a whole number 0 or above (0 turns the limit off)";
    return false;
  } else if(key == "max_open_positions") l.max_open_positions = (int)v;
  else if(key == "max_position_pct") l.max_position_pct = v;
  else if(key == "max_contracts") l.max_contracts = v;
  else if(key == "max_orders_minute") l.max_orders_minute = (int)v;
  else if(key == "max_orders_day") l.max_orders_day = (int)v;
  else {
    error = "no limit " + key + " (max_order_value, max_loss_trade, max_loss_day, max_open_positions, max_position_pct, "
            "max_contracts, require_stop, max_orders_minute, max_orders_day)";
    return false;
  }
  return true;
}

bool closing_order(const Order &o) {
  return o.intent == "close" || ((o.order_class == "oco" || o.type == "trailing_stop") && o.intent != "open");
}

namespace {
// BTC-USD, BTC/USD and BTCUSD are one symbol (brokers write crypto pairs differently)
std::string same_symbol(const std::string &s) {
  std::string k;
  for(unsigned char c : s)
    if(c != '-' && c != '/' && c != ' ') k += static_cast<char>(std::toupper(c));
  return k;
}
std::string qty_text(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}
}  // namespace

bool close_reduces(const GateInput &in, std::string &why) {
  const Order &o = in.order;
  struct Want {
    std::string symbol, side;
    double qty;
  };
  std::vector<Want> want;
  if(o.legs.empty()) want.push_back({o.symbol, o.side, o.qty});
  for(const auto &l : o.legs) want.push_back({l.symbol, l.side, o.qty * (l.ratio > 0 ? l.ratio : 1)});
  for(const auto &w : want) {
    double held = 0;
    for(const auto &p : in.positions)
      if(same_symbol(p.symbol) == same_symbol(w.symbol) && std::isfinite(p.qty)) held += p.qty;
    if(std::fabs(held) < 1e-12) {
      why = "no position in " + w.symbol + " to close";
      return false;
    }
    if(!((w.side == "sell" && held > 0) || (w.side == "buy" && held < 0))) {
      why = "a " + w.side + " of " + w.symbol + " adds to the position (" + qty_text(held) + "), it does not close it";
      return false;
    }
    double waiting = 0;   // orders already at the broker on the same side of the same symbol
    if(in.have_open_orders)
      for(const auto &s : in.open_orders)
        if(same_symbol(s.symbol) == same_symbol(w.symbol) && s.side == w.side && std::isfinite(s.qty))
          waiting += std::max(0.0, s.qty - (std::isfinite(s.filled_qty) ? s.filled_qty : 0.0));
    const double room = std::fabs(held) - waiting;
    if(!(w.qty <= room + 1e-9)) {
      why = qty_text(w.qty) + " of " + w.symbol + " is more than the position (" + qty_text(std::fabs(held)) +
            (waiting > 0 ? ", " + qty_text(waiting) + " already in open orders" : std::string()) + ")";
      return false;
    }
  }
  return true;
}

GateResult check_gate(const GateInput &in, const Switches &s, const RiskSettings &r) {
  GateResult g;
  auto no = [&](const std::string &why) {
    g.ok = false;
    g.problems.push_back(why);
  };
  const Order &o = in.order;
  if(!known_mode(in.mode)) no("the mode is paper or live");
  const std::string sw = switch_asset(o);
  if(!s.is_on(in.broker, in.mode, sw))
    no(in.mode + " " + sw + " trading on " + in.broker + " is off (" +
       (in.mode == "live" ? "the owner's step: ott broker enable " + in.broker + " --mode live --asset " + sw + " --confirm \"" +
                                live_phrase(in.broker, sw) + "\""
                          : "ott broker enable " + in.broker + " --mode paper --asset " + sw) +
       ")");
  const Limits &l = r.of(in.mode);
  // an oco or a trailing stop is an exit unless it is named an opening order; it is taken as a close only when it
  // lowers a position the account holds (a "close" that opens, adds to or flips a position gets every limit)
  std::string not_close;
  const bool wants_close = closing_order(o);
  const bool closing = wants_close && close_reduces(in, not_close);
  g.closing = closing;
  const double m = mult(o.asset);
  double price = o.order_class == "oco" ? in.price : o.limit > 0 ? o.limit : in.price;
  if(o.type == "stop" && price <= 0) price = o.stop;
  if(o.order_class == "oco" && price <= 0) price = o.take_profit;
  g.value = o.qty * price * m;
  if(price <= 0) no("no price for the order (a limit, or the quote)");
  // a bracket carries its own stop: it is the planned stop unless --risk-stop names another
  const double risk_stop = in.risk_stop > 0 ? in.risk_stop : o.order_class == "bracket" ? o.stop_loss : 0;
  if(risk_stop > 0 && price > 0) {
    g.loss = o.qty * std::fabs(price - risk_stop) * m;
    const bool wrong_side = (o.side == "buy" && risk_stop >= price) || (o.side == "sell" && risk_stop <= price);
    if(!closing && wrong_side) no("the risk stop is on the wrong side of the price");
  }
  // the throttle holds every order back, closes too: a loop that sends orders without end is stopped either way
  // (the owner's --override-limits lets one order past both throttles, and the log keeps the reason)
  const bool override_throttle = !in.override_reason.empty();
  if(l.max_orders_minute > 0 && in.orders_minute >= l.max_orders_minute) {
    if(override_throttle) g.throttle_overridden = true;
    else
      no(std::to_string(in.orders_minute) + " orders sent in the last minute: max_orders_minute is " + std::to_string(l.max_orders_minute) +
         " (a runaway loop? ott broker halt stops everything; --override-limits \"REASON\" sends this one order past it)");
  }
  if(closing) return g;   // a close lowers the risk: the other limits do not hold it back
  if(l.max_orders_day > 0 && in.orders_day >= l.max_orders_day) {
    if(override_throttle) g.throttle_overridden = true;
    else
      no(std::to_string(in.orders_day) + " opening orders sent today: max_orders_day is " + std::to_string(l.max_orders_day) +
         " (--override-limits \"REASON\" sends this one order past it)");
  }
  if(l.require_stop && risk_stop <= 0) no("name the planned stop (--risk-stop): every order's loss is known first");
  if(l.max_order_value > 0 && g.value > l.max_order_value) no("the order is " + money(g.value) + ", over max_order_value " + money(l.max_order_value));
  if(l.max_loss_trade > 0 && g.loss > l.max_loss_trade) no("the loss to the stop is " + money(g.loss) + ", over max_loss_trade " + money(l.max_loss_trade));
  if(l.max_loss_day > 0 && in.day_loss >= l.max_loss_day)
    no("today's realized loss " + money(in.day_loss) + " reached max_loss_day " + money(l.max_loss_day) + ": no new trades today");
  if(l.max_open_positions > 0) {
    bool held = false;
    for(const auto &p : in.positions)
      if(p.symbol == o.symbol) held = true;
    if(!held && (int)in.positions.size() >= l.max_open_positions)
      no(std::to_string(in.positions.size()) + " positions open: max_open_positions is " + std::to_string(l.max_open_positions));
  }
  if(l.max_position_pct > 0 && in.account.equity > 0 && g.value > in.account.equity * l.max_position_pct / 100.0) {
    char b[64];
    std::snprintf(b, sizeof b, "%.1f%%", g.value / in.account.equity * 100.0);
    no(std::string("the order is ") + b + " of the account, over max_position_pct " + std::to_string((int)l.max_position_pct) + "%");
  }
  const double contracts = o.legs.empty() ? o.qty : o.qty * (double)o.legs.size();
  if(l.max_contracts > 0 && (o.asset == "option" || o.asset == "crypto_future") && contracts > l.max_contracts)
    no("the order is " + std::to_string((int)contracts) + " contracts, over max_contracts " + std::to_string((int)l.max_contracts));
  if(in.account.buying_power > 0 && g.value > in.account.buying_power && o.asset != "crypto_future")
    no("the order is " + money(g.value) + ", over the buying power " + money(in.account.buying_power));
  if(wants_close && !g.ok) g.problems.push_back("taken as an opening order: --intent close but " + not_close);
  return g;
}

OJ gate_json(const GateResult &g) {
  OJ p = OJ::array();
  for(const auto &x : g.problems) p.push_back(x);
  OJ j = {{"ok", g.ok}, {"closing", g.closing}, {"value", g.value}, {"loss", g.loss}, {"problems", p}};
  if(g.throttle_overridden) j["throttle_overridden"] = true;
  return j;
}

}  // namespace ott::broker
