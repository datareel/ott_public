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
// The CIP universe parity cases, shared by the fixture maker (oca_prod's headers) and test_scans (OTT's copies):
// a made-up market snapshot of 80 products (USD, USDC, EUR and BTC quotes; stablecoins; wrapped coins; offline and
// trading-disabled products; missing and text numbers), then oca_prod's snapshot_frame, build_universe (default
// settings and a second set) and the gainers; and records.h's UTC text on a range of instants (OTT rewrote those
// two functions without the C library).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_CIP_UNIVERSE_CASE_H
#define OTT_PARITY_CIP_UNIVERSE_CASE_H

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "providers.h"   // universe.h uses providers::upper and expects it first (as oca_prod's cip_run.h has it)
#include "universe.h"

namespace parity {

inline std::string cip_universe_text() {
  using oca::py::Row;
  using oca::py::Value;
  std::uint64_t seed = 4242;
  auto rnd = [&seed]() {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(seed >> 11) / 9007199254740992.0;
  };
  const char *bases[] = {"BTC", "ETH", "SOL", "XRP", "DOGE", "ADA", "AVAX", "LINK", "DOT", "LTC", "USDT", "USDC", "DAI",
                         "WBTC", "WETH", "STETH", "PEPE", "SHIB", "ARB", "OP"};
  const char *quotes[] = {"USD", "USDC", "EUR", "BTC"};
  std::vector<Row> products;
  for(int i = 0; i < 80; i++) {
    std::string base = bases[i % 20], quote = quotes[(i / 20) % 4];
    Row r;
    r["product_id"] = Value::str(base + "-" + quote);
    r["symbol"] = Value::str(base);
    r["name"] = Value::str(std::string("Coin ") + base);
    r["quote"] = Value::str(i % 7 == 3 ? std::string("usd") : quote);
    double price = std::floor((0.01 + rnd() * 500) * 1e4) / 1e4;
    r["price"] = i % 11 == 5 ? Value::str(std::to_string(price)) : Value::number(price);
    r["change_24h_pct"] = i % 13 == 6 ? Value::null() : Value::number(std::floor((rnd() - 0.4) * 6000) / 100);
    r["volume_24h"] = Value::number(std::floor(rnd() * 1e7));
    r["quote_volume_24h"] = i % 17 == 8 ? Value::number(NAN) : Value::number(std::floor(std::pow(10, 4 + rnd() * 6)));
    r["volume_change_24h_pct"] = i % 5 == 2 ? Value::null() : Value::number(std::floor((rnd() - 0.3) * 40000) / 100);
    r["status"] = Value::str(i % 19 == 9 ? "offline" : (i % 23 == 4 ? "" : "online"));
    r["trading_disabled"] = Value::boolean(i % 29 == 14);
    r["new"] = Value::boolean(i % 31 == 7);
    r["source"] = Value::str("synthetic");
    products.push_back(r);
  }
  std::string o;
  auto snap = oca::cip::snapshot_frame(products);
  o += "snapshot\t" + std::to_string(snap.size()) + "\n";
  for(const auto &r : snap) o += "snap\t" + r.dumps() + "\n";
  oca::cip::Settings st;
  for(int k = 0; k < 2; k++) {
    if(k == 1) {
      st.quotes = {"USD", "EUR"};
      st.min_quote_volume = 50000;
      st.min_price = 1.0;
      st.include_stablecoins = true;
    }
    auto u = oca::cip::build_universe(snap, st);
    o += "universe\t" + std::to_string(k) + "\t" + std::to_string(u.size()) + "\n";
    for(const auto &r : u) o += "u\t" + r.dumps() + "\n";
    for(const auto &r : oca::cip::universe_gainers(u, st.gainers_top, st.gainers_min_change)) o += "g\t" + r.dumps() + "\n";
  }
  for(std::int64_t t : {0LL, 951782400LL, 1709208000LL, 1796580000LL, 1798761599LL, 4102444800LL})
    o += "utc\t" + std::to_string(t) + "\t" + oca::records::utc_iso(t) + "\t" +
         std::to_string(oca::records::parse_utc(oca::records::utc_iso(t))) + "\n";
  for(const char *s : {"2026-12-08T14:30:00Z", "2026-13-01T00:00:00Z", "2026-02-30T25:61:61Z", "2024-02-29T23:59:59Z", "bad"})
    o += "parse\t" + std::string(s) + "\t" + std::to_string(oca::records::parse_utc(s)) + "\n";
  return o;
}

}  // namespace parity

#endif  // OTT_PARITY_CIP_UNIVERSE_CASE_H
