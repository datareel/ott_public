// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// OTT's stand-in for oca_prod cpp/oca_apis/providers.h (OCA's market data clients, at f0a2fbe): the Provider base,
// the Python-view JSON helpers and the Coinbase Advanced Trade client (products, candles, book, ticker, trades) are
// copied unchanged. Changed: the transport. OCA's real_get (libcurl, OCA's http.h) is left out and the Coinbase
// constructor needs its Get: OTT's comes from cpp/ott_data (cip_market.h: the coinbase_market source, its rate
// limit and retries). http::Params / Headers are OCA's two type names. Kraken, CoinGecko and MarketData are not
// copied (OTT's source order is cpp/ott_data's). universe.h uses upper().
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_OCA_PROVIDERS_STANDIN_H
#define OTT_SCANS_OCA_PROVIDERS_STANDIN_H

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"
#include "py_json.h"
#include "records.h"

namespace oca {
namespace http {
using Params = std::vector<std::pair<std::string, std::string>>;
using Headers = std::vector<std::pair<std::string, std::string>>;
}  // namespace http
}  // namespace oca
namespace oca {
namespace providers {

using json = nlohmann::ordered_json;   // the vendor's key order kept (Python dicts keep it)
using py::Row;
using py::Value;

struct ProviderError : std::runtime_error {
  explicit ProviderError(const std::string &m) : std::runtime_error(m) {}
};
struct NotProvided : ProviderError {
  explicit NotProvided(const std::string &m) : ProviderError(m) {}
};

// The transport: url + params + headers -> JSON (tests give a fake)
using Get = std::function<json(const std::string &, const http::Params &, const http::Headers &)>;


// ---- Python's view of a JSON value ----
inline double jnum(const json *v) {           // records.num(x): float(x), None / junk -> NaN
  if(!v || v->is_null()) return records::nan();
  if(v->is_boolean()) return v->get<bool>() ? 1.0 : 0.0;
  if(v->is_number()) return v->get<double>();
  if(v->is_string()) return py::num(v->get<std::string>());
  return records::nan();
}
inline const json *at(const json &o, const char *k) {
  if(!o.is_object()) return nullptr;
  auto it = o.find(k);
  return it == o.end() ? nullptr : &*it;
}
inline bool truthy(const json *v) {           // Python's bool(x)
  if(!v || v->is_null()) return false;
  if(v->is_boolean()) return v->get<bool>();
  if(v->is_number_integer()) return v->get<long long>() != 0;
  if(v->is_number()) return v->get<double>() != 0;
  if(v->is_string()) return !v->get<std::string>().empty();
  if(v->is_array() || v->is_object()) return !v->empty();
  return false;
}
inline Value jval(const json *v) {            // the value itself, as Python would write it back
  if(!v || v->is_null()) return Value::null();
  if(v->is_boolean()) return Value::boolean(v->get<bool>());
  if(v->is_number_integer()) return Value::integer(v->get<long long>());
  if(v->is_number()) return Value::number(v->get<double>());
  if(v->is_string()) return Value::str(v->get<std::string>());
  return Value::str(v->dump());
}
inline Value or_val(const json *a, const json *b) { return truthy(a) ? jval(a) : jval(b); }   // a or b
inline std::string jstr(const json *v) { return v && v->is_string() ? v->get<std::string>() : ""; }

inline int64_t now_s() { return (int64_t)time(nullptr); }

// Sort by -(x if x is not NaN else -1), stable (rows.sort(key=...))
inline void sort_desc_nan_last(std::vector<Row> &rows, const std::string &key) {
  std::stable_sort(rows.begin(), rows.end(), [&](const Row &a, const Row &b) {
    double x = a.f(key), y = b.f(key);
    double kx = -(std::isnan(x) ? -1 : x), ky = -(std::isnan(y) ? -1 : y);
    return kx < ky;
  });
}

class Provider {
public:
  std::string name = "base";
  std::function<int64_t()> now = now_s;
  virtual ~Provider() {}
  virtual std::vector<Row> products(const std::string &quote = "USD") { (void)quote; throw NotProvided(name + ": products"); }
  virtual std::vector<Row> candles(const std::string &pid, const std::string &gran, int64_t start, int64_t end) {
    (void)pid; (void)gran; (void)start; (void)end;
    throw NotProvided(name + ": candles");
  }
  virtual Row book(const std::string &pid, int limit = 250) { (void)pid; (void)limit; throw NotProvided(name + ": book"); }
  virtual std::vector<Row> ticker(const std::vector<std::string> &pids) { (void)pids; throw NotProvided(name + ": ticker"); }
};

inline std::string upper(std::string s) { for(auto &c : s) c = (char)toupper((unsigned char)c); return s; }

// ----------------------------------------------------------- //
class Coinbase : public Provider {
public:
  static constexpr const char *BASE_URL = "https://api.coinbase.com/api/v3/brokerage/market";
  static const int MAX_CANDLES = 350;
  Get get;
  explicit Coinbase(Get g) { name = "coinbase"; get = g; }   // OTT: the Get is always given (cip_market.h)

  json call(const std::string &path, const http::Params &p = {}) { return get(std::string(BASE_URL) + path, p, {}); }

  std::vector<Row> products(const std::string &quote = "USD") override {
    json data = call("/products", {{"product_type", "SPOT"}, {"get_all_products", "true"}});
    std::string stamp = records::utc_iso(now());
    std::vector<Row> rows;
    const json *ps = at(data, "products");
    if(ps && ps->is_array())
      for(auto &p : *ps) {
        if(!quote.empty() && upper(jstr(at(p, "quote_currency_id"))) != upper(quote)) continue;
        double price = jnum(at(p, "price")), volume = jnum(at(p, "volume_24h"));
        double qv = jnum(at(p, "approximate_quote_24h_volume"));
        if(std::isnan(qv)) qv = price * volume;
        Row r;
        r["product_id"] = jval(at(p, "product_id"));
        r["symbol"] = or_val(at(p, "base_display_symbol"), at(p, "base_currency_id"));
        r["name"] = at(p, "base_name") ? jval(at(p, "base_name")) : Value::str("");
        r["quote"] = jval(at(p, "quote_currency_id"));
        r["price"] = Value::number(price);
        r["change_24h_pct"] = Value::number(jnum(at(p, "price_percentage_change_24h")));
        r["volume_24h"] = Value::number(volume);
        r["quote_volume_24h"] = Value::number(qv);
        r["volume_change_24h_pct"] = Value::number(jnum(at(p, "volume_percentage_change_24h")));
        r["status"] = at(p, "status") ? jval(at(p, "status")) : Value::str("");
        r["trading_disabled"] = Value::boolean(truthy(at(p, "trading_disabled")) || truthy(at(p, "is_disabled")));
        r["cancel_only"] = Value::boolean(truthy(at(p, "cancel_only")));
        r["limit_only"] = Value::boolean(truthy(at(p, "limit_only")));
        r["post_only"] = Value::boolean(truthy(at(p, "post_only")));
        r["new"] = Value::boolean(truthy(at(p, "new")));
        r["base_increment"] = Value::number(jnum(at(p, "base_increment")));
        r["quote_increment"] = Value::number(jnum(at(p, "quote_increment")));
        r["base_min_size"] = Value::number(jnum(at(p, "base_min_size")));
        r["source"] = Value::str(name);
        r["timestamp_utc"] = Value::str(stamp);
        rows.push_back(py::ordered(r, records::PRODUCT()));
      }
    sort_desc_nan_last(rows, "quote_volume_24h");
    return rows;
  }

  std::vector<Row> candles(const std::string &pid, const std::string &granularity, int64_t start, int64_t end) override {
    std::string g = upper(granularity);
    auto gs = records::GRANULARITY_SECONDS().find(g);
    if(gs == records::GRANULARITY_SECONDS().end()) throw ProviderError("coinbase: no " + g + " candles");
    int64_t step = gs->second, t0 = start, t1 = end;
    std::map<int64_t, Row> bars;
    while(t0 < t1) {
      int64_t t_end = std::min(t0 + step * MAX_CANDLES, t1);
      json data = call("/products/" + pid + "/candles", {{"start", std::to_string(t0)}, {"end", std::to_string(t_end)},
                                                         {"granularity", g}, {"limit", std::to_string(MAX_CANDLES)}});
      const json *cs = at(data, "candles");
      if(cs && cs->is_array())
        for(auto &c : *cs) {
          const json *sv = at(c, "start");
          int64_t s = sv && sv->is_string() ? std::stoll(sv->get<std::string>()) : sv && sv->is_number() ? sv->get<int64_t>() : 0;
          if(start <= s && s < t1) {
            Row r;
            r["product_id"] = Value::str(pid); r["start"] = Value::str(records::utc_iso(s));
            r["open"] = Value::number(jnum(at(c, "open"))); r["high"] = Value::number(jnum(at(c, "high")));
            r["low"] = Value::number(jnum(at(c, "low"))); r["close"] = Value::number(jnum(at(c, "close")));
            r["volume"] = Value::number(jnum(at(c, "volume"))); r["source"] = Value::str(name);
            bars[s] = py::ordered(r, records::CANDLE());
          }
        }
      t0 = t_end;
    }
    std::vector<Row> out;
    for(auto &b : bars) out.push_back(b.second);
    return out;
  }

  // The order book's levels too (the traders and the virtual broker use them, not only the summary)
  Row book_levels(const std::string &pid, int limit, std::vector<std::pair<double, double>> &bids,
                  std::vector<std::pair<double, double>> &asks) {
    json data = call("/product_book", {{"product_id", pid}, {"limit", std::to_string(limit)}});
    const json *pb = at(data, "pricebook");
    json empty = json::object();
    const json &book = pb ? *pb : empty;
    auto levels = [&](const char *side, std::vector<std::pair<double, double>> &out) {
      out.clear();
      const json *l = at(book, side);
      if(l && l->is_array())
        for(auto &x : *l) {
          double p = jnum(at(x, "price")), s = jnum(at(x, "size"));
          if(!std::isnan(p) && !std::isnan(s)) out.push_back({p, s});
        }
    };
    levels("bids", bids);
    levels("asks", asks);
    Row m = records::book_metrics(bids, asks);
    m["product_id"] = Value::str(pid);
    m["time"] = truthy(at(book, "time")) ? jval(at(book, "time")) : Value::str(records::utc_iso(now()));
    m["source"] = Value::str(name);
    return py::ordered(m, records::BOOK());
  }

  Row book(const std::string &pid, int limit = 250) override {
    std::vector<std::pair<double, double>> b, a;
    return book_levels(pid, limit, b, a);
  }

  // the last `limit` public trades of a product (the ticker's trades: trade_id, price, size, side, time), as sent
  json trades(const std::string &pid, int limit = 100) {
    json data = call("/products/" + pid + "/ticker", {{"limit", std::to_string(limit)}});
    const json *tr = at(data, "trades");
    return tr && tr->is_array() ? *tr : json::array();
  }

  std::vector<Row> ticker(const std::vector<std::string> &pids) override {
    std::vector<Row> rows;
    std::string stamp = records::utc_iso(now());
    for(auto &pid : pids) {
      json data = call("/products/" + pid + "/ticker", {{"limit", "1"}});
      const json *tr = at(data, "trades");
      Row r;
      r["product_id"] = Value::str(pid);
      r["price"] = Value::number(tr && tr->is_array() && !tr->empty() ? jnum(at((*tr)[0], "price")) : records::nan());
      r["best_bid"] = Value::number(jnum(at(data, "best_bid")));
      r["best_ask"] = Value::number(jnum(at(data, "best_ask")));
      r["volume_24h"] = Value::number(records::nan());
      r["source"] = Value::str(name);
      r["timestamp_utc"] = Value::str(stamp);
      rows.push_back(py::ordered(r, records::TICKER()));
    }
    return rows;
  }
};

}  // namespace providers
}  // namespace oca

#endif  // OTT_SCANS_OCA_PROVIDERS_STANDIN_H
