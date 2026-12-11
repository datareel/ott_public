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
// The optional sources (docs/PLAN.md 11.2; docs/data_sources.md): every other free source and free plan, each one
// off the main path, asked only when a capability's order reaches it or `--source NAME` names it.
//
//   free, no key
//     kraken               Kraken public market data: crypto candles (the 720 latest), OCA's keyless backup
//     coingecko            CoinGecko coin markets: price, 24 h change, volume, market cap, ATH (a demo key, ott keys
//                          coingecko, lifts the rate limit; none needed)
//     cboe                 Cboe's delayed option quotes with the greeks (off by default: its CDN answers browsers only)
//     stooq                Stooq daily bars (off by default: the CSV link now asks for a browser check)
//     finra_short_interest FINRA's consolidated short interest (twice a month), through FINRA's query API
//     bls                  BLS series (CPI, payrolls, unemployment, ...): the v1 API, or v2 with ott keys bls
//     fed_fomc             the Federal Reserve's FOMC meeting calendar (the decisions and the minutes)
//     bea                  BEA's release schedule (free); its NIPA tables need ott keys bea (the UserID)
//     census               the Census Bureau's economic indicator calendar (free); its time series need ott keys census
//     rss                  company and exchange RSS / Atom feeds: Nasdaq trade halts, the SEC, the Fed, PR Newswire,
//                          or any feed URL (a company's investor relations feed)
//   free plans, a key from ott keys (none of them sends a request without one)
//     tiingo               daily bars, IEX intraday bars, news (key tiingo; an Authorization header)
//     alphavantage         daily bars (the latest 100), the earnings calendar, news (key alphavantage; in the query)
//     twelvedata           stock and crypto bars (key twelvedata; an Authorization header)
//     massive              Massive (formerly Polygon.io): stock and crypto aggregates, news (key massive; a Bearer
//                          header)
//     fmp                  Financial Modeling Prep: daily bars, the earnings calendar (key fmp; in the query)
//
// A key in a query string never shows: Http's messages drop the query, and the URL is wiped after the request.
// The FINRA query is a POST (its filters ride in the body); it reads only, as every other request here.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <sstream>

#include "nlohmann/json.hpp"
#include "provider_util.h"

using nlohmann::json;

namespace ott {
namespace data {

std::vector<std::string> option_chain_columns() {
  return {"option", "underlying", "expiry", "type", "strike", "bid", "ask", "last", "volume", "open_interest",
          "iv", "delta", "gamma", "theta", "vega", "underlying_price"};
}
std::vector<std::string> calendar_columns() { return {"day", "time_et", "name", "agency", "importance", "period", "source"}; }

namespace detail {
namespace {

std::string upper(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
  return s;
}
std::string lower(std::string s) {
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return s;
}
std::string arg(const std::map<std::string, std::string> &a, const char *k, const std::string &def = "") {
  auto it = a.find(k);
  return it == a.end() || it->second.empty() ? def : it->second;
}
// A JSON number or numeric string as text ("" for anything else)
std::string jnum(const json &v) {
  double d;
  if(v.is_number()) d = v.get<double>();
  else if(v.is_string() && !v.get<std::string>().empty()) {
    const std::string &s = v.get_ref<const std::string &>();
    char *end = nullptr;
    d = std::strtod(s.c_str(), &end);
    if(end == s.c_str() || *end) return "";
  } else return "";
  char b[40];
  std::snprintf(b, sizeof(b), "%.10g", d);
  return b;
}
double jd(const json &v) {
  if(v.is_number()) return v.get<double>();
  if(v.is_string()) return std::atof(v.get_ref<const std::string &>().c_str());
  return 0;
}
// "2026-12-05" or "2026-12-05 14:30:00" or "2026-12-05T14:30:00(.000)Z": UTC epoch seconds
bool parse_stamp(std::string s, std::int64_t &t) {
  if(s.size() >= 19 && s[10] == ' ') s[10] = 'T';
  if(s.size() >= 19 && s[10] == 'T') return parse_iso(s, t);
  return parse_date(s.substr(0, 10), t);
}
bool all_digits(const std::string &s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= '0' && c <= '9'; });
}
// A symbol that goes into a URL path: letters, digits and . - ^ _ only
bool safe_symbol(const std::string &s) {
  return !s.empty() && s.size() <= 24 &&
         std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isalnum(c) || c == '.' || c == '-' || c == '^' || c == '_'; });
}

// HTML: the text of a fragment (tags as spaces, entities decoded, white space collapsed)
std::string html_text(const std::string &f) {
  std::string t;
  for(std::size_t i = 0; i < f.size(); i++) {
    if(f[i] == '<') {
      std::size_t j = f.find('>', i);
      if(j != std::string::npos) {
        t += ' ';
        i = j;
        continue;
      }
    }
    t += f[i];
  }
  t = xml_text(t);
  std::string o;
  for(char c : t) {
    bool ws = c == ' ' || c == '\t' || c == '\r' || c == '\n';
    if(ws) {
      if(!o.empty() && o.back() != ' ') o += ' ';
    } else o += c;
  }
  while(!o.empty() && o.back() == ' ') o.pop_back();
  // a non-breaking space (UTF-8 C2 A0) as a space
  for(std::size_t p; (p = o.find("\xC2\xA0")) != std::string::npos;) o.replace(p, 2, " ");
  return o;
}
int month_of(std::string name) {
  static const char *m[] = {"january", "february", "march", "april", "may", "june", "july", "august", "september",
                            "october", "november", "december"};
  name = lower(name);
  while(!name.empty() && name.back() == ' ') name.pop_back();
  while(!name.empty() && name.front() == ' ') name.erase(name.begin());
  for(int i = 0; i < 12; i++)
    if(name == m[i] || (name.size() == 3 && std::string(m[i]).compare(0, 3, name) == 0)) return i + 1;
  return 0;
}
std::string day_text(int y, int m, int d) {
  char b[48];
  std::snprintf(b, sizeof(b), "%04d-%02d-%02d", y, m, d);
  return b;
}
// "8:30 AM" / "10:00 a.m." -> "08:30" ("" when none)
std::string time12(const std::string &s) {
  for(std::size_t p = 0; p < s.size(); p++) {
    if(!std::isdigit(static_cast<unsigned char>(s[p])) || (p > 0 && std::isdigit(static_cast<unsigned char>(s[p - 1])))) continue;
    std::size_t q = p;
    while(q < s.size() && q - p < 2 && std::isdigit(static_cast<unsigned char>(s[q]))) q++;
    if(q >= s.size() || s[q] != ':' || q + 2 >= s.size() || !std::isdigit(static_cast<unsigned char>(s[q + 1])) ||
       !std::isdigit(static_cast<unsigned char>(s[q + 2])))
      continue;
    std::size_t r = q + 3;
    while(r < s.size() && s[r] == ' ') r++;
    if(r >= s.size()) continue;
    char ap = static_cast<char>(std::toupper(static_cast<unsigned char>(s[r])));
    if(ap != 'A' && ap != 'P') continue;
    int h = std::atoi(s.substr(p, q - p).c_str()) % 12 + (ap == 'P' ? 12 : 0), mi = std::atoi(s.substr(q + 1, 2).c_str());
    char b[8];
    std::snprintf(b, sizeof(b), "%02d:%02d", h, mi);
    return b;
  }
  return "";
}
// The calendar's importance of a release (OSA's fixed table, osa_news_calendar cal_sources.h importance())
std::string importance(const std::string &name) {
  const std::string n = lower(name);
  static const char *high[] = {"fomc rate decision", "consumer price index", "employment situation", "gdp",
                               "gross domestic product", "personal income and outlays", "retail sales",
                               "producer price index", "advance monthly sales"};
  static const char *medium[] = {"durable goods", "housing starts", "new residential construction", "jolts",
                                 "construction spending", "new residential sales", "fomc minutes", "business inventories",
                                 "trade in goods", "international trade", "industrial production", "pce"};
  for(const char *h : high)
    if(n.find(h) != std::string::npos) return "high";
  for(const char *m : medium)
    if(n.find(m) != std::string::npos) return "medium";
  return "low";
}
// The answer's rows past a 2D JSON array's header ([[h1, h2], [v1, v2], ...]: the Census API)
Status table_2d(const std::string &body, Table &out) {
  json j = json::parse(body, nullptr, false);
  if(j.is_discarded() || !j.is_array() || j.empty() || !j[0].is_array()) return Status::bad("not a JSON table");
  out.columns.clear();
  for(const auto &h : j[0]) out.columns.push_back(h.is_string() ? h.get<std::string>() : h.dump());
  for(std::size_t i = 1; i < j.size(); i++) {
    if(!j[i].is_array()) continue;
    std::vector<std::string> row;
    for(const auto &v : j[i]) row.push_back(v.is_string() ? v.get<std::string>() : v.is_null() ? "" : v.dump());
    row.resize(out.columns.size());
    out.rows.push_back(row);
  }
  return Status::good();
}
// An OCC option symbol's parts: AAPL261218C00200000 -> AAPL, 2026-12-18, call, 200
bool occ_parts(const std::string &occ, std::string &root, std::string &expiry, std::string &type, double &strike) {
  if(occ.size() < 16) return false;
  const std::string tail = occ.substr(occ.size() - 15);
  if(!all_digits(tail.substr(0, 6)) || (tail[6] != 'C' && tail[6] != 'P') || !all_digits(tail.substr(7))) return false;
  root = occ.substr(0, occ.size() - 15);
  while(!root.empty() && root.back() == ' ') root.pop_back();
  expiry = "20" + tail.substr(0, 2) + "-" + tail.substr(2, 2) + "-" + tail.substr(4, 2);
  type = tail[6] == 'C' ? "call" : "put";
  strike = std::atof(tail.substr(7).c_str()) / 1000.0;
  return true;
}
// A URL with a key in its query: requested, then wiped
HttpResponse fetch_wiped(Http &http, const SourceConfig &c, std::string url,
                         const std::vector<std::pair<std::string, std::string>> &h = {}) {
  HttpResponse r = http.get(c.name, c.polite, url, h);
  platform::wipe(url);
  return r;
}
// Bars from a list of objects (oldest or newest first) with the field names given
void bars_from(const json &list, const char *t, const char *o, const char *h, const char *l, const char *c, const char *v,
               const BarRequest &req, bool daily, std::vector<Bar> &out) {
  if(!list.is_array()) return;
  for(const auto &x : list) {
    if(!x.is_object() || !x.contains(t)) continue;
    Bar b;
    if(x[t].is_number()) b.t = x[t].get<std::int64_t>() / 1000;   // milliseconds
    else if(!x[t].is_string() || !parse_stamp(x[t].get<std::string>(), b.t)) continue;
    if(daily) b.t = (b.t / 86400) * 86400;
    b.o = jd(x.value(o, json()));
    b.h = jd(x.value(h, json()));
    b.l = jd(x.value(l, json()));
    b.c = jd(x.value(c, json()));
    b.v = v ? jd(x.value(v, json())) : 0;
    if(b.t >= req.from && b.t < req.to) out.push_back(b);
  }
  std::sort(out.begin(), out.end(), [](const Bar &a, const Bar &b) { return a.t < b.t; });
  out.erase(std::unique(out.begin(), out.end(), [](const Bar &a, const Bar &b) { return a.t == b.t; }), out.end());
}

// ---- Kraken public market data ------------------------------------------------------------------------------
// osa: oca_prod cpp/oca_apis/providers.h Kraken (the keyless candles backup): BTC-USD -> XBTUSD
std::string kraken_pair(const std::string &symbol) {
  std::string s = upper(symbol);
  auto dash = s.find('-');
  std::string base = dash == std::string::npos ? s : s.substr(0, dash), quote = dash == std::string::npos ? "USD" : s.substr(dash + 1);
  if(base == "BTC") base = "XBT";
  if(base == "DOGE") base = "XDG";
  return base + quote;
}

class Kraken : public Provider {
public:
  Kraken()
      : Provider(cfg("kraken", "Kraken public market data (crypto candles, the 720 latest)", "free",
                     {"bars_daily", "bars_intraday"}, {"crypto"}, "https://api.kraken.com/0/public", 1100,
                     "https://docs.kraken.com/api/docs/rest-api/get-ohlc-data")) {}
  Status test(Http &http, std::string &what) override {
    HttpResponse r = fetch(http, cfg_.base_url + "/Time");
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.contains("result")) return Status::bad("/Time: no result");
    what = "server time " + j["result"].value("rfc1123", std::string("?"));
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    static const std::map<std::string, int> minutes = {{"1m", 1}, {"5m", 5}, {"15m", 15}, {"1h", 60}, {"1d", 1440}};
    auto it = minutes.find(req.interval);
    if(it == minutes.end()) return Status::no("Kraken candles are 1m 5m 15m 1h 1d");
    const std::int64_t g = it->second * 60LL;
    HttpResponse r = fetch(http, cfg_.base_url + "/OHLC?pair=" + url_encode(kraken_pair(req.symbol)) + "&interval=" +
                                     std::to_string(it->second) + "&since=" + std::to_string(req.from - 1));
    if(!r.ok()) return http_error(r);
    return parse(r.body, req, g, now_s(), out);
  }
  // {"error": [], "result": {"XXBTZUSD": [[time, open, high, low, close, vwap, volume, count], ...], "last": N}};
  // the last candle is still open (dropped)
  static Status parse(const std::string &body, const BarRequest &req, std::int64_t g, std::int64_t now, std::vector<Bar> &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("OHLC: not a JSON object");
    if(j.contains("error") && j["error"].is_array() && !j["error"].empty()) {
      std::string e = j["error"][0].is_string() ? j["error"][0].get<std::string>() : "error";
      if(e.find("Unknown asset pair") != std::string::npos) return Status::no("Kraken has no " + req.symbol);
      return Status::bad("Kraken: " + e);
    }
    if(!j.contains("result") || !j["result"].is_object()) return Status::bad("OHLC: no result");
    for(auto p = j["result"].begin(); p != j["result"].end(); ++p) {
      if(p.key() == "last" || !p.value().is_array()) continue;
      for(const auto &c : p.value()) {
        if(!c.is_array() || c.size() < 7) continue;
        Bar b{c[0].get<std::int64_t>(), jd(c[1]), jd(c[2]), jd(c[3]), jd(c[4]), jd(c[6])};
        if(b.t + g > now) continue;
        if(b.t >= req.from && b.t < req.to) out.push_back(b);
      }
      break;
    }
    return Status::good();
  }
};

// ---- CoinGecko coin markets ------------------------------------------------------------------------------------
class CoinGecko : public Keyed {
public:
  CoinGecko()
      : Keyed(cfg("coingecko", "CoinGecko coin markets (price, 24 h change, volume, market cap, ATH)", "free",
                  {"crypto_markets"}, {"crypto"}, "https://api.coingecko.com/api/v3", 4000,
                  "https://docs.coingecko.com/v3.0.1/reference/coins-markets")) {
    cfg_.key = "coingecko";   // optional (a demo key): sent in a header when ott keys has it
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "crypto_markets", {{"top", "5"}}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no coins" : std::to_string(t.rows.size()) + " coins, the first " + t.rows[0][0] + " " + t.rows[0][3];
    return Status::good();
  }
  // crypto_markets: args top (1..250, default 100), vs (default usd)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "crypto_markets") return Status::no("no " + cap);
    int top = std::max(1, std::min(250, std::atoi(arg(args, "top", "100").c_str())));
    std::string vs = lower(arg(args, "vs", "usd"));
    if(!safe_symbol(vs)) return Status::bad("vs: a currency (usd)");
    Key k;
    optional_key(k);
    std::vector<std::pair<std::string, std::string>> h;
    if(!k.secret.empty()) h.push_back({"x-cg-demo-api-key", k.secret});
    HttpResponse r = fetch_keyed(http, cfg_.base_url + "/coins/markets?vs_currency=" + vs +
                                           "&order=market_cap_desc&per_page=" + std::to_string(top) + "&page=1", h);
    if(!r.ok()) return http_error(r);
    return parse(r.body, upper(vs), out);
  }
  // symbol (BTC-USD), id, name, price, change_24h_pct, volume_24h, market_cap, rank, high_24h, low_24h, ath,
  // ath_change_pct, circulating_supply
  static Status parse(const std::string &body, const std::string &vs, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_array()) return Status::bad("coins/markets: not a JSON list");
    out.columns = {"symbol", "id", "name", "price", "change_24h_pct", "volume_24h", "market_cap", "rank", "high_24h",
                   "low_24h", "ath", "ath_change_pct", "circulating_supply"};
    for(const auto &c : j) {
      if(!c.is_object() || !c.contains("symbol") || !c["symbol"].is_string()) continue;
      out.rows.push_back({upper(c["symbol"].get<std::string>()) + "-" + vs, c.value("id", std::string()),
                          c.value("name", std::string()), jnum(c.value("current_price", json())),
                          jnum(c.value("price_change_percentage_24h", json())), jnum(c.value("total_volume", json())),
                          jnum(c.value("market_cap", json())), jnum(c.value("market_cap_rank", json())),
                          jnum(c.value("high_24h", json())), jnum(c.value("low_24h", json())), jnum(c.value("ath", json())),
                          jnum(c.value("ath_change_percentage", json())), jnum(c.value("circulating_supply", json()))});
    }
    return Status::good();
  }
};

// ---- Cboe delayed option quotes ---------------------------------------------------------------------------------
class Cboe : public Provider {
public:
  Cboe()
      : Provider(cfg("cboe", "Cboe delayed option quotes (15 minutes; bid, ask, IV and the greeks)", "free",
                     {"option_chain"}, {"stock"}, "https://cdn-api.cboe.com/api/global/delayed_quotes/options", 2000,
                     "https://www.cboe.com/delayed_quotes/")) {
    cfg_.enabled = false;   // its CDN answers browsers only (Cloudflare), as of 12/2026: turn on if it answers
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "option_chain", {{"symbol", "SPY"}}, t);
    if(!s.ok) return s;
    what = "SPY: " + std::to_string(t.rows.size()) + " options";
    return Status::good();
  }
  // option_chain: args symbol (AAPL; an index with its Cboe name, _SPX), expiry (YYYY-MM-DD; default all)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "option_chain") return Status::no("no " + cap);
    std::string sym = upper(arg(args, "symbol"));
    if(!safe_symbol(sym)) return Status::bad("option_chain needs a symbol");
    if(is_crypto_pair(sym)) return Status::no("cboe: stock, ETF and index options only");
    HttpResponse r = fetch(http, cfg_.base_url + "/" + sym + ".json");
    if(r.status == 403) return Status::bad("Cboe's CDN refused the request (it answers browsers only)");
    if(!r.ok()) return http_error(r);
    return parse(r.body, arg(args, "expiry"), out);
  }
  static Status parse(const std::string &body, const std::string &expiry, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object() || !j.contains("data") || !j["data"].is_object())
      return Status::bad("Cboe: no data in the answer");
    const json &d = j["data"];
    const std::string spot = jnum(d.value("current_price", json()));
    out.columns = option_chain_columns();
    if(!d.contains("options") || !d["options"].is_array()) return Status::good();
    for(const auto &o : d["options"]) {
      if(!o.is_object() || !o.contains("option") || !o["option"].is_string()) continue;
      std::string root, exp, type;
      double strike = 0;
      if(!occ_parts(o["option"].get<std::string>(), root, exp, type, strike)) continue;
      if(!expiry.empty() && exp != expiry) continue;
      char k[32];
      std::snprintf(k, sizeof(k), "%.10g", strike);
      out.rows.push_back({o["option"].get<std::string>(), root, exp, type, k, jnum(o.value("bid", json())),
                          jnum(o.value("ask", json())), jnum(o.value("last_trade_price", json())),
                          jnum(o.value("volume", json())), jnum(o.value("open_interest", json())), jnum(o.value("iv", json())),
                          jnum(o.value("delta", json())), jnum(o.value("gamma", json())), jnum(o.value("theta", json())),
                          jnum(o.value("vega", json())), spot});
    }
    return Status::good();
  }
};

// ---- Stooq daily bars ---------------------------------------------------------------------------------------------
class Stooq : public Provider {
public:
  Stooq()
      : Provider(cfg("stooq", "Stooq daily bars (US stocks and ETFs, indexes)", "free", {"bars_daily"}, {"stock"},
                     "https://stooq.com/q/d/l/", 2000, "https://stooq.com/db/h/")) {
    cfg_.enabled = false;   // the CSV link asks for a browser check (JavaScript), as of 12/2026: turn on if it answers
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    if(req.interval != "1d") return Status::no("Stooq: daily bars only");
    std::string s = lower(req.symbol);
    if(!safe_symbol(s)) return Status::bad("Stooq: a symbol like AAPL");
    if(s.find('.') == std::string::npos && s[0] != '^') s += ".us";   // AAPL -> aapl.us
    HttpResponse r = fetch(http, cfg_.base_url + "?s=" + url_encode(s) + "&i=d&d1=" + ymd(req.from, false) + "&d2=" +
                                     ymd(req.to - 1, false));
    if(!r.ok()) return http_error(r);
    return parse(r.body, req, out);
  }
  // Date,Open,High,Low,Close,Volume
  static Status parse(const std::string &body, const BarRequest &req, std::vector<Bar> &out) {
    if(body.find('<') != std::string::npos) return Status::bad("Stooq answered a web page (a browser check), not CSV");
    auto ls = lines(body);
    if(ls.empty() || ls[0].rfind("Date,", 0) != 0) return Status::bad(ls.empty() ? "Stooq: empty" : "Stooq: " + ls[0]);
    for(std::size_t i = 1; i < ls.size(); i++) {
      auto f = csv_fields(ls[i]);
      Bar b;
      if(f.size() < 5 || !parse_date(f[0], b.t)) continue;
      b.o = std::atof(f[1].c_str());
      b.h = std::atof(f[2].c_str());
      b.l = std::atof(f[3].c_str());
      b.c = std::atof(f[4].c_str());
      b.v = f.size() > 5 ? std::atof(f[5].c_str()) : 0;
      if(b.t >= req.from && b.t < req.to) out.push_back(b);
    }
    return Status::good();
  }
};

// ---- FINRA consolidated short interest --------------------------------------------------------------------------
class FinraShortInterest : public Provider {
public:
  FinraShortInterest()
      : Provider(cfg("finra_short_interest", "FINRA consolidated short interest (twice a month; days to cover)", "free",
                     {"short_interest"}, {"stock"},
                     "https://api.finra.org/data/group/otcMarket/name/consolidatedShortInterest", 1000,
                     "https://www.finra.org/finra-data/browse-catalog/equity-short-interest/data")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "short_interest", {{"symbol", "SPY"}}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no SPY rows" : "SPY " + t.rows.back()[0] + ": short " + t.rows.back()[4] + ", " + t.rows.back()[8] + " days to cover";
    return Status::good();
  }
  // short_interest: args symbol (its history from `from`, default a year back) or date (one settlement date, every
  // symbol); oldest first
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "short_interest") return Status::no("no " + cap);
    const std::string sym = upper(arg(args, "symbol")), date = arg(args, "date");
    std::int64_t t = 0;
    if(!date.empty() && !parse_date(date, t)) return Status::bad("date: YYYY-MM-DD (a settlement date)");
    if(sym.empty() && date.empty()) return Status::bad("short_interest needs a symbol or a settlement date");
    std::int64_t from = now_s() - 366 * 86400;
    if(!arg(args, "from").empty() && !parse_date(arg(args, "from"), from)) return Status::bad("from: YYYY-MM-DD");
    json q;
    q["limit"] = 5000;
    q["compareFilters"] = json::array();
    if(!sym.empty()) {
      if(!safe_symbol(sym)) return Status::bad("symbol: a ticker");
      q["compareFilters"].push_back({{"compareType", "EQUAL"}, {"fieldName", "symbolCode"}, {"fieldValue", sym}});
    }
    if(!date.empty())
      q["compareFilters"].push_back({{"compareType", "EQUAL"}, {"fieldName", "settlementDate"}, {"fieldValue", ymd(t, true)}});
    else
      q["dateRangeFilters"] = json::array({{{"fieldName", "settlementDate"}, {"startDate", ymd(from, true)}, {"endDate", ymd(now_s() + 86400, true)}}});
    out.columns = {"settlement_date", "symbol", "name", "market", "short_interest", "previous", "change_pct",
                   "avg_daily_volume", "days_to_cover"};
    for(int page = 0; page < 20; page++) {
      q["offset"] = page * 5000;
      HttpResponse r = http.post(cfg_.name, cfg_.polite, cfg_.base_url, q.dump(), "application/json", {{"Accept", "application/json"}});
      if(!r.ok()) return http_error(r);
      std::size_t before = out.rows.size();
      Status s = parse(r.body, out);
      if(!s.ok) return s;
      if(out.rows.size() - before < 5000) break;
    }
    std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto &a, const auto &b) {
      return a[0] != b[0] ? a[0] < b[0] : a[1] < b[1];
    });
    return Status::good();
  }
  static Status parse(const std::string &body, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded()) return Status::bad("FINRA: not JSON");
    if(j.is_object()) return Status::bad("FINRA: " + j.value("message", std::string("no rows")));
    if(!j.is_array()) return Status::bad("FINRA: not a JSON list");
    for(const auto &x : j) {
      if(!x.is_object()) continue;
      out.rows.push_back({x.value("settlementDate", std::string()), x.value("symbolCode", std::string()),
                          x.value("issueName", std::string()), x.value("marketClassCode", std::string()),
                          jnum(x.value("currentShortPositionQuantity", json())),
                          jnum(x.value("previousShortPositionQuantity", json())), jnum(x.value("changePercent", json())),
                          jnum(x.value("averageDailyVolumeQuantity", json())), jnum(x.value("daysToCoverQuantity", json()))});
    }
    return Status::good();
  }
};

// ---- BLS series -----------------------------------------------------------------------------------------------------
class Bls : public Keyed {
public:
  Bls()
      : Keyed(cfg("bls", "BLS time series (CPI, payrolls, unemployment, PPI, ...)", "free", {"bls_series"}, {"macro"},
                  "https://api.bls.gov/publicAPI", 1000, "https://www.bls.gov/developers/")) {
    cfg_.key = "bls";   // optional: v2 (more requests a day, 20 years) with it, v1 without
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "bls_series", {{"symbol", "CUUR0000SA0"}}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no rows" : "CPI-U " + t.rows.back()[0] + " " + t.rows.back()[2];
    return Status::good();
  }
  // bls_series: args symbol (the series id: CUUR0000SA0 CPI-U, CES0000000001 payrolls, LNS14000000 unemployment),
  // from, to (years; default the last 3); oldest first
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "bls_series") return Status::no("no " + cap);
    const std::string id = upper(arg(args, "symbol"));
    if(!safe_symbol(id)) return Status::bad("bls_series needs a series id (CUUR0000SA0, ...)");
    const int year = std::atoi(ymd(now_s(), true).substr(0, 4).c_str());
    std::string to = arg(args, "to", std::to_string(year)).substr(0, 4), from = arg(args, "from", std::to_string(year - 2)).substr(0, 4);
    if(!all_digits(from) || !all_digits(to)) return Status::bad("from, to: years (YYYY)");
    Key k;
    optional_key(k);
    std::string url = cfg_.base_url + (k.secret.empty() ? "/v1" : "/v2") + "/timeseries/data/" + id + "?startyear=" + from +
                      "&endyear=" + to + (k.secret.empty() ? "" : "&registrationkey=" + k.secret);
    HttpResponse r = fetch_wiped(http, cfg_, url);
    if(!r.ok()) return http_error(r);
    return parse(r.body, out);
  }
  // date (YYYY-MM for months, YYYY-Qn, YYYY-Sn, YYYY for years), series, value, period_name, footnote
  static Status parse(const std::string &body, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("BLS: not a JSON object");
    if(j.value("status", std::string()) != "REQUEST_SUCCEEDED") {
      std::string m = j.contains("message") && j["message"].is_array() && !j["message"].empty() && j["message"][0].is_string()
                          ? j["message"][0].get<std::string>() : j.value("status", std::string("no status"));
      return Status::bad("BLS: " + m);
    }
    out.columns = {"date", "series", "value", "period_name", "footnote"};
    if(!j.contains("Results") || !j["Results"].contains("series")) return Status::bad("BLS: no series");
    for(const auto &s : j["Results"]["series"]) {
      const std::string id = s.value("seriesID", std::string());
      if(!s.contains("data") || !s["data"].is_array()) continue;
      std::vector<std::vector<std::string>> rows;
      for(const auto &d : s["data"]) {
        std::string y = d.value("year", std::string()), p = d.value("period", std::string()), date = y;
        if(p.size() == 3 && p[0] == 'M' && p != "M13") date = y + "-" + p.substr(1);
        else if(p.size() == 3 && (p[0] == 'Q' || p[0] == 'S')) date = y + "-" + p.substr(0, 1) + p.substr(2);
        else if(p == "M13") date = y + "-avg";
        std::string note;
        if(d.contains("footnotes") && d["footnotes"].is_array())
          for(const auto &f : d["footnotes"])
            if(f.is_object() && f.contains("text") && f["text"].is_string()) note += (note.empty() ? "" : "; ") + f["text"].get<std::string>();
        rows.push_back({date, id, d.value("value", std::string()), d.value("periodName", std::string()), note});
      }
      std::reverse(rows.begin(), rows.end());   // BLS sends the newest first
      out.rows.insert(out.rows.end(), rows.begin(), rows.end());
    }
    return Status::good();
  }
};

// ---- the Federal Reserve's FOMC calendar ----------------------------------------------------------------------------
// osa_prod cpp/osa_news_calendar/cal_sources.h parse_fomc: each year's panel ("2026 FOMC Meetings"), each meeting's
// month and days ("27-28*": * = a Summary of Economic Projections), the minutes' release date
class FedFomc : public Provider {
public:
  FedFomc()
      : Provider(cfg("fed_fomc", "The Federal Reserve's FOMC meeting calendar (rate decisions, minutes)", "free",
                     {"fomc_calendar"}, {"macro"}, "https://www.federalreserve.gov/monetarypolicy/fomccalendars.htm", 2000,
                     "https://www.federalreserve.gov/monetarypolicy/fomccalendars.htm")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "fomc_calendar", {}, t);
    if(!s.ok) return s;
    const std::string today = ymd(now_s(), true);
    std::string next;
    for(const auto &r : t.rows)
      if(r[0] >= today && r[2].rfind("FOMC rate decision", 0) == 0) {
        next = r[0];
        break;
      }
    what = std::to_string(t.rows.size()) + " entries; the next decision " + (next.empty() ? "not listed" : next);
    return Status::good();
  }
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &, Table &out) override {
    if(cap != "fomc_calendar") return Status::no("no " + cap);
    HttpResponse r = fetch(http, cfg_.base_url);
    if(!r.ok()) return http_error(r);
    return parse(r.body, out);
  }
  static Status parse(const std::string &page, Table &out) {
    out.columns = calendar_columns();
    static const std::string MARK = " FOMC Meetings</a></h4>", MON = "fomc-meeting__month", DATE = "fomc-meeting__date";
    std::vector<std::pair<std::size_t, int>> heads;   // (body start, year)
    for(std::size_t p = page.find(MARK); p != std::string::npos; p = page.find(MARK, p + 1))
      if(p >= 4 && all_digits(page.substr(p - 4, 4))) heads.push_back({p + MARK.size(), std::atoi(page.substr(p - 4, 4).c_str())});
    if(heads.empty()) return Status::bad("the FOMC page has no year panels (its layout changed)");
    for(std::size_t hi = 0; hi < heads.size(); hi++) {
      const std::size_t end = hi + 1 < heads.size() ? heads[hi + 1].first : page.size();
      const std::string body = page.substr(heads[hi].first, end - heads[hi].first);
      const int year = heads[hi].second;
      for(std::size_t p = body.find(MON); p != std::string::npos;) {
        const std::size_t next = body.find(MON, p + MON.size());
        const std::string meeting = body.substr(p, (next == std::string::npos ? body.size() : next) - p);
        p = next;
        const std::size_t mg = meeting.find('>'), dpos = meeting.find(DATE);
        if(mg == std::string::npos || dpos == std::string::npos) continue;
        const std::string month = html_text(meeting.substr(mg + 1, meeting.find("</div>", mg) - mg - 1));
        const std::size_t dg = meeting.find('>', dpos);
        if(dg == std::string::npos) continue;
        const std::size_t dend = meeting.find("</div>", dg);
        const std::string dates = html_text(meeting.substr(dg + 1, dend == std::string::npos ? std::string::npos : dend - dg - 1));
        const std::string rest = html_text(dend == std::string::npos ? "" : meeting.substr(dend));
        const bool sep = dates.find('*') != std::string::npos;
        // "27-28*", "30-1" (across months: "Apr/May"), "16"
        std::size_t i = 0;
        while(i < dates.size() && std::isdigit(static_cast<unsigned char>(dates[i]))) i++;
        if(i == 0 || i > 2) continue;
        int last = std::atoi(dates.substr(0, i).c_str());
        if(i < dates.size() && dates[i] == '-') {
          std::size_t j = i + 1;
          while(j < dates.size() && std::isdigit(static_cast<unsigned char>(dates[j]))) j++;
          if(j > i + 1) last = std::atoi(dates.substr(i + 1, j - i - 1).c_str());
        }
        const std::string last_month = month.substr(month.rfind('/') == std::string::npos ? 0 : month.rfind('/') + 1);
        const int mo = month_of(last_month);
        if(!mo || last < 1 || last > 31) continue;
        const bool notation = lower(rest).find("notation") != std::string::npos || lower(month).find("unscheduled") != std::string::npos;
        out.rows.push_back({day_text(year, mo, last), "14:00",
                            std::string(notation ? "FOMC notation vote" : "FOMC rate decision") + (sep ? " (with projections)" : ""),
                            "Federal Reserve", notation ? "medium" : "high", month + " " + dates, "fed_fomc"});
        // "Released January 7, 2027": the minutes
        const std::size_t rel = rest.find("Released ");
        if(rel != std::string::npos) {
          std::istringstream is(rest.substr(rel + 9));
          std::string mname, dtxt, ytxt;
          is >> mname >> dtxt >> ytxt;
          int rm = month_of(mname), rd = std::atoi(dtxt.c_str()), ry = std::atoi(ytxt.substr(0, 4).c_str());
          if(rm && rd >= 1 && rd <= 31 && ry > 2000)
            out.rows.push_back({day_text(ry, rm, rd), "14:00", "FOMC minutes", "Federal Reserve", "medium", month + " " + dates,
                                "fed_fomc"});
        }
      }
    }
    std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto &a, const auto &b) { return a[0] < b[0]; });
    return Status::good();
  }
};

// ---- BEA: the release schedule (free) and NIPA tables (the UserID key) -------------------------------------------------
class Bea : public Keyed {
public:
  Bea()
      : Keyed(cfg("bea", "BEA release schedule (GDP, personal income and outlays, trade) and NIPA tables", "free",
                  {"bea_calendar", "bea_table"}, {"macro"}, "https://apps.bea.gov/api/data", 1000,
                  "https://apps.bea.gov/api/")) {
    cfg_.key = "bea";   // bea_table only: the UserID from apps.bea.gov/API/signup
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "bea_calendar", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " scheduled releases" + (t.rows.empty() ? "" : ", the first " + t.rows[0][0] + " " + t.rows[0][2]);
    return Status::good();
  }
  // bea_calendar: none; bea_table: args symbol (the NIPA table: T10101 real GDP, T20600 personal income), frequency
  // (Q, A, M; default Q), year (LAST5 by default, or 2025,2026)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap == "bea_calendar") {
      HttpResponse r = fetch(http, "https://www.bea.gov/news/schedule");
      if(!r.ok()) return http_error(r);
      return parse_schedule(r.body, std::atoi(ymd(now_s(), true).substr(0, 4).c_str()), out);
    }
    if(cap != "bea_table") return Status::no("no " + cap);
    const std::string t = upper(arg(args, "symbol")), f = upper(arg(args, "frequency", "Q")), y = upper(arg(args, "year", "LAST5"));
    if(!safe_symbol(t)) return Status::bad("bea_table needs a NIPA table name (T10101, ...)");
    if(f != "Q" && f != "A" && f != "M") return Status::bad("frequency: Q, A or M");
    if(!std::all_of(y.begin(), y.end(), [](unsigned char c) { return std::isalnum(c) || c == ','; })) return Status::bad("year: LAST5, X or 2025,2026");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_wiped(http, cfg_, cfg_.base_url + "?UserID=" + k.secret + "&method=GetData&DatasetName=NIPA&TableName=" +
                                                 t + "&Frequency=" + f + "&Year=" + y + "&ResultFormat=JSON");
    if(!r.ok()) return http_error(r);
    return parse_table(r.body, out);
  }
  // period, line, description, series, value, unit
  static Status parse_table(const std::string &body, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.contains("BEAAPI")) return Status::bad("BEA: no BEAAPI in the answer");
    const json &a = j["BEAAPI"];
    const json *err = a.contains("Error") ? &a["Error"] : a.contains("Results") && a["Results"].contains("Error") ? &a["Results"]["Error"] : nullptr;
    if(err) {
      const json &e = err->is_array() && !err->empty() ? (*err)[0] : *err;
      return Status::bad("BEA: " + (e.is_object() ? e.value("APIErrorDescription", std::string("error")) : std::string("error")));
    }
    if(!a.contains("Results") || !a["Results"].contains("Data") || !a["Results"]["Data"].is_array()) return Status::bad("BEA: no data");
    out.columns = {"period", "line", "description", "series", "value", "unit"};
    for(const auto &d : a["Results"]["Data"]) {
      std::string v = d.value("DataValue", std::string());
      v.erase(std::remove(v.begin(), v.end(), ','), v.end());
      std::string unit = d.value("CL_UNIT", std::string()), mult = d.value("UNIT_MULT", std::string());
      if(!mult.empty() && mult != "0") unit += " x10^" + mult;
      out.rows.push_back({d.value("TimePeriod", std::string()), d.value("LineNumber", std::string()),
                          d.value("LineDescription", std::string()), d.value("SeriesCode", std::string()), v, unit});
    }
    return Status::good();
  }
  // osa_prod cal_sources.h parse_bea: <tr class="scheduled-releases-type-..."> rows (not article / visual), the date
  // "December 10", the time ("8:30 AM"), the title; the year from "Year 2026", rolling over when the month goes back
  static Status parse_schedule(const std::string &page, int year, Table &out) {
    out.columns = calendar_columns();
    for(std::size_t p = page.find("Year "); p != std::string::npos; p = page.find("Year ", p + 1))
      if(p + 9 <= page.size() && all_digits(page.substr(p + 5, 4))) {
        year = std::atoi(page.substr(p + 5, 4).c_str());
        break;
      }
    static const std::string TR = "<tr class=\"scheduled-releases-type-";
    int prev = 0;
    for(std::size_t p = page.find(TR); p != std::string::npos; p = page.find(TR, p + 1)) {
      std::size_t k = p + TR.size(), ks = k;
      while(k < page.size() && page[k] >= 'a' && page[k] <= 'z') k++;
      const std::string kind = page.substr(ks, k - ks);
      std::size_t e = page.find("</tr>", k);
      if(e == std::string::npos) break;
      if(kind == "article" || kind == "visual") continue;
      const std::string row = page.substr(k, e - k);
      auto after = [&](const std::string &marker, const char *until) {
        std::size_t a = row.find(marker);
        if(a == std::string::npos) return std::string();
        a = row.find('>', a);
        if(a == std::string::npos) return std::string();
        std::size_t b = row.find(until, a + 1);
        return b == std::string::npos ? std::string() : row.substr(a + 1, b - a - 1);
      };
      const std::string date = html_text(after("release-date\"", "<")), time = html_text(after("text-muted\"", "<")),
                        title = html_text(after("class=\"release-title", "</td>"));
      std::istringstream is(date);
      std::string mname;
      int d = 0;
      is >> mname >> d;
      const int m = month_of(mname);
      if(!m || d < 1 || d > 31 || title.empty()) continue;
      if(m < prev) year++;
      prev = m;
      out.rows.push_back({day_text(year, m, d), time12(time), title, "BEA", importance(title), "", "bea"});
    }
    if(out.rows.empty()) return Status::bad("the BEA schedule has no releases (its layout changed)");
    return Status::good();
  }
};

// ---- Census: the economic indicator calendar (free) and time series (the key) -----------------------------------------
class Census : public Keyed {
public:
  Census()
      : Keyed(cfg("census", "Census Bureau economic indicator calendar and time series (retail sales, housing, ...)", "free",
                  {"census_calendar", "census_series"}, {"macro"}, "https://api.census.gov/data/timeseries", 1000,
                  "https://www.census.gov/data/developers/data-sets/economic-indicators.html")) {
    cfg_.key = "census";   // census_series only (the API now asks for a key on every request)
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "census_calendar", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " scheduled releases";
    return Status::good();
  }
  // census_calendar: none; census_series: args symbol (the time series: eits/marts retail, eits/resconst housing
  // starts, eits/m3 factory orders, ...), category (category_code: 44X72), data_type (data_type_code: SM), adjusted
  // (yes / no), from (YYYY or YYYY-MM; default last year)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap == "census_calendar") {
      HttpResponse r = fetch(http, "https://www.census.gov/economic-indicators/calendar-listview.html");
      if(!r.ok()) return http_error(r);
      return parse_calendar(r.body, out);
    }
    if(cap != "census_series") return Status::no("no " + cap);
    const std::string ds = lower(arg(args, "symbol"));
    if(ds.empty() || ds.find("..") != std::string::npos ||
       !std::all_of(ds.begin(), ds.end(), [](unsigned char c) { return std::isalnum(c) || c == '/' || c == '_'; }))
      return Status::bad("census_series needs a time series name (eits/marts, ...)");
    const std::string from = arg(args, "from", std::to_string(std::atoi(ymd(now_s(), true).substr(0, 4).c_str()) - 1));
    std::string url = cfg_.base_url + "/" + ds + "?get=cell_value,data_type_code,time_slot_id,category_code,seasonally_adj&time=from+" +
                      url_encode(from);
    if(!arg(args, "category").empty()) url += "&category_code=" + url_encode(arg(args, "category"));
    if(!arg(args, "data_type").empty()) url += "&data_type_code=" + url_encode(arg(args, "data_type"));
    if(!arg(args, "adjusted").empty()) url += "&seasonally_adj=" + url_encode(arg(args, "adjusted"));
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_wiped(http, cfg_, url + "&key=" + k.secret);
    if(r.status == 204) {
      out.columns = {"cell_value", "data_type_code", "time_slot_id", "category_code", "seasonally_adj", "time"};
      return Status::good();   // nothing matches
    }
    if(!r.ok()) return http_error(r);
    if(r.body.find("<html") != std::string::npos || r.body.find("<!DOCTYPE") != std::string::npos)
      return Status::bad("Census answered a web page (a missing or wrong key)");
    Status s = table_2d(r.body, out);
    if(!s.ok) return s;
    auto ti = std::find(out.columns.begin(), out.columns.end(), "time");
    if(ti != out.columns.end()) {
      const std::size_t c = static_cast<std::size_t>(ti - out.columns.begin());
      std::stable_sort(out.rows.begin(), out.rows.end(), [c](const auto &a, const auto &b) { return a[c] < b[c]; });
    }
    return Status::good();
  }
  // osa_prod cal_sources.h parse_census: <tr height="20"> rows: the name, <td sorttable_customkey="YYYYMMDDHHMM">, the
  // time ("8:30 AM"), the period
  static Status parse_calendar(const std::string &page, Table &out) {
    out.columns = calendar_columns();
    static const std::string TR = "<tr height=\"20\">", KEY = "sorttable_customkey=\"";
    for(std::size_t p = page.find(TR); p != std::string::npos; p = page.find(TR, p + 1)) {
      std::size_t e = page.find("</tr>", p);
      if(e == std::string::npos) break;
      const std::string row = page.substr(p + TR.size(), e - p - TR.size());
      std::vector<std::string> cells;
      for(std::size_t a = row.find("<td"); a != std::string::npos; a = row.find("<td", a + 1)) {
        std::size_t b = row.find("</td>", a);
        if(b == std::string::npos) break;
        cells.push_back(row.substr(a, b - a));
        a = b;
      }
      if(cells.size() < 4) continue;
      const std::size_t k = cells[1].find(KEY);
      if(k == std::string::npos) continue;
      const std::string key = cells[1].substr(k + KEY.size(), 12);
      if(!all_digits(key)) continue;
      auto text = [](const std::string &cell) {
        std::size_t g = cell.find('>');
        return html_text(g == std::string::npos ? cell : cell.substr(g + 1));
      };
      const std::string name = text(cells[0]);
      out.rows.push_back({key.substr(0, 4) + "-" + key.substr(4, 2) + "-" + key.substr(6, 2), time12(text(cells[2])), name,
                          "Census", importance(name), text(cells[3]), "census"});
    }
    if(out.rows.empty()) return Status::bad("the Census calendar has no releases (its layout changed)");
    std::stable_sort(out.rows.begin(), out.rows.end(), [](const auto &a, const auto &b) { return a[0] < b[0]; });
    return Status::good();
  }
};

// ---- company and exchange RSS / Atom feeds ------------------------------------------------------------------------
const std::map<std::string, std::pair<std::string, std::string>> &rss_feeds() {
  static const std::map<std::string, std::pair<std::string, std::string>> f = {
      {"nasdaq_halts", {"https://www.nasdaqtrader.com/rss.aspx?feed=tradehalts", "Nasdaq Trader trade halts"}},
      {"sec_press", {"https://www.sec.gov/news/pressreleases.rss", "SEC press releases"}},
      {"fed_press", {"https://www.federalreserve.gov/feeds/press_all.xml", "Federal Reserve press releases"}},
      {"prnewswire", {"https://www.prnewswire.com/rss/news-releases-list.rss", "PR Newswire news releases"}},
  };
  return f;
}

class Rss : public Provider {
public:
  Rss()
      : Provider(cfg("rss", "Company and exchange RSS / Atom feeds (trade halts, press releases, investor relations)", "free",
                     {"rss", "halts"}, {"stock", "crypto", "macro"}, "", 2000, "https://www.rssboard.org/rss-specification")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "halts", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " Nasdaq trade halts today";
    return Status::good();
  }
  // rss: args feed (nasdaq_halts, sec_press, fed_press, prnewswire) or url (any http(s) RSS or Atom feed: a company's
  // investor relations feed), symbol (the label its rows carry); the news columns. halts: Nasdaq's trade halts.
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap == "halts") {
      HttpResponse r = fetch(http, rss_feeds().at("nasdaq_halts").first);
      if(!r.ok()) return http_error(r);
      return parse_halts(r.body, out);
    }
    if(cap != "rss") return Status::no("no " + cap);
    std::string url = arg(args, "url"), source;
    const std::string feed = arg(args, "feed");
    if(!feed.empty()) {
      auto it = rss_feeds().find(feed);
      if(it == rss_feeds().end()) {
        std::string names;
        for(const auto &kv : rss_feeds()) names += (names.empty() ? "" : ", ") + kv.first;
        return Status::bad("no feed " + feed + " (" + names + ", or --url)");
      }
      url = it->second.first;
      source = it->second.second;
    }
    if(url.rfind("https://", 0) != 0 && url.rfind("http://", 0) != 0) return Status::bad("rss needs --feed NAME or --url https://...");
    if(source.empty()) source = url.substr(url.find("//") + 2, url.find('/', url.find("//") + 2) - url.find("//") - 2);
    HttpResponse r = fetch(http, url);
    if(!r.ok()) return http_error(r);
    return parse_feed(r.body, arg(args, "symbol"), source, out);
  }
  // RSS through parse_rss; Atom (<feed><entry>): title, <link href>, updated / published
  static Status parse_feed(const std::string &body, const std::string &symbol, const std::string &source, Table &out) {
    if(body.find("<feed") == std::string::npos || body.find("<entry") == std::string::npos) return parse_rss(body, symbol, source, out);
    out.columns = {"time", "symbol", "title", "link", "source"};
    for(std::size_t p = body.find("<entry"); p != std::string::npos; p = body.find("<entry", p + 1)) {
      std::size_t e = body.find("</entry>", p);
      if(e == std::string::npos) break;
      const std::string item = body.substr(p, e - p);
      std::string link;
      std::size_t l = item.find("<link");
      if(l != std::string::npos) {
        std::size_t h = item.find("href=\"", l);
        if(h != std::string::npos) link = xml_text(item.substr(h + 6, item.find('"', h + 6) - h - 6));
      }
      std::string when = tag(item, "published");
      if(when.empty()) when = tag(item, "updated");
      std::int64_t t = 0;
      if(when.size() >= 19) {
        std::string w = when.substr(0, 19) + "Z";
        if(parse_iso(w, t) && when.size() >= 25 && (when[19] == '+' || when[19] == '-')) {   // +hh:mm
          std::int64_t off = std::atoi(when.substr(20, 2).c_str()) * 3600 + std::atoi(when.substr(23, 2).c_str()) * 60;
          t -= when[19] == '+' ? off : -off;
        }
      }
      const std::string title = tag(item, "title");
      if(title.empty() || !t) continue;
      out.rows.push_back({std::to_string(t), symbol, title, link, source});
      p = e;
    }
    return Status::good();
  }
  // halt_date, halt_time (ET), symbol, name, market, reason, resume_date, resume_quote_time, resume_trade_time
  static Status parse_halts(const std::string &body, Table &out) {
    if(body.find("<rss") == std::string::npos) return Status::bad("not an RSS feed");
    out.columns = {"halt_date", "halt_time", "symbol", "name", "market", "reason", "resume_date", "resume_quote_time",
                   "resume_trade_time"};
    auto us_date = [](const std::string &d) {   // MM/DD/YYYY -> YYYY-MM-DD
      return d.size() == 10 && d[2] == '/' ? d.substr(6, 4) + "-" + d.substr(0, 2) + "-" + d.substr(3, 2) : d;
    };
    for(std::size_t p = body.find("<item"); p != std::string::npos; p = body.find("<item", p + 1)) {
      std::size_t e = body.find("</item>", p);
      if(e == std::string::npos) break;
      const std::string item = body.substr(p, e - p);
      const std::string sym = tag(item, "ndaq:IssueSymbol");
      if(sym.empty()) continue;
      out.rows.push_back({us_date(tag(item, "ndaq:HaltDate")), tag(item, "ndaq:HaltTime"), sym, tag(item, "ndaq:IssueName"),
                          tag(item, "ndaq:Market"), tag(item, "ndaq:ReasonCode"), us_date(tag(item, "ndaq:ResumptionDate")),
                          tag(item, "ndaq:ResumptionQuoteTime"), tag(item, "ndaq:ResumptionTradeTime")});
      p = e;
    }
    return Status::good();
  }
};

// ---- the keyed free plans ------------------------------------------------------------------------------------------
// news rows: time, symbol, title, link, source
void news_columns(Table &out) { out.columns = {"time", "symbol", "title", "link", "source"}; }

class Tiingo : public Keyed {
public:
  Tiingo()
      : Keyed(cfg("tiingo", "Tiingo end-of-day and IEX intraday stock bars, news", "keyed",
                  {"bars_daily", "bars_intraday", "news"}, {"stock"}, "https://api.tiingo.com", 1500,
                  "https://www.tiingo.com/documentation/general/overview")) {
    cfg_.key = "tiingo";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    static const std::map<std::string, std::string> freq = {{"1m", "1min"}, {"5m", "5min"}, {"15m", "15min"}, {"1h", "1hour"}};
    const bool daily = req.interval == "1d";
    if(!daily && !freq.count(req.interval)) return Status::no("Tiingo bars are 1m 5m 15m 1h (IEX) and 1d");
    if(!safe_symbol(req.symbol)) return Status::bad("Tiingo: a symbol like AAPL");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    std::string url = cfg_.base_url + (daily ? "/tiingo/daily/" : "/iex/") + lower(req.symbol) + "/prices?startDate=" +
                      ymd(req.from, true) + "&endDate=" + ymd(req.to - 1, true) +
                      (daily ? "" : "&resampleFreq=" + freq.at(req.interval) + "&columns=open,high,low,close,volume");
    HttpResponse r = fetch_keyed(http, url, {{"Authorization", "Token " + k.secret}});
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded()) return Status::bad("Tiingo: not JSON");
    if(j.is_object()) return Status::bad("Tiingo: " + j.value("detail", std::string("no prices")));
    bars_from(j, "date", "open", "high", "low", "close", "volume", req, daily, out);
    return Status::good();
  }
  // news: args symbol, limit (default 50)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "news") return Status::no("no " + cap);
    const std::string sym = arg(args, "symbol");
    if(!safe_symbol(sym)) return Status::bad("news needs a symbol");
    if(is_crypto_pair(sym)) return Status::no("tiingo news: stocks only");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_keyed(http, cfg_.base_url + "/tiingo/news?tickers=" + lower(sym) + "&limit=" +
                                           std::to_string(std::max(1, std::min(1000, std::atoi(arg(args, "limit", "50").c_str())))),
                                 {{"Authorization", "Token " + k.secret}});
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.is_array()) return Status::bad("Tiingo news: not a JSON list");
    news_columns(out);
    for(const auto &n : j) {
      std::int64_t t;
      if(!n.is_object() || !parse_stamp(n.value("publishedDate", std::string()), t)) continue;
      out.rows.push_back({std::to_string(t), sym, n.value("title", std::string()), n.value("url", std::string()),
                          "Tiingo: " + n.value("source", std::string())});
    }
    return Status::good();
  }
};

class AlphaVantage : public Keyed {
public:
  AlphaVantage()
      : Keyed(cfg("alphavantage", "Alpha Vantage daily bars (the latest 100), earnings calendar, news", "keyed",
                  {"bars_daily", "earnings", "news"}, {"stock"}, "https://www.alphavantage.co/query", 12000,
                  "https://www.alphavantage.co/documentation/")) {
    cfg_.key = "alphavantage";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    if(req.interval != "1d") return Status::no("alphavantage: daily bars only (intraday is on the paid plans)");
    if(!safe_symbol(req.symbol)) return Status::bad("Alpha Vantage: a symbol like AAPL");
    if(req.from < now_s() - 140 * 86400) return Status::no("alphavantage: the free plan has the latest 100 days only");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_wiped(http, cfg_, cfg_.base_url + "?function=TIME_SERIES_DAILY&outputsize=compact&symbol=" +
                                                 upper(req.symbol) + "&apikey=" + k.secret);
    if(!r.ok()) return http_error(r);
    return parse_daily(r.body, req, out);
  }
  static Status note(const json &j) {
    for(const char *k : {"Note", "Information", "Error Message"})
      if(j.contains(k) && j[k].is_string()) return Status::bad("Alpha Vantage: " + j[k].get<std::string>());
    return Status::good();
  }
  static Status parse_daily(const std::string &body, const BarRequest &req, std::vector<Bar> &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("Alpha Vantage: not a JSON object");
    Status n = note(j);
    if(!n.ok) return n;
    if(!j.contains("Time Series (Daily)") || !j["Time Series (Daily)"].is_object()) return Status::bad("Alpha Vantage: no daily series");
    for(auto it = j["Time Series (Daily)"].begin(); it != j["Time Series (Daily)"].end(); ++it) {
      Bar b;
      if(!parse_date(it.key(), b.t)) continue;
      const json &v = it.value();
      b.o = jd(v.value("1. open", json()));
      b.h = jd(v.value("2. high", json()));
      b.l = jd(v.value("3. low", json()));
      b.c = jd(v.value("4. close", json()));
      b.v = jd(v.value("5. volume", json()));
      if(b.t >= req.from && b.t < req.to) out.push_back(b);
    }
    std::sort(out.begin(), out.end(), [](const Bar &a, const Bar &b) { return a.t < b.t; });
    return Status::good();
  }
  // earnings: args from, to, symbol (the next 3 months, as CSV); news: args symbol, limit
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "earnings" && cap != "news") return Status::no("no " + cap);
    const std::string sym = upper(arg(args, "symbol"));
    if(cap == "news" && (!safe_symbol(sym) || is_crypto_pair(sym))) return Status::bad("news needs a stock symbol");
    if(!sym.empty() && !safe_symbol(sym)) return Status::bad("symbol: a ticker");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    std::string url = cfg_.base_url + (cap == "earnings" ? "?function=EARNINGS_CALENDAR&horizon=3month" + (sym.empty() ? "" : "&symbol=" + sym)
                                                         : "?function=NEWS_SENTIMENT&sort=LATEST&tickers=" + sym + "&limit=" +
                                                               std::to_string(std::max(1, std::min(1000, std::atoi(arg(args, "limit", "50").c_str())))));
    HttpResponse r = fetch_wiped(http, cfg_, url + "&apikey=" + k.secret);
    if(!r.ok()) return http_error(r);
    if(cap == "news") return parse_news(r.body, sym, out);
    std::int64_t from = (now_s() / 86400) * 86400, to = from + 7 * 86400;
    if(!arg(args, "from").empty() && !parse_date(arg(args, "from"), from)) return Status::bad("from: YYYY-MM-DD");
    if(!arg(args, "to").empty() && !parse_date(arg(args, "to"), to)) return Status::bad("to: YYYY-MM-DD");
    return parse_earnings(r.body, ymd(from, true), ymd(to, true), out);
  }
  // symbol,name,reportDate,fiscalDateEnding,estimate,currency(,timeOfTheDay) -> the earnings columns
  static Status parse_earnings(const std::string &body, const std::string &from, const std::string &to, Table &out) {
    if(!body.empty() && body[0] == '{') {
      json j = json::parse(body, nullptr, false);
      Status n = j.is_object() ? note(j) : Status::bad("Alpha Vantage: not CSV");
      return n.ok ? Status::bad("Alpha Vantage: not CSV") : n;
    }
    auto ls = lines(body);
    if(ls.empty() || ls[0].rfind("symbol,", 0) != 0) return Status::bad("Alpha Vantage: no earnings CSV");
    const auto head = csv_fields(ls[0]);
    auto col = [&](const char *n) {
      auto it = std::find(head.begin(), head.end(), n);
      return it == head.end() ? head.size() : static_cast<std::size_t>(it - head.begin());
    };
    const std::size_t cs = col("symbol"), cd = col("reportDate"), ce = col("estimate"), ct = col("timeOfTheDay");
    out.columns = {"date", "symbol", "hour", "eps_estimate", "eps_actual", "revenue_estimate", "revenue_actual"};
    for(std::size_t i = 1; i < ls.size(); i++) {
      auto f = csv_fields(ls[i]);
      f.resize(head.size() + 1);
      if(f[cd] < from || f[cd] > to) continue;
      std::string hour = lower(f[ct]);
      hour = hour == "pre-market" ? "bmo" : hour == "post-market" ? "amc" : hour;
      out.rows.push_back({f[cd], f[cs], hour, f[ce], "", "", ""});
    }
    std::sort(out.rows.begin(), out.rows.end());
    return Status::good();
  }
  static Status parse_news(const std::string &body, const std::string &sym, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("Alpha Vantage: not a JSON object");
    Status n = note(j);
    if(!n.ok) return n;
    news_columns(out);
    if(!j.contains("feed") || !j["feed"].is_array()) return Status::good();
    for(const auto &a : j["feed"]) {
      const std::string tp = a.value("time_published", std::string());   // 20261208T143000 (UTC)
      std::int64_t t;
      if(tp.size() < 15 || !parse_iso(tp.substr(0, 4) + "-" + tp.substr(4, 2) + "-" + tp.substr(6, 2) + "T" + tp.substr(9, 2) + ":" +
                                          tp.substr(11, 2) + ":" + tp.substr(13, 2) + "Z", t))
        continue;
      out.rows.push_back({std::to_string(t), sym, a.value("title", std::string()), a.value("url", std::string()),
                          "Alpha Vantage: " + a.value("source", std::string())});
    }
    return Status::good();
  }
};

class TwelveData : public Keyed {
public:
  TwelveData()
      : Keyed(cfg("twelvedata", "Twelve Data stock and crypto bars", "keyed", {"bars_daily", "bars_intraday"},
                  {"stock", "crypto"}, "https://api.twelvedata.com", 7500, "https://twelvedata.com/docs")) {
    cfg_.key = "twelvedata";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    static const std::map<std::string, std::string> iv = {{"1m", "1min"}, {"5m", "5min"}, {"15m", "15min"}, {"1h", "1h"}, {"1d", "1day"}};
    auto it = iv.find(req.interval);
    if(it == iv.end()) return Status::no("Twelve Data bars are 1m 5m 15m 1h 1d");
    if(!safe_symbol(req.symbol)) return Status::bad("Twelve Data: a symbol like AAPL or BTC-USD");
    std::string sym = upper(req.symbol);
    if(is_crypto_pair(sym)) sym[sym.find('-')] = '/';   // BTC-USD -> BTC/USD
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_keyed(http, cfg_.base_url + "/time_series?symbol=" + url_encode(sym) + "&interval=" + it->second +
                                           "&start_date=" + url_encode(iso_utc(req.from).substr(0, 19)) + "&end_date=" +
                                           url_encode(iso_utc(req.to).substr(0, 19)) + "&timezone=UTC&order=asc&outputsize=5000",
                                 {{"Authorization", "apikey " + k.secret}});
    if(!r.ok()) return http_error(r);
    return parse(r.body, req, out);
  }
  static Status parse(const std::string &body, const BarRequest &req, std::vector<Bar> &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("Twelve Data: not a JSON object");
    if(j.value("status", std::string()) == "error") return Status::bad("Twelve Data: " + j.value("message", std::string("error")));
    bars_from(j.value("values", json::array()), "datetime", "open", "high", "low", "close", "volume", req, req.interval == "1d", out);
    return Status::good();
  }
};

class Massive : public Keyed {
public:
  Massive()
      : Keyed(cfg("massive", "Massive (formerly Polygon.io) stock and crypto aggregates, news", "keyed",
                  {"bars_daily", "bars_intraday", "news"}, {"stock", "crypto"}, "https://api.massive.com", 12500,
                  "https://massive.com/docs/rest/stocks/aggregates/custom-bars")) {
    cfg_.key = "massive";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    static const std::map<std::string, std::string> span = {{"1m", "1/minute"}, {"5m", "5/minute"}, {"15m", "15/minute"},
                                                            {"1h", "1/hour"}, {"1d", "1/day"}};
    auto it = span.find(req.interval);
    if(it == span.end()) return Status::no("Massive bars are 1m 5m 15m 1h 1d");
    if(!safe_symbol(req.symbol)) return Status::bad("Massive: a symbol like AAPL or BTC-USD");
    std::string sym = upper(req.symbol);
    if(is_crypto_pair(sym)) {   // BTC-USD -> X:BTCUSD
      sym.erase(sym.find('-'), 1);
      sym = "X:" + sym;
    }
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    std::string url = cfg_.base_url + "/v2/aggs/ticker/" + url_encode(sym) + "/range/" + it->second + "/" +
                      std::to_string(req.from * 1000) + "/" + std::to_string((req.to - 1) * 1000) + "?adjusted=false&sort=asc&limit=50000";
    for(int page = 0; page < 50 && !url.empty(); page++) {
      HttpResponse r = fetch_keyed(http, url, {{"Authorization", "Bearer " + k.secret}});
      if(!r.ok()) return http_error(r);
      std::string next;
      Status s = parse(r.body, req, out, next);
      if(!s.ok) return s;
      // next_url carries a cursor only (the key stays in the header); it must stay on the same host
      url = next.rfind(cfg_.base_url + "/", 0) == 0 ? next : "";
    }
    return Status::good();
  }
  static Status parse(const std::string &body, const BarRequest &req, std::vector<Bar> &out, std::string &next) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("Massive: not a JSON object");
    const std::string st = j.value("status", std::string());
    if(st == "ERROR" || st == "NOT_AUTHORIZED") return Status::bad("Massive: " + j.value("error", j.value("message", st)));
    std::vector<Bar> got;
    bars_from(j.value("results", json::array()), "t", "o", "h", "l", "c", "v", req, req.interval == "1d", got);
    out.insert(out.end(), got.begin(), got.end());
    next = j.contains("next_url") && j["next_url"].is_string() ? j["next_url"].get<std::string>() : "";
    return Status::good();
  }
  // news: args symbol, limit
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "news") return Status::no("no " + cap);
    const std::string sym = upper(arg(args, "symbol"));
    if(!safe_symbol(sym) || is_crypto_pair(sym)) return Status::bad("news needs a stock symbol");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_keyed(http, cfg_.base_url + "/v2/reference/news?ticker=" + sym + "&order=desc&limit=" +
                                           std::to_string(std::max(1, std::min(1000, std::atoi(arg(args, "limit", "50").c_str())))),
                                 {{"Authorization", "Bearer " + k.secret}});
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("Massive news: not a JSON object");
    news_columns(out);
    for(const auto &n : j.value("results", json::array())) {
      std::int64_t t;
      if(!n.is_object() || !parse_stamp(n.value("published_utc", std::string()), t)) continue;
      std::string pub = n.contains("publisher") && n["publisher"].is_object() ? n["publisher"].value("name", std::string()) : "";
      out.rows.push_back({std::to_string(t), sym, n.value("title", std::string()), n.value("article_url", std::string()), "Massive: " + pub});
    }
    return Status::good();
  }
};

class Fmp : public Keyed {
public:
  Fmp()
      : Keyed(cfg("fmp", "Financial Modeling Prep daily bars and earnings calendar", "keyed", {"bars_daily", "earnings"},
                  {"stock"}, "https://financialmodelingprep.com/stable", 1500, "https://site.financialmodelingprep.com/developer/docs")) {
    cfg_.key = "fmp";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    if(req.interval != "1d") return Status::no("fmp: daily bars only on the free plan");
    if(!safe_symbol(req.symbol) || is_crypto_pair(req.symbol)) return Status::bad("FMP: a stock symbol");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_wiped(http, cfg_, cfg_.base_url + "/historical-price-eod/full?symbol=" + upper(req.symbol) + "&from=" +
                                                 ymd(req.from, true) + "&to=" + ymd(req.to - 1, true) + "&apikey=" + k.secret);
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded()) return Status::bad("FMP: not JSON");
    if(j.is_object()) return Status::bad("FMP: " + j.value("Error Message", j.value("message", std::string("no prices"))));
    if(j.is_array() && !j.empty() && j[0].is_string()) return Status::bad("FMP: " + j[0].get<std::string>());
    bars_from(j, "date", "open", "high", "low", "close", "volume", req, true, out);
    return Status::good();
  }
  // earnings: args from, to (default today and 7 days on), symbol
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "earnings") return Status::no("no " + cap);
    std::int64_t from = (now_s() / 86400) * 86400, to = from + 7 * 86400;
    if(!arg(args, "from").empty() && !parse_date(arg(args, "from"), from)) return Status::bad("from: YYYY-MM-DD");
    if(!arg(args, "to").empty() && !parse_date(arg(args, "to"), to)) return Status::bad("to: YYYY-MM-DD");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_wiped(http, cfg_, cfg_.base_url + "/earnings-calendar?from=" + ymd(from, true) + "&to=" + ymd(to, true) +
                                                 "&apikey=" + k.secret);
    if(!r.ok()) return http_error(r);
    return parse_earnings(r.body, upper(arg(args, "symbol")), out);
  }
  static Status parse_earnings(const std::string &body, const std::string &sym, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded()) return Status::bad("FMP: not JSON");
    if(j.is_object()) return Status::bad("FMP: " + j.value("Error Message", j.value("message", std::string("no earnings"))));
    if(!j.is_array()) return Status::bad("FMP: not a JSON list");
    out.columns = {"date", "symbol", "hour", "eps_estimate", "eps_actual", "revenue_estimate", "revenue_actual"};
    for(const auto &e : j) {
      if(!e.is_object()) continue;
      const std::string s = e.value("symbol", std::string());
      if(!sym.empty() && s != sym) continue;
      out.rows.push_back({e.value("date", std::string()), s, "", jnum(e.value("epsEstimated", json())),
                          jnum(e.value("epsActual", json())), jnum(e.value("revenueEstimated", json())),
                          jnum(e.value("revenueActual", json()))});
    }
    std::sort(out.rows.begin(), out.rows.end());
    return Status::good();
  }
};

}  // namespace

void add_more_providers(std::vector<std::unique_ptr<Provider>> &v) {
  // free first (the order each capability falls back through), then the keyed free plans
  v.emplace_back(new Kraken);
  v.emplace_back(new CoinGecko);
  v.emplace_back(new FinraShortInterest);
  v.emplace_back(new Bls);
  v.emplace_back(new FedFomc);
  v.emplace_back(new Bea);
  v.emplace_back(new Census);
  v.emplace_back(new Rss);
  v.emplace_back(new Cboe);
  v.emplace_back(new Stooq);
  v.emplace_back(new Tiingo);
  v.emplace_back(new TwelveData);
  v.emplace_back(new Massive);
  v.emplace_back(new Fmp);
  v.emplace_back(new AlphaVantage);
}

void set_limits_and_terms(SourceConfig &c) {
  // name -> (the free plan's limits, the terms in short); each provider's own page (docs) has the full text
  static const std::map<std::string, std::pair<const char *, const char *>> notes = {
      {"coinbase", {"public endpoints: about 10 requests a second per IP (bursts to 15); 300 candles a request",
                    "Coinbase developer platform terms (coinbase.com/legal/developer-platform/terms-of-service): market data for your own use"}},
      {"coinbase_market", {"public market endpoints: about 10 requests a second per IP",
                           "Coinbase developer platform terms (coinbase.com/legal/developer-platform/terms-of-service): market data for your own use"}},
      {"alternative_me", {"60 requests a minute; the index changes once a day",
                          "free; credit alternative.me where the index is shown"}},
      {"nasdaq_trader", {"no stated limit; the files change once a night (one read a day is enough)",
                         "Nasdaq Trader site terms: information only, no warranty"}},
      {"nasdaq_screener", {"no stated limit; one request answers every listed stock (read it every few minutes at most)",
                           "nasdaq.com terms of use: personal, non-commercial use; no redistribution"}},
      {"sec_edgar", {"10 requests a second at most; a User-Agent with your name and e-mail is required",
                     "SEC fair access policy (sec.gov/os/accessing-edgar-data); public information"}},
      {"finra", {"one file a trading day (after 6 PM ET); no stated limit",
                 "FINRA data terms of use (finra.org/finra-data): your own use, credit FINRA"}},
      {"treasury", {"no stated limit; one change a business day", "US government data, public domain"}},
      {"yfinance", {"unofficial; Yahoo limits by IP with no stated number (429 when too fast)",
                    "Yahoo terms of service: personal use only; yfinance is not affiliated with Yahoo"}},
      {"alpaca", {"free plan: 200 requests a minute; the IEX feed (the full SIP feed is paid)",
                  "Alpaca market data terms: personal use; no redistribution"}},
      {"fred", {"120 requests a minute per key", "FRED API terms of use (fred.stlouisfed.org/docs/api/terms_of_use.html): cite FRED; some series belong to their sources"}},
      {"finnhub", {"free plan: 60 calls a minute; US stocks", "Finnhub terms of service: personal, non-commercial use on the free plan"}},
      {"yahoo_news", {"no stated limit; read a symbol a few times an hour at most",
                      "Yahoo RSS terms: personal, non-commercial use; link to the article"}},
      {"kraken", {"public endpoints: about 1 request a second per IP; OHLC answers the 720 latest candles",
                  "Kraken terms of service: market data for your own use"}},
      {"coingecko", {"no key: about 5 to 15 calls a minute; a free demo key (ott keys set coingecko): 30 a minute, 10,000 a month",
                     "CoinGecko API terms: attribution to CoinGecko required on the free plans"}},
      {"finra_short_interest", {"query API: 5,000 rows a request; public datasets need no account; twice a month (settlement mid-month and month end, out about 8 business days later)",
                                "FINRA data terms of use (finra.org/finra-data): your own use, credit FINRA"}},
      {"bls", {"v1 (no key): 25 queries a day, 10 years; v2 (a free key, ott keys set bls): 500 queries a day, 20 years",
               "US government data, public domain; BLS asks to be cited"}},
      {"fed_fomc", {"a web page that changes a few times a year: read it once a day at most",
                    "federalreserve.gov: US government information, public domain"}},
      {"bea", {"schedule: a web page, once a day at most; API (a free UserID, ott keys set bea): 100 requests, 100 MB and 30 errors a minute (over: locked out an hour)",
               "US government data, public domain; BEA API terms of service (apps.bea.gov/API/_pdf/bea_api_tos.pdf)"}},
      {"census", {"calendar: a web page, once a day at most; API: a free key is required (ott keys set census)",
                  "public domain; the Census API terms ask apps to say: This product uses the Census Bureau Data API but is not endorsed or certified by the Census Bureau"}},
      {"rss", {"each feed's own; read a feed a few times an hour at most",
               "each publisher's terms: headlines and links for your own use; read the article on its site"}},
      {"cboe", {"delayed 15 minutes; no stated limit; its CDN refuses scripted clients as of 12/2026 (off by default)",
                "Cboe website terms of use: personal, non-commercial use; no redistribution"}},
      {"stooq", {"a daily hit limit per IP (no number stated); the CSV link asks for a browser check as of 12/2026 (off by default)",
                 "stooq.com terms: personal use"}},
      {"tiingo", {"free plan: 50 requests an hour, 1,000 a day, 500 symbols a month",
                  "Tiingo terms of use: personal, internal use on the free plan; no redistribution"}},
      {"alphavantage", {"free key: 25 requests a day; daily bars are the latest 100 days (full history and intraday are paid)",
                        "Alpha Vantage terms of service: personal use on the free key"}},
      {"twelvedata", {"Basic (free) plan: 8 credits a minute, 800 a day; US stocks, forex, crypto",
                      "Twelve Data terms of use: personal, non-commercial use on the Basic plan"}},
      {"massive", {"Basic (free) plan: 5 calls a minute, 2 years of history, end-of-day data",
                   "Massive terms of service: personal, non-commercial use on the free plan"}},
      {"fmp", {"free plan: 250 calls a day; US stocks, end-of-day data",
               "Financial Modeling Prep terms of service: personal use on the free plan; no redistribution"}},
  };
  auto it = notes.find(c.name);
  if(it == notes.end()) return;
  if(c.limits.empty()) c.limits = it->second.first;
  if(c.terms.empty()) c.terms = it->second.second;
}

}  // namespace detail

}  // namespace data
}  // namespace ott
