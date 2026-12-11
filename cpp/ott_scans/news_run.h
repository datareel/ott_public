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
// OSA's news rating on OTT's headlines (`ott news`): each headline row of OTT's news sources (time, symbol, title,
// link, source) made into OSA's news item (osa_news/news_items.h, copied: the cleaned title, the item id, the
// catalyst tags, the six ratings explode / up_lot / up_little / down_little / down_lot / dumped with the rule and
// its confidence), the same story from two sources merged as OSA merges it, each symbol's own rating (a roundup's
// strong rating that belongs to another company is little for this one), and OSA's hot list test (hot.h qualify,
// with OSA's hot list defaults): a hot rating about this company (not only a mention), confidence 0.5 or more, at
// most 4 hours old, liquid (price and 3 month average volume from OTT's bars); an up_little item of a reacting
// kind is a reaction watch for 30 minutes. OTT has no news learning, so the confidence is the rule's own (OSA
// uses its calibrated confidences when it has them) and there is no instant check (`ott plan` and `ott patterns`
// are the manual check).
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_NEWS_RUN_H
#define OTT_SCANS_NEWS_RUN_H

#include <map>
#include <string>
#include <vector>

#include "news_items.h"
#include "nlohmann/json.hpp"

namespace ott {
namespace scans {

// OSA's hot list defaults (osa_news_hot/hot.h hot_defaults)
struct NewsHotSettings {
  std::vector<std::string> ratings = {"explode", "up_lot", "down_lot", "dumped"};
  double min_conf = 0.5;
  double max_age_min = 240;
  double min_price = 0.01;
  double min_avg_volume = 300000;
  bool react = true;
  std::vector<std::string> react_ratings = {"up_little"};
  std::vector<std::string> react_rules = {"contract / launch", "FDA filing / designation", "price target raised", "beat",
                                          "buyback / dividend", "regains compliance", "good words"};
  double react_window_min = 30;
};

// what the hot list test reads of a stock (OSA: its facts cache); a negative value: not known
struct NewsFacts {
  double price = -1;
  double avg_volume = -1;
};

int news_score(const std::string &rating);   // explode 3 ... dumped -3, else 0 (hot.h SCORE)

// One news source's rows (columns time, symbol, title, link, source: OTT's news table) as OSA's items, merged by
// item id into `items` (OSA's merge: symbols, publishers, APIs and tags joined). time: Unix seconds, milliseconds,
// or text. fetched: Unix seconds (0 = now). Rows without a title, a readable time or a symbol are skipped.
void add_news_rows(std::vector<osan::ojson> &items, const std::string &api, const std::vector<std::string> &columns,
                   const std::vector<std::vector<std::string>> &rows, double fetched = 0);

// each item's subjects (the companies it is about) and its per symbol ratings, in place (OSA's store does both)
void rate_news(std::vector<osan::ojson> &items, osan::Companies &companies);

// OSA's hot list test of one item for one symbol at `now` (Unix seconds): {"hot": true, "entry": {...}} or
// {"hot": false, "why": "..."}; the entry has OSA's fields (key, id, symbol, rating, rule, conf, score, title,
// url, publisher, apis, kind, tags, published, seen, rated, liquidity, price, avg_volume) and react / react_until
nlohmann::json news_hot(const osan::ojson &item, const std::string &symbol, osan::Companies &companies,
                        const NewsFacts &facts, double now, const NewsHotSettings &s = NewsHotSettings());

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_NEWS_RUN_H
