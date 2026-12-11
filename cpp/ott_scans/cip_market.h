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
// The CIP run's market data from cpp/ott_data (docs/PLAN.md section 2.1): every Coinbase product's 24 hour snapshot
// and a product's order book through OCA's own Coinbase client (oca_cip/providers.h, copied unchanged), whose
// transport here is the coinbase_market source (its rate limit, retries and settings file); the hourly bars from
// the bar sources and the bar cache (coinbase first for pairs); the Fear & Greed index from alternative_me.
//
//   cip_get(router)          OCA's Get on the router: /products -> market_products, /product_book -> market_book
//   LiveCipSource            the run's CipSource on the router (cip_run.h)
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_CIP_MARKET_H
#define OTT_SCANS_CIP_MARKET_H

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "cip_run.h"
#include "providers.h"
#include "sources.h"

namespace ott {
namespace scans {

// OCA's Get (url, params, headers -> JSON) answered by the router's raw JSON tables. Throws on a failure, as
// OCA's real_get does, so the client's callers see the same exceptions.
inline oca::providers::Get cip_get(data::Router &rt) {
  return [&rt](const std::string &url, const oca::http::Params &params, const oca::http::Headers &) {
    std::string cap;
    if(url.size() >= 9 && url.compare(url.size() - 9, 9, "/products") == 0) cap = "market_products";
    else if(url.size() >= 13 && url.compare(url.size() - 13, 13, "/product_book") == 0) cap = "market_book";
    else throw oca::providers::NotProvided("ott: no source for " + data::url_for_messages(url));
    std::map<std::string, std::string> args(params.begin(), params.end());
    data::Table t;
    data::FetchNote n;
    data::Status s = rt.table(cap, args, t, n);
    if(!s.ok) throw oca::providers::ProviderError(cap + ": " + s.error);
    if(t.rows.empty() || t.rows[0].empty()) throw oca::providers::ProviderError(cap + ": empty answer");
    return oca::providers::json::parse(t.rows[0][0]);
  };
}

// The bars as OCA's CANDLE rows (product_id, start, open, high, low, close, volume, source)
inline std::vector<oca::py::Row> candle_rows(const std::string &product, const std::vector<data::Bar> &bars,
                                             const std::string &source) {
  std::vector<oca::py::Row> out;
  for(const auto &b : bars) {
    oca::py::Row r;
    r["product_id"] = oca::py::Value::str(product);
    r["start"] = oca::py::Value::str(oca::records::utc_iso(b.t));
    r["open"] = oca::py::Value::number(b.o);
    r["high"] = oca::py::Value::number(b.h);
    r["low"] = oca::py::Value::number(b.l);
    r["close"] = oca::py::Value::number(b.c);
    r["volume"] = oca::py::Value::number(b.v);
    r["source"] = oca::py::Value::str(source);
    out.push_back(r);
  }
  return out;
}

// OCA's LiveSource.fear_greed on alternative.me's answer
inline bool parse_fear_greed(const std::string &body, oca::py::Row &out) {
  try {
    auto j = nlohmann::json::parse(body);
    if(!j.contains("data") || j["data"].empty()) return false;
    auto &d = j["data"][0];
    std::int64_t ts = std::stoll(d["timestamp"].get<std::string>());
    out = oca::py::Row();
    out["date"] = oca::py::Value::str(oca::records::utc_iso(ts).substr(0, 10));
    out["value"] = oca::py::Value::integer(std::stoll(d["value"].get<std::string>()));
    out["label"] = oca::py::Value::str(d.value("value_classification", ""));
    return true;
  } catch(...) {
    return false;
  }
}

// The live market for a CIP run: products for each quote (OCA's LiveSource order), the hourly bars over the
// run's hours (the router: cache first, then the bar sources), the book (coinbase_market), Fear & Greed
struct LiveCipSource : CipSource {
  data::Router &rt;
  std::vector<std::string> quotes;
  std::int64_t now;
  std::string bar_source;      // "" = the bar sources' order
  oca::providers::Coinbase cb;
  LiveCipSource(data::Router &r, std::vector<std::string> q, std::int64_t n, std::string only = "")
      : rt(r), quotes(std::move(q)), now(n), bar_source(std::move(only)), cb(cip_get(r)) {
    cb.now = [n]() { return n; };
  }
  std::vector<oca::py::Row> products() override {
    std::vector<oca::py::Row> rows;
    for(const auto &q : quotes) {
      auto got = cb.products(q);
      rows.insert(rows.end(), got.begin(), got.end());
    }
    return rows;
  }
  std::vector<oca::py::Row> candles(const std::string &product, int hours) override {
    data::BarRequest r;
    r.symbol = product;
    r.interval = "1h";
    r.from = now - static_cast<std::int64_t>(hours) * 3600;
    r.to = now;
    std::vector<data::Bar> bars;
    data::FetchNote n;
    data::Status s = rt.bars(r, bars, n, bar_source);
    if(!s.ok) throw std::runtime_error(product + " candles: " + s.error);
    if(bars.empty()) throw std::runtime_error(product + " candles: no data");
    return candle_rows(product, bars, n.source);   // "cache" when nothing was fetched
  }
  bool book(const std::string &product, oca::py::Row &out, std::string &err) override {
    try {
      out = cb.book(product, 250);
      return true;
    } catch(const std::exception &e) {
      err = e.what();
      return false;
    }
  }
  bool fear_greed(oca::py::Row &out) override {
    data::Table t;
    data::FetchNote n;
    if(!rt.table("fear_greed", {}, t, n).ok || t.rows.empty() || t.rows[0].empty()) return false;
    return parse_fear_greed(t.rows[0][0], out);
  }
};

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_CIP_MARKET_H
