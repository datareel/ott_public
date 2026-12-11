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
// Stocks in play (SIP), the inputs gather from OTT's own data (docs/PLAN.md section 2.1): the run inputs folder
// sip_run.h reads (the folder osa_prod's osa_sip_inputs writes), built for the stocks the user names from bars only:
//   bars.jsonl        each stock's daily bars (1y) and 5 minute bars (5d) from OTT's bar sources (the order, the
//                     cache), plus the premium regime's SPY / QQQ / SOXX; bar_sources.json, bar_errors.json
//   universe.csv      one screen row a stock, the Finviz columns OSA's screen has, computed from the bars (below),
//                     then OSA's pre-screen (osa_prod cpp/osa_fetch/screens.h prescreen, copied: the price and
//                     volume filters, Pre_Score, the order)
//   gainers.csv       the universe rows up 2% or more, biggest first (OSA's gainers screen is Finviz's; here the
//                     same stocks' moves)
//   meta.json         the settings (OSA's SIP defaults below, or the caller's), the run's time, the phase
//   news_hot.json, picks.json, inputs.json, corrections.json: empty (no news, picks, profile or corrections yet)
// The screen row from the bars (Finviz's meanings): Price = the last price (the last 5 minute bar when it is newer
// than the last daily close), Change = Price / the previous close - 1, Volume = today's volume, Avg_Volume = the
// mean daily volume of the 63 sessions before today (Finviz: 3 months), Rel_Volume = Volume / Avg_Volume, ATR = the
// 14 day average true range (Wilder), Gap = today's open / the previous close - 1, Change_From_Open, Perf_Week (5
// sessions), Perf_Month (21), High52_Dist / Low52_Dist (Price / the 252 session high or low - 1), Volatility_W / _M
// (the mean of (high - low) / close over 5 / 21 sessions). Company, sector, float and short interest stay empty.
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_SIP_INPUTS_H
#define OTT_SCANS_SIP_INPUTS_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "calendar.h"
#include "nlohmann/json.hpp"
#include "sip_settings_defaults.h"
#include "sources.h"

namespace ott {
namespace scans {

// Bars for the gather: (symbol, interval "1d" / "5m", from, to UTC seconds) -> bars oldest first; src = the source
// that answered; false with why
using SipBarsFn = std::function<bool(const std::string &symbol, const std::string &interval, std::int64_t from,
                                     std::int64_t to, std::vector<data::Bar> &out, std::string &src, std::string &why)>;

// The settings the gather writes when the caller gives none: OSA's SIP settings defaults (osa_prod
// cpp/osa_sip_driver/sip_settings_defaults.h, unchanged) with OTT's two changes: short_top 10 (OSA's default 0: OTT
// shows the short day trade list) and charts off (OTT draws no charts here)
inline nlohmann::ordered_json sip_default_settings() {
  nlohmann::ordered_json s = nlohmann::ordered_json::parse(osa_sip_driver::SETTINGS_DEFAULTS_JSON, nullptr, false);
  if(!s.is_object()) s = nlohmann::ordered_json::object();
  s["short_top"] = 10;
  s["charts"] = false;
  return s;
}

namespace sipgather {

using ojson = nlohmann::ordered_json;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

inline std::string num_text(double x) {
  if(std::isnan(x)) return "";
  char b[40];
  std::snprintf(b, sizeof(b), "%.10g", x);
  return b;
}

inline double cnum(const ojson &r, const char *k) {
  auto it = r.find(k);
  return (it != r.end() && it->is_number()) ? it->get<double>() : kNaN;
}
inline std::string cstr(const ojson &r, const char *k) {
  auto it = r.find(k);
  return (it != r.end() && it->is_string()) ? it->get<std::string>() : std::string();
}

// numpy round(x, 1): rint(x * 10) / 10 (osa_fetch screens.h)
inline double np_round1(double x) { return std::nearbyint(x * 10.0) / 10.0; }

// osa_prod cpp/osa_fetch/screens.h prescreen (universe.prescreen + prescreen_score), copied with OTT's row type:
// the price and volume filters, the ETF filter, Pre_Score, best first
inline std::vector<ojson> prescreen(std::vector<ojson> rows, const ojson &S) {
  auto num = [&](const char *k, double d) { return S.contains(k) && S[k].is_number() ? S[k].get<double>() : d; };
  auto flag = [&](const char *k, bool d) { return S.contains(k) && S[k].is_boolean() ? S[k].get<bool>() : d; };
  if(rows.empty()) return rows;
  bool has_avg = false, has_vol = false;
  for(auto &r : rows) {
    if(!std::isnan(cnum(r, "Avg_Volume"))) has_avg = true;
    if(!std::isnan(cnum(r, "Volume"))) has_vol = true;
  }
  std::string vol_col = has_avg ? "Avg_Volume" : has_vol ? "Volume" : "";
  std::vector<ojson> keep;
  double min_price = num("min_price", 1), mover_price = num("movers_min_price", 1), max_price = num("max_price", 0);
  for(auto &r : rows) {
    std::string ls = cstr(r, "Source");
    for(auto &c : ls) c = (char)std::tolower((unsigned char)c);
    bool mover = ls.find("movers") != std::string::npos;
    double p = cnum(r, "Price");
    if((std::isnan(p) ? 0 : p) < (mover ? mover_price : min_price)) continue;
    if(max_price > 0 && (std::isnan(p) ? INFINITY : p) > max_price) continue;
    if(!vol_col.empty()) {
      double v = cnum(r, vol_col.c_str());
      if(!((std::isnan(v) ? 0 : v) >= num("min_avg_volume", 1e6) || mover)) continue;
    }
    if(!flag("include_etfs", false)) {
      std::string ind = cstr(r, "Industry");
      for(auto &c : ind) c = (char)std::tolower((unsigned char)c);
      if(ind.find("exchange traded fund") != std::string::npos) continue;
    }
    keep.push_back(r);
  }
  auto clip = [](double x, double lo, double hi) { return std::isnan(x) ? x : std::max(lo, std::min(hi, x)); };
  auto z = [](double x) { return std::isnan(x) ? 0.0 : x; };
  for(auto &r : keep) {
    double rv = cnum(r, "Rel_Volume");
    if(std::isnan(rv)) rv = cnum(r, "Volume") / cnum(r, "Avg_Volume");
    double atr = cnum(r, "ATR") / cnum(r, "Price");
    double parts = 40 * z(clip(rv, 0, 5) / 5) + 30 * z(clip(std::fabs(cnum(r, "Change")), 0, .15) / .15);
    parts = parts + 15 * z(clip(std::fabs(cnum(r, "Gap")), 0, .10) / .10);
    parts = parts + 15 * z(clip(atr, 0, .10) / .10);
    r["Pre_Score"] = np_round1(parts);
  }
  std::stable_sort(keep.begin(), keep.end(), [](const ojson &a, const ojson &b) {
    double x = cnum(a, "Pre_Score"), y = cnum(b, "Pre_Score");
    if(x != y) return x > y;
    return cstr(a, "Ticker") < cstr(b, "Ticker");
  });
  return keep;
}

// The Finviz columns OSA's universe has (sip_run_case.h order), then Source and Pre_Score
inline const std::vector<std::string> &universe_columns() {
  static const std::vector<std::string> c = {
      "Ticker", "Company", "Sector", "Industry", "Country", "Market_Cap", "PE", "Price", "Change", "Volume", "Beta",
      "ATR", "High52_Dist", "Low52_Dist", "Change_From_Open", "Gap", "Perf_Week", "Perf_Month", "Volatility_W",
      "Volatility_M", "Avg_Volume", "Rel_Volume", "Outstanding", "Float", "Insider_Own", "Inst_Own", "Short_Float",
      "Short_Ratio", "Source", "Pre_Score"};
  return c;
}
inline bool text_column(const std::string &c) {
  return c == "Ticker" || c == "Company" || c == "Sector" || c == "Industry" || c == "Country" || c == "Source";
}

inline std::string csv_field(const std::string &s) {
  if(s.find_first_of(",\"\n\r") == std::string::npos) return s;
  std::string o = "\"";
  for(char c : s) {
    if(c == '"') o += '"';
    o += c;
  }
  return o + "\"";
}

inline std::string rows_csv(const std::vector<ojson> &rows) {
  std::string out;
  const auto &cols = universe_columns();
  for(std::size_t i = 0; i < cols.size(); i++) out += (i ? "," : "") + cols[i];
  out += "\n";
  for(const auto &r : rows) {
    for(std::size_t i = 0; i < cols.size(); i++) {
      if(i) out += ",";
      out += text_column(cols[i]) ? csv_field(cstr(r, cols[i].c_str())) : num_text(cnum(r, cols[i].c_str()));
    }
    out += "\n";
  }
  return out;
}

inline ojson dtypes() {
  ojson d = ojson::object();
  for(const auto &c : universe_columns()) d[c] = text_column(c) ? "object" : "float64";
  return d;
}

// Eastern session day (YYYY-MM-DD) of a UTC second
inline std::string eastern_day(std::int64_t t) {
  return ooa::date_text(ooa::utc_to_eastern_date(t * ooa::kNsPerSecond));
}

// A daily bar's session day: its start may be UTC midnight, Eastern midnight or the open, so six hours on
inline std::string daily_day(std::int64_t t) { return eastern_day(t + 6 * 3600); }

// One stock's screen row from its daily bars (oldest first; the last may be today's) and 5 minute bars
inline ojson screen_row(const std::string &sym, const std::vector<data::Bar> &d, const std::vector<data::Bar> &m,
                        const std::string &today) {
  ojson r = ojson::object();
  r["Ticker"] = sym;
  r["Source"] = "OTT bars";
  if(d.size() < 2) return r;
  // today's daily bar, when the source has one; else the 5 minute bars of today make it
  std::vector<data::Bar> days = d;
  data::Bar t{};
  bool have_today = daily_day(days.back().t) == today;
  std::vector<data::Bar> tm;
  for(const auto &b : m)
    if(eastern_day(b.t) == today) tm.push_back(b);
  if(!have_today && !tm.empty()) {
    t.t = tm.front().t;
    t.o = tm.front().o;
    t.h = tm.front().h;
    t.l = tm.front().l;
    t.c = tm.back().c;
    for(const auto &b : tm) {
      t.h = std::max(t.h, b.h);
      t.l = std::min(t.l, b.l);
      t.v += b.v;
    }
    days.push_back(t);
    have_today = true;
  }
  const data::Bar &cur = days.back();
  const data::Bar &prev = days[days.size() - 2];
  double price = cur.c;
  if(!m.empty() && m.back().t > cur.t) price = m.back().c;
  const std::size_t n = days.size(), last = n - 1;
  r["Price"] = price;
  r["Change"] = prev.c > 0 ? price / prev.c - 1 : kNaN;
  r["Volume"] = cur.v;
  double sv = 0;
  int cnt = 0;
  for(std::size_t i = last >= 63 ? last - 63 : 0; i < last; i++, cnt++) sv += days[i].v;
  double avg = cnt ? sv / cnt : kNaN;
  r["Avg_Volume"] = avg;
  r["Rel_Volume"] = avg > 0 ? cur.v / avg : kNaN;
  // Wilder ATR 14 over the true ranges
  double atr = kNaN;
  if(n >= 15) {
    std::vector<double> tr;
    for(std::size_t i = 1; i < n; i++)
      tr.push_back(std::max({days[i].h - days[i].l, std::fabs(days[i].h - days[i - 1].c), std::fabs(days[i].l - days[i - 1].c)}));
    double a = 0;
    for(int i = 0; i < 14; i++) a += tr[i];
    a /= 14;
    for(std::size_t i = 14; i < tr.size(); i++) a = (a * 13 + tr[i]) / 14;
    atr = a;
  }
  r["ATR"] = atr;
  r["Gap"] = prev.c > 0 ? cur.o / prev.c - 1 : kNaN;
  r["Change_From_Open"] = cur.o > 0 ? price / cur.o - 1 : kNaN;
  auto perf = [&](std::size_t k) { return last >= k && days[last - k].c > 0 ? price / days[last - k].c - 1 : kNaN; };
  r["Perf_Week"] = perf(5);
  r["Perf_Month"] = perf(21);
  double hi = -INFINITY, lo = INFINITY;
  for(std::size_t i = last >= 251 ? last - 251 : 0; i <= last; i++) {
    hi = std::max(hi, days[i].h);
    lo = std::min(lo, days[i].l);
  }
  r["High52_Dist"] = hi > 0 ? price / hi - 1 : kNaN;
  r["Low52_Dist"] = lo > 0 ? price / lo - 1 : kNaN;
  auto vol = [&](std::size_t k) {
    if(n < k) return kNaN;
    double s = 0;
    for(std::size_t i = n - k; i < n; i++) s += days[i].c > 0 ? (days[i].h - days[i].l) / days[i].c : 0;
    return s / k;
  };
  r["Volatility_W"] = vol(5);
  r["Volatility_M"] = vol(21);
  return r;
}

inline void bar_lines(std::string &out, const std::string &sym, const std::vector<data::Bar> &bars, bool daily) {
  for(const auto &b : bars) {
    ojson j = ojson::object();
    j["k"] = daily ? "d" : "m";
    j["s"] = sym;
    if(daily) j["d"] = daily_day(b.t);
    else j["ts"] = b.t;
    j["o"] = b.o;
    j["h"] = b.h;
    j["l"] = b.l;
    j["c"] = b.c;
    j["v"] = b.v;
    j["f"] = 1;
    j["p"] = daily ? "1y" : "5d";
    j["i"] = daily ? "1d" : "5m";
    out += j.dump() + "\n";
  }
}

}  // namespace sipgather

struct SipGatherResult {
  bool ok = false;
  std::string error;
  std::vector<std::string> screened;            // the stocks that passed the pre-screen, best first
  std::map<std::string, std::string> failed;    // stock -> why (no bars, the pre-screen)
  std::map<std::string, std::string> files;     // the folder's files (name -> text)
};

// Gather the run inputs for the tickers at UTC second now; settings: OSA's SIP settings (null = the defaults)
// extra: screen fields per stock (Company, Sector, Industry, Market_Cap, Source) laid over the rows from the bars
inline SipGatherResult sip_gather(const std::vector<std::string> &tickers, std::int64_t now, const nlohmann::ordered_json &settings_in,
                                  const SipBarsFn &bars, const std::map<std::string, nlohmann::ordered_json> *extra = nullptr) {
  using namespace sipgather;
  SipGatherResult res;
  ojson settings = settings_in.is_object() ? settings_in : sip_default_settings();
  const std::string today = eastern_day(now);
  int sod = 0;
  ooa::utc_to_eastern_date(now * ooa::kNsPerSecond, &sod);
  std::string bars_text;
  ojson srcs = ojson::object(), errs = ojson::object();
  std::vector<ojson> rows;
  std::vector<std::string> all = tickers;
  for(const char *x : {"SPY", "QQQ", "SOXX"})
    if(std::find(all.begin(), all.end(), x) == all.end()) all.push_back(x);
  std::set<std::string> asked(tickers.begin(), tickers.end());
  for(const auto &sym : all) {
    std::vector<data::Bar> d, m;
    std::string src, why;
    bool okd = bars(sym, "1d", now - 380 * 86400, now + 60, d, src, why);
    if(okd && !d.empty()) {
      srcs[sym + "|1y|1d"] = src;
      bar_lines(bars_text, sym, d, true);
    } else {
      errs[sym]["1y|1d|0"] = why.empty() ? "no bars from any source" : why;
      if(asked.count(sym)) res.failed[sym] = "no daily bars: " + (why.empty() ? std::string("none") : why);
      continue;
    }
    src.clear();
    why.clear();
    if(bars(sym, "5m", now - 8 * 86400, now + 60, m, src, why) && !m.empty()) {
      srcs[sym + "|5d|5m"] = src;
      bar_lines(bars_text, sym, m, false);
    } else {
      errs[sym]["5d|5m|0"] = why.empty() ? "no bars from any source" : why;
    }
    if(asked.count(sym)) {
      ojson row = screen_row(sym, d, m, today);
      if(extra && extra->count(sym))
        for(auto it = extra->at(sym).begin(); it != extra->at(sym).end(); ++it) row[it.key()] = it.value();
      rows.push_back(row);
    }
  }
  std::vector<ojson> kept = prescreen(rows, settings);
  std::set<std::string> passed;
  for(const auto &r : kept) {
    res.screened.push_back(cstr(r, "Ticker"));
    passed.insert(cstr(r, "Ticker"));
  }
  for(const auto &r : rows)
    if(!passed.count(cstr(r, "Ticker")))
      res.failed[cstr(r, "Ticker")] = "the pre-screen (price under min_price or average volume under min_avg_volume)";
  std::vector<ojson> gainers;
  for(const auto &r : kept)
    if(cnum(r, "Change") >= 0.02) gainers.push_back(r);
  std::stable_sort(gainers.begin(), gainers.end(), [](const ojson &a, const ojson &b) { return cnum(a, "Change") > cnum(b, "Change"); });
  ojson meta = ojson::object();
  std::string iso = ooa::eastern_iso(now * ooa::kNsPerSecond);
  std::string stamp = iso.substr(0, 4) + iso.substr(5, 2) + iso.substr(8, 2) + "_" + iso.substr(11, 2) + iso.substr(14, 2) + iso.substr(17, 2);
  meta["stamp"] = stamp;
  meta["now"] = iso;
  meta["now_ns"] = now * ooa::kNsPerSecond;
  meta["now_wall_ns"] = (ooa::days_from_civil(ooa::utc_to_eastern_date(now * ooa::kNsPerSecond)) * 86400 + sod) * ooa::kNsPerSecond;
  meta["phase"] = sod < 9 * 3600 + 30 * 60 ? "pre" : sod < 16 * 3600 ? "regular" : "post";
  meta["tickers"] = ojson::array({"SPY"});
  meta["settings"] = settings;
  meta["source"] = "ott sip_gather (bars only)";
  res.files["meta.json"] = meta.dump(1) + "\n";
  res.files["universe.csv"] = rows_csv(kept);
  res.files["gainers.csv"] = rows_csv(gainers);
  res.files["universe_dtypes.json"] = dtypes().dump() + "\n";
  res.files["gainers_dtypes.json"] = dtypes().dump() + "\n";
  res.files["bars.jsonl"] = bars_text;
  res.files["bar_sources.json"] = srcs.dump() + "\n";
  res.files["bar_errors.json"] = errs.dump() + "\n";
  res.files["news_hot.json"] = "[]\n";
  res.files["picks.json"] = "[]\n";
  res.files["inputs.json"] = "{}\n";
  res.files["corrections.json"] = "{}\n";
  res.ok = !kept.empty();
  if(!res.ok) res.error = rows.empty() ? "no stock had bars" : "no stock passed the pre-screen";
  return res;
}

// The screen (the Nasdaq screener's table: Ticker, Company, Price, Change, Volume, Market_Cap, Sector, Industry) ->
// the stocks to gather, as OSA's run picks them from its universe: OSA's pre-screen on the screen, the best
// `candidates` by Pre_Score, then the biggest gainers (2% or more) not in yet, up to max_gainers. extra gets each
// picked stock's screen fields (Company, Sector, Industry, Market_Cap, Source "Nasdaq").
inline std::vector<std::string> sip_screen_pick(const data::Table &screen, const nlohmann::ordered_json &settings_in,
                                                std::map<std::string, nlohmann::ordered_json> &extra, int max_gainers = 20) {
  using namespace sipgather;
  ojson settings = settings_in.is_object() ? settings_in : sip_default_settings();
  std::map<std::string, std::size_t> col;
  for(std::size_t i = 0; i < screen.columns.size(); i++) col[screen.columns[i]] = i;
  auto cell = [&](const std::vector<std::string> &r, const char *k) {
    auto it = col.find(k);
    return it != col.end() && it->second < r.size() ? r[it->second] : std::string();
  };
  std::vector<ojson> rows;
  for(const auto &r : screen.rows) {
    ojson o = ojson::object();
    for(const char *k : {"Ticker", "Company", "Sector", "Industry"}) o[k] = cell(r, k);
    for(const char *k : {"Price", "Change", "Volume", "Market_Cap"}) {
      std::string t = cell(r, k);
      o[k] = t.empty() ? ojson(nullptr) : ojson(std::strtod(t.c_str(), nullptr));
    }
    o["Source"] = "Nasdaq";
    rows.push_back(o);
  }
  std::vector<ojson> kept = prescreen(rows, settings);
  int n = settings.contains("candidates") && settings["candidates"].is_number() ? settings["candidates"].get<int>() : 50;
  std::vector<std::string> out;
  std::set<std::string> in;
  auto take = [&](const ojson &r) {
    std::string t = cstr(r, "Ticker");
    if(!in.insert(t).second) return;
    out.push_back(t);
    ojson e = ojson::object();
    for(const char *k : {"Company", "Sector", "Industry", "Source"}) e[k] = cstr(r, k);
    e["Market_Cap"] = std::isnan(cnum(r, "Market_Cap")) ? ojson(nullptr) : ojson(cnum(r, "Market_Cap"));
    extra[t] = e;
  };
  for(std::size_t i = 0; i < kept.size() && (int)i < n; i++) take(kept[i]);
  std::vector<ojson> g;
  for(const auto &r : kept)
    if(cnum(r, "Change") >= 0.02) g.push_back(r);
  std::stable_sort(g.begin(), g.end(), [](const ojson &a, const ojson &b) { return cnum(a, "Change") > cnum(b, "Change"); });
  int added = 0;
  for(const auto &r : g) {
    if(added >= max_gainers) break;
    if(in.count(cstr(r, "Ticker"))) continue;
    take(r);
    added++;
  }
  return out;
}

// Write the gathered files into dir (made when missing). False with why.
inline bool sip_write_inputs(const SipGatherResult &g, const std::string &dir, std::string &why) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::u8path(dir), ec);
  for(const auto &kv : g.files) {
    std::filesystem::path p = std::filesystem::u8path(dir) / std::filesystem::u8path(kv.first);
    std::ofstream f(p, std::ios::binary);
    f << kv.second;
    if(!f) {
      why = "cannot write " + p.u8string();
      return false;
    }
  }
  return true;
}

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_SIP_INPUTS_H
