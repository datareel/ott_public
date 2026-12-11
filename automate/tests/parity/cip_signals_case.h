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
// The CIP signals parity cases, shared by the fixture maker (compiled against oca_prod's headers) and the OTT test
// (OTT's copies): 8 synthetic coins (seeded random walks with their own drift, swing size and busy hours; no market
// data), 30 days of hourly bars to 2026-12-06 18:00 UTC, each scored at three moments (a bar forming, a bar just
// closed, a later hour that differs by coin), with and without the snapshot's fields.
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_CIP_SIGNALS_CASE_H
#define OTT_PARITY_CIP_SIGNALS_CASE_H

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "cip_signals.h"

namespace parity {

struct CipCase {
  std::string product;
  oca::cip::Frame bars;
  oca::py::Row snap;
  std::int64_t now;
};

inline std::vector<CipCase> cip_cases() {
  std::vector<CipCase> out;
  std::uint64_t seed = 77;
  auto rnd = [&seed]() {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(seed >> 11) / 9007199254740992.0;
  };
  const double drift[] = {0.002, -0.002, 0.0, 0.004, -0.004, 0.001, 0.0005, -0.001};
  const double swing[] = {0.01, 0.012, 0.006, 0.02, 0.018, 0.008, 0.03, 0.015};
  const std::int64_t last = 1796580000LL;   // 2026-12-06T18:00:00Z
  for(int c = 0; c < 8; c++) {
    oca::cip::Frame f;
    double px = 10.0 * (c + 1);
    const int n = 720;
    for(int i = 0; i < n; i++) {
      std::int64_t t = last - (n - 1 - i) * 3600LL;
      int hour = static_cast<int>((t / 3600) % 24);
      bool busy = (hour + c) % 24 >= 13 && (hour + c) % 24 <= 17;   // each coin's busy hours
      double o = px, cl = px * (1 + drift[c] / 24 + (rnd() - 0.5) * swing[c] * (busy ? 2.0 : 1.0));
      f.time.push_back(t);
      f.open.push_back(o);
      f.high.push_back(std::max(o, cl) * (1 + rnd() * swing[c] / 3));
      f.low.push_back(std::min(o, cl) * (1 - rnd() * swing[c] / 3));
      f.close.push_back(cl);
      f.volume.push_back(std::floor((busy ? 3 : 1) * (500 + rnd() * 5000)));
      px = cl;
    }
    for(int k = 0; k < 3; k++) {
      CipCase cs;
      cs.product = "C" + std::to_string(c) + "-USD";
      cs.bars = f;
      cs.now = k == 0 ? last + 1800 : k == 1 ? last + 3600 : last + 3600LL * (2 + c * 3);   // the third: other hours
      if(k != 1) {
        cs.snap["name"] = oca::py::Value::str("Coin " + std::to_string(c));
        cs.snap["symbol"] = oca::py::Value::str("C" + std::to_string(c));
        cs.snap["new"] = oca::py::Value::boolean(c == 3);
        cs.snap["volume_change_24h_pct"] = oca::py::Value::number(c * 12.5 - 30);
      }
      out.push_back(cs);
    }
  }
  return out;
}

// The day trade cases: the 8 coins of each moment together, a made-up order book for every coin but one (C5: no
// book), BTC's 24 hour change from the moment; one text block per moment: each coin's whole row and its block
// levels, then the day trade list (each kept coin's row, blocks, exit rules, warnings) and the run's warnings
inline std::string cip_daytrade_text() {
  std::string o;
  auto cases = cip_cases();
  oca::cip::Settings st;
  for(int k = 0; k < 3; k++) {
    std::vector<oca::cip::Coin> coins;
    std::int64_t now = 0;
    for(std::size_t i = static_cast<std::size_t>(k); i < cases.size(); i += 3) {
      const auto &cs = cases[i];
      now = cs.now;
      coins.push_back(ott::scans::cip_coin(cs.product, cs.bars, cs.snap, st, cs.now, "synthetic"));
    }
    // the coins' own "now" differs at k == 2: the list is made at the last coin's
    oca::cip::BookFn book = [](const std::string &product, oca::py::Row &b, std::string &err) {
      if(product == "C5-USD") {
        err = "no book (test)";
        return false;
      }
      int d = product[1] - '0';
      b["spread_pct"] = oca::py::Value::number(0.02 + d * 0.05);
      b["bid_depth_2pct_usd"] = oca::py::Value::number(20000.0 + d * 15000);
      b["ask_depth_2pct_usd"] = oca::py::Value::number(25000.0 + d * 12000);
      return true;
    };
    oca::py::Row market;
    market["BTC_Change_24h"] = oca::py::Value::number(k == 0 ? 0.012 : k == 1 ? -0.035 : 0.0);
    std::vector<std::string> warns;
    oca::cip::DayTradeList dl = ott::scans::cip_day_trades(coins, book, st, now, market, warns);
    o += "moment\t" + std::to_string(k) + "\t" + std::to_string(now) + "\n";
    for(const auto &c : coins) {
      o += "coin\t" + c.r.dumps() + "\n";
      for(const auto &b : c.blocks) o += "block\t" + b.dumps() + "\n";
    }
    o += "list\t" + std::to_string(dl.day) + "\t" + dl.label + "\t" + (dl.weekend ? "weekend" : "weekday") + "\t" +
         std::to_string(dl.keep.size()) + "\n";
    for(const auto &c : dl.keep) {
      o += "keep\t" + c.r.dumps() + "\n";
      for(const auto &b : c.blocks) o += "keep_block\t" + b.dumps() + "\n";
      for(const auto &e : c.exit_rules) o += "exit\t" + e + "\n";
      for(const auto &w : c.warnings) o += "warning\t" + w + "\n";
    }
    for(const auto &w : warns) o += "run_warning\t" + w + "\n";
  }
  return o;
}

}  // namespace parity

#endif  // OTT_PARITY_CIP_SIGNALS_CASE_H
