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
// The data sources (docs/data_sources.md): each source is a Provider with its settings (SourceConfig), read
// politely through Http, in a fallback order per capability.
//
//   capabilities   bars_daily, bars_intraday (Bar rows); symbols, filings, company_facts, short_volume,
//                  short_interest, rates, series, bls_series, bea_table, census_series, earnings, news, rss,
//                  option_chain, crypto_markets, fomc_calendar, bea_calendar, census_calendar, and the raw JSON
//                  ones (market_products, market_book, fear_greed, stock_screener) (Table rows)
//   settings       built into each provider; <data>/sources/<name>.json changes any of them (the repo's
//                  data/sources/<name>.json files are the built-in settings, written out)
//   order          <data>/sources/order.json: {"bars_daily": ["coinbase", "yfinance", ...], ...}; a capability
//                  not named there uses the built-in order (the free sources first, the keyed ones last)
//   limits, terms  each source's free plan limits and terms of use (the settings files carry them; the rate
//                  limit itself is min_interval_ms)
//   keys           a keyed source names its `ott keys` record (`key`); the key is read from EPDB when a request
//                  needs it and is never written, printed or logged; without the key the source is skipped
//
// Router::bars() reads the bar cache first, asks the sources in order for what is missing, and keeps what they
// answer in the cache (bar_cache.h).
// ----------------------------------------------------------- //
#ifndef OTT_DATA_SOURCES_H
#define OTT_DATA_SOURCES_H

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "http.h"

namespace ott {
namespace data {

struct Bar {
  std::int64_t t = 0;   // the bar's start, UTC epoch seconds
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

// Rows of text (symbol lists, filings, short volume, rates)
struct Table {
  std::vector<std::string> columns;
  std::vector<std::vector<std::string>> rows;
};

struct Status {
  bool ok = false;
  bool unsupported = false;     // this source does not answer this request (the router tries the next)
  std::string error;
  static Status good() { Status s; s.ok = true; return s; }
  static Status bad(std::string e) { Status s; s.error = std::move(e); return s; }
  static Status no(std::string e) { Status s; s.unsupported = true; s.error = std::move(e); return s; }
};

struct SourceConfig {
  std::string name;
  std::string title;
  std::string kind = "free";              // free, bridge (a Python child), keyed
  bool enabled = true;
  std::vector<std::string> caps;
  std::vector<std::string> assets;        // stock, crypto, option, macro
  std::string base_url;
  std::string key;                        // the `ott keys` record (keyed sources)
  std::string docs;                       // the provider's API documentation
  std::string limits;                     // the free plan's limits, as the provider states them
  std::string terms;                      // the terms of use in short, and where they are
  Politeness polite;
};

struct BarRequest {
  std::string symbol;                     // AAPL, BTC-USD
  std::string interval = "1d";            // 1m 5m 15m 1h 1d
  std::int64_t from = 0, to = 0;          // UTC epoch seconds, from <= bar start < to
};

// The key a keyed source asks for: name -> (field -> value) in memory only. The CLI's is `ott keys`.
using KeyReader = std::function<bool(const std::string &record, const std::string &field, std::string &value)>;

class Provider {
public:
  explicit Provider(SourceConfig defaults) : cfg_(std::move(defaults)) {}
  virtual ~Provider() = default;
  const SourceConfig &config() const { return cfg_; }
  SourceConfig &config() { return cfg_; }
  bool has(const std::string &cap) const;
  // Whether the source answers for this symbol (Coinbase: BASE-QUOTE pairs only)
  virtual bool handles(const std::string &symbol) const;
  // A small read-only request that shows the source answers (ott sources test)
  virtual Status test(Http &http, std::string &what) = 0;
  virtual Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out);
  // symbols, filings, short_volume, rates: args by name (symbol, date, ...)
  virtual Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out);
  void set_keys(KeyReader k) { keys_ = std::move(k); }

protected:
  HttpResponse fetch(Http &http, const std::string &url, const std::vector<std::pair<std::string, std::string>> &h = {}) {
    return http.get(cfg_.name, cfg_.polite, url, h);
  }
  SourceConfig cfg_;
  KeyReader keys_;
};

// UTC epoch seconds as 2026-12-08T14:30:00Z; YYYY-MM-DD (or YYYYMMDD) as its UTC midnight (false: not a date)
std::string iso_utc(std::int64_t t);
bool parse_date(const std::string &s, std::int64_t &t);
// Interval names to seconds (0: unknown)
std::int64_t interval_seconds(const std::string &interval);
bool is_crypto_pair(const std::string &symbol);

// Settings as JSON (the data/sources/<name>.json form) and back; apply() changes only the fields given
std::string config_json(const SourceConfig &c);
bool apply_config_json(const std::string &text, SourceConfig &c, std::string &error);

// An RSS feed's items as news rows (time (UTC epoch seconds), symbol, title, link, source); RFC 822 dates
Status parse_rss(const std::string &body, const std::string &symbol, const std::string &source, Table &out);
std::int64_t parse_rfc822(const std::string &s);   // 0: not a date

// option_chain's columns (every source): option (the OCC symbol), underlying, expiry (YYYY-MM-DD), type (call / put),
// strike, bid, ask, last, volume, open_interest, iv (a fraction), delta, gamma, theta, vega, underlying_price; a
// value the source does not give is empty
std::vector<std::string> option_chain_columns();
// The calendars' columns (fomc_calendar, bea_calendar, census_calendar): day (YYYY-MM-DD), time_et (HH:MM or empty),
// name, agency, importance (high / medium / low), period, source
std::vector<std::string> calendar_columns();

// Every built-in provider, in the built-in order
std::vector<std::unique_ptr<Provider>> builtin_providers();
// The repo's python/ folder (the Yahoo bridge): $OTT_PYTHON_DIR, else found from the program's folder
void set_python_dir(const std::string &dir);
// The python/ folder set above (empty: not found)
std::string get_python_dir();

class Sources {
public:
  // dir: <data>/sources (the settings and order files; may not exist)
  explicit Sources(std::string dir);
  // Load the built-in providers and apply <dir>/<name>.json and <dir>/order.json; false + error on a bad file
  bool load(std::string &error);
  void add(std::unique_ptr<Provider> p);                      // the tests' fakes
  Provider *find(const std::string &name) const;
  const std::vector<std::unique_ptr<Provider>> &all() const { return list_; }
  // The capabilities any source has, in a fixed order
  std::vector<std::string> capabilities() const;
  // The order for a capability: order.json's list (unknown names dropped) then the other sources with it
  std::vector<Provider *> order(const std::string &cap) const;
  bool order_overridden(const std::string &cap) const { return order_.count(cap) != 0; }
  // Write order.json with cap's new order (names checked)
  bool set_order(const std::string &cap, const std::vector<std::string> &names, std::string &error);
  const std::string &dir() const { return dir_; }
  void set_keys(const KeyReader &k);

private:
  std::string dir_;
  std::vector<std::unique_ptr<Provider>> list_;
  std::map<std::string, std::vector<std::string>> order_;
};

class BarCache;

struct FetchNote {
  std::string source;      // who answered ("cache" when nothing was fetched)
  std::vector<std::string> tried;   // "name: why" for each source that failed or was skipped
  int cached = 0, fetched = 0;
};

class Router {
public:
  Router(Sources &s, Http &http, BarCache *cache = nullptr) : s_(s), http_(http), cache_(cache) {}
  // only: one source by name ("" = the order); refresh: ask the sources even when the cache has the range
  Status bars(const BarRequest &req, std::vector<Bar> &out, FetchNote &note, const std::string &only = "",
              bool refresh = false);
  Status table(const std::string &cap, const std::map<std::string, std::string> &args, Table &out, FetchNote &note,
               const std::string &only = "");

private:
  Sources &s_;
  Http &http_;
  BarCache *cache_;
};

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_SOURCES_H
