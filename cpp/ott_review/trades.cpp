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
// ott_review/trades.cpp: the round trips from the journal's fills (trades.h)
// ----------------------------------------------------------- //
#include "trades.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <ctime>
#include <map>

namespace ott::review {

namespace {

double Num(const nlohmann::ordered_json &j, const char *k, double d = 0) {
  if(!j.contains(k)) return d;
  const auto &v = j[k];
  if(v.is_number()) return v.get<double>();
  if(v.is_string()) {
    const std::string s = v.get<std::string>();
    char *end = nullptr;
    double x = std::strtod(s.c_str(), &end);
    return end != s.c_str() ? x : d;
  }
  if(v.is_boolean()) return v.get<bool>() ? 1 : 0;
  return d;
}

std::string Str(const nlohmann::ordered_json &j, const char *k) {
  if(!j.contains(k)) return "";
  const auto &v = j[k];
  if(v.is_string()) return v.get<std::string>();
  if(v.is_number_integer()) return std::to_string(v.get<long long>());
  if(v.is_number()) return v.dump();
  return "";
}

bool IsOcc(const std::string &s) {   // NVDA261218C00130000
  if(s.size() < 16) return false;
  const std::string t = s.substr(s.size() - 15);
  if(t[6] != 'C' && t[6] != 'P') return false;
  for(int i = 0; i < 15; i++)
    if(i != 6 && !std::isdigit(static_cast<unsigned char>(t[i]))) return false;
  return true;
}

double Minutes(const std::string &a, const std::string &b) {   // two Eastern ISO times
  auto t = [](const std::string &s) {
    std::tm tm{};
    if(s.size() < 19) return 0.0;
    tm.tm_year = std::atoi(s.substr(0, 4).c_str()) - 1900;
    tm.tm_mon = std::atoi(s.substr(5, 2).c_str()) - 1;
    tm.tm_mday = std::atoi(s.substr(8, 2).c_str());
    tm.tm_hour = std::atoi(s.substr(11, 2).c_str());
    tm.tm_min = std::atoi(s.substr(14, 2).c_str());
    tm.tm_sec = std::atoi(s.substr(17, 2).c_str());
    // days from the civil date (no time zone: both are Eastern)
    int y = tm.tm_year + 1900, m = tm.tm_mon + 1, d = tm.tm_mday;
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const double days = era * 146097.0 + doe - 719468;
    return days * 1440 + tm.tm_hour * 60 + tm.tm_min + tm.tm_sec / 60.0;
  };
  return t(b) - t(a);
}

void Add(std::map<std::string, Bucket> &m, const std::string &key, const RoundTrip &r) {
  Bucket &b = m[key];
  b.key = key;
  b.trades++;
  b.net += r.net;
  if(r.net > 0) b.wins++, b.won += r.net;
  else if(r.net < 0) b.losses++, b.lost += r.net;
}

std::vector<Bucket> List(const std::map<std::string, Bucket> &m) {
  std::vector<Bucket> v;
  for(const auto &kv : m) v.push_back(kv.second);
  return v;
}

template <class J>
std::vector<Fill> FromJournal(const J &entries) {
  std::vector<Fill> out;
  std::map<std::string, std::string> tags;   // order id -> the order's tag
  for(const auto &e0 : entries) {
    nlohmann::ordered_json e = nlohmann::ordered_json::parse(e0.dump());
    const std::string ev = Str(e, "event");
    if(ev == "order" || ev == "crypto_order") tags[(ev == "crypto_order" ? "C" : "") + Str(e, "order_id")] = Str(e, "tag");
    if(ev != "fill" && ev != "crypto_fill") continue;
    Fill f;
    f.time = Str(e, "time");
    f.ts = static_cast<long long>(Num(e, "ts"));
    f.symbol = Str(e, "symbol");
    f.order_id = (ev == "crypto_fill" ? "C" : "") + Str(e, "order_id");
    f.price = Num(e, "price");
    f.fee = Num(e, "fee");
    f.realized = Num(e, "realized");
    f.tag = Str(e, "tag").empty() ? tags[f.order_id] : Str(e, "tag");
    const double q = std::fabs(Num(e, "qty"));
    if(ev == "crypto_fill") {
      const std::string a = Str(e, "action"), k = Str(e, "kind");
      f.kind = k == "spot" || k.empty() ? "crypto_spot" : "crypto_future";
      f.qty = a == "buy" || a == "cover" ? q : -q;
    } else {
      const std::string in = Str(e, "intent"), side = Str(e, "side");
      const bool buy = in == "BTO" || in == "BTC" || (in.empty() && side == "buy");
      f.qty = buy ? q : -q;
      f.multiplier = Num(e, "multiplier", 1);
      f.kind = IsOcc(f.symbol) ? "option" : "stock";
      if(f.kind == "option" && !e.contains("multiplier")) f.multiplier = 100;
    }
    out.push_back(f);
  }
  std::stable_sort(out.begin(), out.end(), [](const Fill &a, const Fill &b) { return a.ts < b.ts; });
  return out;
}

}  // namespace

std::vector<Fill> fills_from_journal(const nlohmann::ordered_json &entries) { return FromJournal(entries); }
std::vector<Fill> fills_from_journal(const nlohmann::json &entries) { return FromJournal(entries); }

TradeBook build_trades(const std::vector<Fill> &fills, const std::string &day) {
  TradeBook b;
  b.fills = fills;
  struct Open {
    RoundTrip r;
    double pos = 0, in_qty = 0, in_value = 0, out_qty = 0, out_value = 0;
  };
  std::map<std::string, Open> open;
  std::vector<RoundTrip> all;
  const double eps = 1e-9;
  auto close = [&](Open &o, const Fill &f) {
    o.r.open = false;
    o.r.closed = f.time;
    o.r.entry = o.in_qty > eps ? o.in_value / o.in_qty : 0;
    o.r.exit = o.out_qty > eps ? o.out_value / o.out_qty : 0;
    o.r.net = o.r.gross - o.r.fees;
    o.r.minutes = Minutes(o.r.opened, o.r.closed);
    all.push_back(o.r);
  };
  for(const Fill &f : fills) {
    Open &o = open[f.symbol];
    double q = f.qty;
    bool first = true;
    while(std::fabs(q) > eps) {
      if(std::fabs(o.pos) < eps) {   // a new round trip
        o = Open();
        o.r.symbol = f.symbol;
        o.r.kind = f.kind;
        o.r.tag = f.tag;
        o.r.direction = q > 0 ? "long" : "short";
        o.r.opened = f.time;
      }
      const bool adds = (o.pos >= 0 && q > 0) || (o.pos <= 0 && q < 0);
      double take = adds ? q : (std::fabs(q) > std::fabs(o.pos) ? -o.pos : q);   // a flip: close first
      o.pos += take;
      o.r.fills += first ? 1 : 0;
      if(first) o.r.fees += f.fee, o.r.gross += f.realized;
      first = false;
      if(adds) o.in_qty += std::fabs(take), o.in_value += std::fabs(take) * f.price;
      else o.out_qty += std::fabs(take), o.out_value += std::fabs(take) * f.price;
      o.r.size = std::max(o.r.size, std::fabs(o.pos));
      q -= take;
      if(std::fabs(o.pos) < eps) {
        o.pos = 0;
        close(o, f);
      }
    }
  }
  for(auto &kv : open)
    if(std::fabs(kv.second.pos) > eps) {
      RoundTrip r = kv.second.r;
      r.entry = kv.second.in_qty > eps ? kv.second.in_value / kv.second.in_qty : 0;
      r.net = r.gross - r.fees;
      all.push_back(r);
    }
  std::stable_sort(all.begin(), all.end(), [](const RoundTrip &a, const RoundTrip &c) { return a.opened < c.opened; });
  std::map<std::string, Bucket> d, s, k, dir, h, t;
  double peak = 0, run = 0;
  for(const RoundTrip &r : all) {
    const std::string on = (r.open ? r.opened : r.closed).substr(0, 10);
    if(!day.empty() && on != day && !(r.open && r.opened.substr(0, 10) <= day)) continue;
    b.trips.push_back(r);
    if(r.open) {
      b.summary.open++;
      continue;
    }
    Summary &m = b.summary;
    m.trades++;
    m.net += r.net;
    m.fees += r.fees;
    if(r.net > 0) m.wins++, m.won += r.net;
    else if(r.net < 0) m.losses++, m.lost += r.net;
    m.best = m.trades == 1 ? r.net : std::max(m.best, r.net);
    m.worst = m.trades == 1 ? r.net : std::min(m.worst, r.net);
    run += r.net;
    peak = std::max(peak, run);
    m.max_drawdown = std::max(m.max_drawdown, peak - run);
    Add(d, on, r);
    Add(s, r.symbol, r);
    Add(k, r.kind, r);
    Add(dir, r.direction, r);
    Add(h, r.opened.size() >= 13 ? r.opened.substr(11, 2) + ":00" : "?", r);
    Add(t, r.tag.empty() ? "(no tag)" : r.tag, r);
  }
  b.by_day = List(d);
  b.by_symbol = List(s);
  b.by_kind = List(k);
  b.by_direction = List(dir);
  b.by_hour = List(h);
  b.by_tag = List(t);
  return b;
}

nlohmann::ordered_json trades_json(const TradeBook &b, const std::string &day) {
  using oj = nlohmann::ordered_json;
  const Summary &m = b.summary;
  oj out = {{"schema", "ott_trades/1"}, {"day", day},
            {"summary", {{"trades", m.trades}, {"wins", m.wins}, {"losses", m.losses}, {"open", m.open}, {"net", m.net},
                         {"fees", m.fees}, {"win_rate", m.win_rate()}, {"avg_win", m.avg_win()}, {"avg_loss", m.avg_loss()},
                         {"profit_factor", m.profit_factor()}, {"expectancy", m.expectancy()}, {"best", m.best},
                         {"worst", m.worst}, {"max_drawdown", m.max_drawdown}}},
            {"trips", oj::array()}};
  for(const RoundTrip &r : b.trips)
    out["trips"].push_back({{"symbol", r.symbol}, {"kind", r.kind}, {"direction", r.direction}, {"tag", r.tag}, {"opened", r.opened},
                            {"closed", r.closed}, {"open", r.open}, {"size", r.size}, {"entry", r.entry}, {"exit", r.exit},
                            {"gross", r.gross}, {"fees", r.fees}, {"net", r.net}, {"fills", r.fills}, {"minutes", r.minutes}});
  auto buckets = [](const std::vector<Bucket> &v) {
    oj a = oj::array();
    for(const Bucket &x : v)
      a.push_back({{"key", x.key}, {"trades", x.trades}, {"wins", x.wins}, {"losses", x.losses}, {"net", x.net}, {"won", x.won},
                   {"lost", x.lost}, {"win_rate", x.trades ? 100.0 * x.wins / x.trades : 0.0}});
    return a;
  };
  out["by_day"] = buckets(b.by_day);
  out["by_symbol"] = buckets(b.by_symbol);
  out["by_kind"] = buckets(b.by_kind);
  out["by_direction"] = buckets(b.by_direction);
  out["by_hour"] = buckets(b.by_hour);
  out["by_tag"] = buckets(b.by_tag);
  return out;
}

}  // namespace ott::review
