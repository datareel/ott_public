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
// The scan methods' parity with their sources. CIP indicators: automate/tests/fixtures/cip_indicators.tsv was made
// by oca_prod's own indicators.h (automate/tests/parity/cip_indicators_gen.cpp); OTT's copies must give the same
// numbers on every bar (the same double; 1e-12 relative allowed for another compiler). CIP signals: the same
// cases through both (automate/tests/parity/cip_signals_case.h), every row equal character for character. CIP
// day trades: the whole coin rows, block levels and the day trade list of those cases, line for line. CIP
// universe: the snapshot, the universe, the gainers and records.h's UTC text (OTT's rewrite), line for line. CIP
// run: every report file, the failures and the log of oca_prod's run() on a made-up market (cip_run_case.h), byte
// for byte; and the live source's parsing through cpp/ott_data (a fake transport) equal to OCA's client's. SIP
// run: every stage file and CSV file of osa_prod's own osa_sip_run on a made-up inputs folder (sip_run_case.h,
// written to the system's scratch folder), byte for byte.
// Usage: test_scans FIXTURE_DIR
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "test_main.h"
#include "technicals.h"
#include "cip_signals_case.h"
#include "cip_universe_case.h"
#include "cip_market.h"
#include "cip_run_case.h"
#include "platform.h"
#include "sip_inputs.h"
#include "sip_run.h"
#include "sip_run_case.h"
#include "tam_run.h"
#include "tam_case.h"
#include "fam_run.h"
#include "fam_case.h"
#include "fam_fund_case.h"
#include "cone_run.h"
#include "cone_case.h"
#include "hold_cone.h"
#include "hold_cone_case.h"
#include "patterns_case.h"
#include "options_case.h"
#include "options_plan.h"
#include "news_case.h"
#include "news_run.h"

namespace {
std::string g_fixtures;

bool same(double a, double b) {
  if(std::isnan(a) || std::isnan(b)) return std::isnan(a) && std::isnan(b);
  return a == b || std::fabs(a - b) <= 1e-12 * std::max(std::fabs(a), std::fabs(b));
}
double num(const std::string &s) { return s == "nan" ? std::nan("") : std::strtod(s.c_str(), nullptr); }
}  // namespace

TEST(cip_indicators_match_oca_prod) {
  std::ifstream in(g_fixtures + "/cip_indicators.tsv");
  CHECK(in.good());
  std::vector<std::vector<std::string>> bars, days;
  std::string line;
  while(std::getline(in, line)) {
    if(line.empty() || line[0] == '#') continue;
    std::vector<std::string> f;
    std::stringstream ss(line);
    std::string x;
    while(std::getline(ss, x, '\t')) f.push_back(x);
    (f[0] == "bar" ? bars : days).push_back(f);
  }
  CHECK_EQ(bars.size(), 1500u);
  std::vector<ott::data::Bar> in_bars;
  for(const auto &f : bars)
    in_bars.push_back(ott::data::Bar{std::stoll(f[1]), num(f[2]), num(f[3]), num(f[4]), num(f[5]), num(f[6])});
  oca::cip::Frame a = ott::scans::technicals(in_bars, true), b = ott::scans::technicals(in_bars, false);
  int bad = 0;
  for(std::size_t i = 0; i < bars.size(); i++) {
    const auto &f = bars[i];
    if(a.et_day(i) != std::stoll(f[7])) bad++;
    const double got[] = {a.sma50[i], a.sma200[i], a.ema9[i], a.ema20[i], a.vwap[i], a.psar[i]};
    for(int k = 0; k < 6; k++)
      if(!same(got[k], num(f[8 + k]))) {
        if(bad < 5) std::printf("  bar %zu column %d: %.17g, oca_prod %s\n", i, 8 + k, got[k], f[8 + k].c_str());
        bad++;
      }
    if(a.sar_trend[i] != std::stoi(f[14])) bad++;
    const double got2[] = {a.macd[i], a.macd_signal[i], a.macd_hist[i], a.rsi14[i], a.adx14[i],
                           a.plus_di[i], a.minus_di[i], a.atr14[i], b.vwap[i]};
    for(int k = 0; k < 9; k++)
      if(!same(got2[k], num(f[15 + k]))) {
        if(bad < 5) std::printf("  bar %zu column %d: %.17g, oca_prod %s\n", i, 15 + k, got2[k], f[15 + k].c_str());
        bad++;
      }
  }
  CHECK_EQ(bad, 0);
  oca::cip::Daily d = oca::cip::daily_bars(a);
  CHECK_EQ(d.size(), days.size());
  for(std::size_t i = 0; i < d.size() && i < days.size(); i++) {
    const auto &f = days[i];
    if(d.day[i] != std::stoll(f[1])) bad++;
    const double got[] = {d.open[i], d.high[i], d.low[i], d.close[i], d.volume[i], d.bars[i]};
    for(int k = 0; k < 6; k++)
      if(!same(got[k], num(f[2 + k]))) {
        if(bad < 5) std::printf("  day %s field %d: %.17g, oca_prod %s\n", f[1].c_str(), k, got[k], f[2 + k].c_str());
        bad++;
      }
  }
  CHECK_EQ(bad, 0);
  // the 2026-11-01 change: Eastern day 2026-11-01 has 25 hourly bars
  bool saw25 = false;
  for(std::size_t i = 0; i < d.size(); i++)
    if(d.bars[i] == 25) saw25 = true;
  CHECK(saw25);
}

// CIP signals: the same cases through OTT's copies; every row must be oca_prod's, character for character
TEST(cip_signals_match_oca_prod) {
  std::ifstream in(g_fixtures + "/cip_signals.tsv");
  CHECK(in.good());
  std::vector<std::string> want;
  std::string line;
  while(std::getline(in, line))
    if(!line.empty() && line[0] != '#') want.push_back(line);
  auto cases = parity::cip_cases();
  CHECK_EQ(want.size(), cases.size());
  oca::cip::Settings st;
  int bad = 0;
  for(std::size_t k = 0; k < cases.size() && k < want.size(); k++) {
    const auto &cs = cases[k];
    ott::scans::CipCoin c = ott::scans::cip_signals(cs.product, cs.bars, cs.snap, st, cs.now);
    std::string got = std::to_string(k) + "\t" + cs.product + "\t" + std::to_string(cs.now) + "\t" + c.status.state + "\t" +
                      c.row.dumps();
    if(got != want[k]) {
      if(bad < 2) {
        std::size_t at = 0;
        while(at < got.size() && at < want[k].size() && got[at] == want[k][at]) at++;
        std::printf("  case %zu differs at %zu: OTT ...%s\n  oca_prod ...%s\n", k, at, got.substr(at, 80).c_str(),
                    want[k].substr(at, 80).c_str());
      }
      bad++;
    }
  }
  CHECK_EQ(bad, 0);
}

// CIP day trades: every coin's whole row and block levels, then the day trade list, line for line
TEST(cip_daytrade_match_oca_prod) {
  std::ifstream in(g_fixtures + "/cip_daytrade.tsv");
  CHECK(in.good());
  std::stringstream want;
  std::string line;
  while(std::getline(in, line))
    if(!line.empty() && line[0] != '#') want << line << "\n";
  std::string got = parity::cip_daytrade_text();
  std::string w = want.str();
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  oca_prod ...%s\n", at, got.substr(at, 100).c_str(), w.substr(at, 100).c_str());
  }
  CHECK(got == w);
  CHECK(w.find("\nkeep\t") != std::string::npos);   // the list is not empty
}

// CIP universe: the snapshot, both universes, the gainers and the UTC text, line for line
TEST(cip_universe_match_oca_prod) {
  std::ifstream in(g_fixtures + "/cip_universe.tsv");
  CHECK(in.good());
  std::stringstream want;
  std::string line;
  while(std::getline(in, line))
    if(!line.empty() && line[0] != '#') want << line << "\n";
  std::string got = parity::cip_universe_text(), w = want.str();
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  oca_prod ...%s\n", at, got.substr(at, 100).c_str(), w.substr(at, 100).c_str());
  }
  CHECK(got == w);
}

// CIP run: OTT's cip_run() on the made-up market against oca_prod's run(): every file, the failures, the log
namespace {
struct CaseSource : ott::scans::CipSource {
  oca::providers::Coinbase cb{parity::cip_run_get()};
  CaseSource() { cb.now = []() { return parity::kCipRunNow; }; }
  std::vector<oca::py::Row> products() override { return cb.products("USD"); }
  std::vector<oca::py::Row> candles(const std::string &product, int) override {
    auto rows = parity::cip_run_candles(product);
    if(rows.empty()) throw std::runtime_error(product + " candles: no data");
    return rows;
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
    out = parity::cip_run_fear_greed();
    return true;
  }
};

std::string read_fixture(const std::string &name) {
  std::ifstream in(g_fixtures + "/" + name);
  std::stringstream want;
  std::string line;
  while(std::getline(in, line))
    if(line.empty() || line[0] != '#') want << line << "\n";
  return want.str();
}
}  // namespace

TEST(cip_run_match_oca_prod) {
  oca::cip::Settings st;
  parity::cip_run_settings(st.candidates);
  CaseSource src;
  std::vector<std::string> log;
  auto r = ott::scans::cip_run(parity::cip_run_products_asked(), st, src, parity::kCipRunNow,
                               [&](const std::string &m) { log.push_back(m); });
  std::string got = parity::cip_run_report(r.files, r.failed, log, r.universe, r.analyzed);
  std::string w = read_fixture("cip_run.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  oca_prod ...%s\n", at, got.substr(at, 100).c_str(), w.substr(at, 100).c_str());
  }
  CHECK(got == w);
  CHECK(r.daytrade.size() >= 3);
  CHECK(r.files.count("cip_universe.csv") == 1);
}

// The live source: OCA's client over cpp/ott_data's coinbase_market and alternative_me (a fake transport)
namespace {
struct FakeNet : ott::data::Transport {
  std::vector<std::string> urls;
  ott::data::HttpResponse get(const ott::data::HttpRequest &req) override {
    urls.push_back(req.url);
    ott::data::HttpResponse r;
    r.status = 200;
    auto q = req.url.find("product_id=");
    if(req.url.find("/products?") != std::string::npos) r.body = parity::cip_run_products().dump();
    else if(q != std::string::npos) {
      std::string pid = req.url.substr(q + 11);
      pid = pid.substr(0, pid.find('&'));
      if(pid == "C3-USD") r.status = 404;
      else r.body = parity::cip_run_book(pid).dump();
    } else if(req.url.find("/fng/") != std::string::npos)
      r.body = R"({"name":"Fear and Greed Index","data":[{"value":"61","value_classification":"Greed","timestamp":"1796688000","time_until_update":"3600"}]})";
    else r.status = 404;
    return r;
  }
};
}  // namespace

TEST(cip_live_source_reads_like_oca) {
  ott::data::Sources s("this/folder/does/not/exist");
  std::string err;
  CHECK(s.load(err));
  FakeNet net;
  ott::data::Http http(net);
  http.set_sleeper([](int) {});
  ott::data::Router rt(s, http, nullptr);
  ott::scans::LiveCipSource live(rt, {"USD"}, parity::kCipRunNow);
  CaseSource ref;
  auto a = live.products(), b = ref.products();
  CHECK(a.size() == b.size() && !a.empty());
  for(std::size_t i = 0; i < a.size() && i < b.size(); i++) CHECK(a[i].dumps() == b[i].dumps());
  oca::py::Row x, y;
  std::string e1, e2;
  CHECK(live.book("C0-USD", x, e1) && ref.book("C0-USD", y, e2));
  CHECK(x.dumps() == y.dumps());
  CHECK(!live.book("C3-USD", x, e1) && !e1.empty());
  oca::py::Row fg;
  CHECK(live.fear_greed(fg));
  CHECK(fg.dumps() == parity::cip_run_fear_greed().dumps());
  for(const auto &u : net.urls) CHECK(u.rfind("https://api.coinbase.com/api/v3/brokerage/market/", 0) == 0 ||
                                      u.rfind("https://api.alternative.me/fng/", 0) == 0);
}

// SIP run: OTT's sip_run() on the made-up inputs folder against osa_prod's osa_sip_run --stage csv
TEST(sip_run_match_osa_prod) {
  std::string dir = ott::platform::path_join(ott::platform::temp_dir(), "ott_test_sip_run_inputs");
  std::error_code ec;
  std::filesystem::remove_all(std::filesystem::u8path(dir), ec);
  CHECK(parity::write_sip_run_case(dir));
  auto r = ott::scans::sip_run(dir);
  CHECK(r.ok);
  std::string got = parity::sip_run_report(r.files), w = read_fixture("sip_run.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 120).c_str(), w.substr(at, 120).c_str());
  }
  CHECK(got == w);
  CHECK(!r.daytrade.empty());
  std::filesystem::remove_all(std::filesystem::u8path(dir), ec);
}

// SIP inputs gather: made-up bars -> the run inputs folder -> the run reads it
TEST(sip_gather_from_bars) {
  using ott::data::Bar;
  // 2026-12-08 15:00 ET = 20:00 UTC
  const std::int64_t now = 1796760000;
  const std::int64_t day0 = now / 86400 * 86400 - 300 * 86400;   // UTC midnight, 300 days before
  auto make = [&](double start, double drift, double vol, double last_jump, std::vector<Bar> &d, std::vector<Bar> &m) {
    double c = start;
    for(int i = 0; i <= 300; i++) {
      std::int64_t t = day0 + (std::int64_t)i * 86400;
      int wd = (int)(((t / 86400) + 4) % 7);   // 0 = Sunday
      if(i < 300 && (wd == 0 || wd == 6)) continue;
      double o = c * (1 + (i % 3 - 1) * 0.004);
      double nc = (i == 300 ? o * (1 + last_jump) : o * (1 + drift + ((i * 7) % 5 - 2) * 0.006));
      d.push_back({t, o, std::max(o, nc) * 1.01, std::min(o, nc) * 0.99, nc, vol * (i == 300 ? 2.5 : 1.0 + (i % 4) * 0.1)});
      c = nc;
    }
    // today's 5 minute bars from 9:30 ET (14:30 UTC) to 15:00 ET
    // the open to the close in 66 steps, a little noise
    double p = d.back().o, step = (d.back().c - d.back().o) / 66;
    for(std::int64_t t = now - 5 * 3600 - 30 * 60; t < now; t += 300) {
      double np = p + step + (((t / 300) % 3) - 1) * 0.0005 * p;
      m.push_back({t, p, std::max(p, np) * 1.001, std::min(p, np) * 0.999, np, vol / 60});
      p = np;
    }
  };
  std::map<std::string, std::pair<std::vector<Bar>, std::vector<Bar>>> mk;
  make(40, 0.002, 3e6, 0.09, mk["UPPY"].first, mk["UPPY"].second);
  make(25, -0.001, 2e6, -0.07, mk["DOWN"].first, mk["DOWN"].second);
  make(0.6, 0.0, 5e6, 0.01, mk["PENY"].first, mk["PENY"].second);   // under $1: the pre-screen drops it
  for(const char *x : {"SPY", "QQQ", "SOXX"}) make(500, 0.0005, 5e7, 0.004, mk[x].first, mk[x].second);
  int asked = 0;
  ott::scans::SipBarsFn bars = [&](const std::string &sym, const std::string &iv, std::int64_t from, std::int64_t to,
                                   std::vector<Bar> &out, std::string &src, std::string &why) {
    asked++;
    CHECK(from < to);
    auto it = mk.find(sym);
    if(it == mk.end()) {
      why = "made-up: no bars";
      return false;
    }
    out = iv == "1d" ? it->second.first : it->second.second;
    src = "made_up";
    return true;
  };
  auto g = ott::scans::sip_gather({"UPPY", "DOWN", "PENY", "NONE"}, now, nlohmann::ordered_json(), bars);
  CHECK(g.ok);
  CHECK_EQ(g.screened.size(), 2u);
  CHECK(g.failed.count("PENY") == 1);
  CHECK(g.failed.count("NONE") == 1);
  CHECK(g.files["universe.csv"].find("UPPY,") != std::string::npos);
  CHECK(g.files["universe.csv"].find("PENY,") == std::string::npos);
  CHECK(g.files["gainers.csv"].find("UPPY,") != std::string::npos);
  CHECK(g.files["gainers.csv"].find("DOWN,") == std::string::npos);
  CHECK(g.files["meta.json"].find("\"phase\": \"regular\"") != std::string::npos);
  CHECK(g.files["meta.json"].find("\"now\": \"2026-12-08T15:00:00\"") != std::string::npos);
  CHECK(g.files["bar_sources.json"].find("\"UPPY|1y|1d\":\"made_up\"") != std::string::npos);
  CHECK_EQ(asked, 2 * 6 + 1);   // 6 stocks with both bar sets, NONE asked once
  // the screen row: today's change from the made-up last daily bar
  auto u = mk["UPPY"].first;
  double want = u.back().c / u[u.size() - 2].c - 1;
  auto row = ott::scans::sipgather::screen_row("UPPY", mk["UPPY"].first, mk["UPPY"].second, "2026-12-08");
  CHECK(std::fabs(row["Price"].get<double>() - mk["UPPY"].second.back().c) < 1e-12);   // the last 5 minute bar is newer
  CHECK(std::fabs(row["Change"].get<double>() - (mk["UPPY"].second.back().c / u[u.size() - 2].c - 1)) < 1e-12);
  CHECK(want > 0);
  CHECK(std::fabs(row["Gap"].get<double>() - (u.back().o / u[u.size() - 2].c - 1)) < 1e-12);
  // the screen pick: OSA's pre-screen on a Nasdaq-style table, the best candidates, then gainers not in yet
  ott::data::Table sc;
  sc.columns = {"Ticker", "Company", "Price", "Change", "Volume", "Market_Cap", "Sector", "Industry"};
  sc.rows = {{"BIGV", "Big Volume", "50", "0.01", "9000000", "1e10", "Tech", "Software"},
             {"GAIN", "Gainer", "12", "0.12", "1500000", "1e9", "Health", "Biotech"},
             {"SMAL", "Small Gain", "8", "0.03", "1200000", "", "Energy", "Oil"},
             {"THIN", "Thin", "20", "0.20", "1000", "1e8", "Tech", "Chips"},
             {"PENY", "Penny", "0.5", "0.30", "9000000", "1e7", "Tech", "Chips"},
             {"FUND", "A Fund", "30", "0.01", "5000000", "", "", "Exchange Traded Fund"}};
  nlohmann::ordered_json st = ott::scans::sip_default_settings();
  CHECK_EQ(st["short_top"].get<int>(), 10);
  CHECK_EQ(st["min_avg_volume"].get<double>(), 1000000.0);
  st["candidates"] = 1;
  std::map<std::string, nlohmann::ordered_json> extra;
  auto picked = ott::scans::sip_screen_pick(sc, st, extra, 5);
  CHECK_EQ(picked.size(), 2u);   // BIGV passes the pre-screen but is neither in the best 1 nor up 2%
  CHECK_EQ(picked[0], std::string("GAIN"));   // the best Pre_Score (the 12% move)
  CHECK_EQ(picked[1], std::string("SMAL"));   // then the gainers by change (GAIN is in already)
  CHECK(std::find(picked.begin(), picked.end(), "THIN") == picked.end());
  CHECK(std::find(picked.begin(), picked.end(), "PENY") == picked.end());
  CHECK(std::find(picked.begin(), picked.end(), "FUND") == picked.end());
  CHECK_EQ(extra["GAIN"]["Company"].get<std::string>(), std::string("Gainer"));
  CHECK_EQ(extra["GAIN"]["Source"].get<std::string>(), std::string("Nasdaq"));
  // the run reads the folder
  std::string dir = ott::platform::path_join(ott::platform::temp_dir(), "ott_test_sip_gather");
  std::error_code ec;
  std::filesystem::remove_all(std::filesystem::u8path(dir), ec);
  std::string why;
  CHECK(ott::scans::sip_write_inputs(g, dir, why));
  auto r = ott::scans::sip_run(dir);
  CHECK(r.ok);
  CHECK(r.scored.size() >= 2u);
  std::filesystem::remove_all(std::filesystem::u8path(dir), ec);
}

// TAM: OSA's swing trade model and hold plan engine (OTT's copy) on the made-up bars against osa_prod's own
TEST(tam_match_osa_prod) {
  std::string got = parity::tam_case_run(), w = read_fixture("tam.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
  CHECK(got == w);
  CHECK(got.find("\"Rating\": \"BUY\"") != std::string::npos);
  CHECK(got.find("\"Rating\": \"PULLBACK\"") != std::string::npos);
  // tam_scan on the same bars: the plans come first among the best scores, errors last
  std::map<std::string, hold::DailyBars> bars;
  for(const auto &sp : parity::tam_specs()) bars[sp.ticker] = parity::tam_bars(sp);
  hold::Model::DailyFn daily = [&](const std::string &t, int) -> std::pair<hold::DailyBars, double> {
    auto it = bars.find(t);
    if(it == bars.end()) throw hold::DataError("no bars");
    return {it->second, it->second.c.back()};
  };
  auto r = ott::scans::tam_scan({"UPP4", "UPP6", "YUNG", "DOWN", "NONE"}, daily,
                                hold::from_wall(hold::days_from_civil(2026, 12, 8), 16, 30));
  CHECK_EQ(r.picks.size(), 5u);
  CHECK(r.picks[0].plan.is_object());
  CHECK(!r.picks[3].error.empty());
  CHECK(!r.picks[4].error.empty());
}

// FAM: OSA's long hold model (OTT's copy) on the made-up bars and fundamentals against osa_prod's own
// Two fixture texts equal line for line and tab field for tab field, a JSON field's numbers within rel of each other
// (under 1 within rel absolute; strings, keys and structure exact). For MSVC only: its long double is a double, so
// osa_prod's long double fits (fam_model.h's trend line) differ in the last digits from GCC's 80 bit ones, and its
// exp / log / pow differ from glibc's in the last bit (the cones); Linux compares byte for byte.
inline bool json_close(const nlohmann::json &a, const nlohmann::json &b, double rel) {
  if(a.is_number() && b.is_number()) {
    double x = a.get<double>(), y = b.get<double>();
    if(x == y || std::fabs(x - y) <= rel * std::max(1.0, std::max(std::fabs(x), std::fabs(y)))) return true;
    std::printf("  not close: %.17g vs %.17g\n", x, y);
    return false;
  }
  if(a.type() != b.type() || a.size() != b.size()) return false;
  if(a.is_object()) {
    for(auto it = a.begin(); it != a.end(); ++it)
      if(!b.contains(it.key()) || !json_close(it.value(), b[it.key()], rel)) return false;
    return true;
  }
  if(a.is_array()) {
    for(std::size_t i = 0; i < a.size(); i++)
      if(!json_close(a[i], b[i], rel)) return false;
    return true;
  }
  if(a != b) std::printf("  not equal: %s\n  vs %s\n", a.dump().substr(0, 300).c_str(), b.dump().substr(0, 300).c_str());
  return a == b;
}
inline bool text_close(const std::string &a, const std::string &b, double rel) {
  std::istringstream x(a), y(b);
  std::string la, lb;
  while(true) {
    bool ga = (bool)std::getline(x, la), gb = (bool)std::getline(y, lb);
    if(ga != gb) return false;
    if(!ga) return true;
    if(la == lb) continue;
    std::istringstream fa(la), fb(lb);
    std::string ca, cb;
    while(true) {
      bool ha = (bool)std::getline(fa, ca, '\t'), hb = (bool)std::getline(fb, cb, '\t');
      if(ha != hb) return false;
      if(!ha) break;
      if(ca == cb) continue;
      // Python's json writes NaN and Infinity, which JSON has not: compared as null on both sides
      auto bare = [](std::string t) {
        for(const char *tok : {"-Infinity", "Infinity", "NaN"})
          for(std::size_t p = t.find(tok); p != std::string::npos; p = t.find(tok, p)) t.replace(p, std::strlen(tok), "null");
        return t;
      };
      auto ja = nlohmann::json::parse(bare(ca), nullptr, false), jb = nlohmann::json::parse(bare(cb), nullptr, false);
      if(ja.is_discarded() || jb.is_discarded() || !json_close(ja, jb, rel)) {
        std::printf("  field differs: %s\n  vs %s\n", ca.substr(0, 200).c_str(), cb.substr(0, 200).c_str());
        return false;
      }
    }
  }
}

TEST(fam_match_osa_prod) {
  std::string got = parity::fam_case_run(), w = read_fixture("fam.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
#ifdef _MSC_VER
  CHECK(got == w || text_close(got, w, 1e-9));
#else
  CHECK(got == w);
#endif
  for(const char *r : {"BUY", "ACCUMULATE", "WATCH", "AVOID"})
    CHECK(got.find(std::string("\"Rating\": \"") + r + "\"") != std::string::npos);
  // fam_scan on the same bars and fundamentals: the plans first, the ETF and the one with none last
  std::map<std::string, hold::DailyBars> bars;
  for(const auto &sp : parity::fam_specs()) bars[sp.ticker] = parity::tam_bars(sp);
  std::map<std::string, hold::J> funds;
  for(const auto &f : parity::fam_funds()) funds[f.ticker] = parity::fam_fund_entry(f, bars[f.ticker].c.back());
  funds["ETFX"] = hold::J{{"fund", true}};
  hold::Model::DailyFn daily = [&](const std::string &t, int) -> std::pair<hold::DailyBars, double> {
    auto it = bars.find(t);
    if(it == bars.end()) throw hold::DataError("no bars");
    return {it->second, it->second.c.back()};
  };
  auto r = ott::scans::fam_scan({"ETFX", "QUAL", "WEAK", "NONE", "ACC2"}, daily,
                                hold::from_wall(hold::days_from_civil(2026, 12, 8), 16, 30), funds);
  CHECK_EQ(r.picks.size(), 5u);
  CHECK_EQ(r.picks[0].ticker, std::string("QUAL"));
  CHECK(r.picks[0].plan.is_object());
  CHECK(r.picks[1].plan.is_object());                          // ACC2: ACCUMULATE
  CHECK(r.picks[2].plan.is_null());                            // WEAK: AVOID
  CHECK(r.picks[3].error.find("ETF") != std::string::npos || r.picks[4].error.find("ETF") != std::string::npos);
}

// The company fundamentals (fam_fund.h stand-in copy): extract, fam_score, the toxic assessment, byte for byte
TEST(fam_fundamentals_match_osa_prod) {
  std::string got = parity::fam_fund_case_run(), w = read_fixture("fam_fund.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
  CHECK(got == w);
  CHECK(got.find("\"FAM_Rating\": \"Toxic\"") != std::string::npos);
  CHECK(got.find("ETFQ\tfund") != std::string::npos);
}

// The SIP forecast cone (cone_model.h, copied): every row, moment and model, byte for byte
TEST(cone_match_osa_prod) {
  std::string got = parity::cone_case_run(), w = read_fixture("cone.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
#ifdef _MSC_VER
  CHECK(got == w || text_close(got, w, 1e-9));
#else
  CHECK(got == w);
#endif
  CHECK(got.find("\"baseline\":false") != std::string::npos);
  // cone_run on the same bars: the GONE row has no bars, THIN no closed bar in the pre session
  auto r = ott::scans::cone_run(parity::cone_case_rows(), parity::cone_case_barmap(), cone::Model(), "2026-12-08", 8 * 60 + 2, "pre");
  CHECK_EQ(r.forecasts.size(), 3u);
  CHECK_EQ(r.skipped.size(), 2u);
  CHECK(r.baseline);
  CHECK_EQ(r.version, std::string("baseline"));
}

// OTT's bars -> the cone's: US Eastern date and minute (winter and summer time), final only once ended
TEST(cone_bars_eastern) {
  using ott::scans::ConeInBar;
  // 2026-12-08 14:35 UTC = 09:35 EST; 2026-07-01 13:30 UTC = 09:30 EDT
  std::vector<ConeInBar> in = {{1796740500, 10, 11, 9.5, 10.5, 1000}, {1782912600, 5, 5.2, 4.9, 5.1, 10}, {1796740800, 0, 1, 1, 1, 1}};
  auto b = ott::scans::cone_bars(in, 1796740500 + 299);
  CHECK_EQ(b.size(), 2u);
  CHECK_EQ(b[0].date, std::string("2026-12-08"));
  CHECK_EQ(b[0].start, 9 * 60 + 35);
  CHECK_EQ(b[0].end, 9 * 60 + 40);
  CHECK(!b[0].final_);
  CHECK_EQ(b[1].date, std::string("2026-07-01"));
  CHECK_EQ(b[1].start, 9 * 60 + 30);
  CHECK(b[1].final_);
  CHECK(ott::scans::cone_bars(in, 1796740500 + 300)[0].final_);
  CHECK_EQ(ott::scans::cone_session(569), std::string("pre"));
  CHECK_EQ(ott::scans::cone_session(570), std::string("regular"));
  CHECK_EQ(ott::scans::cone_session(960), std::string("post"));
}

// The TAM and FAM class cones (hold_cone.h, the port of osa_prod's hold_cone.py): the fitted model and every cone
// equal to the Python's on the same bars (Linux: every number to the last bit; MSVC: 1e-9)
// OSA's pattern detectors (osa_patterns/, copied; the folder and the general rules switch set in the program, not
// the environment): every detection, the edge verdicts from a made-up patterns folder, the candle checks, the daily
// detections, against the fixture osa_prod's own patterns.h wrote
TEST(patterns_match_osa_prod) {
  std::string got = parity::patterns_case_run([](const std::string &r) { otr::patterns::patterns_root_ref() = r; },
                                              [](bool on) { otr::patterns::general_rules_ref() = on; });
  otr::patterns::patterns_root_ref().clear();
  otr::patterns::general_rules_ref() = false;
  std::string w = read_fixture("patterns.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
#ifdef _MSC_VER
  CHECK(got == w || text_close(got, w, 1e-9));
#else
  CHECK(got == w);
#endif
  for(const char *v : {"EDGE", "NEUTRAL", "UNTESTED"}) CHECK(got.find(std::string("\"verdict\":\"") + v + "\"") != std::string::npos);
  CHECK(got.find("\"rule_set\":\"general\"") != std::string::npos);
}

TEST(hold_cone_match_osa_prod) {
  auto bars = parity::hc_bars();
  for(const char *cls : {"tam", "fam"}) {
    std::ifstream in(g_fixtures + "/hold_cone_" + cls + ".json", std::ios::binary);
    nlohmann::json want = nlohmann::json::parse(in, nullptr, false);
    CHECK(!want.is_discarded() && want.contains("model"));
    if(want.is_discarded()) continue;
    nlohmann::json model = ott::scans::holdcone::fit(bars, cls, "2026-12-08");
    nlohmann::json m2 = model;
    m2.erase("fit_date");
    nlohmann::json picks = ott::scans::holdcone::evaluate(bars, cls, model, parity::hc_table_rows(cls));
#ifdef _MSC_VER
    const double rel = 1e-9;
#else
    const double rel = 0.0;
#endif
    bool mok = json_close(m2, want["model"], rel), pok = json_close(picks, want["picks"], rel);
    if(!mok) std::printf("  %s model differs\n", cls);
    if(!pok) std::printf("  %s picks differ:\n  OTT %s\n  osa_prod %s\n", cls, picks.dump().substr(0, 300).c_str(), want["picks"].dump().substr(0, 300).c_str());
    CHECK(mok);
    CHECK(pok);
    CHECK_EQ(picks.size(), 9u);
  }
}

// OOA's options flow reads (ooa_options/, copied): options_read, read_tag, flow_side, short_interest, feed_history,
// feed_intraday on made-up quotes and bars, against the fixture ooa_prod's own strategy.cpp and osa_signals.cpp wrote
TEST(options_reads_match_ooa_prod) {
  std::string got = parity::options_case_run(), w = read_fixture("options.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  ooa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
#ifdef _MSC_VER
  CHECK(got == w || text_close(got, w, 1e-9));
#else
  CHECK(got == w);
#endif
  for(const char *t : {"\"heavy_calls\"", "\"heavy_puts\"", "\"balanced\"", "\"thin\"", "\"call_buying\""})
    CHECK(got.find(t) != std::string::npos);
}

// the options plan on a hand made chain: spot 100, one expiry 10 days out, strikes 90-110 by 5; every idea's net,
// max loss / gain and break-evens worked by hand (buy at the ask, sell at the bid)
TEST(options_plan_ideas) {
  std::vector<std::string> cols = {"option", "bid", "ask", "last", "volume", "open_interest"};
  std::vector<std::vector<std::string>> rows;
  // strike, call bid/ask, put bid/ask
  const double t[5][5] = {{90, 10.4, 10.6, 0.3, 0.4}, {95, 6.0, 6.2, 1.0, 1.2}, {100, 2.5, 2.7, 2.4, 2.6},
                          {105, 0.8, 1.0, 5.6, 5.8}, {110, 0.2, 0.3, 9.9, 10.2}};
  for(const auto &r : t) {
    char c[32], p[32];
    std::snprintf(c, sizeof c, "XYZ261218C%08d", static_cast<int>(r[0] * 1000));
    std::snprintf(p, sizeof p, "XYZ261218P%08d", static_cast<int>(r[0] * 1000));
    rows.push_back({c, std::to_string(r[1]), std::to_string(r[2]), std::to_string(r[2]), "900", "2000"});
    rows.push_back({p, std::to_string(r[3]), std::to_string(r[4]), std::to_string(r[3]), "100", "2000"});
  }
  rows.push_back({"not an option", "1", "2", "", "", ""});
  rows.push_back({"XYZ261218C00120000", "", "0.05", "", "", ""});   // no bid: in the read, not in the ideas
  ott::scans::OptionsPlanInput in;
  in.symbol = "XYZ";
  in.spot = 100.0;
  in.now = 1796747400LL * ooa::kNsPerSecond;   // 2026-12-08 11:30 ET
  in.quotes = ott::scans::quotes_from_rows(cols, rows);
  CHECK_EQ(in.quotes.size(), 11u);
  CHECK_EQ(in.quotes.back().bid, 0);
  CHECK_EQ(in.quotes.back().volume, -1);
  CHECK_EQ(in.quotes[4].ask, 27000);
  in.short_interest = {{"days_to_cover", 6.0}};
  nlohmann::json j = ott::scans::options_plan(in);
  CHECK_EQ(j["schema"].get<std::string>(), std::string("ott_options_plan/1"));
  CHECK(j["history"].is_null());
  CHECK(j["intraday"].is_null());
  CHECK_EQ(j["read"]["tag"].get<std::string>(), std::string("heavy_calls"));   // 4500 calls, 500 puts
  CHECK_EQ(j["read"]["call_volume"].get<long long>(), 4500LL);
  // every call traded at the ask, every put at the bid: call buying (and put selling)
  bool call_buying = false;
  for(const auto &tg : j["flow_side"]["tags"]) call_buying = call_buying || tg.get<std::string>() == "call_buying";
  CHECK(call_buying);
  CHECK_EQ(j["lean"]["lean"].get<std::string>(), std::string("bull"));
  CHECK(j["flow_signal"].is_null());   // OOA's rule wants the near expiry (7 days) heavy too; nothing trades there
  CHECK_EQ(j["read"]["top_call"].get<std::string>(), std::string("XYZ261218C00090000"));
  CHECK(j["chain"].size() >= 10u);
  std::map<std::string, nlohmann::json> by;
  for(const auto &i : j["ideas"]) by[i["method"].get<std::string>()] = i;
  CHECK_EQ(by.size(), 8u);
  auto near = [](const nlohmann::json &v, double x) { return v.is_number() && std::fabs(v.get<double>() - x) < 1e-9; };
  // long call 100: 2.70
  CHECK(near(by["long call"]["net"], 2.7));
  CHECK(near(by["long call"]["max_loss"], 270));
  CHECK(near(by["long call"]["breakevens"][0], 102.7));
  CHECK(by["long call"]["favored"].get<bool>());
  // bull call 100/105: 2.70 - 0.80 = 1.90; gain (5 - 1.9) * 100
  CHECK(near(by["bull call spread"]["net"], 1.9));
  CHECK(near(by["bull call spread"]["max_loss"], 190));
  CHECK(near(by["bull call spread"]["max_gain"], 310));
  CHECK(near(by["bull call spread"]["breakevens"][0], 101.9));
  // bull put credit 95/90: sell 1.00, buy 0.40 = 0.60 credit
  CHECK(near(by["bull put credit spread"]["net"], -0.6));
  CHECK_EQ(by["bull put credit spread"]["net_kind"].get<std::string>(), std::string("credit"));
  CHECK(near(by["bull put credit spread"]["max_gain"], 60));
  CHECK(near(by["bull put credit spread"]["max_loss"], 440));
  CHECK(near(by["bull put credit spread"]["breakevens"][0], 94.4));
  // long put 100: 2.60
  CHECK(near(by["long put"]["max_gain"], 9740));
  CHECK(near(by["long put"]["breakevens"][0], 97.4));
  CHECK(!by["long put"]["favored"].get<bool>());
  // bear put 100/95: 2.60 - 1.00 = 1.60
  CHECK(near(by["bear put spread"]["max_loss"], 160));
  CHECK(near(by["bear put spread"]["max_gain"], 340));
  // bear call credit 105/110: 0.80 - 0.30 = 0.50
  CHECK(near(by["bear call credit spread"]["max_gain"], 50));
  CHECK(near(by["bear call credit spread"]["max_loss"], 450));
  CHECK(near(by["bear call credit spread"]["breakevens"][0], 105.5));
  // iron condor: 0.60 + 0.50 = 1.10 credit, width 5
  CHECK(near(by["iron condor"]["max_gain"], 110));
  CHECK(near(by["iron condor"]["max_loss"], 390));
  CHECK(near(by["iron condor"]["breakevens"][0], 93.9));
  CHECK(near(by["iron condor"]["breakevens"][1], 106.1));
  // long straddle 100: 2.70 + 2.60 = 5.30
  CHECK(near(by["long straddle"]["max_loss"], 530));
  CHECK(near(by["long straddle"]["breakevens"][0], 94.7));
  CHECK(near(by["long straddle"]["breakevens"][1], 105.3));
  CHECK_EQ(by["long call"]["liquidity"].get<std::string>(), std::string("ok"));
  // the same chain 3 days out: the near expiry is heavy calls too, so OOA's rule buys the call nearest the price;
  // no expiry 7 days out or more, so no ideas
  for(auto &r : rows) {
    std::size_t at = r[0].find("261218");
    if(at != std::string::npos) r[0].replace(at, 6, "261211");
  }
  in.quotes = ott::scans::quotes_from_rows(cols, rows);
  nlohmann::json n = ott::scans::options_plan(in);
  CHECK_EQ(n["read"]["near_tag"].get<std::string>(), std::string("heavy_calls"));
  CHECK_EQ(n["flow_signal"]["signal"].get<std::string>(), std::string("heavy_calls"));
  CHECK_EQ(n["flow_signal"]["buy"].get<std::string>(), std::string("XYZ261211C00100000"));
  CHECK(near(n["flow_signal"]["ask"], 2.7));
  CHECK(n["ideas"].empty());
  CHECK_EQ(n["lean"]["score"].get<int>(), 3);
  // no quotes: the reads still there, no ideas
  ott::scans::OptionsPlanInput none;
  none.symbol = "XYZ";
  none.spot = 100.0;
  none.now = in.now;
  nlohmann::json e = ott::scans::options_plan(none);
  CHECK(e["ideas"].empty());
  CHECK_EQ(e["read"]["tag"].get<std::string>(), std::string("thin"));
  CHECK_EQ(e["lean"]["lean"].get<std::string>(), std::string("neutral"));
  CHECK(e["flow_signal"].is_null());
}

// OSA's news items and ratings (osa_news/, copied): made-up headlines through make_item, subjects, rate_for,
// set_symbol_ratings, merge and the text and time helpers, against the fixture osa_prod's own news_items.cpp wrote
TEST(news_items_match_osa_prod) {
  std::string got = parity::news_case_run([](const std::map<std::string, std::string> &names) {
    osan::Companies co("");
    for(const auto &kv : names) co.add(kv.first, kv.second);
    return co;
  });
  std::string w = read_fixture("news.tsv");
  CHECK(!w.empty());
  if(got != w) {
    std::size_t at = 0;
    while(at < got.size() && at < w.size() && got[at] == w[at]) at++;
    std::printf("  differs at %zu: OTT ...%s\n  osa_prod ...%s\n", at, got.substr(at, 160).c_str(), w.substr(at, 160).c_str());
  }
  CHECK(got == w);
  for(const char *r : {"explode", "up_lot", "up_little", "down_little", "down_lot", "dumped"})
    CHECK(got.find(std::string("\"rating\":\"") + r + "\"") != std::string::npos);
}

// OTT's news run: rows of two sources merged into one item, the per symbol rating of a roundup, and OSA's hot list
// test (a hot rating, about the company, fresh, liquid; the reaction watch; each refusal)
TEST(news_run_hot_list) {
  const double now = 1796747400;   // 2026-12-08 16:30 UTC
  osan::set_fake_now(now);
  osan::Companies co("");
  co.add("ACME", "Acme Robotics Inc.");
  co.add("DGRD", "Delta Grid Corp");
  co.add("FLXN", "Fluxion Inc");
  std::vector<std::string> cols = {"time", "symbol", "title", "link", "source"};
  std::vector<osan::ojson> items;
  ott::scans::add_news_rows(items, "yahoo_news", cols,
                            {{"1796740267", "ACME", "Acme Robotics to be Acquired by Zenith Industries for $12.50 per Share", "https://e/1", "Wire One"},
                             {"2026-12-08T16:10:00Z", "FLXN", "Fluxion Announces $100 Million Share Repurchase Program", "https://e/2", "Wire One"},
                             {"2026-12-08T09:00:00Z", "DGRD", "Delta Grid Misses Q3 Estimates, Cuts Full-Year Guidance", "https://e/3", "Wire Two"},
                             {"1796740267", "ACME,DGRD", "Top Stocks Today: Acme Robotics Soars, Delta Grid Falls", "https://e/4", "Wire Two"},
                             {"", "ACME", "no time", "", ""}, {"1796740267", "", "no symbol", "", ""}},
                            now);
  ott::scans::add_news_rows(items, "finnhub", cols,
                            {{"1796740267000", "ACME", "Acme Robotics to be Acquired by Zenith Industries for $12.50 per Share", "https://e/5", "Wire Three"}},
                            now);
  CHECK_EQ(items.size(), 4u);
  CHECK_EQ(items[0]["apis"].size(), 2u);
  CHECK_EQ(items[0]["publishers"].size(), 2u);
  ott::scans::rate_news(items, co);
  CHECK_EQ(items[0]["rating"].get<std::string>(), std::string("explode"));
  CHECK(items[0]["subjects"].is_array());
  ott::scans::NewsFacts liquid{25.0, 2500000};
  auto h = ott::scans::news_hot(items[0], "ACME", co, liquid, now);
  CHECK(h["hot"].get<bool>());
  CHECK_EQ(h["entry"]["score"].get<int>(), 3);
  CHECK_EQ(h["entry"]["key"].get<std::string>(), items[0]["id"].get<std::string>() + ":ACME");
  CHECK_EQ(h["entry"]["liquidity"].get<std::string>(), std::string("ok"));
  // thin and penny: refused with OSA's words
  auto thin = ott::scans::news_hot(items[0], "ACME", co, ott::scans::NewsFacts{25.0, 1000}, now);
  CHECK(!thin["hot"].get<bool>());
  CHECK_EQ(thin["why"].get<std::string>(), std::string("average volume 1000 < 300000"));
  auto unknown = ott::scans::news_hot(items[0], "ACME", co, ott::scans::NewsFacts{}, now);
  CHECK_EQ(unknown["entry"]["liquidity"].get<std::string>(), std::string("unknown"));
  // up_little buyback: a reaction watch for 30 minutes from the time it was published
  CHECK_EQ(items[1]["rating"].get<std::string>(), std::string("up_little"));
  auto r = ott::scans::news_hot(items[1], "FLXN", co, liquid, now);
  CHECK(r["hot"].get<bool>());
  CHECK(r["entry"]["react"].get<bool>());
  CHECK_EQ(r["entry"]["react_until"].get<std::string>(), std::string("2026-12-08T16:40:00Z"));
  auto late = ott::scans::news_hot(items[1], "FLXN", co, liquid, now + 3600);
  CHECK_EQ(late["why"].get<std::string>(), std::string("old news for a reaction watch"));
  // the guidance cut seen 7.5 hours after it was published: old news
  CHECK_EQ(items[2]["rating"].get<std::string>(), std::string("down_lot"));
  auto old = ott::scans::news_hot(items[2], "DGRD", co, liquid, now);
  CHECK_EQ(old["why"].get<std::string>(), std::string("old news"));
  // not a hot rating, not about the company
  CHECK_EQ(ott::scans::news_hot(items[2], "ACME", co, liquid, now)["why"].get<std::string>(),
           std::string("not about this company (only mentioned)"));
  CHECK_EQ(ott::scans::news_score("dumped"), -3);
  CHECK_EQ(ott::scans::news_score("none"), 0);
  osan::set_fake_now(0);
}

int main(int argc, char **argv) {
  g_fixtures = argc > 1 ? argv[1] : "automate/tests/fixtures";
  return ooa_test::run_all();
}
