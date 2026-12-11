// OTT STAND-IN (cpp/ott_scans/ooa_options): ooa_prod cpp/src/agents/osa_signals.cpp at a0f84dc without the
// functions that read or write OSA's data folder (standalone, line_symbol, osa_data_dir, read_osa_feed, osa_inputs,
// publish_osa_watch; $HOME / $OSA_DATA): OTT fills OsaFeedSymbol from its own bars. Everything else unchanged.
// osa_signals.cpp - OSA's stock data for the AI trader (see osa_signals.h)
#include "osa_signals.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "calendar.h"

namespace ooa {

using J = nlohmann::json;

namespace {
double r2(double v) { return std::round(v * 100) / 100; }
double r1(double v) { return std::round(v * 10) / 10; }

bool number(const J &j, const char *k, double &out) {
  auto it = j.find(k);
  if(it == j.end() || !it->is_number()) return false;
  out = it->get<double>();
  return true;
}

// The daily history fields from closes / highs / lows (oldest first), as price_history writes them
J history_of(const std::vector<std::string> &dates, const std::vector<OsaFeedBar> &bars) {
  const std::size_t n = bars.size();
  double close = bars.back().c;
  J out = {{"date", dates.back()}, {"close", r2(close)}, {"source", "OSA market feed daily bars"}};
  for(int k : {5, 10, 20, 60}) {
    std::string key = "change_" + std::to_string(k) + "d_pct";
    if(n > static_cast<std::size_t>(k)) {
      double then = bars[n - 1 - k].c;
      out[key] = then > 0 ? J(r2((close / then - 1) * 100)) : J();
    } else {
      out[key] = nullptr;
    }
  }
  int streak = 0;
  for(std::size_t i = n - 1; i > 0; i--) {
    double c = bars[i].c, p = bars[i - 1].c;
    int d = c > p ? 1 : c < p ? -1 : 0;
    if(d == 0 || (streak != 0 && (d > 0) != (streak > 0))) break;
    streak += d;
  }
  out["streak_days"] = streak;
  double hi = -1e300, lo = 1e300;
  for(std::size_t i = n > 20 ? n - 20 : 0; i < n; i++) {
    hi = std::max(hi, bars[i].h);
    lo = std::min(lo, bars[i].l);
  }
  if(hi > 0 && lo < 1e300 && lo > 0) {
    out["high_20d"] = r2(hi);
    out["low_20d"] = r2(lo);
    out["from_high_20d_pct"] = r2((close / hi - 1) * 100);
    out["from_low_20d_pct"] = r2((close / lo - 1) * 100);
  }
  // RSI 14 (Wilder's smoothing over every day there is)
  if(n >= 15) {
    double gain = 0, loss = 0;
    for(std::size_t i = 1; i <= 14; i++) {
      double d = bars[i].c - bars[i - 1].c;
      if(d > 0) gain += d;
      else loss -= d;
    }
    gain /= 14;
    loss /= 14;
    for(std::size_t i = 15; i < n; i++) {
      double d = bars[i].c - bars[i - 1].c;
      gain = (gain * 13 + (d > 0 ? d : 0)) / 14;
      loss = (loss * 13 + (d < 0 ? -d : 0)) / 14;
    }
    out["rsi_14"] = loss == 0 ? 100.0 : r2(100 - 100 / (1 + gain / loss));
  } else {
    out["rsi_14"] = nullptr;
  }
  for(int k : {50, 200}) {
    std::string key = "sma_" + std::to_string(k);
    if(n >= static_cast<std::size_t>(k)) {
      double s = 0;
      for(std::size_t i = n - k; i < n; i++) s += bars[i].c;
      out[key] = r2(s / k);
    } else {
      out[key] = nullptr;
    }
  }
  return out;
}
}  // namespace

J feed_history(const OsaFeedSymbol &s) {
  if(s.daily.size() < 2) return J();
  std::vector<std::string> dates;
  std::vector<OsaFeedBar> bars;
  std::size_t skip = s.daily.size() > 260 ? s.daily.size() - 260 : 0;   // about a year
  for(const auto &kv : s.daily) {
    if(skip > 0) {
      skip--;
      continue;
    }
    dates.push_back(kv.first);
    bars.push_back(kv.second);
  }
  return history_of(dates, bars);
}

J feed_intraday(const OsaFeedSymbol &s, Timestamp now) {
  const Date today = utc_to_eastern_date(now);
  std::vector<std::pair<std::int64_t, OsaFeedBar>> bars;   // today's, oldest first
  std::vector<int> sods;
  for(const auto &kv : s.minutes) {
    int sod = 0;
    if(utc_to_eastern_date(kv.first * kNsPerSecond, &sod) == today) {
      bars.push_back(kv);
      sods.push_back(sod);
    }
  }
  if(bars.empty()) return J();
  const OsaFeedBar &lastb = bars.back().second;
  const std::int64_t last_ts = bars.back().first;
  const int last_sod = sods.back();
  double last = lastb.c;
  J out = {{"last_bar", eastern_iso(last_ts * kNsPerSecond)}, {"last", r2(last)},
           {"session", last_sod < 9 * 3600 + 30 * 60 ? "pre" : last_sod < 16 * 3600 ? "regular" : "post"},
           {"source", "OSA market feed 5 minute bars"}};
  if(!s.daily.empty()) {
    double prev = s.daily.rbegin()->second.c;
    out["prev_close"] = r2(prev);
    out["change_today_pct"] = prev > 0 ? J(r2((last / prev - 1) * 100)) : J();
  }
  for(int mins : {30, 60}) {
    std::string key = "change_" + std::to_string(mins) + "m_pct";
    out[key] = nullptr;
    for(std::size_t i = bars.size(); i-- > 0;)
      if(bars[i].first <= last_ts - mins * 60) {
        double then = bars[i].second.c;
        if(then > 0) out[key] = r2((last / then - 1) * 100);
        break;
      }
  }
  double open = 0, hi = -1e300, lo = 1e300, pv = 0, vol = 0;
  for(std::size_t i = 0; i < bars.size(); i++) {
    if(sods[i] < 9 * 3600 + 30 * 60 || sods[i] >= 16 * 3600) continue;
    const OsaFeedBar &b = bars[i].second;
    if(open == 0) open = b.o;
    hi = std::max(hi, b.h);
    lo = std::min(lo, b.l);
    pv += (b.h + b.l + b.c) / 3 * b.v;
    vol += b.v;
  }
  if(open > 0) {
    out["open"] = r2(open);
    out["from_open_pct"] = r2((last / open - 1) * 100);
    out["high"] = r2(hi);
    out["low"] = r2(lo);
    out["range_position_pct"] = hi > lo ? J(r1((last - lo) / (hi - lo) * 100)) : J();
    out["volume"] = static_cast<std::int64_t>(std::llround(vol));
    if(vol > 0) {
      double vwap = pv / vol;
      out["vwap"] = r2(vwap);
      out["vs_vwap_pct"] = r2((last / vwap - 1) * 100);
    }
  }
  return out;
}

J short_interest(const J &inputs, const std::string &sym) {
  if(!inputs.is_object() || !inputs.contains("symbols") || !inputs["symbols"].is_object()) return J();
  const J &all = inputs["symbols"];
  auto it = all.find(sym);
  if(it == all.end() || !it->is_object()) return J();
  double pct = 0, ratio = 0, fl = 0;
  bool has_pct = number(*it, "shortPercentOfFloat", pct), has_ratio = number(*it, "shortRatio", ratio);
  if(!has_pct && !has_ratio) return J();
  J out = {{"short_pct_of_float", has_pct ? J(r2(pct * 100)) : J()}, {"days_to_cover", has_ratio ? J(r2(ratio)) : J()},
           {"source", "OSA inputs: Yahoo's short interest (reported twice a month)"}};
  if(number(*it, "floatShares", fl)) out["float_shares"] = static_cast<std::int64_t>(std::llround(fl));
  if(inputs.contains("updated") && inputs["updated"].is_string()) out["as_of"] = inputs["updated"];
  return out;
}

J flow_side(const std::vector<QuoteUpdate> &qs) {
  std::int64_t v[2][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}};   // [call, put][at_ask, at_bid, between, unknown]
  for(const QuoteUpdate &q : qs) {
    if(q.volume <= 0) continue;
    int side = 3;
    if(q.last > 0 && (q.bid > 0 || q.ask > 0)) side = q.ask > 0 && q.last >= q.ask ? 0 : q.bid > 0 && q.last <= q.bid ? 1 : 2;
    v[q.contract.right == OptionRight::Call ? 0 : 1][side] += q.volume;
  }
  J out;
  J tags = J::array();
  const char *names[2] = {"call", "put"};
  for(int r = 0; r < 2; r++) {
    std::string n = names[r];
    out[n + "_volume_at_ask"] = v[r][0];
    out[n + "_volume_at_bid"] = v[r][1];
    out[n + "_volume_between"] = v[r][2];
    out[n + "_volume_unknown"] = v[r][3];
    std::int64_t sided = v[r][0] + v[r][1];
    out[n + "s_bought_pct"] = sided > 0 ? J(r1(100.0 * static_cast<double>(v[r][0]) / static_cast<double>(sided))) : J();
    if(v[r][0] >= 200 && v[r][0] >= 2 * v[r][1]) tags.push_back(n + "_buying");
    if(v[r][1] >= 200 && v[r][1] >= 2 * v[r][0]) tags.push_back(n + "_selling");
  }
  out["tags"] = tags;
  out["method"] = "each contract's volume today by its last trade against its quote: at or over the ask bought, at or "
                  "under the bid sold (covered calls and other premium selling); a proxy";
  return out;
}

}  // namespace ooa
