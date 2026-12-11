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
// See news_run.h. news_hot() is osa_prod cpp/osa_news_hot/hot.h HotList::qualify step for step, on OTT's facts
// and without the calibration file.
// ----------------------------------------------------------- //
#include "news_run.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace ott {
namespace scans {

namespace {

using osan::ojson;

const ojson &field(const ojson &o, const char *k) {
  static const ojson none;
  if(!o.is_object()) return none;
  auto it = o.find(k);
  return it == o.end() ? none : *it;
}

std::string text_of(const ojson &v) {
  if(v.is_string()) return v.get<std::string>();
  if(v.is_null()) return std::string();
  return v.dump();
}

bool in_list(const std::vector<std::string> &list, const std::string &v) {
  return std::find(list.begin(), list.end(), v) != list.end();
}

std::string num(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%g", v);
  return b;
}

int col_of(const std::vector<std::string> &cols, const char *name, int dflt) {
  for(std::size_t i = 0; i < cols.size(); i++)
    if(cols[i] == name) return static_cast<int>(i);
  return dflt;
}

}  // namespace

int news_score(const std::string &r) {
  if(r == "explode") return 3;
  if(r == "up_lot") return 2;
  if(r == "up_little") return 1;
  if(r == "down_little") return -1;
  if(r == "down_lot") return -2;
  if(r == "dumped") return -3;
  return 0;
}

void add_news_rows(std::vector<ojson> &items, const std::string &api, const std::vector<std::string> &columns,
                   const std::vector<std::vector<std::string>> &rows, double fetched) {
  const int ct = col_of(columns, "time", 0), cs = col_of(columns, "symbol", 1), cti = col_of(columns, "title", 2),
            cl = col_of(columns, "link", 3), cso = col_of(columns, "source", 4);
  auto at = [](const std::vector<std::string> &r, int i) { return i >= 0 && i < static_cast<int>(r.size()) ? r[i] : std::string(); };
  for(const auto &r : rows) {
    const std::string t = at(r, ct);
    osan::When when = osan::When::none();
    if(!t.empty() && t.find_first_not_of("0123456789.") == std::string::npos) when = osan::When::of_number(std::atof(t.c_str()));
    else if(!t.empty()) when = osan::When::of_text(t);
    std::vector<std::string> syms;
    std::string sl = at(r, cs);
    std::size_t p = 0;
    while(p <= sl.size()) {   // one symbol, or several split by commas
      std::size_t q = sl.find(',', p);
      if(q == std::string::npos) q = sl.size();
      if(q > p) syms.push_back(sl.substr(p, q - p));
      p = q + 1;
    }
    auto item = osan::make_item(api, at(r, cti), when, syms, at(r, cl), "", at(r, cso), "news", nullptr, fetched);
    if(!item) continue;
    auto same = std::find_if(items.begin(), items.end(), [&](const ojson &o) { return field(o, "id") == (*item)["id"]; });
    if(same == items.end()) items.push_back(*item);
    else *same = osan::merge(*same, *item).first;
  }
}

void rate_news(std::vector<ojson> &items, osan::Companies &companies) {
  for(auto &it : items) {
    it["subjects"] = osan::subjects(it, companies);
    osan::set_symbol_ratings(it, companies);
  }
}

nlohmann::json news_hot(const ojson &item, const std::string &symbol, osan::Companies &companies, const NewsFacts &f,
                        double now, const NewsHotSettings &s) {
  auto no = [](const std::string &why) { return nlohmann::json{{"hot", false}, {"why", why}}; };
  const std::string rating = text_of(field(item, "rating")), rule = text_of(field(item, "rating_rule"));
  bool react = false;
  if(!in_list(s.ratings, rating)) {
    if(!(s.react && in_list(s.react_ratings, rating) && in_list(s.react_rules, rule))) return no("not a hot rating");
    react = true;
  }
  ojson subs = field(item, "subjects");
  if(subs.is_null()) subs = osan::subjects(item, companies);
  bool about = false;
  if(subs.is_array())
    for(const auto &x : subs) about = about || (x.is_string() && x.get<std::string>() == symbol);
  if(!about) return no("not about this company (only mentioned)");
  const osan::RateFor rf = osan::rate_for(item, symbol, companies.company(symbol));
  if(react) {
    if(!(in_list(s.react_ratings, rf.rating) && in_list(s.react_rules, rf.rule))) return no(rf.rule + ": the rating is about another company in the item");
  } else if(!in_list(s.ratings, rf.rating)) {
    return no(rf.rule + ": the rating is about another company in the item");
  }
  const double conf = rf.conf.is_number() ? rf.conf.get<double>() : 0.0;
  if(!react && conf < s.min_conf) return no("confidence " + num(conf) + " < " + num(s.min_conf));
  auto published = osan::parse_iso(text_of(field(item, "time")));
  auto seen = osan::parse_iso(text_of(field(item, "fetched")));
  const double seen_t = seen ? *seen : now;
  if(!published || seen_t - *published > s.max_age_min * 60) return no("old news");
  if(react && now - *published > s.react_window_min * 60) return no("old news for a reaction watch");
  if(f.price >= 0 && f.price < s.min_price) return no("price " + num(f.price) + " < " + num(s.min_price));
  if(f.avg_volume >= 0 && f.avg_volume < s.min_avg_volume) {
    char b[64];
    std::snprintf(b, sizeof b, "%.0f", f.avg_volume);
    return no(std::string("average volume ") + b + " < " + num(s.min_avg_volume));
  }
  nlohmann::json e;
  e["key"] = text_of(field(item, "id")) + ":" + symbol;
  e["id"] = text_of(field(item, "id"));
  e["symbol"] = symbol;
  e["rating"] = rf.rating;
  e["rule"] = rf.rule;
  e["conf"] = nlohmann::json::parse(field(item, "rating_conf").dump());
  e["score"] = news_score(rf.rating);
  e["title"] = text_of(field(item, "title"));
  e["url"] = text_of(field(item, "url"));
  e["publisher"] = text_of(field(item, "publisher"));
  e["apis"] = nlohmann::json::parse(field(item, "apis").is_array() ? field(item, "apis").dump() : "[]");
  e["kind"] = text_of(field(item, "kind"));
  e["tags"] = nlohmann::json::parse(field(item, "tags").is_array() ? field(item, "tags").dump() : "[]");
  e["published"] = osan::iso(*published);
  e["seen"] = osan::iso(seen_t);
  e["rated"] = osan::iso(now);
  e["liquidity"] = f.price < 0 && f.avg_volume < 0 ? "unknown" : "ok";
  e["price"] = f.price >= 0 ? nlohmann::json(f.price) : nlohmann::json();
  e["avg_volume"] = f.avg_volume >= 0 ? nlohmann::json(f.avg_volume) : nlohmann::json();
  if(react) {
    e["react"] = true;
    e["react_until"] = osan::iso(*published + s.react_window_min * 60);
  }
  return nlohmann::json{{"hot", true}, {"entry", e}};
}

}  // namespace scans
}  // namespace ott
