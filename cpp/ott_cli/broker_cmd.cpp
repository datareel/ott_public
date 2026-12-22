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
// broker_cmd.cpp: `ott broker` (broker_cmd.h)
//
//   ott broker list                                   the brokers, their switches, the keys they read
//   ott broker account|positions|orders BROKER        read the account (--mode paper|live; orders: --all)
//   ott broker fills|pnl BROKER                       the filled orders as trades.csv rows; P&L by ticker (tax_more_cmd.h)
//   ott broker watchlist BROKER --name N --symbols A,B [--yes]   a watch list in the broker's app (Webull; no order)
//   ott broker order BROKER --symbol S --side buy|sell --qty N [--type limit --limit P] [--stop P] [--asset A]
//                    [--intent open|close] [--risk-stop P] [--price P] [--tif day] [--extended]
//                    [--legs SYM:buy:open,SYM:sell:open] [--preview | --yes]
//                    [--class bracket|oco --take-profit P --stop-loss P] [--trail-percent P | --trail-price P]
//                    [--override-limits "REASON"]   this one order goes past max_orders_minute and max_orders_day
//                                                   (the reason is logged; every other rule still holds)
//   ott broker cancel BROKER ID --yes;  ott broker replace BROKER ID [--qty] [--limit] [--stop] [--override-limits R] --yes
//   ott broker enable|disable BROKER --mode paper|live --asset A [--confirm "LIVE BROKER ASSET"]
//   ott broker risk [--mode paper|live];  ott broker risk set KEY=VALUE ... --mode paper|live
//   ott broker log [DAY]                              the writes OTT sent (or refused), from trading/broker_log.jsonl
//   ott broker halt [BROKER|all] [--mode live|paper|all]   the kill switch: every switch off at once (no confirmation
//                                                     to stop; open orders stay at the broker: cancel them there)
//
// --recorded FILE answers every request from a recorded answers file (RecordedTransport): no network and no key.
// A live broker sends nothing (not even a read) while all its live switches are off; a write goes only after the
// switch and the risk gate (risk.h) pass and --yes is given; a write to an account whose keys come from the
// drsecrets copy (OSA's accounts) is always refused.
// ----------------------------------------------------------- //
#include "broker_cmd.h"
#include "tax_more_cmd.h"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "broker.h"
#include "calendar.h"
#include "clock.h"
#include "platform.h"
#include "risk.h"

namespace ott {
namespace cli {

namespace {

namespace bk = ott::broker;
using oj = nlohmann::ordered_json;

int fail(const std::string &why, int rc = 1) {
  std::cerr << "ott: " << why << "\n";
  return rc;
}
std::string money(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.2f", v);
  return b;
}
std::string num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%.10g", v);
  return b;
}
bool read_double(const CmdArgs &a, const char *k, double &v, std::string &why) {
  v = 0;
  if(!a.has(k)) return true;
  char *end = nullptr;
  const std::string s = a.get(k);
  v = std::strtod(s.c_str(), &end);
  if(s.empty() || !end || *end || v < 0) {
    why = std::string("--") + k + " is a number 0 or above";
    return false;
  }
  return true;
}
std::string now_iso() { return ooa::eastern_iso(ooa::SimClock::system_wall()); }

std::string log_path(const std::string &data) { return platform::path_join(platform::path_join(data, "trading"), "broker_log.jsonl"); }

// One broker log entry: the Eastern time to read and the UTC epoch seconds the throttle counts with (no DST repeat)
bool log_write(const std::string &data, oj e) {
  std::string err;
  if(!platform::make_private_dir(platform::path_join(data, "trading"), &err)) return false;
  std::ofstream f(std::filesystem::u8path(log_path(data)), std::ios::app | std::ios::binary);
  const ooa::Timestamp now = ooa::SimClock::system_wall();
  e["time"] = ooa::eastern_iso(now);
  e["epoch"] = static_cast<long long>(now / 1000000000LL);
  f << e.dump() << "\n";
  f.flush();
  return static_cast<bool>(f);
}

// The throttle needs the log: it must be writable before anything is sent (an order that cannot be recorded is not sent)
bool log_writable(const std::string &data, std::string &why) {
  std::string err;
  if(!platform::make_private_dir(platform::path_join(data, "trading"), &err)) {
    why = err;
    return false;
  }
  std::ofstream f(std::filesystem::u8path(log_path(data)), std::ios::app | std::ios::binary);
  if(!f) {
    why = "cannot write " + log_path(data);
    return false;
  }
  return true;
}

struct Conn {
  std::unique_ptr<bk::Transport> t;
  std::unique_ptr<bk::Broker> b;
  bool recorded = false;
};

// The broker, after the mode's checks: a live broker with every live switch off sends nothing
int open_broker(const CmdArgs &a, const std::string &broker, const std::string &mode, const bk::Switches &s, data::KeyReader keys,
                Conn &c) {
  if(!bk::broker_info(broker)) return fail("no broker " + broker + " (ott broker list)", 2);
  if(mode != "paper" && mode != "live") return fail("--mode is paper or live", 2);
  c.recorded = a.has("recorded");
  if(mode == "live" && !s.any_on(broker, "live") && !c.recorded)
    return fail("live " + broker + " is off: OTT sends it nothing, not even a read (turning it on is the owner's step: ott broker enable " +
                    broker + " --mode live --asset ASSET --confirm \"LIVE " + broker + " ASSET\")",
                3);
  if(c.recorded) {
    auto r = std::make_unique<bk::RecordedTransport>();
    std::string err;
    if(!r->load(a.get("recorded"), err)) return fail(err, 2);
    c.t = std::move(r);
  } else
    c.t = std::make_unique<bk::TlsTransport>();
  std::string err;
  c.b = bk::make_broker(broker, mode, c.recorded ? data::KeyReader() : keys, *c.t, err);
  if(!c.b) return fail(err, 2);
  c.b->recorded(c.recorded);
  return 0;
}

int show_result(const bk::Result &r) {
  if(r.ok) return 0;
  std::cerr << "ott: " << r.error << "\n";
  return r.code == "refused" ? 3 : r.code == "config" ? 2 : 1;
}

void print_account(const bk::Account &x) {
  std::printf("account %s (%s, %s)\n", x.id.c_str(), x.type.c_str(), x.status.c_str());
  std::printf("  equity        %s\n  cash          %s\n  buying power  %s\n", money(x.equity).c_str(), money(x.cash).c_str(),
              money(x.buying_power).c_str());
  if(x.day_pl != 0) std::printf("  today         %s%s\n", x.day_pl >= 0 ? "+" : "", money(x.day_pl).c_str());
  if(x.pattern_day_trader || x.day_trades) std::printf("  day trades    %d%s\n", x.day_trades, x.pattern_day_trader ? " (pattern day trader)" : "");
}

// --legs SYM:buy:open,SYM:sell:open[:ratio]
bool parse_legs(const std::string &s, std::vector<bk::Leg> &out, std::string &why) {
  std::stringstream ss(s);
  std::string item;
  while(std::getline(ss, item, ',')) {
    std::vector<std::string> p;
    std::stringstream is(item);
    std::string w;
    while(std::getline(is, w, ':')) p.push_back(w);
    if(p.size() < 2 || p.size() > 4) {
      why = "--legs SYMBOL:buy|sell[:open|close[:ratio]],...";
      return false;
    }
    bk::Leg l;
    l.symbol = p[0];
    l.side = p[1];
    if(p.size() > 2) l.intent = p[2];
    if(p.size() > 3) l.ratio = std::atoi(p[3].c_str());
    if((l.side != "buy" && l.side != "sell") || (!l.intent.empty() && l.intent != "open" && l.intent != "close") || l.ratio < 1) {
      why = "a leg is SYMBOL:buy|sell[:open|close[:ratio]]";
      return false;
    }
    out.push_back(l);
  }
  return true;
}

int cmd_list(const CmdArgs &a, const bk::Switches &s, const bk::RiskSettings &r, bool shared_keys) {
  if(a.has("json")) {
    oj b = oj::array();
    for(const auto &i : bk::brokers()) {
      oj as = oj::array();
      for(const auto &x : i.assets) as.push_back(x);
      b.push_back({{"name", i.name}, {"title", i.title}, {"assets", as}, {"paper", i.paper}, {"keys", i.keys}, {"how", i.how}});
    }
    oj out = {{"schema", "ott_broker_list/1"}, {"brokers", b}, {"switches", bk::switches_json(s)["brokers"]}, {"risk", bk::risk_json(r)},
              {"shared_keys", shared_keys}};
    std::cout << out.dump(2) << "\n";
    return 0;
  }
  for(const auto &i : bk::brokers()) {
    std::printf("%-9s %s\n", i.name, i.title);
    std::string as;
    for(const auto &x : i.assets) as += (as.empty() ? "" : ", ") + x;
    std::printf("  assets  %s\n  keys    %s\n", as.c_str(), i.keys);
    for(const char *m : {"paper", "live"}) {
      if(std::string(m) == "paper" && !i.paper) {
        std::printf("  paper   none (%s)\n", i.how);
        continue;
      }
      std::string on;
      for(const auto &x : i.assets) on += std::string(on.empty() ? "" : ", ") + x + (s.is_on(i.name, m, x) ? " ON" : " off");
      std::printf("  %-7s %s\n", m, on.c_str());
    }
  }
  if(shared_keys) std::printf("\nkeys: OTT's own keys first, then the drsecrets copy (OSA's accounts) for the rest: reads only, a write with a drsecrets key is refused\n");
  return 0;
}

int cmd_risk(const CmdArgs &a, const std::string &data, bk::RiskSettings &r) {
  if(a.pos.size() > 1 && a.pos[1] == "set") {
    const std::string mode = a.get("mode");
    if(mode != "paper" && mode != "live") return fail("ott broker risk set KEY=VALUE ... --mode paper|live", 2);
    if(a.pos.size() < 3) return fail("ott broker risk set KEY=VALUE ... --mode paper|live", 2);
    for(std::size_t i = 2; i < a.pos.size(); i++) {
      const auto eq = a.pos[i].find('=');
      if(eq == std::string::npos) return fail("KEY=VALUE, not " + a.pos[i], 2);
      std::string err;
      if(!bk::set_limit(r.of(mode), a.pos[i].substr(0, eq), a.pos[i].substr(eq + 1), err)) return fail(err, 2);
    }
    std::string err;
    if(!bk::save_risk(data, r, err)) return fail(err);
  }
  oj j = bk::risk_json(r);
  if(a.has("json")) {
    std::cout << j.dump(2) << "\n";
    return 0;
  }
  for(const char *m : {"paper", "live"}) {
    if(a.has("mode") && a.get("mode") != m) continue;
    std::printf("%s\n", m);
    for(auto it = j[m].begin(); it != j[m].end(); ++it) std::printf("  %-20s %s\n", it.key().c_str(), it.value().dump().c_str());
  }
  return 0;
}

// The orders this broker and mode sent (the broker log): in the last 60 seconds (every order and replace) and today
// (opening ones). Sent means it left: "ok" and "failed" both count (a request that timed out may have reached the
// broker); "refused" never left. Recorded test runs (--recorded) and real sends are counted apart: a test run never
// holds back a real order. False when the log exists but cannot be read: the caller refuses then (the throttle never
// counts 0 for a log it could not read).
bool count_sends(const std::string &data, const std::string &broker, const std::string &mode, bool recorded, int &minute,
                 int &day) {
  minute = day = 0;
  const ooa::Timestamp now = ooa::SimClock::system_wall();
  const long long now_s = static_cast<long long>(now / 1000000000LL);
  const std::string since = ooa::eastern_iso(now - 60LL * 1000000000LL), today = ooa::eastern_iso(now).substr(0, 10);
  std::error_code ec;
  if(!std::filesystem::exists(std::filesystem::u8path(log_path(data)), ec)) return true;
  std::ifstream f(std::filesystem::u8path(log_path(data)));
  if(!f) return false;
  std::string line;
  while(std::getline(f, line)) {
    if(line.find("\"order\"") == std::string::npos && line.find("\"replace\"") == std::string::npos) continue;
    oj e = oj::parse(line, nullptr, false);
    if(e.is_discarded() || !e.is_object()) continue;
    auto str = [&](const char *k) {
      auto it = e.find(k);
      return it != e.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    const std::string action = str("action"), result = str("result");
    if(str("broker") != broker || str("mode") != mode || (action != "order" && action != "replace") ||
       (result != "ok" && result != "failed"))
      continue;
    auto rec = e.find("recorded");
    if((rec != e.end() && rec->is_boolean() && rec->get<bool>()) != recorded) continue;
    auto ep = e.find("epoch");
    const std::string t = str("time");
    if(ep != e.end() && ep->is_number()) {
      if(ep->get<double>() >= static_cast<double>(now_s - 60)) minute++;
    } else if(t >= since) {
      minute++;
    }
    auto op = e.find("opening");
    const bool opening = op == e.end() || !op->is_boolean() || op->get<bool>();
    if(action == "order" && t.rfind(today, 0) == 0 && opening) day++;
  }
  return true;
}

// One order write at a time per data folder (count, gate, send, log): parallel scripts cannot all pass the throttle
bool lock_writes(platform::FileLock &lock, const std::string &data, std::string &why) {
  std::string err;
  if(!platform::make_private_dir(platform::path_join(data, "trading"), &err) ||
     !lock.acquire(platform::path_join(platform::path_join(data, "trading"), "broker_send.lock"), true, &err)) {
    why = "cannot lock the broker log: " + err;
    return false;
  }
  return true;
}

// The kill switch: every switch of the broker (or every broker) off, in the mode (or both); nothing is sent
int cmd_halt(const CmdArgs &a, const std::string &data, bk::Switches &s) {
  const std::string which = a.pos.size() > 1 ? a.pos[1] : "all", mode = a.get("mode", "all");
  if(mode != "all" && mode != "live" && mode != "paper") return fail("--mode is live, paper or all", 2);
  if(which != "all" && !bk::broker_info(which)) return fail("no broker " + which + " (alpaca, schwab, webull, coinbase, or all)", 2);
  int turned = 0;
  std::string err;
  for(auto &b : s.on) {
    if(which != "all" && b.first != which) continue;
    for(auto &m : b.second) {
      if(mode != "all" && m.first != mode) continue;
      for(auto &x : m.second)
        if(x.second) {
          x.second = false;
          s.changed[b.first + "/" + m.first + "/" + x.first] = now_iso() + " off (halt)";
          turned++;
        }
    }
  }
  if(turned && !bk::save_switches(data, s, err)) return fail(err, 1);   // one write: every switch off together
  log_write(data, {{"broker", which}, {"mode", mode}, {"action", "halt"}, {"result", "ok"},
                   {"detail", std::to_string(turned) + " switch(es) turned off"}});
  std::printf("HALT: %d switch(es) turned off (%s, %s mode). OTT sends no order on them until they are enabled again.\n"
              "Orders already at the broker stay there: list them with ott broker orders BROKER and cancel them\n"
              "(ott broker cancel BROKER ID --yes) or in the broker's own app.\n",
              turned, which.c_str(), mode.c_str());
  return 0;
}

int cmd_log(const CmdArgs &a, const std::string &data) {
  const std::string day = a.pos.size() > 1 ? a.pos[1] : "";
  std::ifstream f(std::filesystem::u8path(log_path(data)));
  std::string line;
  oj all = oj::array();
  while(std::getline(f, line)) {
    oj e = oj::parse(line, nullptr, false);
    if(e.is_discarded()) continue;
    if(!day.empty() && e.value("time", std::string()).rfind(day, 0) != 0) continue;
    all.push_back(e);
  }
  if(a.has("json")) {
    std::cout << oj({{"schema", "ott_broker_log/1"}, {"entries", all}}).dump(2) << "\n";
    return 0;
  }
  if(all.empty()) std::printf("no broker writes%s\n", day.empty() ? "" : (" on " + day).c_str());
  for(const auto &e : all)
    std::printf("%s  %-8s %-5s %-7s %-6s %s\n", e.value("time", std::string()).c_str(), e.value("broker", std::string()).c_str(),
                e.value("mode", std::string()).c_str(), e.value("action", std::string()).c_str(), e.value("result", std::string()).c_str(),
                e.value("detail", std::string()).c_str());
  return 0;
}

}  // namespace

// The key record a broker's writes sign with in a mode
std::string key_record(const std::string &broker, const std::string &mode) {
  if(broker == "coinbase") return "coinbase_trade";
  if(broker == "schwab") return "schwab";
  return broker + "_" + mode;   // alpaca_paper, alpaca_live, webull_paper, webull_live
}

int broker_command(const CmdArgs &a, const std::string &data, data::KeyReader keys, bool shared_keys,
                   std::function<bool(const std::string &record)> from_drsecrets) {
  const std::string sub = a.pos.empty() ? "list" : a.pos[0];
  bk::Switches s;
  bk::RiskSettings risk;
  std::string err;
  if(!bk::load_switches(data, s, err)) {
    // the kill switch still works when brokers.json is damaged: every switch off is the safe state to write
    if(sub == "halt") {
      if(!bk::save_switches(data, bk::Switches(), err)) return fail(err);
      std::printf("brokers.json could not be read; wrote it with every switch off: nothing is sent until you turn one on\n");
      return 0;
    }
    return fail(err);
  }
  if(sub == "halt") return cmd_halt(a, data, s);   // before the risk file: a damaged risk.json never stops the kill switch
  if(!bk::load_risk(data, risk, err)) return fail(err);
  if(sub == "list") return cmd_list(a, s, risk, shared_keys);
  if(sub == "risk") return cmd_risk(a, data, risk);
  if(sub == "log") return cmd_log(a, data);
  if(sub == "enable" || sub == "disable") {
    if(a.pos.size() < 2 || !a.has("mode") || !a.has("asset"))
      return fail("ott broker " + sub + " BROKER --mode paper|live --asset stock|option|crypto_spot|crypto_future", 2);
    const bool on = sub == "enable";
    if(!bk::set_switch(data, a.pos[1], a.get("mode"), a.get("asset"), on, a.get("confirm"), err)) return fail(err, 2);
    std::printf("%s %s %s: %s\n", a.pos[1].c_str(), a.get("mode").c_str(), a.get("asset").c_str(), on ? "ON" : "off");
    if(on && a.get("mode") == "live")
      std::printf("live trading is ON for this broker and asset: every order still passes the risk gate (ott broker risk --mode live)\n");
    return 0;
  }
  if(sub != "account" && sub != "positions" && sub != "orders" && sub != "order" && sub != "cancel" && sub != "replace" &&
     sub != "fills" && sub != "pnl" && sub != "watchlist")
    return fail("ott broker list|account|positions|orders|fills|pnl|watchlist|order|cancel|replace|enable|disable|risk|log|halt", 2);
  if(a.pos.size() < 2) return fail("ott broker " + sub + " BROKER (alpaca, schwab, webull, coinbase)", 2);
  const std::string broker = a.pos[1];
  const bk::BrokerInfo *info = bk::broker_info(broker);
  const std::string mode = a.get("mode", info && info->paper ? "paper" : "live");
  Conn c;
  if(int rc = open_broker(a, broker, mode, s, keys, c)) return rc;
  bk::Broker &b = *c.b;
  const bool json = a.has("json");
  if(sub == "fills" || sub == "pnl") return broker_fills(a, broker, mode, b, data);   // reads only (tax_more_cmd.h)

  if(sub == "account") {
    bk::Account x;
    if(int rc = show_result(b.account(x))) return rc;
    if(json) std::cout << oj({{"schema", "ott_broker_account/1"}, {"broker", broker}, {"mode", mode}, {"account", bk::account_json(x)}}).dump(2) << "\n";
    else {
      std::printf("%s %s ", broker.c_str(), mode.c_str());
      print_account(x);
    }
    return 0;
  }
  if(sub == "positions") {
    std::vector<bk::Position> ps;
    if(int rc = show_result(b.positions(ps))) return rc;
    oj l = oj::array();
    for(const auto &p : ps) l.push_back(bk::position_json(p));
    if(json) std::cout << oj({{"schema", "ott_broker_positions/1"}, {"broker", broker}, {"mode", mode}, {"positions", l}}).dump(2) << "\n";
    else {
      std::printf("%s %s: %zu position%s\n", broker.c_str(), mode.c_str(), ps.size(), ps.size() == 1 ? "" : "s");
      for(const auto &p : ps)
        std::printf("  %-22s %-13s %10s @ %-10s value %-10s P/L %s\n", p.symbol.c_str(), p.asset.c_str(), num(p.qty).c_str(),
                    money(p.avg_price).c_str(), money(p.market_value).c_str(), money(p.unrealized).c_str());
    }
    return 0;
  }
  if(sub == "orders") {
    std::vector<bk::OrderState> os;
    if(int rc = show_result(b.orders(os, !a.has("all")))) return rc;
    oj l = oj::array();
    for(const auto &o : os) l.push_back(bk::order_state_json(o));
    if(json) std::cout << oj({{"schema", "ott_broker_orders/1"}, {"broker", broker}, {"mode", mode}, {"open_only", !a.has("all")}, {"orders", l}}).dump(2) << "\n";
    else {
      std::printf("%s %s: %zu %sorder%s\n", broker.c_str(), mode.c_str(), os.size(), a.has("all") ? "" : "open ", os.size() == 1 ? "" : "s");
      for(const auto &o : os)
        std::printf("  %-14s %-22s %-5s %-10s %8s filled %-8s %s\n", o.id.empty() ? o.client_id.c_str() : o.id.c_str(), o.symbol.c_str(),
                    o.side.c_str(), o.type.c_str(), num(o.qty).c_str(), num(o.filled_qty).c_str(), o.status.c_str());
    }
    return 0;
  }

  // ---- the writes ----
  oj entry = {{"broker", broker}, {"mode", mode}, {"action", sub}, {"recorded", c.recorded}};
  auto refuse = [&](const std::string &why, int rc) {
    entry["result"] = "refused";
    entry["detail"] = why;
    if(!a.has("preview")) log_write(data, entry);
    return fail(why, rc);
  };
  // --override-limits "REASON": the owner sends this one order (or replace) past the two throttles; the reason goes
  // in the log. A bare flag (no reason) is refused, so a script cannot skip them by accident.
  std::string override_reason;
  if(a.has("override-limits")) {
    override_reason = a.get("override-limits");
    while(!override_reason.empty() && std::isspace(static_cast<unsigned char>(override_reason.back()))) override_reason.pop_back();
    while(!override_reason.empty() && std::isspace(static_cast<unsigned char>(override_reason.front()))) override_reason.erase(override_reason.begin());
    if(override_reason.empty() || override_reason == "1")
      return fail("--override-limits needs the reason in words: --override-limits \"year-end sells\"", 2);
    entry["override_limits"] = override_reason;
  }
  if(shared_keys && !c.recorded && (!from_drsecrets || from_drsecrets(key_record(broker, mode))))
    return refuse("the key " + key_record(broker, mode) + " comes from the drsecrets copy (OSA's accounts): OTT only reads it. "
                  "Store OTT's own key (ott keys set " + key_record(broker, mode) + ") to trade",
                  3);
  if(sub == "watchlist") {
    // a watch list in the broker's app: a write to the account, never an order (the switch and --yes; no risk gate)
    std::vector<std::string> syms;
    {
      std::stringstream ss(a.get("symbols"));
      std::string t;
      while(std::getline(ss, t, ',')) {
        while(!t.empty() && std::isspace(static_cast<unsigned char>(t.front()))) t.erase(t.begin());
        while(!t.empty() && std::isspace(static_cast<unsigned char>(t.back()))) t.pop_back();
        for(char &ch : t) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if(!t.empty() && std::find(syms.begin(), syms.end(), t) == syms.end()) syms.push_back(t);
      }
    }
    const std::string name = a.get("name");
    if(name.empty() || syms.empty()) return fail("ott broker watchlist BROKER --name NAME --symbols A,B,... [--yes]", 2);
    std::string list;
    for(const auto &x : syms) list += (list.empty() ? "" : ", ") + x;
    entry["watchlist"] = name;
    entry["symbols"] = syms;
    if(!a.has("yes")) {
      std::printf("would make (or add to) the %s %s watch list \"%s\": %s\nadd --yes to send it (no order is placed)\n", broker.c_str(),
                  mode.c_str(), name.c_str(), list.c_str());
      return 0;
    }
    if(!s.any_on(broker, mode)) return refuse(mode + " " + broker + " is off (ott broker enable)", 3);
    std::string why;
    if(!log_writable(data, why)) return refuse(why, 1);
    if(mode == "live") b.allow_live_writes(true);   // the switch is on; a watch list holds no order
    std::string id;
    bool made = false;
    bk::Result r = b.watchlist(name, syms, id, made);
    b.allow_live_writes(false);
    entry["result"] = r.ok ? "sent" : "failed";
    if(!r.ok) entry["detail"] = r.error;
    if(!id.empty()) entry["watchlist_id"] = id;
    if(!log_write(data, entry)) std::fprintf(stderr, "warning: the watch list was sent but could not be written to %s\n", log_path(data).c_str());
    if(!r.ok) return fail(r.error, 1);
    std::printf("%s watch list \"%s\" (%s): %zu symbol%s added: %s\n", made ? "made the" : "added to the", name.c_str(), id.c_str(),
                syms.size(), syms.size() == 1 ? "" : "s", list.c_str());
    return 0;
  }
  if(sub == "cancel" || sub == "replace") {
    if(a.pos.size() < 3) return fail("ott broker " + sub + " BROKER ORDER_ID --yes", 2);
    const std::string id = a.pos[2];
    entry["order_id"] = id;
    if(!s.any_on(broker, mode)) return refuse(mode + " trading on " + broker + " is off (ott broker enable)", 3);
    if(!a.has("yes")) return fail("add --yes to " + sub + " order " + id + " at " + broker + " (" + mode + ")", 2);
    platform::FileLock lock;
    std::string why;
    double q = 0, l = 0, st = 0;
    if(sub == "replace") {
      // A replace can make an order bigger: it counts toward max_orders_minute, and a new size at a known price must
      // keep within max_order_value. A cancel only lowers the risk and is never held back.
      if(!read_double(a, "qty", q, err) || !read_double(a, "limit", l, err) || !read_double(a, "stop", st, err)) return fail(err, 2);
      const bk::Limits &lim = risk.of(mode);
      const double px = l > 0 ? l : st;
      if(lim.max_order_value > 0 && q > 0 && px > 0 && q * px > lim.max_order_value)
        return refuse("the new size " + num(q) + " x " + num(px) + " is over max_order_value " + money(lim.max_order_value), 3);
      if(!lock_writes(lock, data, why) || !log_writable(data, why)) return refuse(why, 1);
      int minute = 0, day = 0;
      if(!count_sends(data, broker, mode, c.recorded, minute, day)) return refuse("cannot read " + log_path(data) + " for the throttle", 1);
      if(lim.max_orders_minute > 0 && minute >= lim.max_orders_minute && !override_reason.empty()) entry["throttle_overridden"] = true;
      else if(lim.max_orders_minute > 0 && minute >= lim.max_orders_minute)
        return refuse(std::to_string(minute) + " orders and replaces in the last minute: max_orders_minute is " +
                          std::to_string(lim.max_orders_minute),
                      3);
    }
    if(mode == "live") b.allow_live_writes(true);   // the switch is on: a cancel lowers the risk; a replace passed the checks above
    bk::Result r;
    if(sub == "cancel") r = b.cancel(id);
    else {
      bk::OrderState o;
      r = b.replace(id, q, l, st, o);
    }
    entry["result"] = r.ok ? "ok" : "failed";
    entry["detail"] = r.ok ? sub + " " + id : r.error;
    if(!log_write(data, entry)) std::fprintf(stderr, "warning: the %s was sent but could not be written to %s\n", sub.c_str(), log_path(data).c_str());
    if(r.ok) std::printf("%s %s: %s sent\n", broker.c_str(), id.c_str(), sub.c_str());
    return show_result(r);
  }

  // order
  bk::Order o;
  o.symbol = a.get("symbol");
  o.side = a.get("side");
  o.intent = a.get("intent");
  o.asset = a.get("asset", "stock");
  o.type = a.get("type", a.has("trail-percent") || a.has("trail-price") ? "trailing_stop"
                         : a.has("limit") ? (a.has("stop") ? "stop_limit" : "limit") : a.has("stop") ? "stop" : "market");
  o.tif = a.get("tif", "day");
  o.extended = a.has("extended");
  o.client_id = a.get("client-id", bk::new_client_id());
  o.order_class = a.get("class");
  if(o.order_class == "simple") o.order_class.clear();
  double price = 0, risk_stop = 0;
  if(!read_double(a, "qty", o.qty, err) || !read_double(a, "limit", o.limit, err) || !read_double(a, "stop", o.stop, err) ||
     !read_double(a, "price", price, err) || !read_double(a, "risk-stop", risk_stop, err) || !read_double(a, "leverage", o.leverage, err) ||
     !read_double(a, "take-profit", o.take_profit, err) || !read_double(a, "stop-loss", o.stop_loss, err) ||
     !read_double(a, "trail-percent", o.trail_percent, err) || !read_double(a, "trail-price", o.trail_price, err))
    return fail(err, 2);
  if(a.has("legs") && !parse_legs(a.get("legs"), o.legs, err)) return fail(err, 2);
  if(o.legs.empty() && o.symbol.empty()) return fail("--symbol is needed (or --legs)", 2);
  bk::Request req;
  bk::Result pr = b.place_request(o, req);
  if(!pr.ok) return fail(pr.error, 2);
  entry["order"] = bk::order_json(o);
  // The gate's account view: the account and positions, read first (paper; live only with its switch on)
  bk::GateInput in;
  in.broker = broker;
  in.mode = mode;
  in.order = o;
  in.price = price;
  in.risk_stop = risk_stop;
  in.override_reason = override_reason;
  bk::Result r = b.account(in.account);
  if(r.ok) r = b.positions(in.positions);
  if(!r.ok) return refuse("the risk gate needs the account first: " + r.error, 1);
  // a close is checked against the position less the closes already waiting; when the broker cannot list its open
  // orders each close is held to the position alone
  if(bk::closing_order(o)) in.have_open_orders = b.orders(in.open_orders, true).ok;
  in.day_loss = in.account.day_pl < 0 ? -in.account.day_pl : 0;
  platform::FileLock lock;   // held through the send and its log line (a preview takes it too: it is short)
  std::string why;
  if(!lock_writes(lock, data, why)) return refuse(why, 1);
  if(!count_sends(data, broker, mode, c.recorded, in.orders_minute, in.orders_day))
    return refuse("cannot read " + log_path(data) + " for the throttle", 1);
  bk::GateResult g = bk::check_gate(in, s, risk);
  entry["opening"] = !g.closing;   // a "close" that does not lower a held position counts toward max_orders_day
  entry["gate"] = bk::gate_json(g);
  if(a.has("preview") || json) {
    oj out = {{"schema", "ott_broker_order/1"}, {"broker", broker}, {"mode", mode}, {"preview", a.has("preview")}, {"order", bk::order_json(o)},
              {"request", bk::request_json(req)}, {"gate", bk::gate_json(g)}};
    if(a.has("preview")) {
      std::cout << (json ? out.dump(2) : "") << (json ? "\n" : "");
      if(!json) {
        std::printf("%s %s preview: %s %s %s x %s (%s)\n", broker.c_str(), mode.c_str(), o.side.c_str(), o.legs.empty() ? o.symbol.c_str() : "combo",
                    o.asset.c_str(), num(o.qty).c_str(), o.type.c_str());
        std::printf("  value %s, loss to the stop %s\n  %s %s\n  %s\n", money(g.value).c_str(), money(g.loss).c_str(), req.method.c_str(),
                    req.url.c_str(), req.body.c_str());
        std::printf("  gate: %s\n", g.ok ? "passes" : "refuses");
        if(g.throttle_overridden) std::printf("    - past the order-count limits: --override-limits \"%s\"\n", override_reason.c_str());
        for(const auto &p : g.problems) std::printf("    - %s\n", p.c_str());
      }
      return g.ok ? 0 : 3;
    }
  }
  if(!g.ok) {
    std::string why;
    for(const auto &p : g.problems) why += (why.empty() ? "" : "; ") + p;
    return refuse("the risk gate refused the order: " + why, 3);
  }
  if(!a.has("yes")) return fail("the gate passes; add --yes to send it (or --preview to see the request)", 2);
  if(!log_writable(data, why)) return refuse(why + ": the order is not sent (the throttle counts from the log)", 1);
  if(mode == "live") b.allow_live_writes(true);   // the switch and the gate passed
  bk::OrderState st;
  r = b.place(o, st);
  entry["result"] = r.ok ? "ok" : "failed";
  entry["detail"] = r.ok ? "order " + (st.id.empty() ? st.client_id : st.id) : r.error;
  if(!log_write(data, entry)) std::fprintf(stderr, "warning: the order was sent but could not be written to %s\n", log_path(data).c_str());
  if(!r.ok) return show_result(r);
  if(json) std::cout << oj({{"schema", "ott_broker_order/1"}, {"broker", broker}, {"mode", mode}, {"preview", false}, {"state", bk::order_state_json(st)},
                            {"gate", bk::gate_json(g)}}).dump(2) << "\n";
  else std::printf("%s %s: order %s %s (%s)\n", broker.c_str(), mode.c_str(), st.id.empty() ? st.client_id.c_str() : st.id.c_str(), st.status.c_str(),
                   o.client_id.c_str());
  return 0;
}

}  // namespace cli
}  // namespace ott
