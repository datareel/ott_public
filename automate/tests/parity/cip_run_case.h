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
// The CIP run parity case, shared by the fixture maker (oca_prod's run() and Coinbase client) and the OTT test (OTT's
// cip_run() and the copied client): a made-up market on Tuesday 2026-12-08 18:30 UTC (no market data):
//
//   Coinbase's /products answer: 22 products in Advanced Trade's format (numbers as text), with a stablecoin, a
//     wrapped coin, a disabled one, a delisted one, a EUR pair, a coin under the volume floor, one without
//     approximate_quote_24h_volume (price x volume) and one whose fields are missing
//   Coinbase's /product_book answers: made-up levels around each coin's last close; C3-USD's request fails
//   30 days of hourly bars for BTC, ETH and C0..C9 (seeded walks with their own drift, swing and busy hours);
//     C8-USD has only 120 bars; NOPE-USD (asked for by name) has none
//   Fear & Greed: 2026-12-08, 61, Greed
//
// cip_run_get(): OCA's Get answering /products and /product_book from this market. cip_run_report(): the run's
// files, failures and log as one text (the fixture's format).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_CIP_RUN_CASE_H
#define OTT_PARITY_CIP_RUN_CASE_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"
#include "providers.h"

namespace parity {

constexpr std::int64_t kCipRunLast = 1796752800LL;          // 2026-12-08T18:00:00Z, the last hourly bar
constexpr std::int64_t kCipRunNow = kCipRunLast + 1800;     // the run, while that bar forms

struct CipRunCoin {
  const char *product;
  double price0, drift, swing;
  int busy_shift;     // the coin's busy hours: (hour + shift) % 24 in 13..17
  int bars;
  double surge;       // the last 8 hours: this move an hour and 4 times the volume (0: none)
};

inline const std::vector<CipRunCoin> &cip_run_coins() {
  static const std::vector<CipRunCoin> v = {
      {"BTC-USD", 60000, 0.0008, 0.006, 0, 720, 0.002},  {"ETH-USD", 3000, -0.0005, 0.008, 2, 720, 0},
      {"C0-USD", 12, 0.006, 0.012, 20, 720, 0.012},      {"C1-USD", 3.5, -0.006, 0.014, 6, 720, -0.01},
      {"C2-USD", 0.8, 0.0, 0.007, 21, 720, 0.008},       {"C3-USD", 45, 0.009, 0.02, 4, 720, 0.015},
      {"C4-USD", 1.2, -0.009, 0.018, 22, 720, 0},        {"C5-USD", 220, 0.002, 0.009, 1, 720, 0.006},
      {"C6-USD", 0.05, 0.0012, 0.03, 19, 720, 0.02},     {"C7-USD", 9, -0.002, 0.015, 9, 720, -0.012},
      {"C8-USD", 2, 0.003, 0.01, 2, 120, 0},             {"C9-USD", 0.3, 0.012, 0.025, 23, 720, 0.01}};
  return v;
}

// One coin's hourly bars, oldest first: {t, o, h, l, c, v}
inline std::vector<std::vector<double>> cip_run_bars(const std::string &product) {
  std::vector<std::vector<double>> out;
  const auto &coins = cip_run_coins();
  for(std::size_t k = 0; k < coins.size(); k++) {
    const auto &c = coins[k];
    if(product != c.product) continue;
    std::uint64_t seed = 1000 + k * 7919;
    auto rnd = [&seed]() {
      seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
      return static_cast<double>(seed >> 11) / 9007199254740992.0;
    };
    double px = c.price0;
    for(int i = 0; i < c.bars; i++) {
      std::int64_t t = kCipRunLast - static_cast<std::int64_t>(c.bars - 1 - i) * 3600LL;
      int hour = static_cast<int>((t / 3600) % 24);
      bool busy = (hour + c.busy_shift) % 24 >= 13 && (hour + c.busy_shift) % 24 <= 17;
      bool surge = c.surge != 0 && i >= c.bars - 8;
      double o = px, cl = px * (1 + c.drift / 24 + (surge ? c.surge : 0) + (rnd() - 0.5) * c.swing * (busy ? 2.0 : 1.0));
      double hi = std::max(o, cl) * (1 + rnd() * c.swing / 3), lo = std::min(o, cl) * (1 - rnd() * c.swing / 3);
      double vol = std::floor((busy ? 3 : 1) * (500 + rnd() * 5000) * (1000.0 / c.price0 + 1) * (surge ? 4 : 1));
      out.push_back({static_cast<double>(t), o, hi, lo, cl, vol});
      px = cl;
    }
  }
  return out;
}

inline std::string cip_run_num(double x) {   // Coinbase sends numbers as text
  char b[40];
  std::snprintf(b, sizeof(b), "%.10g", x);
  return b;
}

// Coinbase's /products answer
inline oca::providers::json cip_run_products() {
  using J = oca::providers::json;
  J ps = J::array();
  auto add = [&](const std::string &pid, const std::string &base, const std::string &quote, double price, double vol,
                 double chg, double vchg, bool with_qv, const std::string &status, bool disabled) {
    J p = J::object();
    p["product_id"] = pid;
    p["price"] = cip_run_num(price);
    p["price_percentage_change_24h"] = cip_run_num(chg);
    p["volume_24h"] = cip_run_num(vol);
    p["volume_percentage_change_24h"] = cip_run_num(vchg);
    p["base_increment"] = "0.00000001";
    p["quote_increment"] = "0.01";
    p["quote_min_size"] = "1";
    p["base_min_size"] = "0.00000001";
    p["base_name"] = base == "BTC" ? "Bitcoin" : base == "ETH" ? "Ethereum" : "Coin " + base;
    p["quote_name"] = quote == "USD" ? "US Dollar" : "Euro";
    p["status"] = status;
    p["cancel_only"] = false;
    p["limit_only"] = false;
    p["post_only"] = false;
    p["trading_disabled"] = disabled;
    p["is_disabled"] = false;
    p["new"] = base == "C9";
    p["quote_currency_id"] = quote;
    p["base_currency_id"] = base;
    p["base_display_symbol"] = base;
    if(with_qv) p["approximate_quote_24h_volume"] = cip_run_num(price * vol);
    ps.push_back(p);
  };
  const auto &coins = cip_run_coins();
  for(std::size_t k = 0; k < coins.size(); k++) {
    std::string pid = coins[k].product, base = pid.substr(0, pid.find('-'));
    auto bars = cip_run_bars(pid);
    double last = bars.back()[4], day_ago = bars[bars.size() - 25][4], vol = 0;
    for(std::size_t i = bars.size() - 24; i < bars.size(); i++) vol += bars[i][5];
    double chg = (last / day_ago - 1) * 100;
    add(pid, base, "USD", last, vol * (40 + 10.0 * k), chg, -20 + 17.5 * k, k != 6, "online", false);
  }
  add("USDC-USD", "USDC", "USD", 1.0, 9e9, 0.01, 3, true, "online", false);
  add("WBTC-USD", "WBTC", "USD", 60100, 900, 1.1, 5, true, "online", false);
  add("OFF-USD", "OFF", "USD", 4, 9e7, 30, 150, true, "online", true);
  add("GONE-USD", "GONE", "USD", 2, 9e7, 25, 120, true, "delisted", false);
  add("BTC-EUR", "BTC", "EUR", 55000, 3000, 1.0, 2, true, "online", false);
  add("LOWV-USD", "LOWV", "USD", 1.5, 1000, 45, 300, true, "online", false);
  add("NOPE-USD", "NOPE", "USD", 0.9, 5e6, 8, 40, true, "online", false);
  ps.push_back(J{{"product_id", "ODD-USD"}, {"quote_currency_id", "USD"}, {"status", "online"}});   // fields missing
  return J{{"products", ps}, {"num_products", ps.size()}};
}

// Coinbase's /product_book answer for a coin: 30 levels a side around the last close
inline oca::providers::json cip_run_book(const std::string &pid) {
  using J = oca::providers::json;
  auto bars = cip_run_bars(pid);
  if(bars.empty()) throw std::runtime_error("404 Not Found");
  double mid = bars.back()[4];
  int k = 0;
  for(char ch : pid) k = (k * 31 + ch) % 97;
  double spread = mid * (0.0002 + 0.0004 * (k % 7)), step = mid * 0.001;
  double size_usd = 4000.0 * (1 + k % 5);
  J bids = J::array(), asks = J::array();
  for(int i = 0; i < 30; i++) {
    double bp = mid - spread / 2 - i * step, ap = mid + spread / 2 + i * step;
    bids.push_back(J{{"price", cip_run_num(bp)}, {"size", cip_run_num(size_usd / bp)}});
    asks.push_back(J{{"price", cip_run_num(ap)}, {"size", cip_run_num(size_usd * 1.2 / ap)}});
  }
  return J{{"pricebook", J{{"product_id", pid}, {"bids", bids}, {"asks", asks}, {"time", "2026-12-08T18:29:59.123456Z"}}},
           {"last", cip_run_num(mid)}};
}

// OCA's Get on the made-up market
inline oca::providers::Get cip_run_get() {
  return [](const std::string &url, const oca::http::Params &params, const oca::http::Headers &) {
    auto ends = [&](const std::string &s) { return url.size() >= s.size() && url.compare(url.size() - s.size(), s.size(), s) == 0; };
    std::map<std::string, std::string> p(params.begin(), params.end());
    if(ends("/products")) return cip_run_products();
    if(ends("/product_book")) {
      if(p["product_id"] == "C3-USD") throw std::runtime_error("503 Service Unavailable");
      return cip_run_book(p["product_id"]);
    }
    throw std::runtime_error("no such request: " + url);
  };
}

// A coin's bars as CANDLE rows (the bar store's: source coinbase)
inline std::vector<oca::py::Row> cip_run_candles(const std::string &product) {
  std::vector<oca::py::Row> out;
  for(const auto &b : cip_run_bars(product)) {
    oca::py::Row r;
    r["product_id"] = oca::py::Value::str(product);
    r["start"] = oca::py::Value::str(oca::records::utc_iso(static_cast<std::int64_t>(b[0])));
    r["open"] = oca::py::Value::number(b[1]);
    r["high"] = oca::py::Value::number(b[2]);
    r["low"] = oca::py::Value::number(b[3]);
    r["close"] = oca::py::Value::number(b[4]);
    r["volume"] = oca::py::Value::number(b[5]);
    r["source"] = oca::py::Value::str("coinbase");
    out.push_back(r);
  }
  return out;
}

inline oca::py::Row cip_run_fear_greed() {
  oca::py::Row r;
  r["date"] = oca::py::Value::str("2026-12-08");
  r["value"] = oca::py::Value::integer(61);
  r["label"] = oca::py::Value::str("Greed");
  return r;
}

// The run's settings (a smaller screen than the default 40) and the pairs asked for by name
inline void cip_run_settings(int &candidates) { candidates = 8; }
inline std::vector<std::string> cip_run_products_asked() { return {"C9-USD", "NOPE-USD", "C8-USD"}; }

// The fixture's text: every file (name sorted), the failures, the log
inline std::string cip_run_report(const std::map<std::string, std::string> &files,
                                  const std::map<std::string, std::string> &failed, const std::vector<std::string> &log,
                                  std::size_t universe, std::size_t analyzed) {
  std::string o = "universe\t" + std::to_string(universe) + "\nanalyzed\t" + std::to_string(analyzed) + "\n";
  for(const auto &kv : failed) o += "failed\t" + kv.first + "\t" + kv.second + "\n";
  for(const auto &l : log) o += "log\t" + l + "\n";
  for(const auto &kv : files) o += "== " + kv.first + "\n" + kv.second + (kv.second.empty() || kv.second.back() == '\n' ? "" : "\n") + "==\n";
  return o;
}

}  // namespace parity

#endif  // OTT_PARITY_CIP_RUN_CASE_H
