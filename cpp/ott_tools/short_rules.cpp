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
// SPDX-License-Identifier: GPL-3.0-or-later
// The short sale rules (short_rules.h).
// ----------------------------------------------------------- //
#include "short_rules.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "calendar.h"
#include "json_writer.h"
#include "market_views.h"
#include "workspace.h"

namespace ott {

bool load_borrow(const std::string &path, std::map<std::string, BorrowEntry> &out, std::string *error) {
  out.clear();
  std::ifstream in(path);
  if(!in) return true;
  std::string line;
  long n = 0;
  while(std::getline(in, line)) {
    n++;
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(line.empty() || line[0] == '#' || line.rfind("symbol,", 0) == 0) continue;
    std::istringstream is(line);
    BorrowEntry e;
    std::string rate;
    std::getline(is, e.symbol, ',');
    std::getline(is, e.status, ',');
    std::getline(is, rate, ',');
    char *end = nullptr;
    e.annual_rate = rate.empty() ? 0 : std::strtod(rate.c_str(), &end);
    if(e.symbol.empty() || (e.status != "etb" && e.status != "htb" && e.status != "none") ||
       (!rate.empty() && (!end || *end)) || e.annual_rate < 0) {
      if(error) *error = path + ":" + std::to_string(n) + ": expected symbol,etb|htb|none,annual_rate";
      return false;
    }
    out[e.symbol] = e;
  }
  return true;
}

bool save_borrow(const std::string &path, const std::map<std::string, BorrowEntry> &table, std::string *error) {
  std::string text = "symbol,status,annual_rate\n";
  for(const auto &kv : table) {
    char r[32];
    std::snprintf(r, sizeof(r), "%.6g", kv.second.annual_rate);
    text += kv.first + "," + kv.second.status + "," + r + "\n";
  }
  return write_file_atomic(path, text, error);
}

BorrowEntry borrow_of(const std::map<std::string, BorrowEntry> &table, const std::string &symbol) {
  auto it = table.find(symbol);
  if(it != table.end()) return it->second;
  BorrowEntry e;
  e.symbol = symbol;
  return e;
}

SsrState ssr_state(const std::vector<MarketRecord> &rows, const std::string &symbol, Timestamp at) {
  // Each Eastern day's last print (its close) and the first print at or below 90% of the previous day's close
  struct Day {
    Price close = 0;
    Timestamp trigger_ts = 0;
    Price trigger_px = 0, ref = 0;
  };
  std::map<std::int64_t, Day> days;   // by days_from_civil
  Price prev_close = 0;
  std::int64_t cur = INT64_MIN;
  for(const MarketRecord &r : rows) {
    if(r.ts > at) break;
    if(r.kind != MarketRecord::Kind::Underlying || r.underlying != symbol) continue;
    Price p = record_price(r);
    if(p <= 0) continue;
    std::int64_t d = ooa::days_from_civil(ooa::utc_to_eastern_date(r.ts));
    if(d != cur) {
      if(cur != INT64_MIN) prev_close = days[cur].close;
      cur = d;
    }
    Day &x = days[d];
    if(prev_close > 0 && x.trigger_ts == 0 && p * 10 <= prev_close * 9) {
      x.trigger_ts = r.ts;
      x.trigger_px = p;
      x.ref = prev_close;
    }
    x.close = p;
  }
  SsrState s;
  if(days.empty()) return s;
  const std::int64_t today = ooa::days_from_civil(ooa::utc_to_eastern_date(at));
  auto describe = [&](const Day &x) {
    char b[160];
    std::snprintf(b, sizeof(b), "triggered %s ET: %s is %.1f%% below the previous close %s", ooa::eastern_iso(x.trigger_ts).c_str(),
                  ooa::money_text(x.trigger_px).c_str(), 100.0 * (x.ref - x.trigger_px) / x.ref, ooa::money_text(x.ref).c_str());
    return std::string(b);
  };
  auto it = days.find(today);
  if(it != days.end() && it->second.trigger_ts) {
    s.active = true;
    s.why = describe(it->second);
    return s;
  }
  // The previous trading day with prints (the next day after a trigger keeps the restriction)
  auto prev = days.lower_bound(today);
  if(prev != days.begin()) {
    --prev;
    if(prev->second.trigger_ts) {
      s.active = true;
      s.why = describe(prev->second) + " (the restriction holds through the next trading day)";
    }
  }
  return s;
}

std::string check_short_sale(const BorrowEntry &borrow, const SsrState &ssr, Price limit, Price bid, bool locate) {
  if(borrow.status == "none") return "no shares to borrow for " + borrow.symbol + " (borrow status none): the short is refused";
  if(borrow.status == "htb" && !locate) {
    char b[64];
    std::snprintf(b, sizeof(b), "%.2f%%", borrow.annual_rate * 100);
    return borrow.symbol + " is hard to borrow (fee " + b + " a year): add --locate to confirm the locate and the fee";
  }
  if(ssr.active) {
    if(limit <= 0) return "SSR (rule 201) " + ssr.why + ": a short sale must be a limit above the bid";
    if(bid > 0 && limit <= bid)
      return "SSR (rule 201) " + ssr.why + ": the short limit " + ooa::money_text(limit) + " must be above the bid " +
             ooa::money_text(bid);
  }
  return "";
}

}  // namespace ott
