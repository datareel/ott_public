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
// The SIP run parity case, shared by the fixture maker (osa_prod's own osa_sip_run on this folder) and the OTT test
// (OTT's sip_run()): a made-up SIP run inputs folder (no market data) for Tuesday 2026-12-08 11:15 ET, regular hours:
//
//   universe.csv  14 made-up stocks with the Finviz screen's columns (one 3x leveraged ETF, one with no bars, one
//                 with 60 daily bars)
//   gainers.csv   4 made-up gainers (two also in the universe), gapping up today
//   news_hot.json an "explode" story (a stock in no screen), an up_lot one, a down one; picks.json a manual pick
//   bars.jsonl    each stock's 250 daily bars (seeded walks; the last 5 days built from its 5 minute bars) and 5
//                 days of 5 minute bars, 04:00 - 20:00 ET (today to 11:10), as OSA's run inputs write them; SPY too
//   inputs.json   news fields for a few stocks; meta.json the run's time, a few settings (12 candidates, 4 gainers,
//                 short list on, charts off), the market regime
//
// write_sip_run_case(dir) writes the folder; sip_run_report(files) is the fixture's text.
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_SIP_RUN_CASE_H
#define OTT_PARITY_SIP_RUN_CASE_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace parity {

constexpr std::int64_t kSipDay0 = 1796688000LL;             // 2026-12-08T00:00:00Z
constexpr std::int64_t kSipNow = kSipDay0 + 16 * 3600 + 900; // 11:15 ET (EST, UTC-5)

struct SipStock {
  const char *ticker, *company, *sector, *industry;
  double price0, drift, swing, avg_volume;
  double gap;          // today's gap (pre-market move), as a fraction
  double today;        // today's regular-hours drift a 5 minute bar
  int daily;           // daily bars (250 = a year)
  bool universe, gainer;
};

inline const std::vector<SipStock> &sip_stocks() {
  static const std::vector<SipStock> v = {
      {"ALFA", "Alfa Robotics Inc", "Technology", "Semiconductors", 24, 0.0015, 0.07, 4e6, 0.07, 0.0012, 250, true, false},
      {"BRVO", "Bravo Therapeutics Inc", "Healthcare", "Biotechnology", 6, -0.001, 0.09, 2.5e6, 0.12, 0.002, 250, true, true},
      {"CHRL", "Charlie Energy Corp", "Energy", "Oil & Gas E&P", 41, 0.0005, 0.03, 1.8e6, 0.035, 0.0004, 250, true, false},
      {"DLTA", "Delta Software Holdings", "Technology", "Software - Application", 88, 0.002, 0.025, 3.2e6, 0.03, -0.004, 250, true, false},
      {"ECHO", "Echo Mining Ltd", "Basic Materials", "Gold", 3.2, -0.002, 0.08, 6e6, -0.09, -0.003, 250, true, false},
      {"FXTR", "Foxtrot Motors Inc", "Consumer Cyclical", "Auto Manufacturers", 15, 0.0005, 0.08, 9e6, 0.08, 0.0018, 250, true, true},
      {"GOLF", "Golf Retail Group", "Consumer Cyclical", "Specialty Retail", 52, -0.0025, 0.05, 1.1e6, -0.06, -0.002, 250, true, false},
      {"HTEL", "Hotel Data Systems", "Technology", "Information Technology Services", 12, 0.001, 0.06, 2e6, 0.04, 0.0016, 250, true, false},
      {"INDA", "India Bancorp", "Financial Services", "Banks - Regional", 29, 0.0002, 0.015, 8e5, 0.0, 0.0001, 250, true, false},
      {"JULT", "Direxion Daily Juliet Bull 3X Shares", "Financial", "Exchange Traded Fund", 33, 0.001, 0.07, 1.2e7, 0.06, 0.0015, 250, true, false},
      {"KILO", "Kilo Pharma Inc", "Healthcare", "Drug Manufacturers - Specialty & Generic", 1.8, -0.004, 0.1, 5e6, -0.14, -0.0025, 250, true, false},
      {"LIMA", "Lima Labs Corp", "Healthcare", "Diagnostics & Research", 9, 0.001, 0.03, 1.5e6, 0.0, 0.0, 60, true, false},
      {"MIKE", "Mike Networks Inc", "Communication Services", "Telecom Services", 7, 0.0, 0.03, 2e6, 0.0, 0.0, 0, true, false},
      {"NOVA", "November Solar Inc", "Technology", "Solar", 4.5, 0.0005, 0.09, 7e6, 0.10, 0.003, 250, false, true},
      {"OSCR", "Oscar Biosciences", "Healthcare", "Biotechnology", 2.4, 0.0, 0.11, 3e6, 0.18, 0.004, 250, false, true},
      {"PAPA", "Papa Foods Inc", "Consumer Defensive", "Packaged Foods", 18, 0.0005, 0.06, 1.3e6, 0.06, 0.0009, 250, false, false},
      {"QBEC", "Quebec Quantum Inc", "Technology", "Computer Hardware", 11, 0.001, 0.08, 4e6, 0.08, 0.0022, 250, false, false},
      {"SPY", "SPDR S&P 500 ETF Trust", "Financial", "Exchange Traded Fund", 600, 0.0004, 0.01, 6e7, 0.002, 0.0001, 250, false, false}};
  return v;
}

inline std::string sip_num(double x) {
  if(!std::isfinite(x)) return "";
  char b[40];
  std::snprintf(b, sizeof(b), "%.10g", x);
  return b;
}

// The Eastern wall time (EST: the case is in December) of a UTC second, and back
inline std::int64_t sip_utc(int day_index, int minute_et) {   // day_index: days after 2026-12-08 (negative before)
  return kSipDay0 + day_index * 86400LL + (minute_et + 300) * 60LL;
}

struct SipBars {
  std::vector<std::vector<double>> daily;   // {day index, o, h, l, c, v}
  std::vector<std::vector<double>> minute;  // {ts, o, h, l, c, v}
};

inline bool sip_weekday(int day_index) {   // 2026-12-08 is a Tuesday
  int wd = ((day_index % 7) + 7 + 2) % 7;  // 0 = Sunday
  return wd != 0 && wd != 6;
}

inline SipBars sip_bars(std::size_t k) {
  const SipStock &s = sip_stocks()[k];
  SipBars out;
  if(s.daily == 0) return out;
  std::uint64_t seed = 4242 + k * 104729;
  auto rnd = [&seed]() {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<double>(seed >> 11) / 9007199254740992.0;
  };
  std::vector<int> days;   // the trading days, oldest first, to today
  for(int d = 0; static_cast<int>(days.size()) < s.daily; d--)
    if(sip_weekday(d)) days.insert(days.begin(), d);
  double px = s.price0;
  const std::size_t intraday_from = days.size() >= 5 ? days.size() - 5 : 0;
  for(std::size_t i = 0; i < days.size(); i++) {
    int d = days[i];
    if(i < intraday_from) {
      double o = px * (1 + (rnd() - 0.5) * s.swing * 0.3);
      double c = o * (1 + s.drift + (rnd() - 0.5) * s.swing);
      double h = std::max(o, c) * (1 + rnd() * s.swing / 2), l = std::min(o, c) * (1 - rnd() * s.swing / 2);
      double v = std::floor(s.avg_volume * (0.5 + rnd()));
      out.daily.push_back({static_cast<double>(d), o, h, l, c, v});
      px = c;
      continue;
    }
    // 5 minute bars 04:00 - 20:00 ET; today to 11:10 (the bar forming at 11:15 is not in)
    const bool today = d == 0;
    const double gap = today ? s.gap : (rnd() - 0.5) * s.swing * 0.3;
    const double step = today ? s.today * 0.5 : s.drift / 78;
    double p = px;
    double ro = NAN, rh = -1, rl = 1e300, rc = NAN, rv = 0;
    for(int m = 240; m < 1200; m += 5) {
      if(today && m > 670) break;
      const bool pre = m < 570, post = m >= 960, regular = !pre && !post;
      if(m == 240) p = px * (1 + gap * 0.4);
      if(m == 540) p = p * (1 + gap * 0.6);
      double o = p, c = p * (1 + step + (rnd() - 0.5) * s.swing * (regular ? 0.03 : 0.01));
      double h = std::max(o, c) * (1 + rnd() * s.swing * 0.015), l = std::min(o, c) * (1 - rnd() * s.swing * 0.015);
      double base = s.avg_volume / 78 * (std::fabs(gap) > 0.03 && today ? 7.0 : 1.0);
      double v = std::floor(base * (regular ? (m < 600 || m > 930 ? 2.0 : 0.8) : 0.05) * (0.5 + rnd()));
      out.minute.push_back({static_cast<double>(sip_utc(d, m)), o, h, l, c, v});
      if(regular) {
        if(std::isnan(ro)) ro = o;
        rh = std::max(rh, h);
        rl = std::min(rl, l);
        rc = c;
        rv += v;
      }
      p = c;
    }
    out.daily.push_back({static_cast<double>(d), ro, rh, rl, rc, rv});
    px = p;
  }
  return out;
}

inline std::string sip_date(int day_index) {
  std::int64_t days = kSipDay0 / 86400 + day_index;
  // civil_from_days (H. Hinnant)
  days += 719468;
  std::int64_t era = (days >= 0 ? days : days - 146096) / 146097;
  unsigned doe = static_cast<unsigned>(days - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
  unsigned dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9;
  char b[16];
  std::snprintf(b, sizeof(b), "%04d-%02u-%02u", y + (mm <= 2), mm, dd);
  return b;
}

inline const char *sip_universe_header() {
  return "Ticker,Company,Sector,Industry,Country,Market_Cap,PE,Price,Change,Volume,Beta,ATR,High52_Dist,Low52_Dist,"
         "Change_From_Open,Gap,Perf_Week,Perf_Month,Volatility_W,Volatility_M,Avg_Volume,Rel_Volume,Outstanding,Float,"
         "Insider_Own,Inst_Own,Short_Float,Short_Ratio,Source";
}

// One screen row from the stock's bars (Finviz's fields as fractions, as OSA's screen writes them)
inline std::string sip_screen_row(std::size_t k, const SipBars &b, const std::string &source) {
  const SipStock &s = sip_stocks()[k];
  std::string q = "\"";
  std::vector<std::string> f = {s.ticker, q + s.company + q, s.sector, q + s.industry + q, "USA"};
  double last = NAN, prev = NAN, open = NAN, vol = NAN, hi52 = NAN, lo52 = NAN, wk = NAN, mo = NAN, atr = NAN;
  if(!b.daily.empty()) {
    const auto &t = b.daily.back();
    last = t[4];
    open = t[1];
    vol = t[5];
    prev = b.daily.size() > 1 ? b.daily[b.daily.size() - 2][4] : NAN;
    hi52 = -1;
    lo52 = 1e300;
    for(const auto &x : b.daily) {
      hi52 = std::max(hi52, x[2]);
      lo52 = std::min(lo52, x[3]);
    }
    if(b.daily.size() > 6) wk = last / b.daily[b.daily.size() - 6][4] - 1;
    if(b.daily.size() > 22) mo = last / b.daily[b.daily.size() - 22][4] - 1;
    double tr = 0;
    std::size_t n = 0;
    for(std::size_t i = b.daily.size() > 15 ? b.daily.size() - 14 : 1; i < b.daily.size(); i++, n++)
      tr += std::max(b.daily[i][2], b.daily[i - 1][4]) - std::min(b.daily[i][3], b.daily[i - 1][4]);
    atr = n ? tr / static_cast<double>(n) : NAN;
  } else {
    last = s.price0;
  }
  double mcap = last * s.avg_volume * 40, rel = std::isnan(vol) ? NAN : vol / s.avg_volume * 2.5;
  f.push_back(sip_num(mcap));
  f.push_back(k % 3 == 0 ? "" : sip_num(10 + static_cast<double>(k) * 2.5));
  f.push_back(sip_num(last));
  f.push_back(sip_num(last / prev - 1));
  f.push_back(sip_num(vol));
  f.push_back(sip_num(0.8 + 0.1 * static_cast<double>(k % 7)));
  f.push_back(sip_num(atr));
  f.push_back(sip_num(last / hi52 - 1));
  f.push_back(sip_num(last / lo52 - 1));
  f.push_back(sip_num(last / open - 1));
  f.push_back(sip_num(open / prev - 1));
  f.push_back(sip_num(wk));
  f.push_back(sip_num(mo));
  f.push_back(sip_num(s.swing * 1.2));
  f.push_back(sip_num(s.swing * 1.5));
  f.push_back(sip_num(s.avg_volume));
  f.push_back(sip_num(rel));
  f.push_back(sip_num(s.avg_volume * 40));
  f.push_back(sip_num(s.avg_volume * 32));
  f.push_back(sip_num(0.02 * static_cast<double>(k % 5)));
  f.push_back(sip_num(0.3 + 0.04 * static_cast<double>(k % 9)));
  f.push_back(sip_num(k % 4 == 1 ? 0.24 : 0.03 + 0.01 * static_cast<double>(k % 6)));
  f.push_back(sip_num(1.2 + 0.7 * static_cast<double>(k % 5)));
  f.push_back(source);
  std::string line;
  for(std::size_t i = 0; i < f.size(); i++) line += (i ? "," : "") + f[i];
  return line;
}

inline bool sip_write(const std::filesystem::path &p, const std::string &text) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  f << text;
  return static_cast<bool>(f);
}

inline bool write_sip_run_case(const std::string &dir) {
  namespace fs = std::filesystem;
  using J = nlohmann::ordered_json;
  std::error_code ec;
  fs::create_directories(dir, ec);
  const fs::path d(dir);
  const auto &stocks = sip_stocks();
  std::vector<SipBars> bars;
  for(std::size_t k = 0; k < stocks.size(); k++) bars.push_back(sip_bars(k));

  // the universe, best pre-score first (the screen's order); the gainers, biggest change first
  std::string uni = std::string(sip_universe_header()) + ",Pre_Score\n";
  int rank = 0;
  for(std::size_t k = 0; k < stocks.size(); k++)
    if(stocks[k].universe) uni += sip_screen_row(k, bars[k], "Finviz") + "," + sip_num(98.0 - 6.5 * rank++) + "\n";
  std::string gai = std::string(sip_universe_header()) + ",Dollar_Volume,Spread_Pct,Reference_Close,Exchange\n";
  for(std::size_t k = 0; k < stocks.size(); k++)
    if(stocks[k].gainer) {
      const auto &b = bars[k].daily;
      double last = b.back()[4], dv = last * b.back()[5];
      gai += sip_screen_row(k, bars[k], "Finviz gainers") + "," + sip_num(dv) + "," + sip_num(0.05 + 0.01 * static_cast<double>(k % 4)) +
             "," + sip_num(b[b.size() - 2][4]) + "," + (k % 2 ? "NASD" : "NYSE") + "\n";
    }

  std::string lines;
  J sources = J::object();
  for(std::size_t k = 0; k < stocks.size(); k++) {
    const std::string t = stocks[k].ticker;
    for(const auto &x : bars[k].daily) {
      J j = {{"k", "d"}, {"s", t}, {"d", sip_date(static_cast<int>(x[0]))}, {"o", x[1]}, {"h", x[2]}, {"l", x[3]},
             {"c", x[4]}, {"v", x[5]}, {"f", 1}, {"p", "1y"}, {"i", "1d"}};
      lines += j.dump() + "\n";
    }
    for(const auto &x : bars[k].minute) {
      J j = {{"k", "m"}, {"s", t}, {"ts", static_cast<std::int64_t>(x[0])}, {"o", x[1]}, {"h", x[2]}, {"l", x[3]},
             {"c", x[4]}, {"v", x[5]}, {"f", 1}, {"p", "5d"}, {"i", "5m"}};
      lines += j.dump() + "\n";
    }
    if(!bars[k].daily.empty()) {
      sources[t + "|1y|1d"] = "alpaca_sip";
      sources[t + "|5d|5m"] = "alpaca_sip";
    }
  }
  J errors = {{"MIKE", {{"1y|1d|0", "no bars from any source"}}}};

  const std::int64_t now_ns = kSipNow * 1000000000LL;
  J settings = {{"candidates", 14}, {"daytrade_gainers", 4}, {"short_top", 5}, {"charts", false}, {"intraday", true},
                {"bars_source", "auto"}, {"history", "1y"}, {"intraday_period", "5d"}, {"intraday_interval", "5m"}};
  J regime = {{"state", "bull"}, {"computed_state", "bull"}, {"drawdown_pct", 3.2}, {"symbol", "SPY"}, {"override", "auto"}};
  J meta = {{"stamp", "20261208_111500"}, {"now", "2026-12-08T11:15:00"}, {"now_ns", now_ns},
            {"now_wall_ns", now_ns - 5 * 3600 * 1000000000LL}, {"phase", "regular"}, {"tickers", J::array({"SPY"})},
            {"settings", settings}, {"market_regime", regime}};
  J news = J::array();
  news.push_back({{"symbol", "QBEC"}, {"rating", "explode"}, {"title", "Quebec Quantum wins a large contract"},
                  {"published", "2026-12-08T14:02:00Z"}, {"kind", "news"}});
  news.push_back({{"symbol", "ALFA"}, {"rating", "up_lot"}, {"rating_after", "up_lot"}, {"title", "Alfa Robotics raises guidance"},
                  {"published", "2026-12-08T13:10:00Z"}, {"kind", "news"}});
  news.push_back({{"symbol", "KILO"}, {"rating", "down_lot"}, {"title", "Kilo Pharma trial misses"},
                  {"published", "2026-12-08T12:30:00Z"}, {"kind", "news"}});
  J picks = J::array();
  picks.push_back({{"id", "case-PAPA"}, {"ticker", "PAPA"}, {"side", "long"}, {"reason", "a manual pick"},
                   {"source", "manual:case"}, {"created", "2026-12-08T08:00:00"}, {"expires", "day"},
                   {"sessions", J::array({"pre", "regular"})}, {"priority", 5}, {"action", "add"}});
  const std::int64_t ns = 1000000000LL;
  J inputs = {{"ALFA", {{"news_count", 3}, {"tagged_news_count", 2}, {"latest_news", "Alfa Robotics raises guidance"},
                        {"news_tags", "Guidance"}, {"news_newest_ns", (kSipNow - 7500) * ns}, {"news_naive", false},
                        {"news_sources", "finnhub, nasdaq"}, {"news_rating", "up_lot"}, {"earnings_ts", nullptr},
                        {"tam_report", "all_stocks/ALFA/ALFA.html"}}},
              {"KILO", {{"news_count", 1}, {"tagged_news_count", 1}, {"latest_news", "Kilo Pharma trial misses"},
                        {"news_tags", "Clinical"}, {"news_newest_ns", (kSipNow - 9900) * ns}, {"news_naive", false},
                        {"news_sources", "email"}, {"news_rating", "down_lot"}, {"earnings_ts", nullptr}}},
              {"FXTR", {{"news_count", 0}, {"earnings_ts", (kSipNow + 2 * 86400) * ns}}}};
  J udt = J::object(), gdt = J::object();
  for(const char *c : {"Ticker", "Company", "Sector", "Industry", "Country"}) udt[c] = gdt[c] = "object";
  for(const char *c : {"Market_Cap", "PE", "Price", "Change", "Volume", "Beta", "ATR", "High52_Dist", "Low52_Dist",
                       "Change_From_Open", "Gap", "Perf_Week", "Perf_Month", "Volatility_W", "Volatility_M", "Avg_Volume",
                       "Rel_Volume", "Outstanding", "Float", "Insider_Own", "Inst_Own", "Short_Float", "Short_Ratio"})
    udt[c] = gdt[c] = "float64";
  udt["Source"] = gdt["Source"] = "object";
  udt["Pre_Score"] = "float64";
  for(const char *c : {"Dollar_Volume", "Spread_Pct", "Reference_Close"}) gdt[c] = "float64";
  gdt["Exchange"] = "object";

  bool ok = true;
  ok &= sip_write(d / "meta.json", meta.dump(1) + "\n");
  ok &= sip_write(d / "universe.csv", uni);
  ok &= sip_write(d / "gainers.csv", gai);
  ok &= sip_write(d / "news_hot.json", news.dump() + "\n");
  ok &= sip_write(d / "picks.json", picks.dump() + "\n");
  ok &= sip_write(d / "bars.jsonl", lines);
  ok &= sip_write(d / "bar_errors.json", errors.dump() + "\n");
  ok &= sip_write(d / "bar_sources.json", sources.dump() + "\n");
  ok &= sip_write(d / "inputs.json", inputs.dump() + "\n");
  ok &= sip_write(d / "corrections.json", "{}\n");
  ok &= sip_write(d / "universe_dtypes.json", udt.dump() + "\n");
  ok &= sip_write(d / "gainers_dtypes.json", gdt.dump() + "\n");
  return ok;
}

// The fixture's text: every file, name sorted
inline std::string sip_run_report(const std::map<std::string, std::string> &files) {
  std::string o;
  for(const auto &kv : files)
    o += "== " + kv.first + "\n" + kv.second + (kv.second.empty() || kv.second.back() == '\n' ? "" : "\n") + "==\n";
  return o;
}

}  // namespace parity

#endif  // OTT_PARITY_SIP_RUN_CASE_H
