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
// The built-in data sources, free ones first (docs/data_sources.md has each one's API, limits and terms):
//
//   coinbase        Coinbase Exchange public market data: crypto candles (no key)
//   coinbase_market Coinbase Advanced Trade public market data: every product's 24 hour snapshot, a product's
//                   order book (no key); raw JSON tables, parsed by OCA's own client (ott_scans/cip_market.h)
//   alternative_me  the crypto Fear & Greed index (no key; raw JSON table)
//   yfinance        Yahoo through yfinance, a Python child (python/ott_yahoo, after osa_prod python/osa_yahoo):
//                   stock and ETF bars (Yahoo refuses plain HTTP clients, so this one source goes through Python)
//   sec_edgar       SEC EDGAR: the ticker / CIK list and each company's filings (no key; SEC asks for a
//                   User-Agent that names the user: set user_agent in <data>/sources/sec_edgar.json)
//   nasdaq_trader   Nasdaq Trader's symbol directory: every Nasdaq and other-exchange listed symbol (no key)
//   finra           FINRA's daily Reg SHO short sale volume files (no key)
//   treasury        US Treasury daily par yield curve rates (no key)
//   alpaca          Alpaca market data, the free plan's IEX feed: stock bars (key: ott keys alpaca_paper)
//   fred            FRED (St. Louis Fed) economic series (key: ott keys fred)
//   finnhub         Finnhub's earnings calendar and company news (key: ott keys finnhub)
//   yahoo_news      Yahoo Finance's RSS headlines for a symbol (no key; news: time, symbol, title, link, source)
//
// A keyed source reads its key from `ott keys` (KeyReader) only when it sends a request, keeps it in memory for
// that request and wipes it; without the key it answers "unsupported" and the router goes on to the next source.
//
// Every request is a GET (read only) through Http's rate limit and retries.
// ----------------------------------------------------------- //
#include "sources.h"
#include "provider_util.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <regex>
#include <set>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <sstream>

#include "nlohmann/json.hpp"
#include "platform.h"

namespace fs = std::filesystem;
using nlohmann::json;

namespace ott {
namespace data {

using namespace detail;

namespace detail {

// Calendar arithmetic without the C library's time zone calls (H. Hinnant's days_from_civil)
std::int64_t days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<std::int64_t>(doe) - 719468;
}
void civil_from_days(std::int64_t z, int &y, unsigned &m, unsigned &d) {
  z += 719468;
  const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<int>(yoe + era * 400);
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y += m <= 2;
}
}  // namespace detail
std::string iso_utc(std::int64_t t) {
  std::int64_t days = t >= 0 ? t / 86400 : (t - 86399) / 86400;
  std::int64_t s = t - days * 86400;
  int y;
  unsigned m, d;
  civil_from_days(days, y, m, d);
  char b[32];
  std::snprintf(b, sizeof(b), "%04d-%02u-%02uT%02d:%02d:%02dZ", y, m, d, static_cast<int>(s / 3600),
                static_cast<int>(s / 60 % 60), static_cast<int>(s % 60));
  return b;
}
namespace detail {
std::string ymd(std::int64_t t, bool dashes) {
  std::string i = iso_utc(t).substr(0, 10);
  if(!dashes) i.erase(std::remove(i.begin(), i.end(), '-'), i.end());
  return i;
}
std::int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
// 2026-12-08T14:30:00Z (or with fractional seconds) -> UTC epoch seconds; false when not that form
bool parse_iso(const std::string &s, std::int64_t &t) {
  if(s.size() < 19 || s[4] != '-' || s[7] != '-' || s[10] != 'T' || s[13] != ':' || s[16] != ':') return false;
  try {
    t = days_from_civil(std::stoi(s.substr(0, 4)), static_cast<unsigned>(std::stoi(s.substr(5, 2))),
                        static_cast<unsigned>(std::stoi(s.substr(8, 2)))) * 86400 +
        std::stoi(s.substr(11, 2)) * 3600 + std::stoi(s.substr(14, 2)) * 60 + std::stoi(s.substr(17, 2));
  } catch(const std::exception &) {
    return false;
  }
  return true;
}
}  // namespace detail
bool parse_date(const std::string &s0, std::int64_t &t) {
  std::string s = s0;
  s.erase(std::remove(s.begin(), s.end(), '-'), s.end());
  if(s.size() != 8 || !std::all_of(s.begin(), s.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }))
    return false;
  t = days_from_civil(std::stoi(s.substr(0, 4)), static_cast<unsigned>(std::stoi(s.substr(4, 2))),
                      static_cast<unsigned>(std::stoi(s.substr(6, 2)))) * 86400;
  return true;
}

namespace detail {
std::vector<std::string> split(const std::string &s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for(char c : s) {
    if(c == sep) {
      out.push_back(cur);
      cur.clear();
    } else if(c != '\r') {
      cur += c;
    }
  }
  out.push_back(cur);
  return out;
}
std::vector<std::string> lines(const std::string &s) {
  std::vector<std::string> out;
  std::istringstream is(s);
  std::string l;
  while(std::getline(is, l)) {
    if(!l.empty() && l.back() == '\r') l.pop_back();
    if(!l.empty()) out.push_back(l);
  }
  return out;
}
// One CSV line with "quoted, fields"
std::vector<std::string> csv_fields(const std::string &l) {
  std::vector<std::string> out;
  std::string cur;
  bool q = false;
  for(std::size_t i = 0; i < l.size(); i++) {
    char c = l[i];
    if(q) {
      if(c == '"' && i + 1 < l.size() && l[i + 1] == '"') {
        cur += '"';
        i++;
      } else if(c == '"') {
        q = false;
      } else {
        cur += c;
      }
    } else if(c == '"') {
      q = true;
    } else if(c == ',') {
      out.push_back(cur);
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(cur);
  return out;
}

Status http_error(const HttpResponse &r) {
  return Status::bad(r.error.empty() ? "HTTP " + std::to_string(r.status) : r.error);
}

SourceConfig cfg(const char *name, const char *title, const char *kind, std::vector<std::string> caps,
                 std::vector<std::string> assets, const char *base, int min_ms, const char *docs) {
  SourceConfig c;
  c.name = name;
  c.title = title;
  c.kind = kind;
  c.caps = std::move(caps);
  c.assets = std::move(assets);
  c.base_url = base;
  c.polite.min_interval_ms = min_ms;
  c.docs = docs;
  return c;
}

// ---- Coinbase Exchange public market data --------------------------------------------------------------------
class Coinbase : public Provider {
public:
  Coinbase()
      : Provider(cfg("coinbase", "Coinbase Exchange public market data (crypto candles)", "free",
                     {"bars_daily", "bars_intraday"}, {"crypto"}, "https://api.exchange.coinbase.com", 350,
                     "https://docs.cdp.coinbase.com/exchange/reference/exchangerestapi_getproductcandles")) {}
  Status test(Http &http, std::string &what) override {
    HttpResponse r = fetch(http, cfg_.base_url + "/time");
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.contains("iso")) return Status::bad("/time: no time in the answer");
    what = "server time " + j["iso"].get<std::string>();
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    const std::int64_t g = interval_seconds(req.interval);
    if(g != 60 && g != 300 && g != 900 && g != 3600 && g != 21600 && g != 86400)
      return Status::no("Coinbase candles are 1m 5m 15m 1h 6h 1d");
    // 300 candles a request at most, newest first
    for(std::int64_t start = req.from; start < req.to;) {
      std::int64_t end = std::min(req.to, start + g * 300);
      std::string url = cfg_.base_url + "/products/" + url_encode(req.symbol) + "/candles?granularity=" +
                        std::to_string(g) + "&start=" + iso_utc(start) + "&end=" + iso_utc(end - 1);
      HttpResponse r = fetch(http, url);
      if(!r.ok()) return http_error(r);
      json j = json::parse(r.body, nullptr, false);
      if(j.is_discarded() || !j.is_array()) return Status::bad("candles: not a JSON array");
      for(const auto &c : j) {
        if(!c.is_array() || c.size() < 6) continue;
        Bar b;   // [time, low, high, open, close, volume]
        b.t = c[0].get<std::int64_t>();
        b.l = c[1].get<double>();
        b.h = c[2].get<double>();
        b.o = c[3].get<double>();
        b.c = c[4].get<double>();
        b.v = c[5].get<double>();
        if(b.t >= req.from && b.t < req.to) out.push_back(b);
      }
      start = end;
    }
    return Status::good();
  }
};

// ---- Yahoo through yfinance (python/ott_yahoo/yahoo_child.py) -----------------------------------------------
std::string &python_dir_ref() {
  static std::string d;
  return d;
}

class Yahoo : public Provider {
public:
  Yahoo()
      : Provider(cfg("yfinance", "Yahoo Finance through yfinance (a Python child; stock and ETF bars, option chains)", "bridge",
                     {"bars_daily", "bars_intraday", "option_chain"}, {"stock"}, "python/ott_yahoo/yahoo_child.py", 1000,
                     "https://github.com/ranaroussi/yfinance")) {}
  Status test(Http &, std::string &what) override {
    json j;
    Status s = child({"bars", "SPY", "1d", std::to_string(now_s() - 10 * 86400), std::to_string(now_s())}, j);
    if(!s.ok) return s;
    what = std::to_string(j["bars"].size()) + " SPY daily bars (yfinance " + j.value("yfinance", "?") + ")";
    return Status::good();
  }
  Status bars(Http &, const BarRequest &req, std::vector<Bar> &out) override {
    const std::string &i = req.interval;
    if(i != "1m" && i != "5m" && i != "15m" && i != "1h" && i != "1d") return Status::no("yfinance bars are 1m 5m 15m 1h 1d");
    json j;
    Status s = child({"bars", req.symbol, i, std::to_string(req.from), std::to_string(req.to)}, j);
    if(!s.ok) return s;
    for(const auto &c : j["bars"]) {
      if(!c.is_array() || c.size() < 6 || !c[1].is_number()) continue;
      out.push_back(Bar{c[0].get<std::int64_t>(), c[1].get<double>(), c[2].get<double>(), c[3].get<double>(),
                        c[4].get<double>(), c[5].is_number() ? c[5].get<double>() : 0});
    }
    return Status::good();
  }
  // option_chain: args symbol, expiry (YYYY-MM-DD; default the nearest); the columns of option_chain_columns()
  Status table(Http &, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "option_chain") return Status::no("no " + cap);
    auto s = args.find("symbol");
    if(s == args.end() || s->second.empty()) return Status::bad("option_chain needs a symbol");
    if(is_crypto_pair(s->second)) return Status::no("yfinance: stock and ETF options only");
    std::vector<std::string> a = {"options", s->second};
    auto e = args.find("expiry");
    if(e != args.end() && !e->second.empty()) {
      std::int64_t t;
      if(!parse_date(e->second, t)) return Status::bad("expiry: YYYY-MM-DD");
      a.push_back(ymd(t, true));
    }
    json j;
    Status st = child(a, j, "options");
    if(!st.ok) return st;
    out.columns = option_chain_columns();
    const std::string spot = j.contains("spot") && j["spot"].is_number() ? std::to_string(j["spot"].get<double>()) : "";
    auto num = [](const json &v) {
      if(!v.is_number()) return std::string();
      char b[40];
      std::snprintf(b, sizeof(b), "%.10g", v.get<double>());
      return std::string(b);
    };
    // [contract, expiry, type, strike, bid, ask, last, volume, open_interest, iv]
    for(const auto &o : j["options"]) {
      if(!o.is_array() || o.size() < 10 || !o[0].is_string()) continue;
      out.rows.push_back({o[0].get<std::string>(), s->second, o[1].is_string() ? o[1].get<std::string>() : "",
                          o[2].is_string() ? o[2].get<std::string>() : "", num(o[3]), num(o[4]), num(o[5]), num(o[6]),
                          num(o[7]), num(o[8]), num(o[9]), "", "", "", "", spot});
    }
    return Status::good();
  }

private:
  // One call, one JSON line (the last line of the child's output)
  Status child(std::vector<std::string> args, json &j, const char *need = "bars") {
    std::string py = platform::find_program("python3");
    if(py.empty()) py = platform::find_program("python");
    if(py.empty()) return Status::bad("no python3 (the yfinance bridge needs Python with yfinance)");
    std::string dir = platform::env("OTT_PYTHON_DIR");
    if(dir.empty()) dir = python_dir_ref();
    std::string script = platform::path_join(platform::path_join(dir, "ott_yahoo"), "yahoo_child.py");
    std::error_code ec;
    if(dir.empty() || !fs::exists(fs::u8path(script), ec))
      return Status::bad("no " + (dir.empty() ? std::string("python/ott_yahoo/yahoo_child.py") : script) +
                         " (set OTT_PYTHON_DIR to the repo's python folder)");
    std::vector<std::string> argv = {py, script};   // not -I: yfinance is often in the user site-packages
    argv.insert(argv.end(), args.begin(), args.end());
    // the child keeps the source's gap and retries itself; one child at a time
    platform::ProgramResult r = platform::run_program(argv, "");
    if(!r.started) return Status::bad(r.error);
    auto ls = lines(r.out);
    j = ls.empty() ? json() : json::parse(ls.back(), nullptr, false);
    if(j.is_discarded() || !j.is_object()) {
      auto el = lines(r.err);
      return Status::bad("yahoo_child exit " + std::to_string(r.exit_code) + (el.empty() ? "" : ": " + el.back()));
    }
    if(j.contains("error")) return Status::bad(j["error"].get<std::string>());
    if(!j.contains(need) || !j[need].is_array()) return Status::bad(std::string("yahoo_child: no ") + need);
    return Status::good();
  }
};

// ---- SEC EDGAR ---------------------------------------------------------------------------------------------
class SecEdgar : public Provider {
public:
  SecEdgar()
      : Provider(cfg("sec_edgar", "SEC EDGAR (the ticker / CIK list, company filings, XBRL company facts)", "free",
                     {"symbols", "filings", "company_facts"},
                     {"stock"}, "https://www.sec.gov", 250,
                     "https://www.sec.gov/search-filings/edgar-application-programming-interfaces")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = filings(http, "AAPL", 5, t);
    if(!s.ok) return s;
    what = "AAPL: " + std::to_string(t.rows.size()) + " filings, the latest " +
           (t.rows.empty() ? std::string("none") : t.rows[0][1] + " " + t.rows[0][0]);
    return Status::good();
  }
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap == "symbols") {
      Status u = agent_set();
      if(!u.ok) return u;
      return tickers(http, out);
    }
    if(cap == "filings") {
      auto it = args.find("symbol");
      if(it == args.end() || it->second.empty()) return Status::bad("filings needs a symbol");
      int limit = 40;
      auto lt = args.find("limit");
      if(lt != args.end()) limit = std::max(1, std::atoi(lt->second.c_str()));
      return filings(http, it->second, limit, out);
    }
    if(cap == "company_facts") {
      auto it = args.find("symbol");
      if(it == args.end() || it->second.empty()) return Status::bad("company_facts needs a symbol");
      auto c = args.find("concept");
      return facts(http, it->second, c == args.end() ? "" : c->second, out);
    }
    return Status::no("no " + cap);
  }
  // XBRL facts (data.sec.gov/api/xbrl): one concept's history (concept: Revenues, us-gaap:EarningsPerShareDiluted,
  // dei:EntityCommonStockSharesOutstanding) or, with none, each concept's latest value. Columns: taxonomy, concept,
  // unit, end, value, form, fy, fp, filed, label
  static Status parse_facts(const std::string &body, bool one_concept, Table &out) {
    json j = json::parse(body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("XBRL: not a JSON object");
    out.columns = {"taxonomy", "concept", "unit", "end", "value", "form", "fy", "fp", "filed", "label"};
    auto num = [](const json &v) {
      if(!v.is_number()) return v.is_string() ? v.get<std::string>() : std::string();
      char b[40];
      std::snprintf(b, sizeof(b), "%.15g", v.get<double>());
      return std::string(b);
    };
    // a field that is null or not a string reads as "" (json::value throws on a null: EDGAR has null labels)
    auto str = [](const json &o, const char *key) {
      auto it = o.find(key);
      return it != o.end() && it->is_string() ? it->get<std::string>() : std::string();
    };
    auto add = [&](const std::string &tax, const std::string &concept_name, const json &c) {
      if(!c.is_object() || !c.contains("units") || !c["units"].is_object()) return;
      const std::string label = str(c, "label");
      for(auto u = c["units"].begin(); u != c["units"].end(); ++u) {
        if(!u.value().is_array()) continue;
        std::vector<std::vector<std::string>> rows;
        for(const auto &f : u.value()) {
          if(!f.is_object()) continue;
          rows.push_back({tax, concept_name, u.key(), str(f, "end"), num(f.value("val", json())), str(f, "form"),
                          num(f.value("fy", json())), str(f, "fp"), str(f, "filed"), label});
        }
        std::stable_sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
          return a[3] != b[3] ? a[3] < b[3] : a[8] < b[8];
        });
        if(one_concept) out.rows.insert(out.rows.end(), rows.begin(), rows.end());
        else if(!rows.empty()) out.rows.push_back(rows.back());
      }
    };
    if(one_concept) {
      add(str(j, "taxonomy"), str(j, "tag"), j);
    } else {
      if(!j.contains("facts") || !j["facts"].is_object()) return Status::bad("XBRL: no facts");
      for(auto t = j["facts"].begin(); t != j["facts"].end(); ++t)
        if(t.value().is_object())
          for(auto c = t.value().begin(); c != t.value().end(); ++c) add(t.key(), c.key(), c.value());
    }
    return Status::good();
  }

private:
  // SEC refuses (403) a User-Agent that does not name who is asking: no request is sent until one is set, in
  // <data>/sources/sec_edgar.json or in the keys (the record sec_edgar's password; drsecrets: news/sec). The keys'
  // one is kept in memory only and never shown.
  std::string agent_;
  Status agent_set() {
    if(cfg_.polite.user_agent != Politeness().user_agent && cfg_.polite.user_agent.find('@') != std::string::npos) {
      agent_ = cfg_.polite.user_agent;
      return Status::good();
    }
    if(agent_.empty() && keys_) {
      std::string ua;
      if(keys_("sec_edgar", "password", ua) && ua.find('@') != std::string::npos) agent_ = ua;
      platform::wipe(ua);
    }
    if(agent_.empty())
      return Status::no("SEC asks for a User-Agent with your name and e-mail: set \"user_agent\": \"Your Name "
                        "you@example.com\" in <data>/sources/sec_edgar.json (ott sources show sec_edgar), or the "
                        "key sec_edgar (drsecrets: news/sec)");
    return Status::good();
  }
  HttpResponse sec_get(Http &http, const std::string &url) {
    Politeness p = cfg_.polite;
    p.user_agent = agent_;
    return http.get(cfg_.name, p, url);
  }
  Table tickers_;   // the ticker list, read once a process (filings of many symbols ask for it each time)
  Status tickers(Http &http, Table &out) {
    if(!tickers_.rows.empty()) {
      out = tickers_;
      return Status::good();
    }
    HttpResponse r = sec_get(http, cfg_.base_url + "/files/company_tickers.json");
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.is_object()) return Status::bad("company_tickers.json: not a JSON object");
    out.columns = {"symbol", "cik", "name"};
    for(auto it = j.begin(); it != j.end(); ++it) {
      const json &v = it.value();
      if(!v.contains("ticker")) continue;
      char cik[16];
      std::snprintf(cik, sizeof(cik), "%010lld", static_cast<long long>(v.value("cik_str", 0LL)));
      out.rows.push_back({v.value("ticker", ""), cik, v.value("title", "")});
    }
    tickers_ = out;
    return Status::good();
  }
  Status cik_of(Http &http, const std::string &symbol, std::string &cik) {
    Status u = agent_set();
    if(!u.ok) return u;
    Table t;
    Status s = tickers(http, t);
    if(!s.ok) return s;
    std::string up = symbol;
    std::transform(up.begin(), up.end(), up.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    cik.clear();
    for(const auto &r : t.rows)
      if(r[0] == up) {
        cik = r[1];
        break;
      }
    if(cik.empty()) return Status::bad(symbol + " is not in the SEC ticker list");
    return Status::good();
  }
  Status facts(Http &http, const std::string &symbol, std::string concept_name, Table &out) {
    std::string cik;
    Status s = cik_of(http, symbol, cik);
    if(!s.ok) return s;
    std::string url = "https://data.sec.gov/api/xbrl/companyfacts/CIK" + cik + ".json";
    if(!concept_name.empty()) {
      std::string tax = "us-gaap";
      auto colon = concept_name.find(':');
      if(colon != std::string::npos) {
        tax = concept_name.substr(0, colon);
        concept_name = concept_name.substr(colon + 1);
      }
      if(concept_name.empty() || concept_name.find_first_of("/?#&. ") != std::string::npos || tax.find_first_of("/?#&. ") != std::string::npos)
        return Status::bad("concept: a name like Revenues or dei:EntityCommonStockSharesOutstanding");
      url = "https://data.sec.gov/api/xbrl/companyconcept/CIK" + cik + "/" + tax + "/" + concept_name + ".json";
    }
    HttpResponse r = sec_get(http, url);
    if(!r.ok()) return http_error(r);
    return parse_facts(r.body, !concept_name.empty(), out);
  }
  Status filings(Http &http, const std::string &symbol, int limit, Table &out) {
    std::string cik;
    Status s = cik_of(http, symbol, cik);
    if(!s.ok) return s;
    HttpResponse r = sec_get(http, "https://data.sec.gov/submissions/CIK" + cik + ".json");
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.contains("filings")) return Status::bad("submissions: no filings");
    const json &rec = j["filings"]["recent"];
    out.columns = {"filed", "form", "report_date", "accession", "url"};
    std::size_t n = rec.contains("form") ? rec["form"].size() : 0;
    for(std::size_t i = 0; i < n && static_cast<int>(out.rows.size()) < limit; i++) {
      std::string acc = rec["accessionNumber"][i].get<std::string>(), flat = acc;
      flat.erase(std::remove(flat.begin(), flat.end(), '-'), flat.end());
      std::string doc = rec["primaryDocument"][i].get<std::string>();
      std::string cik_n = std::to_string(std::stoll(cik));
      out.rows.push_back({rec["filingDate"][i].get<std::string>(), rec["form"][i].get<std::string>(),
                          rec["reportDate"][i].is_string() ? rec["reportDate"][i].get<std::string>() : "", acc,
                          "https://www.sec.gov/Archives/edgar/data/" + cik_n + "/" + flat + "/" + doc});
    }
    return Status::good();
  }
};

// ---- Nasdaq Trader symbol directory ------------------------------------------------------------------------
class NasdaqTrader : public Provider {
public:
  NasdaqTrader()
      : Provider(cfg("nasdaq_trader", "Nasdaq Trader symbol directory (Nasdaq and other listed symbols)", "free",
                     {"symbols"}, {"stock"}, "https://www.nasdaqtrader.com/dynamic/SymDir", 1000,
                     "https://www.nasdaqtrader.com/trader.aspx?id=symboldirdefs")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "symbols", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " listed symbols";
    return Status::good();
  }
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &,
               Table &out) override {
    if(cap != "symbols") return Status::no("no " + cap);
    out.columns = {"symbol", "name", "exchange", "etf", "test_issue"};
    // nasdaqlisted: Symbol|Security Name|Market Category|Test Issue|Financial Status|Round Lot Size|ETF|NextShares
    // otherlisted: ACT Symbol|Security Name|Exchange|CQS Symbol|ETF|Round Lot Size|Test Issue|NASDAQ Symbol
    for(const char *file : {"nasdaqlisted.txt", "otherlisted.txt"}) {
      HttpResponse r = fetch(http, cfg_.base_url + "/" + file);
      if(!r.ok()) return http_error(r);
      auto ls = lines(r.body);
      if(ls.size() < 2) return Status::bad(std::string(file) + ": empty");
      bool nasdaq = std::string(file) == "nasdaqlisted.txt";
      for(std::size_t i = 1; i < ls.size(); i++) {
        if(ls[i].rfind("File Creation Time", 0) == 0) continue;
        auto f = split(ls[i], '|');
        if(f.size() < 8) continue;
        static const std::map<std::string, std::string> ex = {
            {"A", "NYSE American"}, {"N", "NYSE"}, {"P", "NYSE Arca"}, {"Z", "Cboe BZX"}, {"V", "IEX"}};
        std::string exch = nasdaq ? "Nasdaq" : (ex.count(f[2]) ? ex.at(f[2]) : f[2]);
        out.rows.push_back({f[0], f[1], exch, nasdaq ? f[6] : f[4], nasdaq ? f[3] : f[6]});
      }
    }
    return Status::good();
  }
};

// ---- FINRA Reg SHO daily short sale volume -----------------------------------------------------------------
class Finra : public Provider {
public:
  Finra()
      : Provider(cfg("finra", "FINRA Reg SHO daily short sale volume (consolidated NMS)", "free", {"short_volume"},
                     {"stock"}, "https://cdn.finra.org/equity/regsho/daily", 1000,
                     "https://www.finra.org/finra-data/browse-catalog/short-sale-volume-data/daily-short-sale-volume-files")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "short_volume", {{"symbol", "SPY"}}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no SPY row" : "SPY " + t.rows[0][0] + " short " + t.rows[0][2] + " of " + t.rows[0][4];
    return Status::good();
  }
  // args: date (YYYY-MM-DD; default the latest file in the last 7 days), symbol (one symbol; default all)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap != "short_volume") return Status::no("no " + cap);
    std::int64_t day = 0;
    auto d = args.find("date");
    bool given = d != args.end() && !d->second.empty();
    if(given && !parse_date(d->second, day)) return Status::bad("date: YYYY-MM-DD");
    if(!given) day = (now_s() / 86400) * 86400;
    std::string sym;
    auto s = args.find("symbol");
    if(s != args.end()) sym = s->second;
    std::transform(sym.begin(), sym.end(), sym.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    HttpResponse r;
    for(int back = 0; back < (given ? 1 : 7); back++, day -= 86400) {
      std::int64_t dow = (day / 86400 + 4) % 7;   // 0 = Sunday
      if(!given && (dow == 0 || dow == 6)) continue;
      r = fetch(http, cfg_.base_url + "/CNMSshvol" + ymd(day, false) + ".txt");
      if(r.ok()) break;
      if(r.status != 403 && r.status != 404) return http_error(r);
    }
    if(!r.ok()) return Status::bad(given ? "no FINRA file for " + d->second : "no FINRA file in the last 7 days");
    out.columns = {"date", "symbol", "short_volume", "short_exempt_volume", "total_volume", "market"};
    auto ls = lines(r.body);
    for(std::size_t i = 1; i < ls.size(); i++) {
      auto f = split(ls[i], '|');
      if(f.size() < 6 || f[0].size() != 8) continue;   // the trailer line is a count
      if(!sym.empty() && f[1] != sym) continue;
      f[0] = f[0].substr(0, 4) + "-" + f[0].substr(4, 2) + "-" + f[0].substr(6, 2);
      out.rows.push_back({f[0], f[1], f[2], f[3], f[4], f[5]});
    }
    return Status::good();
  }
};

// ---- US Treasury daily par yield curve ---------------------------------------------------------------------
class Treasury : public Provider {
public:
  Treasury()
      : Provider(cfg("treasury", "US Treasury daily par yield curve rates", "free", {"rates"}, {"macro"},
                     "https://home.treasury.gov/resource-center/data-chart-center/interest-rates", 1000,
                     "https://home.treasury.gov/treasury-daily-interest-rate-xml-feed")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "rates", {}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no rows" : std::to_string(t.rows.size()) + " days, the latest " + t.rows[0][0];
    return Status::good();
  }
  // args: year (default this year)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap != "rates") return Status::no("no " + cap);
    std::string year = ymd(now_s(), true).substr(0, 4);
    auto y = args.find("year");
    if(y != args.end() && !y->second.empty()) year = y->second;
    if(year.size() != 4 || !std::all_of(year.begin(), year.end(), [](unsigned char c) { return c >= '0' && c <= '9'; })) return Status::bad("year: YYYY");
    HttpResponse r = fetch(http, cfg_.base_url + "/daily-treasury-rates.csv/" + year +
                                     "/all?type=daily_treasury_yield_curve&field_tdr_date_value=" + year +
                                     "&page&_format=csv");
    if(!r.ok()) return http_error(r);
    auto ls = lines(r.body);
    if(ls.empty()) return Status::bad("no rows for " + year);
    out.columns = csv_fields(ls[0]);
    for(auto &c : out.columns)   // "1 Mo" -> 1_mo, Date -> date
      for(auto &ch : c) ch = ch == ' ' ? '_' : static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    for(std::size_t i = 1; i < ls.size(); i++) {
      auto f = csv_fields(ls[i]);
      if(f.empty()) continue;
      // MM/DD/YYYY -> YYYY-MM-DD
      if(f[0].size() == 10 && f[0][2] == '/') f[0] = f[0].substr(6, 4) + "-" + f[0].substr(0, 2) + "-" + f[0].substr(3, 2);
      f.resize(out.columns.size());
      out.rows.push_back(f);
    }
    return Status::good();
  }
};


// ---- raw JSON sources -------------------------------------------------------------------------------------------
// A table of one column "json" and one row: the source's answer as sent. The scans parse it with the source method's
// own code (ott_scans/cip_market.h: OCA's Coinbase client), so OTT reads these exactly as OCA does.
Status raw_table(const HttpResponse &r, Table &out) {
  if(!r.ok()) return http_error(r);
  json j = json::parse(r.body, nullptr, false);
  if(j.is_discarded()) return Status::bad("not JSON");
  out.columns = {"json"};
  out.rows = {{r.body}};
  return Status::good();
}

std::string query(const std::map<std::string, std::string> &args) {
  std::string q;
  for(const auto &kv : args) q += (q.empty() ? "?" : "&") + url_encode(kv.first) + "=" + url_encode(kv.second);
  return q;
}

// ---- Coinbase Advanced Trade public market data -------------------------------------------------------------
class CoinbaseMarket : public Provider {
public:
  CoinbaseMarket()
      : Provider(cfg("coinbase_market", "Coinbase Advanced Trade public market data (products snapshot, order book)",
                     "free", {"market_products", "market_book"}, {"crypto"},
                     "https://api.coinbase.com/api/v3/brokerage/market", 250,
                     "https://docs.cdp.coinbase.com/coinbase-app/advanced-trade-apis/rest-api")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "market_book", {{"product_id", "BTC-USD"}, {"limit", "1"}}, t);
    if(!s.ok) return s;
    json j = json::parse(t.rows[0][0], nullptr, false);
    const json &pb = j.contains("pricebook") ? j["pricebook"] : json::object();
    what = "BTC-USD book: " + std::to_string(pb.value("bids", json::array()).size()) + " bid / " +
           std::to_string(pb.value("asks", json::array()).size()) + " ask level";
    return Status::good();
  }
  // market_products: args are the query (product_type, get_all_products); market_book: product_id, limit
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap == "market_products") return raw_table(fetch(http, cfg_.base_url + "/products" + query(args)), out);
    if(cap == "market_book") {
      auto p = args.find("product_id");
      if(p == args.end() || p->second.empty()) return Status::bad("product_id");
      return raw_table(fetch(http, cfg_.base_url + "/product_book" + query(args)), out);
    }
    return Status::no("no " + cap);
  }
};

// ---- the crypto Fear & Greed index ----------------------------------------------------------------------------
class AlternativeMe : public Provider {
public:
  AlternativeMe()
      : Provider(cfg("alternative_me", "The crypto Fear & Greed index (alternative.me)", "free", {"fear_greed"},
                     {"crypto"}, "https://api.alternative.me", 2000, "https://alternative.me/crypto/fear-and-greed-index/")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "fear_greed", {}, t);
    if(!s.ok) return s;
    json j = json::parse(t.rows[0][0], nullptr, false);
    what = j.contains("data") && j["data"].is_array() && !j["data"].empty()
               ? "today " + j["data"][0].value("value", std::string("?")) + " (" + j["data"][0].value("value_classification", std::string("")) + ")"
               : "no data";
    return Status::good();
  }
  // fear_greed: the latest value (OCA's request: limit 1, JSON)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &,
               Table &out) override {
    if(cap != "fear_greed") return Status::no("no " + cap);
    return raw_table(fetch(http, cfg_.base_url + "/fng/?limit=1&format=json"), out);
  }
};

// ---- the Nasdaq stock screener (OSA's free screen) --------------------------------------------------------------
// osa_prod cpp/osa_fetch/free_screens.h nasdaq_universe: one request for every listed stock's last sale, change,
// volume, market cap, sector and industry; the same browser headers OSA sends (the API refuses other clients).
// stock_screener: Ticker, Company, Price, Change (a fraction), Volume, Market_Cap, Sector, Industry; numbers as
// text (%.17g), empty when the API has none.
inline double osa_parse_number(std::string t) {   // osa_fetch finviz.h parse_number
  while(!t.empty() && std::isspace((unsigned char)t.back())) t.pop_back();
  std::size_t b = 0;
  while(b < t.size() && std::isspace((unsigned char)t[b])) b++;
  std::string o;
  for(char c : t.substr(b))
    if(c != ',' && c != '$') o += c;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  if(o.empty() || o == "-" || o == "--" || o == "N/A" || o == "NA" || o == "nan" || o == "NaN" || o == "None") return nan;
  double scale = 1.0;
  if(o.back() == '%') {
    o.pop_back();
    scale = 0.01;
  } else if(o.back() == 'K' || o.back() == 'M' || o.back() == 'B' || o.back() == 'T') {
    scale = o.back() == 'K' ? 1e3 : o.back() == 'M' ? 1e6 : o.back() == 'B' ? 1e9 : 1e12;
    o.pop_back();
  }
  char *end = nullptr;
  double v = std::strtod(o.c_str(), &end);
  if(end == o.c_str() || *end) return nan;
  return v * scale;
}

class NasdaqScreener : public Provider {
public:
  NasdaqScreener()
      : Provider(cfg("nasdaq_screener", "Nasdaq stock screener (every listed stock's last sale, change, volume)", "free",
                     {"stock_screener"}, {"stock"}, "https://api.nasdaq.com/api/screener/stocks", 2000,
                     "https://www.nasdaq.com/market-activity/stocks/screener")) {
    cfg_.polite.user_agent = "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/125 Safari/537.36";
    cfg_.polite.timeout_s = 60;
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "stock_screener", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " stocks";
    return Status::good();
  }
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &, Table &out) override {
    if(cap != "stock_screener") return Status::no("no " + cap);
    HttpResponse r = fetch(http, cfg_.base_url + "?tableonly=true&limit=0&offset=0&download=true",
                           {{"Accept", "application/json, text/plain, */*"}, {"Accept-Language", "en-US,en;q=0.9"},
                            {"Origin", "https://www.nasdaq.com"}, {"Referer", "https://www.nasdaq.com/"}});
    if(!r.ok()) return http_error(r);
    return parse_screener(r.body, out);
  }
  static Status parse_screener(const std::string &body, Table &out) {
    json doc = json::parse(body, nullptr, false);
    if(doc.is_discarded()) return Status::bad("Nasdaq screener: not JSON");
    json rows = json::array();
    if(doc.is_object() && doc.contains("data") && doc["data"].is_object()) {
      const json &t = doc["data"];
      if(t.contains("rows") && t["rows"].is_array() && !t["rows"].empty()) rows = t["rows"];
      else if(t.contains("table") && t["table"].is_object() && t["table"].contains("rows") && t["table"]["rows"].is_array())
        rows = t["table"]["rows"];
    }
    out.columns = {"Ticker", "Company", "Price", "Change", "Volume", "Market_Cap", "Sector", "Industry"};
    out.rows.clear();
    static const std::regex ticker_re("^[A-Z0-9][A-Z0-9.\\-=^]{0,19}$");   // universe.TICKER_PATTERN
    std::set<std::string> have;
    auto text = [](const json &q, const char *k) {
      auto it = q.find(k);
      std::string v = it != q.end() && it->is_string() ? it->get<std::string>() : "";
      std::size_t a = v.find_first_not_of(" \t\r\n"), b = v.find_last_not_of(" \t\r\n");
      return a == std::string::npos ? std::string() : v.substr(a, b - a + 1);
    };
    auto num = [](const json &q, const char *k) {
      auto it = q.find(k);
      double v = std::numeric_limits<double>::quiet_NaN();
      if(it != q.end() && it->is_number()) v = it->get<double>();
      else if(it != q.end() && it->is_string()) v = osa_parse_number(it->get<std::string>());
      if(std::isnan(v)) return std::string();
      char b[40];
      std::snprintf(b, sizeof(b), "%.17g", v);
      return std::string(b);
    };
    for(const auto &q : rows) {
      if(!q.is_object()) continue;
      std::string sym = text(q, "symbol");
      for(auto &c : sym) c = (char)std::toupper((unsigned char)c);
      if(!std::regex_match(sym, ticker_re) || !have.insert(sym).second) continue;
      out.rows.push_back({sym, text(q, "name"), num(q, "lastsale"), num(q, "pctchange"), num(q, "volume"),
                          num(q, "marketCap"), text(q, "sector"), text(q, "industry")});
    }
    if(out.rows.empty()) return Status::bad("Nasdaq screener returned no stocks");
    return Status::good();
  }
};

// ---- keyed sources ------------------------------------------------------------------------------------------
// The key's fields, in memory for one request, wiped after
// Key and Keyed: provider_util.h

class Alpaca : public Keyed {
public:
  Alpaca()
      : Keyed(cfg("alpaca", "Alpaca market data, the free plan's IEX feed (stock bars)", "keyed",
                  {"bars_daily", "bars_intraday"}, {"stock"}, "https://data.alpaca.markets", 350,
                  "https://docs.alpaca.markets/reference/stockbars")) {
    cfg_.key = "alpaca_paper";
  }
  Status test(Http &http, std::string &what) override {
    BarRequest r;
    r.symbol = "SPY";
    r.to = now_s();
    r.from = r.to - 10 * 86400;
    std::vector<Bar> b;
    Status s = bars(http, r, b);
    if(!s.ok) return s;
    what = std::to_string(b.size()) + " SPY daily bars (IEX)";
    return Status::good();
  }
  Status bars(Http &http, const BarRequest &req, std::vector<Bar> &out) override {
    static const std::map<std::string, std::string> tf = {
        {"1m", "1Min"}, {"5m", "5Min"}, {"15m", "15Min"}, {"1h", "1Hour"}, {"1d", "1Day"}};
    auto it = tf.find(req.interval);
    if(it == tf.end()) return Status::no("Alpaca bars are 1m 5m 15m 1h 1d");
    Key k;
    Status ks = key(k, true);
    if(!ks.ok) return ks;
    const bool daily = req.interval == "1d";
    std::string token;
    for(int page = 0; page < 100; page++) {
      std::string url = cfg_.base_url + "/v2/stocks/" + url_encode(req.symbol) + "/bars?timeframe=" + it->second +
                        "&start=" + iso_utc(req.from) + "&end=" + iso_utc(req.to - 1) +
                        "&limit=10000&adjustment=raw&feed=iex" + (token.empty() ? "" : "&page_token=" + url_encode(token));
      HttpResponse r = fetch_keyed(http, url, {{"APCA-API-KEY-ID", k.id}, {"APCA-API-SECRET-KEY", k.secret}});
      if(!r.ok()) return http_error(r);
      json j = json::parse(r.body, nullptr, false);
      if(j.is_discarded() || !j.is_object()) return Status::bad("bars: not a JSON object");
      if(j.contains("bars") && j["bars"].is_array())
        for(const auto &b : j["bars"]) {
          Bar x;
          if(!parse_iso(b.value("t", ""), x.t)) continue;
          if(daily) x.t = (x.t / 86400) * 86400;   // 05:00Z (midnight New York) -> the date's UTC midnight
          x.o = b.value("o", 0.0);
          x.h = b.value("h", 0.0);
          x.l = b.value("l", 0.0);
          x.c = b.value("c", 0.0);
          x.v = b.value("v", 0.0);
          out.push_back(x);
        }
      token = j.contains("next_page_token") && j["next_page_token"].is_string() ? j["next_page_token"].get<std::string>() : "";
      if(token.empty()) break;
    }
    return Status::good();
  }
};

class Fred : public Keyed {
public:
  Fred()
      : Keyed(cfg("fred", "FRED economic data series (St. Louis Fed)", "keyed", {"series"}, {"macro"},
                  "https://api.stlouisfed.org/fred", 600, "https://fred.stlouisfed.org/docs/api/fred/")) {
    cfg_.key = "fred";
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "series", {{"symbol", "DGS10"}, {"limit", "5"}}, t);
    if(!s.ok) return s;
    what = t.rows.empty() ? "no rows" : "DGS10 " + t.rows.back()[0] + " " + t.rows.back()[1];
    return Status::good();
  }
  // args: symbol (the series id: DGS10, CPIAUCSL, FEDFUNDS, ...), from, limit (the latest N)
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap != "series") return Status::no("no " + cap);
    auto sid = args.find("symbol");
    if(sid == args.end() || sid->second.empty()) return Status::bad("series needs a series id (DGS10, CPIAUCSL, ...)");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    int limit = 100;
    auto lt = args.find("limit");
    if(lt != args.end()) limit = std::max(1, std::atoi(lt->second.c_str()));
    // FRED takes the key only in the query string (never shown: messages drop the query)
    std::string url = cfg_.base_url + "/series/observations?series_id=" + url_encode(sid->second) +
                      "&file_type=json&sort_order=desc&limit=" + std::to_string(limit) + "&api_key=" + k.secret;
    HttpResponse r = fetch(http, url);
    platform::wipe(url);
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.contains("observations")) return Status::bad("observations: none in the answer");
    out.columns = {"date", "value"};
    for(const auto &o : j["observations"]) out.rows.push_back({o.value("date", ""), o.value("value", "")});
    std::reverse(out.rows.begin(), out.rows.end());   // oldest first
    return Status::good();
  }
};

class Finnhub : public Keyed {
public:
  Finnhub()
      : Keyed(cfg("finnhub", "Finnhub earnings calendar and company news", "keyed", {"earnings", "news"}, {"stock"}, "https://finnhub.io/api/v1",
                  1100, "https://finnhub.io/docs/api/earnings-calendar")) {
    cfg_.key = "finnhub";
  }
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "earnings", {}, t);
    if(!s.ok) return s;
    what = std::to_string(t.rows.size()) + " earnings reports in the next 7 days";
    return Status::good();
  }
  // args: from, to (YYYY-MM-DD; default today and 7 days on), symbol
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args,
               Table &out) override {
    if(cap == "news") return news(http, args, out);
    if(cap != "earnings") return Status::no("no " + cap);
    std::int64_t from = (now_s() / 86400) * 86400, to = from + 7 * 86400;
    auto f = args.find("from");
    if(f != args.end() && !parse_date(f->second, from)) return Status::bad("from: YYYY-MM-DD");
    auto t = args.find("to");
    if(t != args.end() && !parse_date(t->second, to)) return Status::bad("to: YYYY-MM-DD");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    std::string url = cfg_.base_url + "/calendar/earnings?from=" + ymd(from, true) + "&to=" + ymd(to, true);
    auto s = args.find("symbol");
    if(s != args.end() && !s->second.empty()) url += "&symbol=" + url_encode(s->second);
    HttpResponse r = fetch_keyed(http, url, {{"X-Finnhub-Token", k.secret}});
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.contains("earningsCalendar")) return Status::bad("no earningsCalendar in the answer");
    out.columns = {"date", "symbol", "hour", "eps_estimate", "eps_actual", "revenue_estimate", "revenue_actual"};
    auto num = [](const json &v) {
      if(!v.is_number()) return std::string();
      std::ostringstream o;
      o << v.get<double>();
      return o.str();
    };
    for(const auto &e : j["earningsCalendar"])
      out.rows.push_back({e.value("date", ""), e.value("symbol", ""), e.value("hour", ""), num(e["epsEstimate"]),
                          num(e["epsActual"]), num(e["revenueEstimate"]), num(e["revenueActual"])});
    std::sort(out.rows.begin(), out.rows.end());
    return Status::good();
  }

private:
  // news: args symbol (and from, to: YYYY-MM-DD, default yesterday and today); time, symbol, title, link, source
  Status news(Http &http, const std::map<std::string, std::string> &args, Table &out) {
    auto s = args.find("symbol");
    if(s == args.end() || s->second.empty()) return Status::bad("news needs a symbol");
    std::int64_t to = (now_s() / 86400) * 86400, from = to - 86400;
    auto f = args.find("from");
    if(f != args.end() && !parse_date(f->second, from)) return Status::bad("from: YYYY-MM-DD");
    auto t = args.find("to");
    if(t != args.end() && !parse_date(t->second, to)) return Status::bad("to: YYYY-MM-DD");
    Key k;
    Status ks = key(k, false);
    if(!ks.ok) return ks;
    HttpResponse r = fetch_keyed(http, cfg_.base_url + "/company-news?symbol=" + url_encode(s->second) + "&from=" +
                                           ymd(from, true) + "&to=" + ymd(to, true),
                                 {{"X-Finnhub-Token", k.secret}});
    if(!r.ok()) return http_error(r);
    json j = json::parse(r.body, nullptr, false);
    if(j.is_discarded() || !j.is_array()) return Status::bad("company-news: not a JSON list");
    out.columns = {"time", "symbol", "title", "link", "source"};
    for(const auto &e : j) {
      if(!e.is_object() || !e.contains("datetime") || !e["datetime"].is_number()) continue;
      out.rows.push_back({std::to_string(e["datetime"].get<std::int64_t>()), s->second, e.value("headline", ""),
                          e.value("url", ""), "Finnhub: " + e.value("source", "")});
    }
    return Status::good();
  }
};

// ---- Yahoo Finance RSS headlines ------------------------------------------------------------------------------
class YahooNews : public Provider {
public:
  YahooNews()
      : Provider(cfg("yahoo_news", "Yahoo Finance RSS headlines (a symbol's latest news)", "free", {"news"}, {"stock"},
                     "https://feeds.finance.yahoo.com/rss/2.0/headline", 1500,
                     "https://finance.yahoo.com/rss/")) {}
  Status test(Http &http, std::string &what) override {
    Table t;
    Status s = table(http, "news", {{"symbol", "AAPL"}}, t);
    if(!s.ok) return s;
    what = "AAPL: " + std::to_string(t.rows.size()) + " headlines";
    return Status::good();
  }
  // news: args symbol; time, symbol, title, link, source
  Status table(Http &http, const std::string &cap, const std::map<std::string, std::string> &args, Table &out) override {
    if(cap != "news") return Status::no("no " + cap);
    auto s = args.find("symbol");
    if(s == args.end() || s->second.empty()) return Status::bad("news needs a symbol");
    if(is_crypto_pair(s->second)) return Status::no("yahoo_news: stocks only");
    HttpResponse r = fetch(http, cfg_.base_url + "?s=" + url_encode(s->second) + "&region=US&lang=en-US");
    if(!r.ok()) return http_error(r);
    return parse_rss(r.body, s->second, "Yahoo Finance", out);
  }
};

}  // namespace detail

namespace detail {

std::string xml_text(std::string v) {
  auto trim = [](std::string &x) {
    std::size_t a = x.find_first_not_of(" \t\r\n"), b = x.find_last_not_of(" \t\r\n");
    x = a == std::string::npos ? std::string() : x.substr(a, b - a + 1);
  };
  trim(v);
  if(v.rfind("<![CDATA[", 0) == 0 && v.size() >= 12 && v.compare(v.size() - 3, 3, "]]>") == 0) return v.substr(9, v.size() - 12);
  std::string o;
  for(std::size_t i = 0; i < v.size(); i++) {
    if(v[i] != '&') {
      o += v[i];
      continue;
    }
    std::size_t semi = v.find(';', i);
    if(semi == std::string::npos || semi - i > 8) {
      o += v[i];
      continue;
    }
    std::string ent = v.substr(i + 1, semi - i - 1);
    if(ent == "amp") o += '&';
    else if(ent == "lt") o += '<';
    else if(ent == "gt") o += '>';
    else if(ent == "quot") o += '"';
    else if(ent == "apos") o += '\'';
    else if(!ent.empty() && ent[0] == '#') {
      long c = ent.size() > 1 && (ent[1] == 'x' || ent[1] == 'X') ? std::strtol(ent.c_str() + 2, nullptr, 16) : std::strtol(ent.c_str() + 1, nullptr, 10);
      if(c > 0 && c < 0x80) o += static_cast<char>(c);
      else if(c < 0x800) { o += static_cast<char>(0xC0 | (c >> 6)); o += static_cast<char>(0x80 | (c & 0x3F)); }
      else if(c < 0x10000) { o += static_cast<char>(0xE0 | (c >> 12)); o += static_cast<char>(0x80 | ((c >> 6) & 0x3F)); o += static_cast<char>(0x80 | (c & 0x3F)); }
    } else {
      o += v.substr(i, semi - i + 1);
    }
    i = semi;
  }
  return o;
}

std::string tag(const std::string &item, const char *name) {
  const std::string open = std::string("<") + name, close = std::string("</") + name + ">";
  std::size_t a = item.find(open);
  while(a != std::string::npos && item[a + open.size()] != '>' && item[a + open.size()] != ' ') a = item.find(open, a + 1);
  if(a == std::string::npos) return "";
  a = item.find('>', a);
  std::size_t b = item.find(close, a);
  if(a == std::string::npos || b == std::string::npos) return "";
  return xml_text(item.substr(a + 1, b - a - 1));
}

long civil_days(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  return era * 146097 + static_cast<long>(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

}  // namespace detail

std::int64_t parse_rfc822(const std::string &s) {
  // "Tue, 08 Dec 2026 21:36:28 +0000" (the day name optional; GMT, UT, Z or +hhmm / -hhmm)
  static const char *mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  std::string t = s;
  auto comma = t.find(',');
  if(comma != std::string::npos) t = t.substr(comma + 1);
  int d = 0, y = 0, hh = 0, mm = 0, ss = 0;
  char mname[8] = {0}, zone[8] = {0};
  int n = std::sscanf(t.c_str(), " %d %3s %d %d:%d:%d %7s", &d, mname, &y, &hh, &mm, &ss, zone);
  if(n < 6) return 0;
  int m = 0;
  for(int i = 0; i < 12; i++)
    if(std::string(mname) == mon[i]) m = i + 1;
  if(!m || d < 1 || d > 31) return 0;
  std::int64_t off = 0;
  if((zone[0] == '+' || zone[0] == '-') && std::strlen(zone) == 5) {
    int z = std::atoi(zone + 1);
    off = (z / 100) * 3600 + (z % 100) * 60;
    if(zone[0] == '-') off = -off;
  }
  return static_cast<std::int64_t>(civil_days(y, static_cast<unsigned>(m), static_cast<unsigned>(d))) * 86400 + hh * 3600 + mm * 60 + ss - off;
}

Status parse_rss(const std::string &body, const std::string &symbol, const std::string &source, Table &out) {
  out.columns = {"time", "symbol", "title", "link", "source"};
  out.rows.clear();
  if(body.find("<rss") == std::string::npos && body.find("<channel") == std::string::npos) return Status::bad("not an RSS feed");
  std::size_t p = 0;
  while((p = body.find("<item", p)) != std::string::npos) {
    std::size_t e = body.find("</item>", p);
    if(e == std::string::npos) break;
    const std::string item = body.substr(p, e - p);
    p = e + 7;
    const std::string title = tag(item, "title"), link = tag(item, "link");
    const std::int64_t t = parse_rfc822(tag(item, "pubDate"));
    if(title.empty() || !t) continue;
    out.rows.push_back({std::to_string(t), symbol, title, link, source});
  }
  return Status::good();
}


void set_python_dir(const std::string &dir) { python_dir_ref() = dir; }
std::string get_python_dir() { return python_dir_ref(); }

std::vector<std::unique_ptr<Provider>> builtin_providers() {
  std::vector<std::unique_ptr<Provider>> v;
  v.emplace_back(new Coinbase);
  v.emplace_back(new CoinbaseMarket);
  v.emplace_back(new AlternativeMe);
  v.emplace_back(new NasdaqTrader);
  v.emplace_back(new NasdaqScreener);
  v.emplace_back(new SecEdgar);
  v.emplace_back(new Finra);
  v.emplace_back(new Treasury);
  v.emplace_back(new Yahoo);
  v.emplace_back(new Alpaca);
  v.emplace_back(new Fred);
  v.emplace_back(new Finnhub);
  v.emplace_back(new YahooNews);
  add_more_providers(v);
  for(auto &p : v) set_limits_and_terms(p->config());
  return v;
}

}  // namespace data
}  // namespace ott
