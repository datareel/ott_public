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
// scoreboard.cpp: each method's score from its labelled picks (scoreboard.h)
// ----------------------------------------------------------- //
#include "scoreboard.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace ott::review {

namespace {

using oj = nlohmann::ordered_json;

bool in_range(const std::string &day, const std::string &from, const std::string &to) {
  return (from.empty() || day >= from) && (to.empty() || day <= to);
}

void add(Score &s, const Outcome *o) {
  s.picks++;
  if(!o) return;
  s.labeled++;
  if(o->result == "no_fill") {
    s.no_fill++;
    return;
  }
  s.filled++;
  if(o->result == "t1") s.t1++;
  else if(o->result == "t2") s.t2++;
  else if(o->result == "stop") s.stop++;
  else s.open++;
  s.sum_r += o->r;
  s.sum_mfe += o->mfe;
  s.sum_mae += o->mae;
  if(s.filled == 1 || o->r > s.best) s.best = o->r;
  if(s.filled == 1 || o->r < s.worst) s.worst = o->r;
}

double r2(double x) { return std::round(x * 100) / 100; }

}  // namespace

Scoreboard build_scoreboard(const std::vector<Pick> &picks, const std::map<std::string, Outcome> &labels,
                            const std::vector<Fill> &fills, const std::string &from, const std::string &to) {
  Scoreboard sb;
  sb.from = from;
  sb.to = to;
  std::map<std::string, Score> by, method_total;
  Score all;
  all.method = all.side = all.asset = "all";
  // the symbols traded each day (a round trip opened that day)
  const TradeBook book = build_trades(fills, "");
  std::set<std::string> traded;
  for(const RoundTrip &r : book.trips) {
    traded.insert(r.opened.substr(0, 10) + "|" + r.symbol);
    if(!r.open && in_range(r.closed.substr(0, 10), from, to)) sb.trips.push_back(r);
  }
  std::map<std::string, Bucket> tags;
  for(const RoundTrip &r : sb.trips) {
    Bucket &b = tags[r.tag.empty() ? "untagged" : r.tag];
    b.key = r.tag.empty() ? "untagged" : r.tag;
    b.trades++;
    b.net += r.net;
    if(r.net > 0) {
      b.wins++;
      b.won += r.net;
    } else if(r.net < 0) {
      b.losses++;
      b.lost += r.net;
    }
  }
  for(auto &kv : tags) sb.by_tag.push_back(kv.second);
  std::vector<Pick> sorted(picks);
  std::stable_sort(sorted.begin(), sorted.end(), [](const Pick &x, const Pick &y) { return x.t > y.t; });
  for(const Pick &p : sorted) {
    if(!in_range(p.day, from, to)) continue;
    auto it = labels.find(p.id);
    const Outcome *o = it == labels.end() ? nullptr : &it->second;
    const std::string key = p.method + "|" + p.side + "|" + p.asset;
    Score &s = by[key];
    s.method = p.method;
    s.side = p.side;
    s.asset = p.asset;
    add(s, o);
    Score &m = method_total[p.method];
    m.method = p.method;
    m.side = m.asset = "all";
    add(m, o);
    add(all, o);
    if(!o) {
      sb.pending.push_back(p);
      continue;
    }
    sb.labeled.emplace_back(p, *o);
    if((o->result == "t1" || o->result == "t2") && !traded.count(p.day + "|" + p.symbol)) sb.missed.emplace_back(p, *o);
  }
  // the methods in a fixed order: the day trades, then swing, then long
  auto rank = [](const std::string &m) { return m == "sip" ? 0 : m == "cip" ? 1 : m == "swing" ? 2 : m == "long" ? 3 : 4; };
  std::vector<Score> rows;
  for(auto &kv : by) rows.push_back(kv.second);
  std::stable_sort(rows.begin(), rows.end(), [&](const Score &x, const Score &y) {
    if(rank(x.method) != rank(y.method)) return rank(x.method) < rank(y.method);
    return x.side < y.side;
  });
  for(std::size_t i = 0; i < rows.size(); i++) {
    sb.rows.push_back(rows[i]);
    if(i + 1 == rows.size() || rows[i + 1].method != rows[i].method) sb.rows.push_back(method_total[rows[i].method]);
  }
  if(all.picks) sb.rows.push_back(all);
  return sb;
}

oj scoreboard_json(const Scoreboard &s) {
  oj out = {{"schema", "ott_scoreboard/1"}, {"from", s.from}, {"to", s.to}, {"rows", oj::array()}};
  for(const Score &x : s.rows)
    out["rows"].push_back({{"method", x.method}, {"side", x.side}, {"asset", x.asset}, {"picks", x.picks},
                           {"labeled", x.labeled}, {"pending", x.picks - x.labeled}, {"no_fill", x.no_fill},
                           {"filled", x.filled}, {"t1", x.t1}, {"t2", x.t2}, {"stop", x.stop}, {"open", x.open},
                           {"hit_rate", r2(x.hit_rate())}, {"fill_rate", r2(x.fill_rate())}, {"avg_r", r2(x.avg_r())},
                           {"sum_r", r2(x.sum_r)}, {"avg_mfe", r2(x.filled ? x.sum_mfe / x.filled : 0)},
                           {"avg_mae", r2(x.filled ? x.sum_mae / x.filled : 0)}, {"best_r", r2(x.best)},
                           {"worst_r", r2(x.worst)}});
  auto both = [](const std::vector<std::pair<Pick, Outcome>> &v) {
    oj a = oj::array();
    for(const auto &po : v) {
      oj j = pick_json(po.first);
      j["outcome"] = outcome_json(po.second);
      a.push_back(std::move(j));
    }
    return a;
  };
  out["labeled"] = both(s.labeled);
  out["missed"] = both(s.missed);
  out["pending"] = oj::array();
  for(const Pick &p : s.pending) out["pending"].push_back(pick_json(p));
  oj t = oj::array();
  for(const Bucket &b : s.by_tag)
    t.push_back({{"tag", b.key}, {"trades", b.trades}, {"wins", b.wins}, {"losses", b.losses},
                 {"net", std::round(b.net * 100) / 100}, {"win_rate", r2(b.trades ? 100.0 * b.wins / b.trades : 0)}});
  out["trades_by_tag"] = t;
  int n = 0, w = 0;
  double net = 0;
  for(const RoundTrip &r : s.trips) {
    n++;
    if(r.net > 0) w++;
    net += r.net;
  }
  out["trades"] = {{"closed", n}, {"wins", w}, {"net", std::round(net * 100) / 100}, {"win_rate", r2(n ? 100.0 * w / n : 0)}};
  return out;
}

}  // namespace ott::review
