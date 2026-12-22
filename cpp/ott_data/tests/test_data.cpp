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
// The data stack offline: a fake transport answers with canned bodies in each source's real format (no network),
// the waits are recorded instead of slept, the bar cache and the settings live in a scratch folder.
// ----------------------------------------------------------- //
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>

#include "test_main.h"
#include "bar_cache.h"
#include "feeds.h"
#include "http.h"
#include "jobs.h"
#include "platform.h"
#include "sources.h"
#include "websocket.h"

using namespace ott;
using namespace ott::data;
namespace fs = std::filesystem;

namespace {

// Records the headers too (the keyed sources' key headers)
std::vector<std::vector<std::pair<std::string, std::string>>> g_headers;

// Answers by URL prefix (the longest match); a list of answers is used in turn, the last one repeated
struct FakeTransport : Transport {
  std::map<std::string, std::vector<HttpResponse>> answers;
  std::vector<std::string> urls;
  std::vector<std::string> agents;
  HttpResponse get(const HttpRequest &req) override {
    urls.push_back(req.url);
    agents.push_back(req.user_agent);
    g_headers.push_back(req.headers);
    const std::string *best = nullptr;
    for(auto &kv : answers)
      if(req.url.rfind(kv.first, 0) == 0 && (!best || kv.first.size() > best->size())) best = &kv.first;
    if(!best) {
      HttpResponse r;
      r.status = 404;
      r.error = "fake: 404 " + req.url;
      return r;
    }
    auto &v = answers[*best];
    HttpResponse r = v.front();
    if(v.size() > 1) v.erase(v.begin());
    return r;
  }
  std::vector<std::string> posted;   // POST bodies (FINRA's query)
  HttpResponse post(const HttpRequest &req, const std::string &body, const std::string &) override {
    posted.push_back(body);
    return get(req);
  }
  void on(const std::string &prefix, int status, const std::string &body, const std::string &retry_after = "") {
    HttpResponse r;
    r.status = status;
    r.body = body;
    r.retry_after = retry_after;
    if(status < 200 || status >= 300) r.error = "HTTP " + std::to_string(status);
    answers[prefix].push_back(r);
  }
};

std::string scratch(const char *name) {
  std::string p = platform::path_join(platform::temp_dir(), std::string(name) + "_" + std::to_string(platform::process_id()));
  fs::remove_all(fs::u8path(p));
  return p;
}

Politeness fast() {
  Politeness p;
  p.min_interval_ms = 0;
  p.retries = 3;
  p.backoff_ms = 100;
  return p;
}

// The sources with no gaps between requests (the gap has its own test)
void quick(Sources &s) {
  for(const auto &p : s.all()) {
    p->config().polite.min_interval_ms = 0;
    p->config().polite.backoff_ms = 1;
  }
}

}  // namespace

TEST(http_retries_and_backoff) {
  FakeTransport t;
  t.on("https://x/a", 503, "");
  t.on("https://x/a", 429, "", "5");
  t.on("https://x/a", 200, "ok");
  Http h(t);
  std::vector<int> waits;
  h.set_sleeper([&](int ms) { waits.push_back(ms); });
  HttpResponse r = h.get("x", fast(), "https://x/a?token=SECRET");
  CHECK(r.ok());
  CHECK_EQ(r.body, std::string("ok"));
  CHECK_EQ(h.requests(), 3);
  CHECK_EQ(waits.size(), 2u);
  CHECK_EQ(waits[0], 100);       // the first back-off
  CHECK_EQ(waits[1], 5000);      // Retry-After: 5 is longer than the doubled 200
  // no retry on a 404, and the error never shows the query string
  t.on("https://x/b", 404, "");
  waits.clear();
  r = h.get("x", fast(), "https://x/b?apikey=SECRET");
  CHECK_EQ(r.status, 404);
  CHECK(waits.empty());
  CHECK_EQ(url_for_messages("https://x/b?apikey=SECRET"), std::string("https://x/b"));
  // gives up after the retries
  t.on("https://x/c", 500, "");
  r = h.get("x", fast(), "https://x/c");
  CHECK_EQ(r.status, 500);
  CHECK_EQ(t.urls.size(), 3u + 1u + 4u);
  CHECK_EQ(url_encode("BTC-USD a/b"), std::string("BTC-USD%20a%2Fb"));
}

TEST(http_rate_limit_gap) {
  FakeTransport t;
  t.on("https://x/", 200, "ok");
  Http h(t);
  std::vector<int> waits;
  h.set_sleeper([&](int ms) { waits.push_back(ms); });
  Politeness p = fast();
  p.min_interval_ms = 60000;
  h.get("x", p, "https://x/1");
  CHECK(waits.empty());           // the first request goes at once
  h.get("x", p, "https://x/2");
  CHECK_EQ(waits.size(), 1u);     // the second waits for the gap
  CHECK(waits[0] > 59000 && waits[0] <= 60000);
  h.get("y", p, "https://x/3");   // another source has its own gap
  CHECK_EQ(waits.size(), 1u);
  CHECK_EQ(t.agents[0], fast().user_agent);
}

TEST(bar_cache_put_get_replace) {
  std::string dir = scratch("ott_test_bar_cache");
  {
    BarCache c;
    CHECK(!c.open(dir, false));
    CHECK(c.open(dir, true));
    std::vector<Bar> b = {{86400, 1, 2, 0.5, 1.5, 100}, {2 * 86400, 1.5, 3, 1, 2.5, 200}, {3 * 86400, 2.5, 4, 2, 3, 300}};
    CHECK(c.put("AAPL", 86400, b, "yfinance", 1000));
    CHECK(c.put("AAPLX", 86400, {{86400, 9, 9, 9, 9, 9}}, "yfinance", 1000));
    CHECK(c.put("AAPL", 60, {{86400, 7, 7, 7, 7, 7}}, "yfinance", 1000));
    CHECK_EQ(c.count(), 5);
    auto g = c.get("AAPL", 86400, 0, 10 * 86400);
    CHECK_EQ(g.size(), 3u);
    CHECK_EQ(g[2].c, 3.0);
    CHECK_EQ(c.get("AAPL", 86400, 2 * 86400, 3 * 86400).size(), 1u);
    // fetched again: replaced, not added
    CHECK(c.put("AAPL", 86400, {{3 * 86400, 2.5, 5, 2, 4.5, 350}}, "coinbase", 2000));
    CHECK_EQ(c.count(), 5);
    g = c.get("AAPL", 86400, 0, 10 * 86400);
    CHECK_EQ(g.back().c, 4.5);
    CHECK_EQ(c.source_of("AAPL", 86400, 3 * 86400), std::string("coinbase"));
    CHECK_EQ(c.source_of("AAPL", 86400, 86400), std::string("yfinance"));
  }
  BarCache again;   // reopened
  CHECK(again.open(dir, false));
  CHECK_EQ(again.get("AAPL", 86400, 0, 10 * 86400).size(), 3u);
  again.close();
  fs::remove_all(fs::u8path(dir));
}

TEST(settings_and_order) {
  std::string dir = scratch("ott_test_sources");
  Sources s(dir);
  std::string err;
  CHECK(s.load(err));   // no folder: the built-in settings
  CHECK(s.find("coinbase") != nullptr);
  CHECK(s.find("finra") != nullptr);
  CHECK_EQ(s.order("bars_daily").front()->config().name, std::string("coinbase"));
  // settings round trip, then a file that changes one setting
  SourceConfig c = s.find("finra")->config();
  SourceConfig back;
  back.name = "finra";
  CHECK(apply_config_json(config_json(c), back, err));
  CHECK_EQ(config_json(back), config_json(c));
  CHECK(!apply_config_json("{\"name\":\"finra\",\"bogus\":1}", back, err));
  CHECK(err.find("bogus") != std::string::npos);
  fs::create_directories(fs::u8path(dir));
  { std::ofstream(fs::u8path(platform::path_join(dir, "finra.json"))) << "{\"_comment\":\"x\",\"enabled\":false,\"min_interval_ms\":2000}"; }
  CHECK(s.set_order("bars_daily", {"yfinance", "coinbase"}, err));
  CHECK(!s.set_order("bars_daily", {"finra"}, err));     // finra has no bars
  CHECK(!s.set_order("bars_daily", {"nobody"}, err));
  Sources s2(dir);
  CHECK(s2.load(err));
  CHECK(!s2.find("finra")->config().enabled);
  CHECK_EQ(s2.find("finra")->config().polite.min_interval_ms, 2000);
  CHECK_EQ(s2.order("bars_daily")[0]->config().name, std::string("yfinance"));
  CHECK(s2.order_overridden("bars_daily"));
  CHECK(s2.set_order("bars_daily", {}, err));            // back to the built-in order
  Sources s3(dir);
  CHECK(s3.load(err));
  CHECK_EQ(s3.order("bars_daily")[0]->config().name, std::string("coinbase"));
  CHECK_EQ(s3.order("symbols")[0]->config().name, std::string("nasdaq_trader"));
  { std::ofstream(fs::u8path(platform::path_join(dir, "finra.json"))) << "{\"name\":\"coinbase\"}"; }
  CHECK(!s3.load(err));                                  // a file for the wrong source
  fs::remove_all(fs::u8path(dir));
}

TEST(coinbase_candles_paged) {
  FakeTransport t;
  // 400 one-minute candles from 0: two requests (300 + 100), newest first as Coinbase answers
  auto page = [](int from, int n) {
    std::string b = "[";
    for(int i = n - 1; i >= 0; i--) {
      int ts = (from + i) * 60;
      b += "[" + std::to_string(ts) + ",1,3,2,2.5,10]" + (i ? "," : "");
    }
    return b + "]";
  };
  t.on("https://api.exchange.coinbase.com/products/BTC-USD/candles?granularity=60&start=1970-01-01T00:00:00Z", 200, page(0, 300));
  t.on("https://api.exchange.coinbase.com/products/BTC-USD/candles?granularity=60&start=1970-01-01T05:00:00Z", 200, page(300, 100));
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  std::vector<Bar> out;
  BarRequest r;
  r.symbol = "BTC-USD";
  r.interval = "1m";
  r.from = 0;
  r.to = 400 * 60;
  CHECK(s.find("coinbase")->bars(h, r, out).ok);
  CHECK_EQ(t.urls.size(), 2u);
  CHECK_EQ(out.size(), 400u);
  CHECK(t.urls[0].find("&end=1970-01-01T04:59:59Z") != std::string::npos);
  CHECK_EQ(out[0].o, 2.0);   // [time, low, high, open, close, volume]
  CHECK_EQ(out[0].l, 1.0);
  CHECK_EQ(out[0].h, 3.0);
  CHECK(!s.find("coinbase")->handles("AAPL"));
  CHECK(s.find("coinbase")->handles("ETH-USD"));
  r.interval = "1h";
}

TEST(router_fallback_and_cache) {
  std::string dir = scratch("ott_test_router");
  FakeTransport t;
  t.on("https://api.exchange.coinbase.com/products/ETH-USD/candles", 503, "");
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  BarCache cache;
  CHECK(cache.open(dir, true));
  Router rt(s, h, &cache);
  BarRequest r;
  r.symbol = "ETH-USD";
  r.interval = "1d";
  r.from = 10 * 86400;
  r.to = 13 * 86400;
  std::vector<Bar> out;
  FetchNote note;
  Status st = rt.bars(r, out, note);
  CHECK(!st.ok);                       // Coinbase down (4 tries), yfinance is for stocks, Kraken 404 (1 try)
  CHECK(st.error.find("coinbase") != std::string::npos);
  CHECK(st.error.find("yfinance: not for ETH-USD") != std::string::npos);
  CHECK(st.error.find("kraken") != std::string::npos);
  CHECK_EQ(t.urls.size(), 5u);
  // Coinbase answers: the bars are kept, the second read comes from the cache with no request
  t.answers.clear();
  t.on("https://api.exchange.coinbase.com/products/ETH-USD/candles", 200,
       "[[1036800,1,2,1,2,5],[950400,1,2,1,2,5],[864000,1,2,1,2,5]]");
  FetchNote n2;
  CHECK(rt.bars(r, out, n2).ok);
  CHECK_EQ(out.size(), 3u);
  CHECK_EQ(n2.source, std::string("coinbase"));
  std::size_t before = t.urls.size();
  FetchNote n3;
  CHECK(rt.bars(r, out, n3).ok);
  CHECK_EQ(n3.source, std::string("cache"));
  CHECK_EQ(t.urls.size(), before);
  // the sources fail later: the cache still answers, and says so
  t.answers.clear();
  FetchNote n4;
  CHECK(rt.bars(r, out, n4, "", true).ok);
  CHECK_EQ(n4.source, std::string("cache (the sources failed)"));
  CHECK(!rt.bars(r, out, n4, "nobody").ok);
  cache.close();
  fs::remove_all(fs::u8path(dir));
}

TEST(finra_nasdaq_treasury_sec_formats) {
  FakeTransport t;
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  Router rt(s, h);
  // FINRA: the given day's file, one symbol
  t.on("https://cdn.finra.org/equity/regsho/daily/CNMSshvol20261204.txt", 200,
       "Date|Symbol|ShortVolume|ShortExemptVolume|TotalVolume|Market\r\n20261204|AAPL|100|1|250|B,Q,N\r\n"
       "20261204|SPY|900|0|2000|B,Q,N\r\n2\r\n");
  Table tb;
  FetchNote n;
  CHECK(rt.table("short_volume", {{"date", "2026-12-04"}, {"symbol", "spy"}}, tb, n).ok);
  CHECK_EQ(tb.rows.size(), 1u);
  CHECK_EQ(tb.rows[0][0], std::string("2026-12-04"));
  CHECK_EQ(tb.rows[0][2], std::string("900"));
  CHECK(!rt.table("short_volume", {{"date", "2026-12-05"}}, tb, n).ok);   // no file that day
  // Nasdaq Trader: both files
  t.on("https://www.nasdaqtrader.com/dynamic/SymDir/nasdaqlisted.txt", 200,
       "Symbol|Security Name|Market Category|Test Issue|Financial Status|Round Lot Size|ETF|NextShares\n"
       "AAPL|Apple Inc. - Common Stock|Q|N|N|100|N|N\nFile Creation Time: 1208202600:00|||||||\n");
  t.on("https://www.nasdaqtrader.com/dynamic/SymDir/otherlisted.txt", 200,
       "ACT Symbol|Security Name|Exchange|CQS Symbol|ETF|Round Lot Size|Test Issue|NASDAQ Symbol\n"
       "SPY|SPDR S&P 500 ETF Trust|P|SPY|Y|100|N|SPY\nFile Creation Time: 1208202600:00|||||||\n");
  Table sy;
  CHECK(rt.table("symbols", {}, sy, n, "nasdaq_trader").ok);
  CHECK_EQ(sy.rows.size(), 2u);
  CHECK_EQ(sy.rows[1][2], std::string("NYSE Arca"));
  CHECK_EQ(sy.rows[1][3], std::string("Y"));
  // Nasdaq screener: OSA's parsing ($, %, commas, NA), bad and repeated tickers dropped, OSA's browser headers
  t.on("https://api.nasdaq.com/api/screener/stocks?tableonly=true&limit=0&offset=0&download=true", 200,
       "{\"data\":{\"rows\":[{\"symbol\":\"aapl \",\"name\":\" Apple Inc. \",\"lastsale\":\"$190.25\","
       "\"pctchange\":\"-1.5%\",\"volume\":\"52,000,100\",\"marketCap\":\"2,900,000,000,000.00\","
       "\"sector\":\"Technology\",\"industry\":\"Computer Manufacturing\"},"
       "{\"symbol\":\"AAPL\",\"lastsale\":\"$1\"},{\"symbol\":\"bad sym\"},"
       "{\"symbol\":\"XYZ\",\"name\":\"X\",\"lastsale\":\"NA\",\"pctchange\":\"\",\"volume\":\"0\"}]}}");
  Table sc;
  CHECK(rt.table("stock_screener", {}, sc, n).ok);
  CHECK_EQ(sc.rows.size(), 2u);
  CHECK_EQ(sc.rows[0][0], std::string("AAPL"));
  CHECK_EQ(sc.rows[0][1], std::string("Apple Inc."));
  CHECK_EQ(std::stod(sc.rows[0][2]), 190.25);
  CHECK_EQ(std::stod(sc.rows[0][3]), -1.5 * 0.01);
  CHECK_EQ(std::stod(sc.rows[0][4]), 52000100.0);
  CHECK_EQ(sc.rows[1][2], std::string(""));
  CHECK_EQ(t.agents.back().rfind("Mozilla/5.0", 0), 0u);
  // Treasury: the CSV with quoted headings, dates turned to YYYY-MM-DD
  t.on("https://home.treasury.gov/resource-center/data-chart-center/interest-rates/daily-treasury-rates.csv/2026/", 200,
       "Date,\"1 Mo\",\"10 Yr\"\n12/04/2026,4.01,4.15\n12/03/2026,4.02,4.10\n");
  Table rt_;
  CHECK(rt.table("rates", {{"year", "2026"}}, rt_, n).ok);
  CHECK_EQ(rt_.columns[1], std::string("1_mo"));
  CHECK_EQ(rt_.rows[0][0], std::string("2026-12-04"));
  CHECK_EQ(rt_.rows[0][2], std::string("4.15"));
  // SEC: nothing is sent without a contact User-Agent; then the ticker list and the company's recent filings
  std::size_t sent = t.urls.size();
  Table none;
  CHECK(!rt.table("filings", {{"symbol", "aapl"}}, none, n, "sec_edgar").ok);
  CHECK_EQ(t.urls.size(), sent);
  s.find("sec_edgar")->config().polite.user_agent = "Test Person test@example.com";
  t.on("https://www.sec.gov/files/company_tickers.json", 200,
       "{\"0\":{\"cik_str\":320193,\"ticker\":\"AAPL\",\"title\":\"Apple Inc.\"}}");
  t.on("https://data.sec.gov/submissions/CIK0000320193.json", 200,
       "{\"filings\":{\"recent\":{\"accessionNumber\":[\"0000320193-26-000100\"],\"filingDate\":[\"2026-11-01\"],"
       "\"reportDate\":[\"2026-09-27\"],\"form\":[\"10-K\"],\"primaryDocument\":[\"aapl-20260927.htm\"]}}}");
  Table fi;
  CHECK(rt.table("filings", {{"symbol", "aapl"}}, fi, n).ok);
  CHECK_EQ(fi.rows.size(), 1u);
  CHECK_EQ(fi.rows[0][1], std::string("10-K"));
  CHECK_EQ(fi.rows[0][4], std::string("https://www.sec.gov/Archives/edgar/data/320193/000032019326000100/aapl-20260927.htm"));
  CHECK(!rt.table("filings", {{"symbol", "NOPE"}}, fi, n).ok);
  CHECK_EQ(t.agents.back(), std::string("Test Person test@example.com"));
  // the User-Agent from the keys (drsecrets: news/sec), when the settings have none
  Sources s2("");
  CHECK(s2.load(err));
  quick(s2);
  s2.set_keys([](const std::string &rec, const std::string &field, std::string &v) {
    if(rec != "sec_edgar" || field != "password") return false;
    v = "Key Person key@example.invalid";
    return true;
  });
  Router rt2(s2, h);
  Table fi2;
  FetchNote n2;
  CHECK(rt2.table("filings", {{"symbol", "aapl"}}, fi2, n2, "sec_edgar").ok);
  CHECK_EQ(fi2.rows.size(), 1u);
  CHECK_EQ(t.agents.back(), std::string("Key Person key@example.invalid"));
  for(const auto &m : n2.tried) CHECK(m.find("key@example") == std::string::npos);
}

TEST(keyed_sources_made_up_keys) {
  FakeTransport t;
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  Router rt(s, h);
  // no key reader: Alpaca is skipped (no request), and the order goes on
  s.set_order("bars_daily", {"alpaca"}, err);   // no folder: the order write fails, the built-in order stays
  BarRequest r;
  r.symbol = "AAPL";
  r.interval = "1d";
  r.from = 20000 * 86400;
  r.to = 20003 * 86400;
  std::vector<Bar> out;
  FetchNote n;
  CHECK(!rt.bars(r, out, n, "alpaca").ok);
  CHECK(t.urls.empty());
  CHECK(n.tried[0].find("ott keys set alpaca_paper") != std::string::npos);
  // made-up keys from a fake reader
  int reads = 0;
  s.set_keys([&](const std::string &rec, const std::string &field, std::string &v) {
    reads++;
    if(rec == "alpaca_paper") v = field == "username" ? "MADE-UP-ID" : "MADE-UP-SECRET";
    else if(rec == "fred") v = "MADEUPFREDKEY";
    else return false;
    return true;
  });
  t.on("https://data.alpaca.markets/v2/stocks/AAPL/bars?timeframe=1Day", 200,
       "{\"bars\":[{\"t\":\"2024-10-04T04:00:00Z\",\"o\":1,\"h\":2,\"l\":0.5,\"c\":1.5,\"v\":10}],"
       "\"next_page_token\":\"P2\"}");
  t.on("https://data.alpaca.markets/v2/stocks/AAPL/bars?timeframe=1Day", 200,
       "{\"bars\":[{\"t\":\"2024-10-05T04:00:00Z\",\"o\":2,\"h\":3,\"l\":1,\"c\":2.5,\"v\":20}],\"next_page_token\":null}");
  FetchNote n2;
  CHECK(rt.bars(r, out, n2, "alpaca").ok);
  CHECK_EQ(out.size(), 2u);
  CHECK_EQ(out[0].t, 20000 * 86400LL);                 // the day's UTC midnight
  CHECK_EQ(t.urls.size(), 2u);
  CHECK(t.urls[1].find("&page_token=P2") != std::string::npos);
  CHECK(t.urls[0].find("MADE-UP") == std::string::npos);    // the key goes in headers, not the URL
  CHECK_EQ(g_headers.back()[0].first, std::string("APCA-API-KEY-ID"));
  // FRED: the key is in the query string; an error never shows it
  t.on("https://api.stlouisfed.org/fred/series/observations", 400, "");
  Table tb;
  FetchNote n3;
  Status st = rt.table("series", {{"symbol", "DGS10"}}, tb, n3);
  CHECK(!st.ok);
  CHECK(st.error.find("MADEUPFREDKEY") == std::string::npos);
  t.answers.clear();
  t.on("https://api.stlouisfed.org/fred/series/observations", 200,
       "{\"observations\":[{\"date\":\"2026-12-07\",\"value\":\"4.15\"},{\"date\":\"2026-12-04\",\"value\":\"4.10\"}]}");
  CHECK(rt.table("series", {{"symbol", "DGS10"}}, tb, n3).ok);
  CHECK_EQ(tb.rows[0][0], std::string("2026-12-04"));   // oldest first
  // Finnhub: no key in the reader -> skipped with the reason
  Table e;
  FetchNote n4;
  CHECK(!rt.table("earnings", {}, e, n4).ok);
  CHECK(n4.tried[0].find("no key finnhub") != std::string::npos);
  CHECK(reads > 0);
}

TEST(jobs_schedule_and_runs) {
  std::string dir = scratch("ott_test_jobs");
  fs::create_directories(fs::u8path(dir));
  FakeTransport t;
  Sources s(platform::path_join(dir, "sources"));
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  BarCache cache;
  CHECK(cache.open(platform::path_join(dir, "cache"), true));
  { std::ofstream(fs::u8path(platform::path_join(dir, "jobs.json"))) << "{\"bars_intraday\": {\"every_minutes\": 15, \"start_et\": \"09:30\", \"end_et\": \"16:00\"}}"; }
  Jobs jobs(dir, s, h, &cache);
  CHECK(jobs.load(err));
  CHECK_EQ(jobs.list().size(), 6u);
  const JobConfig *sym = nullptr, *intra = nullptr;
  for(const auto &j : jobs.list()) {
    if(j.name == "symbols") sym = &j;
    if(j.name == "bars_intraday") intra = &j;
  }
  CHECK(sym && intra);
  CHECK_EQ(intra->every_minutes, 15);
  // Monday 2026-12-07: 06:59 ET = 11:59 UTC (EST), 07:00 ET = 12:00 UTC; Saturday 2026-12-05 12:00 UTC
  const std::int64_t mon = 20794LL * 86400;   // 2026-12-07 00:00 UTC
  CHECK(!jobs.due(*sym, mon + 11 * 3600 + 59 * 60));
  CHECK(jobs.due(*sym, mon + 12 * 3600));
  CHECK(!jobs.due(*sym, mon - 2 * 86400 + 12 * 3600));   // weekdays only
  CHECK(!jobs.due(*intra, mon + 14 * 3600 + 29 * 60));   // 09:29 ET
  CHECK(jobs.due(*intra, mon + 14 * 3600 + 30 * 60));    // 09:30 ET
  // the symbols job writes ref/symbols.tsv and its state; then not due again that day
  t.on("https://www.nasdaqtrader.com/dynamic/SymDir/nasdaqlisted.txt", 200,
       "Symbol|Security Name|Market Category|Test Issue|Financial Status|Round Lot Size|ETF|NextShares\nAAPL|Apple|Q|N|N|100|N|N\n");
  t.on("https://www.nasdaqtrader.com/dynamic/SymDir/otherlisted.txt", 200,
       "ACT Symbol|Security Name|Exchange|CQS Symbol|ETF|Round Lot Size|Test Issue|NASDAQ Symbol\nSPY|SPDR|P|SPY|Y|100|N|SPY\n");
  JobState st = jobs.run("symbols", mon + 12 * 3600);
  CHECK(st.ok);
  CHECK_EQ(st.rows, 2);
  CHECK(fs::exists(fs::u8path(platform::path_join(platform::path_join(dir, "ref"), "symbols.tsv"))));
  CHECK(!jobs.due(*sym, mon + 20 * 3600));
  CHECK(jobs.due(*sym, mon + 86400 + 12 * 3600));         // the next weekday
  Jobs again(dir, s, h, &cache);                           // the state was saved
  CHECK(again.load(err));
  CHECK_EQ(again.state("symbols").rows, 2);
  CHECK(again.state("symbols").ok);
  // bars: an empty watch list is fine; then a crypto pair from the fake Coinbase
  st = jobs.run("bars_daily", mon + 22 * 3600);
  CHECK(st.ok);
  CHECK(st.note.find("watch list is empty") != std::string::npos);
  { std::ofstream(fs::u8path(platform::path_join(dir, "watchlist.txt"))) << "# mine\neth-usd\n\nETH-USD  # twice\n"; }
  CHECK_EQ(jobs.watchlist().size(), 1u);
  t.on("https://api.exchange.coinbase.com/products/ETH-USD/candles", 200, "[[" + std::to_string(mon) + ",1,2,1,2,5]]");
  st = jobs.run("bars_daily", mon + 22 * 3600);
  CHECK(st.ok);
  CHECK_EQ(cache.get("ETH-USD", 86400, 0, mon + 86400).size(), 1u);
  // a failed job keeps the last good run's time
  t.answers.clear();
  st = jobs.run("short_volume", mon + 23 * 3600);
  CHECK(!st.ok);
  CHECK_EQ(st.last_ok, 0);
  CHECK(!jobs.run("nope", mon).ok);
  // a bad jobs.json
  { std::ofstream(fs::u8path(platform::path_join(dir, "jobs.json"))) << "{\"nope\": {}}"; }
  Jobs bad(dir, s, h, &cache);
  CHECK(!bad.load(err));
  cache.close();
  fs::remove_all(fs::u8path(dir));
}

// The optional sources (providers_more.cpp) on canned answers in each one's real format
TEST(more_sources_free) {
  FakeTransport t;
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  Router rt(s, h);
  // every source has its limits and terms, and the two that refuse scripts are off
  for(const auto &p : s.all()) {
    CHECK(!p->config().limits.empty());
    CHECK(!p->config().terms.empty());
  }
  CHECK(!s.find("cboe")->config().enabled);
  CHECK(!s.find("stooq")->config().enabled);
  // Kraken: BTC-USD -> XBTUSD; the open (last) candle dropped
  BarRequest r;
  r.symbol = "BTC-USD";
  r.interval = "1d";
  r.from = 20000 * 86400LL;
  r.to = 20003 * 86400LL;
  t.on("https://api.kraken.com/0/public/OHLC?pair=XBTUSD&interval=1440", 200,
       "{\"error\":[],\"result\":{\"XXBTZUSD\":[[1728000000,\"1\",\"2\",\"0.5\",\"1.5\",\"1.4\",\"10\",5],"
       "[1728086400,\"1.5\",\"3\",\"1\",\"2.5\",\"2\",\"20\",6]],\"last\":1728086400}}");
  std::vector<Bar> out;
  FetchNote n;
  CHECK(rt.bars(r, out, n, "kraken").ok);
  CHECK_EQ(out.size(), 2u);
  CHECK_EQ(out[1].c, 2.5);
  CHECK_EQ(out[1].v, 20.0);
  t.on("https://api.kraken.com/0/public/OHLC?pair=NOPEUSD", 200, "{\"error\":[\"EQuery:Unknown asset pair\"]}");
  r.symbol = "NOPE-USD";
  out.clear();
  FetchNote n1;
  CHECK(!rt.bars(r, out, n1, "kraken").ok);
  CHECK(n1.tried[0].find("Kraken has no NOPE-USD") != std::string::npos);
  // CoinGecko: no key, no key header
  t.on("https://api.coingecko.com/api/v3/coins/markets", 200,
       "[{\"id\":\"bitcoin\",\"symbol\":\"btc\",\"name\":\"Bitcoin\",\"current_price\":90000,\"price_change_percentage_24h\":-2.5,"
       "\"total_volume\":3.1e10,\"market_cap\":1.8e12,\"market_cap_rank\":1,\"ath\":126000,\"circulating_supply\":19900000}]");
  Table cg;
  FetchNote n2;
  CHECK(rt.table("crypto_markets", {{"top", "1"}}, cg, n2).ok);
  CHECK_EQ(cg.rows[0][0], std::string("BTC-USD"));
  CHECK_EQ(cg.rows[0][3], std::string("90000"));
  CHECK_EQ(cg.rows[0][4], std::string("-2.5"));
  CHECK(t.urls.back().find("per_page=1") != std::string::npos);
  CHECK(g_headers.back().empty());
  // Cboe: off unless turned on; the greeks from the OCC symbols, one expiry
  Table ch;
  FetchNote n3;
  CHECK(!rt.table("option_chain", {{"symbol", "AAPL"}}, ch, n3, "cboe").ok);
  s.find("cboe")->config().enabled = true;
  t.on("https://cdn-api.cboe.com/api/global/delayed_quotes/options/AAPL.json", 200,
       "{\"data\":{\"current_price\":201.5,\"options\":[{\"option\":\"AAPL261218C00200000\",\"bid\":5.1,\"ask\":5.3,\"iv\":0.27,"
       "\"delta\":0.55,\"gamma\":0.03,\"theta\":-0.12,\"vega\":0.2,\"open_interest\":1200,\"volume\":300,\"last_trade_price\":5.2},"
       "{\"option\":\"AAPL270115P00190000\",\"bid\":4,\"ask\":4.2}]}}");
  CHECK(rt.table("option_chain", {{"symbol", "aapl"}, {"expiry", "2026-12-18"}}, ch, n3, "cboe").ok);
  CHECK_EQ(ch.rows.size(), 1u);
  CHECK_EQ(ch.rows[0][2], std::string("2026-12-18"));
  CHECK_EQ(ch.rows[0][3], std::string("call"));
  CHECK_EQ(ch.rows[0][4], std::string("200"));
  CHECK_EQ(ch.rows[0][11], std::string("0.55"));
  CHECK_EQ(ch.rows[0][15], std::string("201.5"));
  CHECK(ch.columns == option_chain_columns());
  // Stooq: a browser check page is an error, not bars
  s.find("stooq")->config().enabled = true;
  t.on("https://stooq.com/q/d/l/", 200, "<!DOCTYPE html><html><noscript>This site requires JavaScript</noscript></html>");
  r.symbol = "AAPL";
  out.clear();
  FetchNote n4;
  CHECK(!rt.bars(r, out, n4, "stooq").ok);
  CHECK(n4.tried[0].find("browser check") != std::string::npos);
  t.answers.erase("https://stooq.com/q/d/l/");
  t.on("https://stooq.com/q/d/l/?s=aapl.us&i=d&d1=", 200, "Date,Open,High,Low,Close,Volume\n2024-10-04,1,2,0.5,1.5,100\n");
  FetchNote n5;
  CHECK(rt.bars(r, out, n5, "stooq", true).ok);
  CHECK_EQ(out.size(), 1u);
  // FINRA short interest: a POST query (filters in the body), oldest first
  t.on("https://api.finra.org/data/group/otcMarket/name/consolidatedShortInterest", 200,
       "[{\"settlementDate\":\"2026-11-13\",\"symbolCode\":\"GME\",\"issueName\":\"GameStop\",\"marketClassCode\":\"NYSE\","
       "\"currentShortPositionQuantity\":41054446,\"previousShortPositionQuantity\":42393750,\"changePercent\":-3.16,"
       "\"averageDailyVolumeQuantity\":5977827,\"daysToCoverQuantity\":6.87},"
       "{\"settlementDate\":\"2026-10-30\",\"symbolCode\":\"GME\",\"currentShortPositionQuantity\":42393750}]");
  Table si;
  FetchNote n6;
  CHECK(rt.table("short_interest", {{"symbol", "gme"}}, si, n6).ok);
  CHECK_EQ(si.rows.size(), 2u);
  CHECK_EQ(si.rows[0][0], std::string("2026-10-30"));
  CHECK_EQ(si.rows[1][8], std::string("6.87"));
  CHECK(t.posted.back().find("\"fieldValue\":\"GME\"") != std::string::npos);
  CHECK(t.posted.back().find("dateRangeFilters") != std::string::npos);
  CHECK(!rt.table("short_interest", {}, si, n6).ok);
  // BLS v1 with no key: oldest first, months as YYYY-MM
  t.on("https://api.bls.gov/publicAPI/v1/timeseries/data/CUUR0000SA0", 200,
       "{\"status\":\"REQUEST_SUCCEEDED\",\"Results\":{\"series\":[{\"seriesID\":\"CUUR0000SA0\",\"data\":["
       "{\"year\":\"2026\",\"period\":\"M10\",\"periodName\":\"October\",\"value\":\"337.511\",\"footnotes\":[{}]},"
       "{\"year\":\"2026\",\"period\":\"M09\",\"periodName\":\"September\",\"value\":\"336.940\",\"footnotes\":[{\"text\":\"preliminary\"}]}]}]}}");
  Table bl;
  FetchNote n7;
  CHECK(rt.table("bls_series", {{"symbol", "CUUR0000SA0"}}, bl, n7).ok);
  CHECK_EQ(bl.rows[0][0], std::string("2026-09"));
  CHECK_EQ(bl.rows[1][2], std::string("337.511"));
  CHECK_EQ(bl.rows[0][4], std::string("preliminary"));
  t.on("https://api.bls.gov/publicAPI/v1/timeseries/data/BAD", 200,
       "{\"status\":\"REQUEST_NOT_PROCESSED\",\"message\":[\"daily threshold reached\"]}");
  CHECK(!rt.table("bls_series", {{"symbol", "BAD"}}, bl, n7).ok);
}

TEST(more_sources_calendars_feeds) {
  FakeTransport t;
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  Router rt(s, h);
  // FOMC: the year panels, a projections meeting, the minutes' release
  t.on("https://www.federalreserve.gov/monetarypolicy/fomccalendars.htm", 200,
       "<h4><a id=\"1\">2026 FOMC Meetings</a></h4><div class=\"fomc-meeting__month col-xs-5\"><strong>December</strong></div>"
       "<div class=\"fomc-meeting__date col-xs-4\">8-9*</div><div class=\"col-xs-12\">Minutes: <a>HTML</a> (Released December 30, 2026)</div>"
       "<h4><a id=\"2\">2027 FOMC Meetings</a></h4><div class=\"fomc-meeting__month\"><strong>Jan/Feb</strong></div>"
       "<div class=\"fomc-meeting__date\">31-1</div>");
  Table f;
  FetchNote n;
  CHECK(rt.table("fomc_calendar", {}, f, n).ok);
  CHECK_EQ(f.rows.size(), 3u);
  CHECK_EQ(f.rows[0][0], std::string("2026-12-09"));
  CHECK_EQ(f.rows[0][2], std::string("FOMC rate decision (with projections)"));
  CHECK_EQ(f.rows[1][0], std::string("2026-12-30"));
  CHECK_EQ(f.rows[1][2], std::string("FOMC minutes"));
  CHECK_EQ(f.rows[2][0], std::string("2027-02-01"));
  CHECK(f.columns == calendar_columns());
  // BEA: the year rolls over when the month goes back; articles skipped
  t.on("https://www.bea.gov/news/schedule", 200,
       "<h2>Year 2026</h2><tr class=\"scheduled-releases-type-press\"><td headers=\"view-field-scheduled-release-date-1\">"
       "<div class=\"release-date\">December 23</div><small class=\"text-muted\">8:30 AM</small></td>"
       "<td class=\"release-title views-field\">Personal Income and Outlays, November 2026 </td></tr>"
       "<tr class=\"scheduled-releases-type-article\"><td><div class=\"release-date\">December 24</div></td>"
       "<td class=\"release-title\">An article</td></tr>"
       "<tr class=\"scheduled-releases-type-press\"><td><div class=\"release-date\">January 29</div>"
       "<small class=\"text-muted\">10:00 AM</small></td><td class=\"release-title\">GDP (Advance Estimate), 4th Quarter 2026</td></tr>");
  Table b;
  CHECK(rt.table("bea_calendar", {}, b, n).ok);
  CHECK_EQ(b.rows.size(), 2u);
  CHECK_EQ(b.rows[0][0], std::string("2026-12-23"));
  CHECK_EQ(b.rows[0][1], std::string("08:30"));
  CHECK_EQ(b.rows[0][4], std::string("high"));
  CHECK_EQ(b.rows[1][0], std::string("2027-01-29"));
  CHECK_EQ(b.rows[1][1], std::string("10:00"));
  // BEA tables need the UserID: no key, no request
  std::size_t before = t.urls.size();
  CHECK(!rt.table("bea_table", {{"symbol", "T10101"}}, b, n).ok);
  CHECK_EQ(t.urls.size(), before);
  // Census calendar
  t.on("https://www.census.gov/economic-indicators/calendar-listview.html", 200,
       "<tr height=\"20\"><td height=\"20\">Advance Monthly Sales for Retail and Food Services</td>"
       "<td sorttable_customkey=\"202701150830\">January 15</td><td>8:30 AM</td><td>December 2026</td></tr>");
  Table c;
  CHECK(rt.table("census_calendar", {}, c, n).ok);
  CHECK_EQ(c.rows.size(), 1u);
  CHECK_EQ(c.rows[0][0], std::string("2027-01-15"));
  CHECK_EQ(c.rows[0][4], std::string("high"));
  CHECK_EQ(c.rows[0][5], std::string("December 2026"));
  // Nasdaq trade halts
  t.on("https://www.nasdaqtrader.com/rss.aspx?feed=tradehalts", 200,
       "<rss><channel><item><title>VAI</title><pubDate>Tue, 08 Dec 2026 05:00:00 GMT</pubDate>"
       "<ndaq:HaltDate>12/08/2026</ndaq:HaltDate><ndaq:HaltTime>15:56:07.706</ndaq:HaltTime><ndaq:IssueSymbol>VAI</ndaq:IssueSymbol>"
       "<ndaq:IssueName>Valor Energy</ndaq:IssueName><ndaq:Market>NASDAQ</ndaq:Market><ndaq:ReasonCode>LUDP</ndaq:ReasonCode>"
       "<ndaq:ResumptionDate>12/08/2026</ndaq:ResumptionDate><ndaq:ResumptionQuoteTime>15:56:07</ndaq:ResumptionQuoteTime>"
       "<ndaq:ResumptionTradeTime>16:00:00</ndaq:ResumptionTradeTime></item></channel></rss>");
  Table hl;
  CHECK(rt.table("halts", {}, hl, n).ok);
  CHECK_EQ(hl.rows.size(), 1u);
  CHECK_EQ(hl.rows[0][0], std::string("2026-12-08"));
  CHECK_EQ(hl.rows[0][2], std::string("VAI"));
  CHECK_EQ(hl.rows[0][5], std::string("LUDP"));
  // A company's Atom feed by URL; an unknown feed name refused
  t.on("https://ir.example.com/feed.atom", 200,
       "<?xml version=\"1.0\"?><feed xmlns=\"http://www.w3.org/2005/Atom\"><entry><title>Q4 results date set</title>"
       "<link href=\"https://ir.example.com/news/1\"/><updated>2026-12-08T09:00:00-05:00</updated></entry></feed>");
  Table at;
  CHECK(rt.table("rss", {{"url", "https://ir.example.com/feed.atom"}, {"symbol", "EXM"}}, at, n).ok);
  CHECK_EQ(at.rows.size(), 1u);
  CHECK_EQ(at.rows[0][0], std::to_string(1796738400LL));   // 14:00 UTC
  CHECK_EQ(at.rows[0][1], std::string("EXM"));
  CHECK_EQ(at.rows[0][3], std::string("https://ir.example.com/news/1"));
  CHECK(!rt.table("rss", {{"feed", "nope"}}, at, n).ok);
  // SEC XBRL: each concept's latest value, or one concept's history
  s.find("sec_edgar")->config().polite.user_agent = "Test Person test@example.com";
  t.on("https://www.sec.gov/files/company_tickers.json", 200, "{\"0\":{\"cik_str\":320193,\"ticker\":\"AAPL\",\"title\":\"Apple Inc.\"}}");
  t.on("https://data.sec.gov/api/xbrl/companyfacts/CIK0000320193.json", 200,
       "{\"facts\":{\"us-gaap\":{\"Revenues\":{\"label\":\"Revenues\",\"units\":{\"USD\":["
       "{\"end\":\"2025-09-27\",\"val\":416161000000,\"fy\":2025,\"fp\":\"FY\",\"form\":\"10-K\",\"filed\":\"2025-10-31\"},"
       "{\"end\":\"2024-09-28\",\"val\":391035000000,\"fy\":2024,\"fp\":\"FY\",\"form\":\"10-K\",\"filed\":\"2024-11-01\"}]}}}}}");
  Table fa;
  CHECK(rt.table("company_facts", {{"symbol", "AAPL"}}, fa, n).ok);
  CHECK_EQ(fa.rows.size(), 1u);
  CHECK_EQ(fa.rows[0][3], std::string("2025-09-27"));
  CHECK_EQ(fa.rows[0][4], std::string("416161000000"));
  t.on("https://data.sec.gov/api/xbrl/companyconcept/CIK0000320193/us-gaap/Revenues.json", 200,
       "{\"taxonomy\":\"us-gaap\",\"tag\":\"Revenues\",\"label\":\"Revenues\",\"units\":{\"USD\":["
       "{\"end\":\"2025-09-27\",\"val\":416161000000,\"form\":\"10-K\",\"filed\":\"2025-10-31\"},"
       "{\"end\":\"2024-09-28\",\"val\":391035000000,\"form\":\"10-K\",\"filed\":\"2024-11-01\"}]}}");
  CHECK(rt.table("company_facts", {{"symbol", "AAPL"}, {"concept", "Revenues"}}, fa, n).ok);
  CHECK_EQ(fa.rows.size(), 2u);
  CHECK_EQ(fa.rows[0][3], std::string("2024-09-28"));
  CHECK(!rt.table("company_facts", {{"symbol", "AAPL"}, {"concept", "../x"}}, fa, n).ok);
  // EDGAR sends null for some fields (a label, a period): read as empty, never a crash
  t.on("https://data.sec.gov/api/xbrl/companyconcept/CIK0000320193/us-gaap/EarningsPerShareDiluted.json", 200,
       "{\"taxonomy\":\"us-gaap\",\"tag\":\"EarningsPerShareDiluted\",\"label\":null,\"units\":{\"USD/shares\":["
       "{\"end\":\"2025-09-27\",\"val\":7.46,\"fy\":2025,\"fp\":\"FY\",\"form\":\"10-K\",\"filed\":\"2025-10-31\"},"
       "{\"end\":\"2025-06-28\",\"val\":1.57,\"fy\":null,\"fp\":null,\"form\":\"10-Q\",\"filed\":null}]}}");
  CHECK(rt.table("company_facts", {{"symbol", "AAPL"}, {"concept", "us-gaap:EarningsPerShareDiluted"}}, fa, n).ok);
  CHECK_EQ(fa.rows.size(), 2u);
  CHECK_EQ(fa.rows[1][4], std::string("7.46"));
  CHECK_EQ(fa.rows[0][7], std::string());
  CHECK_EQ(fa.rows[0][9], std::string());
}

TEST(more_sources_keyed_made_up_keys) {
  FakeTransport t;
  Sources s("");
  std::string err;
  CHECK(s.load(err));
  quick(s);
  Http h(t);
  h.set_sleeper([](int) {});
  Router rt(s, h);
  BarRequest r;
  r.symbol = "AAPL";
  r.interval = "1d";
  r.from = 20000 * 86400LL;
  r.to = 20003 * 86400LL;
  // no reader: every keyed one is skipped with no request
  for(const char *name : {"tiingo", "twelvedata", "massive", "fmp"}) {
    std::vector<Bar> out;
    FetchNote n;
    CHECK(!rt.bars(r, out, n, name).ok);
  }
  CHECK(t.urls.empty());
  s.set_keys([&](const std::string &rec, const std::string &field, std::string &v) {
    if(field != "password") return false;
    v = "MADEUP-" + rec;
    return true;
  });
  // Tiingo: the key in a header
  t.on("https://api.tiingo.com/tiingo/daily/aapl/prices", 200,
       "[{\"date\":\"2024-10-04T00:00:00.000Z\",\"open\":1,\"high\":2,\"low\":0.5,\"close\":1.5,\"volume\":10}]");
  std::vector<Bar> out;
  FetchNote n;
  CHECK(rt.bars(r, out, n, "tiingo").ok);
  CHECK_EQ(out.size(), 1u);
  CHECK_EQ(out[0].t, 20000 * 86400LL);
  CHECK(t.urls.back().find("MADEUP") == std::string::npos);
  CHECK_EQ(g_headers.back()[0].second, std::string("Token MADEUP-tiingo"));
  // Twelve Data: BTC-USD -> BTC/USD, the key in a header; an error answer says why
  t.on("https://api.twelvedata.com/time_series?symbol=BTC%2FUSD", 200,
       "{\"status\":\"ok\",\"values\":[{\"datetime\":\"2024-10-05\",\"open\":\"2\",\"high\":\"3\",\"low\":\"1\",\"close\":\"2.5\",\"volume\":\"7\"},"
       "{\"datetime\":\"2024-10-04\",\"open\":\"1\",\"high\":\"2\",\"low\":\"0.5\",\"close\":\"1.5\",\"volume\":\"5\"}]}");
  BarRequest c = r;
  c.symbol = "BTC-USD";
  out.clear();
  CHECK(rt.bars(c, out, n, "twelvedata").ok);
  CHECK_EQ(out.size(), 2u);
  CHECK_EQ(out[0].c, 1.5);   // oldest first
  CHECK(t.urls.back().find("MADEUP") == std::string::npos);
  t.on("https://api.twelvedata.com/time_series?symbol=AAPL", 200, "{\"status\":\"error\",\"code\":429,\"message\":\"run out of credits\"}");
  out.clear();
  FetchNote n2;
  CHECK(!rt.bars(r, out, n2, "twelvedata").ok);
  CHECK(n2.tried[0].find("run out of credits") != std::string::npos);
  // Massive: crypto as X:BTCUSD, millisecond times, next_url followed on its own host only
  t.on("https://api.massive.com/v2/aggs/ticker/X%3ABTCUSD/range/1/day/", 200,
       "{\"status\":\"OK\",\"results\":[{\"t\":1728000000000,\"o\":1,\"h\":2,\"l\":0.5,\"c\":1.5,\"v\":3}],"
       "\"next_url\":\"https://api.massive.com/v2/aggs/ticker/X:BTCUSD/range/1/day/c2\"}");
  t.on("https://api.massive.com/v2/aggs/ticker/X:BTCUSD/range/1/day/c2", 200,
       "{\"status\":\"OK\",\"results\":[{\"t\":1728086400000,\"o\":2,\"h\":3,\"l\":1,\"c\":2.5,\"v\":4}],"
       "\"next_url\":\"https://elsewhere.example.com/steal\"}");
  out.clear();
  CHECK(rt.bars(c, out, n, "massive").ok);
  CHECK_EQ(out.size(), 2u);
  CHECK(t.urls.back().find("elsewhere") == std::string::npos);
  CHECK_EQ(g_headers.back()[0].second, std::string("Bearer MADEUP-massive"));
  // FMP: the key in the query, never in an error
  t.on("https://financialmodelingprep.com/stable/historical-price-eod/full", 401, "");
  out.clear();
  FetchNote n3;
  CHECK(!rt.bars(r, out, n3, "fmp").ok);
  for(const auto &why : n3.tried) CHECK(why.find("MADEUP") == std::string::npos);
  t.on("https://financialmodelingprep.com/stable/earnings-calendar", 200,
       "[{\"symbol\":\"NVDA\",\"date\":\"2026-12-10\",\"epsEstimated\":0.8,\"revenueEstimated\":3.5e10},"
       "{\"symbol\":\"AAPL\",\"date\":\"2026-12-09\",\"epsEstimated\":1.5}]");
  Table e;
  FetchNote n4;
  CHECK(rt.table("earnings", {{"symbol", "nvda"}}, e, n4, "fmp").ok);
  CHECK_EQ(e.rows.size(), 1u);
  CHECK_EQ(e.rows[0][3], std::string("0.8"));
  // Alpha Vantage: the rate-limit note is an error; old ranges are not on the free plan
  r.from = (std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count() / 86400 - 10) * 86400;
  r.to = r.from + 5 * 86400;
  t.on("https://www.alphavantage.co/query?function=TIME_SERIES_DAILY", 200,
       "{\"Information\":\"We have detected your API key as MADE and our standard API rate limit is 25 requests per day.\"}");
  out.clear();
  FetchNote n5;
  CHECK(!rt.bars(r, out, n5, "alphavantage").ok);
  CHECK(n5.tried[0].find("25 requests per day") != std::string::npos);
  r.from = 20000 * 86400LL;
  FetchNote n6;
  CHECK(!rt.bars(r, out, n6, "alphavantage").ok);
  CHECK(n6.tried[0].find("latest 100 days") != std::string::npos);
  // BLS with a key: v2, the key only in the query
  t.on("https://api.bls.gov/publicAPI/v2/timeseries/data/LNS14000000", 500, "");
  Table bl;
  FetchNote n7;
  Status st = rt.table("bls_series", {{"symbol", "LNS14000000"}}, bl, n7);
  CHECK(!st.ok);
  CHECK(st.error.find("MADEUP") == std::string::npos);
  CHECK(t.urls.back().find("/v2/") != std::string::npos);
  // CoinGecko with a demo key: the header
  t.on("https://api.coingecko.com/api/v3/coins/markets", 200, "[]");
  Table cg;
  CHECK(rt.table("crypto_markets", {}, cg, n7).ok);
  CHECK_EQ(g_headers.back()[0].first, std::string("x-cg-demo-api-key"));
}


// A server replayed: what the client sends is kept, what the server says comes in the chunks given
struct FakeStream : ByteStream {
  std::vector<std::string> chunks;   // the server's bytes, one read each
  std::string sent;
  std::size_t at = 0;
  bool closed = false;
  bool connect(const std::string &host, int port, int, std::string &error) override {
    if(host == "down.example") {
      error = host + ": refused";
      return false;
    }
    (void)port;
    return true;
  }
  bool send(const std::string &b) override {
    sent += b;
    return true;
  }
  int read(std::string &out, std::size_t) override {
    if(at >= chunks.size()) {
      out.clear();
      return closed ? -1 : 0;
    }
    out = chunks[at++];
    return static_cast<int>(out.size());
  }
  void close() override { closed = true; }
};

// A frame as a server sends it (not masked)
static std::string server_frame(int op, const std::string &p, bool fin = true) {
  std::string f;
  f += static_cast<char>((fin ? 0x80 : 0) | op);
  if(p.size() < 126) {
    f += static_cast<char>(p.size());
  } else {
    f += static_cast<char>(126);
    f += static_cast<char>((p.size() >> 8) & 0xff);
    f += static_cast<char>(p.size() & 0xff);
  }
  return f + p;
}

TEST(websocket_frames_and_handshake) {
  // SHA-1 and the RFC 6455 handshake example
  auto hex = [](const std::string &b) {
    static const char *d = "0123456789abcdef";
    std::string o;
    for(unsigned char c : b) {
      o += d[c >> 4];
      o += d[c & 15];
    }
    return o;
  };
  CHECK_EQ(hex(sha1("abc")), std::string("a9993e364706816aba3e25717850c26c9cd0d89d"));
  CHECK_EQ(hex(sha1("")), std::string("da39a3ee5e6b4b0d3255bfef95601890afd80709"));
  CHECK_EQ(hex(sha1(std::string(1000, 'a'))), std::string("291e9a6c66994949b57ba5e650361e98fc36b1ba"));
  CHECK_EQ(ws_accept("dGhlIHNhbXBsZSBub25jZQ=="), std::string("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="));
  // a client frame: masked; the RFC's "Hello" example
  const unsigned char mk[4] = {0x37, 0xfa, 0x21, 0x3d};
  CHECK_EQ(hex(ws_frame(1, "Hello", mk)), std::string("818537fa213d7f9f4d5158"));
  CHECK_EQ(ws_frame(1, std::string(300, 'x'), mk).size(), 2u + 2u + 4u + 300u);
  // the parser: a fragmented text, a ping between the fragments, a 126-length frame, split anywhere
  WsParser p;
  std::string all = server_frame(1, "Hel", false) + server_frame(9, "pp") + server_frame(0, "lo") + server_frame(1, std::string(200, 'y'));
  WsMessage m;
  std::string err;
  for(char c : all) p.feed(std::string(1, c));
  CHECK(p.next(m, err) && m.opcode == 9 && m.payload == "pp");
  CHECK(p.next(m, err) && m.opcode == 1 && m.payload == "Hello");
  CHECK(p.next(m, err) && m.payload.size() == 200u);
  CHECK(!p.next(m, err) && err.empty());
  WsParser bad;
  bad.feed(server_frame(0, "x"));
  CHECK(!bad.next(m, err) && err.find("continuation") != std::string::npos);
  WsUrl u;
  CHECK(parse_ws_url("wss://ws-feed.exchange.coinbase.com", u) && u.host == "ws-feed.exchange.coinbase.com" && u.path == "/" && u.port == 443);
  CHECK(parse_ws_url("wss://stream.data.alpaca.markets:8443/v2/iex", u) && u.port == 8443 && u.path == "/v2/iex");
  CHECK(!parse_ws_url("ws://plain.example/", u));
  // the client: the handshake (the key fixed: the RFC's), a message in the same read as the 101, a ping answered
  {
    auto stream = std::unique_ptr<FakeStream>(new FakeStream());
    FakeStream *f = stream.get();
    f->chunks = {"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: "
                 "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n" + server_frame(1, "first"),
                 server_frame(9, "hb") + server_frame(1, "second"), server_frame(8, std::string("\x03\xe8", 2) + "bye")};
    WsClient c(std::move(stream));
    c.set_key("dGhlIHNhbXBsZSBub25jZQ==");
    c.set_mask(mk);
    CHECK(c.open("wss://feed.example/ws", {{"X-Test", "1"}}, "ott_test", 5, err));
    CHECK(f->sent.find("GET /ws HTTP/1.1\r\nHost: feed.example\r\n") == 0);
    CHECK(f->sent.find("Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n") != std::string::npos);
    CHECK(f->sent.find("X-Test: 1\r\n") != std::string::npos);
    std::string text;
    CHECK_EQ(c.receive(text, err), 1);
    CHECK_EQ(text, std::string("first"));
    f->sent.clear();
    CHECK_EQ(c.receive(text, err), 1);
    CHECK_EQ(text, std::string("second"));
    CHECK_EQ(f->sent, ws_frame(10, "hb", mk));   // the pong
    CHECK(c.send_text("sub"));
    CHECK_EQ(c.receive(text, err), -1);
    CHECK(err.find("1000 bye") != std::string::npos);
    CHECK(!c.is_open());
  }
  {  // a wrong accept, a 200, a refused connect
    auto stream = std::unique_ptr<FakeStream>(new FakeStream());
    stream->chunks = {"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nSec-WebSocket-Accept: AAAA\r\n\r\n"};
    WsClient c(std::move(stream));
    CHECK(!c.open("wss://feed.example/", {}, "ott_test", 5, err) && err.find("Sec-WebSocket-Accept") != std::string::npos);
    auto f2 = std::unique_ptr<FakeStream>(new FakeStream());
    f2->chunks = {"HTTP/1.1 200 OK\r\nContent-Length: 0\r\n\r\n"};
    WsClient c2(std::move(f2));
    CHECK(!c2.open("wss://feed.example/", {}, "ott_test", 5, err) && err.find("did not switch") != std::string::npos);
    WsClient c3(std::unique_ptr<ByteStream>(new FakeStream()));
    CHECK(!c3.open("wss://down.example/", {}, "ott_test", 5, err) && err.find("refused") != std::string::npos);
  }
}

TEST(feed_messages) {
  std::vector<FeedQuote> q;
  std::string st;
  CHECK_EQ(coinbase_subscribe({"BTC-USD", "ETH-USD"}), std::string(R"({"channels":["ticker"],"product_ids":["BTC-USD","ETH-USD"],"type":"subscribe"})"));
  CHECK(parse_coinbase_message(R"({"type":"subscriptions","channels":[{"name":"ticker","product_ids":["BTC-USD"]}]})", q, st));
  CHECK_EQ(st, std::string("subscribed"));
  CHECK(parse_coinbase_message(
      R"({"type":"ticker","sequence":1,"product_id":"BTC-USD","price":"97123.45","volume_24h":"8123.5","best_bid":"97123.40","best_bid_size":"0.5","best_ask":"97123.46","best_ask_size":"1.25","side":"sell","time":"2026-12-09T15:30:00.123456Z","trade_id":9,"last_size":"0.01"})",
      q, st));
  CHECK_EQ(q.size(), 1u);
  CHECK_EQ(q[0].symbol, std::string("BTC-USD"));
  CHECK_EQ(q[0].bid, 97123.40);
  CHECK_EQ(q[0].ask, 97123.46);
  CHECK_EQ(q[0].last, 97123.45);
  CHECK_EQ(q[0].aggressor, 'S');
  CHECK_EQ(q[0].t_ns % 1000000000LL, 123456000LL);
  CHECK(parse_coinbase_message(R"({"type":"error","message":"Failed to subscribe","reason":"NOPE-USD is not a valid product"})", q, st));
  CHECK(st.find("error: Failed to subscribe") == 0);
  CHECK(!parse_coinbase_message("not json", q, st));
  // Alpaca: the auth message holds the key it is given; quotes and trades in one message
  CHECK(alpaca_auth("ID", "SECRET").find(R"("secret":"SECRET")") != std::string::npos);
  CHECK_EQ(alpaca_subscribe({"AAPL"}), std::string(R"({"action":"subscribe","quotes":["AAPL"],"trades":["AAPL"]})"));
  q.clear();
  CHECK(parse_alpaca_message(R"([{"T":"success","msg":"authenticated"}])", q, st) && st == "authenticated");
  CHECK(parse_alpaca_message(R"([{"T":"subscription","trades":["AAPL"],"quotes":["AAPL"]}])", q, st) && st == "subscribed");
  CHECK(parse_alpaca_message(R"([{"T":"error","code":406,"msg":"connection limit exceeded"}])", q, st));
  CHECK_EQ(st, std::string("error: 406 connection limit exceeded"));
  CHECK(parse_alpaca_message(
      R"([{"T":"q","S":"AAPL","bx":"V","bp":190.1,"bs":3,"ax":"V","ap":190.2,"as":2,"t":"2026-12-09T15:30:01.5Z","c":["R"],"z":"C"},{"T":"t","S":"AAPL","i":1,"x":"V","p":190.2,"s":100,"t":"2026-12-09T15:30:02Z","c":["@"],"z":"C"}])",
      q, st));
  CHECK_EQ(q.size(), 2u);
  FeedQuote m;
  merge_quote(m, q[0]);
  merge_quote(m, q[1]);
  CHECK_EQ(m.bid, 190.1);
  CHECK_EQ(m.ask, 190.2);
  CHECK_EQ(m.last, 190.2);
  CHECK_EQ(m.aggressor, 'B');   // at the ask
  CHECK_EQ(m.last_size, 100.0);
  // an option chain's rows
  Table t;
  t.columns = option_chain_columns();
  std::vector<std::string> row(t.columns.size());
  for(std::size_t i = 0; i < t.columns.size(); i++) {
    if(t.columns[i] == "option") row[i] = "SPY261218C00600000";
    if(t.columns[i] == "bid") row[i] = "12.5";
    if(t.columns[i] == "ask") row[i] = "12.9";
    if(t.columns[i] == "open_interest") row[i] = "4000";
  }
  t.rows = {row};
  auto oq = chain_quotes(t, 5);
  CHECK_EQ(oq.size(), 1u);
  CHECK(oq[0].option && oq[0].symbol == "SPY261218C00600000" && oq[0].ask == 12.9 && oq[0].open_interest == 4000 && oq[0].volume < 0);
}

int main() { return ooa_test::run_all(); }
