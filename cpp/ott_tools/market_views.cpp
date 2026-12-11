// ----------------------------------------------------------- //
// C++ Source Code File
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
// Symbols, bars, the text chart and the movers screen (market_views.h).
// ----------------------------------------------------------- //
#include "market_views.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include "calendar.h"
#include "json_writer.h"

namespace ott {

const char *to_string(AssetKind k) {
  switch(k) {
  case AssetKind::Stock: return "stock";
  case AssetKind::Crypto: return "crypto";
  case AssetKind::Option: return "option";
  }
  return "?";
}

AssetKind classify(const std::string &symbol, ooa::OccSymbol *occ) {
  if(symbol.size() >= 16) {
    auto o = ooa::parse_occ(symbol);
    if(o) {
      if(occ) *occ = *o;
      return AssetKind::Option;
    }
  }
  if(symbol.find('-') != std::string::npos) return AssetKind::Crypto;
  return AssetKind::Stock;
}

bool parse_interval(const std::string &text, std::int64_t &seconds) {
  static const std::map<std::string, std::int64_t> k = {{"1m", 60},    {"5m", 300},    {"15m", 900}, {"30m", 1800},
                                                        {"1h", 3600},  {"4h", 14400},  {"1d", 86400}};
  auto it = k.find(text);
  if(it == k.end()) return false;
  seconds = it->second;
  return true;
}

Price record_price(const MarketRecord &r) {
  if(r.bid > 0 && r.ask > 0 && (r.kind == MarketRecord::Kind::Option || r.last <= 0)) return (r.bid + r.ask) / 2;
  return r.last;
}

namespace {
bool record_is(const MarketRecord &r, AssetKind kind, const ooa::OccSymbol &occ, const std::string &symbol) {
  if(kind == AssetKind::Option) return r.kind == MarketRecord::Kind::Option && r.contract == occ;
  return r.kind == MarketRecord::Kind::Underlying && r.underlying == symbol;
}

std::int64_t bucket_of(Timestamp ts, std::int64_t seconds) {
  if(seconds == 86400) return ooa::days_from_civil(ooa::utc_to_eastern_date(ts));
  const std::int64_t ns = seconds * 1000000000LL;
  return ts >= 0 ? ts / ns : (ts - ns + 1) / ns;
}
}  // namespace

std::vector<Bar> make_bars(const std::vector<MarketRecord> &rows, const std::string &symbol, std::int64_t seconds) {
  std::vector<Bar> bars;
  ooa::OccSymbol occ;
  AssetKind kind = classify(symbol, &occ);
  std::int64_t cur = 0;
  for(const MarketRecord &r : rows) {
    if(!record_is(r, kind, occ, symbol)) continue;
    Price p = record_price(r);
    if(p <= 0) continue;
    std::int64_t b = bucket_of(r.ts, seconds);
    if(bars.empty() || b != cur) {
      cur = b;
      Bar n;
      n.start = r.ts;
      n.open = n.high = n.low = n.close = p;
      bars.push_back(n);
    }
    Bar &x = bars.back();
    x.high = std::max(x.high, p);
    x.low = std::min(x.low, p);
    x.close = p;
    x.prints++;
  }
  return bars;
}

std::string text_chart(const std::vector<Bar> &bars, int height) {
  if(bars.empty()) return "";
  if(height < 3) height = 3;
  Price lo = bars.front().low, hi = bars.front().high;
  for(const Bar &b : bars) {
    lo = std::min(lo, b.low);
    hi = std::max(hi, b.high);
  }
  const double span = hi > lo ? static_cast<double>(hi - lo) : 1.0;
  auto row_of = [&](Price p) {   // 0 = top
    return static_cast<int>(std::lround((hi - p) / span * (height - 1)));
  };
  std::vector<std::string> grid(height, std::string(bars.size(), ' '));
  for(std::size_t c = 0; c < bars.size(); c++) {
    for(int r = row_of(bars[c].high); r <= row_of(bars[c].low); r++) grid[r][c] = '|';
    grid[row_of(bars[c].close)][c] = 'o';
  }
  std::string out;
  for(int r = 0; r < height; r++) {
    std::string label;
    if(r == 0) label = ooa::money_text(hi);
    else if(r == height - 1) label = ooa::money_text(lo);
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%12s ", label.c_str());
    out += buf + grid[r] + "\n";
  }
  return out;
}

std::vector<MoveRow> screen_moves(const std::vector<MarketRecord> &rows, Timestamp at, bool gainers, Price min_price) {
  const ooa::Date day = ooa::utc_to_eastern_date(at);
  struct State {
    Price prev = 0, first_today = 0, last = 0;
    Timestamp last_ts = 0;
  };
  std::map<std::string, State> by;
  for(const MarketRecord &r : rows) {
    if(r.kind != MarketRecord::Kind::Underlying || r.ts > at) continue;
    Price p = record_price(r);
    if(p <= 0) continue;
    State &s = by[r.underlying];
    if(ooa::utc_to_eastern_date(r.ts) < day) {
      s.prev = p;
    } else {
      if(s.first_today == 0) s.first_today = p;
      s.last = p;
      s.last_ts = r.ts;
    }
  }
  std::vector<MoveRow> out;
  for(const auto &kv : by) {
    const State &s = kv.second;
    if(s.last <= 0 || s.last < min_price) continue;
    MoveRow m;
    m.symbol = kv.first;
    m.prev_is_open = s.prev <= 0;
    m.prev_close = m.prev_is_open ? s.first_today : s.prev;
    m.last = s.last;
    m.last_ts = s.last_ts;
    m.change_pct = m.prev_close > 0 ? 100.0 * (m.last - m.prev_close) / m.prev_close : 0;
    if(gainers ? m.change_pct > 0 : m.change_pct < 0) out.push_back(m);
  }
  std::stable_sort(out.begin(), out.end(), [&](const MoveRow &a, const MoveRow &b) {
    return gainers ? a.change_pct > b.change_pct : a.change_pct < b.change_pct;
  });
  return out;
}

}  // namespace ott
