// ----------------------------------------------------------- //
// C++ Source Code File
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
// Portfolio margin (portfolio_margin.h).
// ----------------------------------------------------------- //
#include "portfolio_margin.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "bsm.h"
#include "calendar.h"
#include "iv.h"

namespace ooa {

std::vector<double> portfolio_moves(const std::string &underlying) {
  std::vector<double> m;
  if(broad_index_root(underlying))
    for(int p = -8; p <= 6; p += 2) m.push_back(p / 100.0);
  else
    for(int p = -15; p <= 15; p += 3) m.push_back(p / 100.0);
  return m;
}

namespace {

struct Priced {
  const MarginPosition *p;
  double sigma = 0;   // 0: no implied volatility (valued at its intrinsic value plus today's time value)
  double t = 0;
  double time_value = 0;
};

double intrinsic(const OccSymbol &c, double spot) {
  const double k = c.strike_milli / 1000.0;
  return c.right == OptionRight::Call ? std::max(spot - k, 0.0) : std::max(k - spot, 0.0);
}

double value_at(const Priced &x, double spot, double rate) {
  const OccSymbol &c = x.p->contract;
  if(x.sigma <= 0 || x.t <= 0) return intrinsic(c, spot) + x.time_value;
  pricing::BsmInputs b;
  b.spot = spot;
  b.strike = c.strike_milli / 1000.0;
  b.t = x.t;
  b.r = rate;
  b.sigma = x.sigma;
  b.right = c.right;
  return pricing::bsm_price(b);
}

}  // namespace

MarginResult compute_portfolio_margin(const MarginInputs &in, std::int64_t today, double rate) {
  MarginResult res;
  std::set<std::string> unders;
  std::map<std::string, std::vector<Priced>> opts;
  for(const MarginPosition &p : in.options) {
    if(p.qty == 0) continue;
    const std::string u = margin_underlying(p.contract);
    unders.insert(u);
    Priced x;
    x.p = &p;
    const double mark = (double)p.mark / kPriceScale;
    auto s = in.spots.find(u);
    const double spot = s == in.spots.end() ? 0 : (double)s->second / kPriceScale;
    x.t = std::max<double>(days_from_civil(p.contract.expiry) - today, 0) / 365.0;
    x.time_value = std::max(mark - intrinsic(p.contract, spot), 0.0);
    if(spot > 0 && x.t > 0 && mark > 0) {
      pricing::BsmInputs b;
      b.spot = spot;
      b.strike = p.contract.strike_milli / 1000.0;
      b.t = x.t;
      b.r = rate;
      b.right = p.contract.right;
      pricing::IvResult iv = pricing::bsm_implied_vol(mark, b);
      if(iv.status == pricing::IvStatus::Ok) x.sigma = iv.sigma;
    }
    opts[u].push_back(x);
  }
  for(const auto &kv : in.shares)
    if(kv.second != 0) unders.insert(kv.first);
  for(const std::string &u : unders) {
    auto s = in.spots.find(u);
    const double spot = s == in.spots.end() ? 0 : (double)s->second / kPriceScale;
    auto sh = in.shares.find(u);
    const double shares = sh == in.shares.end() ? 0 : (double)sh->second;
    double worst = 0, worst_move = 0, contracts = 0;
    auto value = [&](double at) {
      double v = shares * at;
      for(const Priced &x : opts[u]) v += (double)x.p->qty * x.p->multiplier * value_at(x, at, rate);
      return v;
    };
    if(spot > 0) {
      const double now = value(spot);
      for(double m : portfolio_moves(u)) {
        const double loss = now - value(spot * (1 + m));
        if(loss > worst) worst = loss, worst_move = m;
      }
    }
    double floor_req = 0;
    for(const Priced &x : opts[u]) {
      contracts += (double)std::llabs(x.p->qty);
      floor_req += 0.375 * x.p->multiplier * (double)std::llabs(x.p->qty);
    }
    const double req = std::max(worst, floor_req);
    char d[96];
    std::snprintf(d, sizeof d, "worst move %+.0f%%, %.0f contracts%s", worst_move * 100, contracts,
                  req > worst ? " (the $37.50 a contract minimum)" : "");
    const Price r = (Price)std::llround(req * kPriceScale);
    res.lines.push_back(MarginLine{u, "portfolio", d, r, r});
    res.option_requirement += r;   // one figure for the whole underlying (shares and options together)
  }
  return res;
}

}  // namespace ooa
