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
// The watchers (watchers.h).
// ----------------------------------------------------------- //
#include "watchers.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>

namespace ott {
namespace mgr {

namespace {

const int kDay = 24 * 60;

std::string fmt(const char *f, double x) {
  char b[64];
  std::snprintf(b, sizeof(b), f, x);
  return b;
}

std::string price_text(double p) { return p >= 1 ? fmt("%.2f", p) : fmt("%.4g", p); }

std::string big_text(double v) {
  if(v >= 1e12) return fmt("%.1fT", v / 1e12);
  if(v >= 1e9) return fmt("%.1fB", v / 1e9);
  if(v >= 1e6) return fmt("%.1fM", v / 1e6);
  if(v >= 1e3) return fmt("%.0fK", v / 1e3);
  return fmt("%.0f", v);
}

double num(const std::string &s) {
  if(s.empty()) return std::nan("");
  char *end = nullptr;
  double v = std::strtod(s.c_str(), &end);
  return end == s.c_str() ? std::nan("") : v;
}

std::string lower(std::string s) {
  for(char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

int col(const data::Table &t, const char *name, int fallback) {
  for(std::size_t i = 0; i < t.columns.size(); i++)
    if(t.columns[i] == name) return static_cast<int>(i);
  return fallback;
}

std::string at(const std::vector<std::string> &r, int i) { return i >= 0 && i < static_cast<int>(r.size()) ? r[i] : ""; }

// Days from 1970-01-01 (Howard Hinnant's days_from_civil)
long days_from_civil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long>(doe) - 719468;
}

bool parse_day(const std::string &s, long &out) {
  int y, m, d;
  if(s.size() < 10 || std::sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  out = days_from_civil(y, static_cast<unsigned>(m), static_cast<unsigned>(d));
  return true;
}

std::string day_text(long z) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long y = static_cast<long>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp + (mp < 10 ? 3 : -9);
  char b[40];
  std::snprintf(b, sizeof(b), "%04ld-%02u-%02u", y + (m <= 2), m, d);
  return b;
}

Event make(const char *kind, const std::string &symbol, const std::string &key, const std::string &title) {
  Event e;
  e.kind = kind;
  e.symbol = symbol;
  e.key = key;
  e.title = title;
  return e;
}

// The ticker as a word of the headline ("NVDA", "(NVDA)", "NVDA's"), or $NVDA
bool mentions(const std::string &title, const std::string &sym) {
  std::size_t p = 0;
  while((p = title.find(sym, p)) != std::string::npos) {
    const bool left = p == 0 || !std::isalnum(static_cast<unsigned char>(title[p - 1]));
    const std::size_t e = p + sym.size();
    const bool right = e >= title.size() || !std::isalnum(static_cast<unsigned char>(title[e]));
    if(left && right) return true;
    p = e;
  }
  return false;
}

std::string plan_link(const std::string &sym) {
  return data::is_crypto_pair(sym) ? "ott cip " + sym : "ott plan " + sym;
}

}  // namespace

int days_between(const std::string &a, const std::string &b) {
  long x, y;
  if(!parse_day(a, x) || !parse_day(b, y)) return 1 << 20;
  return static_cast<int>(y - x);
}

std::string previous_day(const std::string &day) {
  long z;
  return parse_day(day, z) ? day_text(z - 1) : day;
}

bool load_watch_settings(const std::string &path, WatchSettings &w, std::string *error) {
  std::ifstream f(path);
  if(!f) return true;
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    if(error) *error = path + ": not a JSON object";
    return false;
  }
  auto d = [&](const char *k, double &v) {
    if(j.contains(k) && j[k].is_number()) v = j[k].get<double>();
  };
  auto i = [&](const char *k, int &v) {
    if(j.contains(k) && j[k].is_number()) v = static_cast<int>(j[k].get<double>());
  };
  d("gainer_pct", w.gainer_pct);
  d("gainer_min_price", w.gainer_min_price);
  d("gainer_min_volume", w.gainer_min_volume);
  i("gainer_top", w.gainer_top);
  d("crypto_pct", w.crypto_pct);
  d("crypto_min_volume_usd", w.crypto_min_volume_usd);
  i("crypto_top", w.crypto_top);
  d("move_pct", w.move_pct);
  i("move_minutes", w.move_minutes);
  d("volume_x", w.volume_x);
  i("news_max_age_minutes", w.news_max_age_min);
  i("news_per_symbol", w.news_per_symbol);
  d("position_loss_pct", w.position_loss_pct);
  d("position_gain_pct", w.position_gain_pct);
  i("expiry_days", w.expiry_days);
  d("liquidation_pct", w.liquidation_pct);
  i("earnings_days", w.earnings_days);
  d("iv_jump_points", w.iv_jump_points);
  d("iv_jump_pct", w.iv_jump_pct);
  i("iv_min_days", w.iv_min_days);
  d("flow_volume_oi_x", w.flow_volume_oi_x);
  d("flow_min_volume", w.flow_min_volume);
  d("flow_min_premium", w.flow_min_premium);
  i("flow_top", w.flow_top);
  if(w.gainer_pct <= 0 || w.crypto_pct <= 0 || w.move_pct <= 0 || w.move_minutes < 5 || w.volume_x <= 1) {
    if(error) *error = path + ": gainer_pct, crypto_pct and move_pct are above 0, move_minutes at least 5, volume_x above 1";
    return false;
  }
  return true;
}

json watch_settings_json(const WatchSettings &w) {
  return {{"gainer_pct", w.gainer_pct},
          {"gainer_min_price", w.gainer_min_price},
          {"gainer_min_volume", w.gainer_min_volume},
          {"gainer_top", w.gainer_top},
          {"crypto_pct", w.crypto_pct},
          {"crypto_min_volume_usd", w.crypto_min_volume_usd},
          {"crypto_top", w.crypto_top},
          {"move_pct", w.move_pct},
          {"move_minutes", w.move_minutes},
          {"volume_x", w.volume_x},
          {"news_max_age_minutes", w.news_max_age_min},
          {"news_per_symbol", w.news_per_symbol},
          {"position_loss_pct", w.position_loss_pct},
          {"position_gain_pct", w.position_gain_pct},
          {"expiry_days", w.expiry_days},
          {"liquidation_pct", w.liquidation_pct},
          {"earnings_days", w.earnings_days},
          {"iv_jump_points", w.iv_jump_points},
          {"iv_jump_pct", w.iv_jump_pct},
          {"iv_min_days", w.iv_min_days},
          {"flow_volume_oi_x", w.flow_volume_oi_x},
          {"flow_min_volume", w.flow_min_volume},
          {"flow_min_premium", w.flow_min_premium},
          {"flow_top", w.flow_top}};
}

std::vector<Event> gainer_events(const data::Table &screen, const WatchSettings &w, const std::string &day,
                                 const std::set<std::string> &watched) {
  struct Hit {
    std::string sym, name;
    double price, chg, vol, cap;
  };
  const int ct = col(screen, "Ticker", 0), cn = col(screen, "Company", 1), cp = col(screen, "Price", 2),
            cc = col(screen, "Change", 3), cv = col(screen, "Volume", 4), cm = col(screen, "Market_Cap", 5);
  std::vector<Hit> up, down;
  for(const auto &r : screen.rows) {
    Hit h{at(r, ct), at(r, cn), num(at(r, cp)), num(at(r, cc)), num(at(r, cv)), num(at(r, cm))};
    if(h.sym.empty() || std::isnan(h.price) || std::isnan(h.chg) || std::isnan(h.vol)) continue;
    if(h.price < w.gainer_min_price || h.vol < w.gainer_min_volume) continue;
    if(std::fabs(h.chg) * 100 < w.gainer_pct) continue;
    (h.chg > 0 ? up : down).push_back(h);
  }
  auto by = [](const Hit &a, const Hit &b) { return std::fabs(a.chg) > std::fabs(b.chg); };
  std::stable_sort(up.begin(), up.end(), by);
  std::stable_sort(down.begin(), down.end(), by);
  std::vector<Event> out;
  for(auto *list : {&up, &down})
    for(std::size_t i = 0; i < list->size() && static_cast<int>(i) < w.gainer_top; i++) {
      const Hit &h = (*list)[i];
      const bool rising = h.chg > 0;
      const int step = static_cast<int>(std::floor(std::fabs(h.chg) * 100 / w.gainer_pct));
      Event e = make(rising ? "gainer" : "loser", h.sym,
                     std::string(rising ? "gainer:" : "loser:") + h.sym + ":" + day + ":" + std::to_string(step),
                     h.sym + (rising ? " up " : " down ") + fmt("%.1f%%", std::fabs(h.chg) * 100) + " at " + price_text(h.price));
      e.text = h.name + "; volume " + big_text(h.vol) + (std::isnan(h.cap) || h.cap <= 0 ? "" : ", market cap $" + big_text(h.cap));
      e.link = plan_link(h.sym);
      e.priority = watched.count(h.sym) ? "high" : "normal";
      e.cooldown_min = kDay;
      out.push_back(e);
    }
  return out;
}

std::vector<Event> crypto_mover_events(const std::string &products_json, const WatchSettings &w, const std::string &day,
                                       const std::set<std::string> &watched) {
  std::vector<Event> out;
  json j = json::parse(products_json, nullptr, false);
  if(j.is_discarded() || !j.is_object() || !j.contains("products") || !j["products"].is_array()) return out;
  struct Hit {
    std::string id;
    double price, chg, usd;
  };
  std::vector<Hit> hits;
  auto d = [](const json &p, const char *k) {
    if(!p.contains(k)) return std::nan("");
    if(p[k].is_number()) return p[k].get<double>();
    if(p[k].is_string()) return num(p[k].get<std::string>());
    return std::nan("");
  };
  for(const auto &p : j["products"]) {
    if(!p.is_object()) continue;
    const std::string id = p.value("product_id", "");
    const std::string quote = p.value("quote_currency_id", "");
    if(id.empty() || quote != "USD") continue;   // the USD pair (its USDC twin is the same market)
    if(p.value("trading_disabled", false) || p.value("is_disabled", false)) continue;
    if(p.contains("product_type") && p["product_type"].is_string() && p["product_type"].get<std::string>() != "SPOT") continue;
    if(p.contains("status") && p["status"].is_string() && lower(p["status"].get<std::string>()) != "online") continue;
    const double price = d(p, "price"), chg = d(p, "price_percentage_change_24h"), vol = d(p, "volume_24h");
    if(std::isnan(price) || std::isnan(chg) || std::isnan(vol) || price <= 0) continue;
    if(std::fabs(chg) < w.crypto_pct || vol * price < w.crypto_min_volume_usd) continue;
    hits.push_back({id, price, chg, vol * price});
  }
  std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return std::fabs(a.chg) > std::fabs(b.chg); });
  for(std::size_t i = 0; i < hits.size() && static_cast<int>(i) < w.crypto_top; i++) {
    const Hit &h = hits[i];
    const int step = static_cast<int>(std::floor(std::fabs(h.chg) / w.crypto_pct));
    Event e = make("crypto_mover", h.id, "crypto_mover:" + h.id + ":" + day + ":" + (h.chg > 0 ? "up" : "down") + ":" + std::to_string(step),
                   h.id + (h.chg > 0 ? " up " : " down ") + fmt("%.1f%%", std::fabs(h.chg)) + " in 24h at " + price_text(h.price));
    e.text = "24-hour volume $" + big_text(h.usd);
    e.link = plan_link(h.id);
    e.priority = watched.count(h.id) ? "high" : "normal";
    e.cooldown_min = kDay;
    out.push_back(e);
  }
  return out;
}

std::vector<Event> bar_events(const std::string &symbol, const std::vector<data::Bar> &bars, const WatchSettings &w,
                              std::int64_t now) {
  std::vector<Event> out;
  std::vector<data::Bar> b;
  for(const auto &x : bars)
    if(x.t + 300 <= now) b.push_back(x);   // closed bars only
  if(b.size() < 2) return out;
  const data::Bar &last = b.back();
  if(now - (last.t + 300) > 15 * 60) return out;   // nothing recent (the market is closed for this symbol)
  const std::size_t back = static_cast<std::size_t>(w.move_minutes / 5);
  if(b.size() > back) {
    const double from = b[b.size() - 1 - back].c;
    if(from > 0) {
      const double chg = (last.c - from) / from * 100;
      if(std::fabs(chg) >= w.move_pct) {
        Event e = make("move", symbol, "move:" + symbol + ":" + (chg > 0 ? "up" : "down"),
                       symbol + (chg > 0 ? " up " : " down ") + fmt("%.1f%%", std::fabs(chg)) + " in " +
                           std::to_string(w.move_minutes) + " min at " + price_text(last.c));
        e.text = "from " + price_text(from) + "; the bar's high " + price_text(last.h) + ", low " + price_text(last.l);
        e.link = plan_link(symbol);
        e.priority = std::fabs(chg) >= 2 * w.move_pct ? "high" : "normal";
        e.cooldown_min = 60;
        out.push_back(e);
      }
    }
  }
  if(b.size() >= 6) {
    const std::size_t n = std::min<std::size_t>(20, b.size() - 1);
    double sum = 0;
    for(std::size_t i = b.size() - 1 - n; i < b.size() - 1; i++) sum += b[i].v;
    const double avg = sum / static_cast<double>(n);
    if(avg > 0 && last.v >= w.volume_x * avg) {
      Event e = make("volume", symbol, "volume:" + symbol,
                     symbol + " volume " + fmt("%.1fx", last.v / avg) + " the average at " + price_text(last.c));
      e.text = "5-minute volume " + big_text(last.v) + " against " + big_text(avg) + " (the last " + std::to_string(n) +
               " bars); the bar " + (last.c >= last.o ? "up" : "down") + " from " + price_text(last.o);
      e.link = plan_link(symbol);
      e.cooldown_min = 60;
      out.push_back(e);
    }
  }
  return out;
}

std::string filing_priority(const std::string &form) {
  static const char *high[] = {"8-K", "6-K", "S-1", "S-3", "F-1", "F-3", "S-1/A", "S-3/A", "F-1/A", "F-3/A", "SC 13D", "SC 13D/A", "25-NSE", "15-12B"};
  static const char *normal[] = {"10-Q", "10-K", "20-F", "40-F", "SC 13G", "SC 13G/A", "DEF 14A", "10-K/A", "10-Q/A", "8-K/A", "425", "SC TO-T", "SC 14D9"};
  for(const char *h : high)
    if(form == h) return "high";
  if(form.rfind("424B", 0) == 0) return "high";   // a prospectus: an offering (dilution)
  for(const char *n : normal)
    if(form == n) return "normal";
  return "low";
}

std::vector<Event> filing_events(const std::string &symbol, const data::Table &filings, const std::string &day,
                                 const std::string &prev_day) {
  std::vector<Event> out;
  const int cf = col(filings, "filed", 0), cform = col(filings, "form", 1), ca = col(filings, "accession", 3), cu = col(filings, "url", 4);
  for(const auto &r : filings.rows) {
    const std::string filed = at(r, cf), form = at(r, cform);
    if(filed != day && filed != prev_day) continue;
    const std::string pri = filing_priority(form);
    Event e = make("filing", symbol, "filing:" + at(r, ca), symbol + " filed " + form + " (" + filed + ")");
    e.text = form.rfind("424B", 0) == 0 || form.rfind("S-1", 0) == 0 || form.rfind("S-3", 0) == 0 || form.rfind("F-", 0) == 0
                 ? "an offering or shelf registration: possible dilution"
                 : form.rfind("8-K", 0) == 0 || form == "6-K" ? "a current report: news the company must disclose" : "";
    e.link = at(r, cu);
    e.priority = pri;
    e.cooldown_min = 7 * kDay;
    out.push_back(e);
  }
  return out;
}

std::vector<Event> news_events(const data::Table &news, const WatchSettings &w, std::int64_t now,
                               const std::map<std::string, std::string> &names_of) {
  std::vector<Event> out;
  std::map<std::string, int> sent;
  static const char *hot[] = {"halt", "offering", "fda", "approval", "acquire", "acquisition", "buyout", "merger", "to be acquired",
                              "bankrupt", "chapter 11", "guidance", "downgrade", "upgrade", "recall", "sec charges", "delist",
                              "reverse split", "short report", "investigation", "beats", "misses"};
  const int ct = col(news, "time", 0), cs = col(news, "symbol", 1), cti = col(news, "title", 2), cl = col(news, "link", 3),
            cso = col(news, "source", 4);
  std::set<std::string> seen;
  std::vector<std::vector<std::string>> rows = news.rows;   // newest first (the per-symbol limit keeps the newest)
  std::stable_sort(rows.begin(), rows.end(), [&](const std::vector<std::string> &x, const std::vector<std::string> &y) {
    return num(at(x, ct)) > num(at(y, ct));
  });
  for(const auto &r : rows) {
    const double t = num(at(r, ct));
    const std::string title = at(r, cti), link = at(r, cl), sym = at(r, cs);
    if(std::isnan(t) || title.empty()) continue;
    if(now - static_cast<std::int64_t>(t) > static_cast<std::int64_t>(w.news_max_age_min) * 60) continue;
    const std::string key = "news:" + (link.empty() ? sym + ":" + title : link);
    if(!seen.insert(lower(title)).second) continue;   // the same headline from two sources
    Event e = make("news", sym, key, sym + ": " + title);
    const std::string lt = lower(title);
    // a feed's headline that does not name the stock is market news: logged, not sent
    const bool names = mentions(title, sym) || (names_of.count(sym) && !names_of.at(sym).empty() &&
                                                lt.find(lower(names_of.at(sym))) != std::string::npos);
    bool is_hot = false;
    for(const char *h : hot)
      if(lt.find(h) != std::string::npos) {
        is_hot = true;
        break;
      }
    e.priority = !names ? "low" : is_hot ? "high" : "normal";
    if(names && ++sent[sym] > w.news_per_symbol) e.priority = "low";
    e.text = at(r, cso);
    e.link = link;
    e.cooldown_min = 7 * kDay;
    out.push_back(e);
  }
  return out;
}

std::string halt_reason(const std::string &code) {
  static const std::map<std::string, std::string> names = {
      {"T1", "news pending"}, {"T2", "news released"}, {"T3", "news and resumption times"}, {"T5", "single stock trading pause"},
      {"T6", "extraordinary market activity"}, {"T7", "quotation only period"}, {"T8", "ETF"}, {"T12", "information requested by Nasdaq"},
      {"H4", "non-compliance"}, {"H9", "not current in filings"}, {"H10", "SEC trading suspension"}, {"H11", "regulatory concern"},
      {"LUDP", "volatility trading pause"}, {"LUDS", "volatility pause, straddle condition"}, {"MWC1", "market-wide circuit breaker level 1"},
      {"MWC2", "market-wide circuit breaker level 2"}, {"MWC3", "market-wide circuit breaker level 3"}, {"IPO1", "IPO not yet trading"},
      {"M", "volatility trading pause"}, {"D", "security deletion"}};
  auto it = names.find(code);
  return it == names.end() ? code : it->second + " (" + code + ")";
}

std::vector<Event> halt_events(const data::Table &halts, const std::set<std::string> &watched, const std::string &day) {
  std::vector<Event> out;
  const int cd = col(halts, "halt_date", 0), ct = col(halts, "halt_time", 1), cs = col(halts, "symbol", 2), cn = col(halts, "name", 3),
            cr = col(halts, "reason", 5), crt = col(halts, "resume_trade_time", 8);
  for(const auto &r : halts.rows) {
    const std::string sym = at(r, cs), date = at(r, cd), t = at(r, ct);
    if(sym.empty() || date != day) continue;
    const bool w = watched.count(sym) > 0;
    const std::string why = halt_reason(at(r, cr));
    Event e = make("halt", sym, "halt:" + sym + ":" + date + ":" + t, sym + " halted at " + t + ": " + why);
    e.text = at(r, cn);
    e.link = "ott plan " + sym;
    e.priority = w ? "high" : "normal";
    e.cooldown_min = kDay;
    out.push_back(e);
    const std::string resumed = at(r, crt);
    if(!resumed.empty()) {
      Event x = make("halt", sym, "resume:" + sym + ":" + date + ":" + t, sym + " resumed trading at " + resumed + " (halted " + t + ")");
      x.text = at(r, cn);
      x.link = e.link;
      x.priority = e.priority;
      x.cooldown_min = kDay;
      out.push_back(x);
    }
  }
  return out;
}

double atm_iv(const data::Table &chain, const std::string &today, int min_days, std::string *expiry) {
  const int ce = col(chain, "expiry", 2), ck = col(chain, "strike", 4), civ = col(chain, "iv", 10),
            cu = col(chain, "underlying_price", 15);
  std::string best;
  double spot = 0;
  for(const auto &r : chain.rows) {
    const std::string e = at(r, ce);
    if(e.size() != 10 || days_between(today, e) < min_days) continue;
    if(best.empty() || e < best) best = e;
    if(spot <= 0) spot = std::atof(at(r, cu).c_str());
  }
  if(best.empty() || spot <= 0) return 0;
  double near = -1;
  for(const auto &r : chain.rows)
    if(at(r, ce) == best) {
      const double k = std::atof(at(r, ck).c_str());
      if(near < 0 || std::fabs(k - spot) < std::fabs(near - spot)) near = k;
    }
  double sum = 0;
  int n = 0;
  for(const auto &r : chain.rows)
    if(at(r, ce) == best && std::fabs(std::atof(at(r, ck).c_str()) - near) < 1e-9) {
      double iv = std::atof(at(r, civ).c_str());
      if(iv > 0 && iv < 5) iv *= 100;   // a fraction (0.35) as points (35)
      if(iv > 0) sum += iv, n++;
    }
  if(!n) return 0;
  if(expiry) *expiry = best;
  return sum / n;
}

std::vector<Event> iv_events(const std::string &symbol, double iv_now, double iv_base, const WatchSettings &w, const std::string &day,
                             bool held) {
  std::vector<Event> out;
  if(iv_now <= 0 || iv_base <= 0) return out;
  const double d = iv_now - iv_base;
  if(std::fabs(d) < w.iv_jump_points && std::fabs(d) / iv_base * 100 < w.iv_jump_pct) return out;
  char b[160];
  std::snprintf(b, sizeof b, "%s implied volatility %s to %.1f (from %.1f at the day's first reading, %+.1f points)", symbol.c_str(),
                d > 0 ? "jumped" : "dropped", iv_now, iv_base, d);
  Event e = make("iv", symbol, "iv:" + symbol + ":" + day + (d > 0 ? ":up" : ":down"), b);
  e.text = d > 0 ? "options are pricing a bigger move (news, earnings, a halt?)" : "the options' premium is coming out (an event passed?)";
  e.link = "ott options " + symbol;
  e.priority = held ? "high" : "normal";
  e.cooldown_min = kDay;
  out.push_back(e);
  return out;
}

std::vector<Event> flow_events(const std::string &symbol, const data::Table &chain, const WatchSettings &w, const std::string &day,
                               bool held) {
  struct Hit {
    std::string option, type, expiry;
    double strike, volume, oi, premium;
  };
  std::vector<Hit> hits;
  const int co = col(chain, "option", 0), ce = col(chain, "expiry", 2), cty = col(chain, "type", 3), ck = col(chain, "strike", 4),
            cb = col(chain, "bid", 5), ca = col(chain, "ask", 6), cl = col(chain, "last", 7), cv = col(chain, "volume", 8),
            coi = col(chain, "open_interest", 9);
  for(const auto &r : chain.rows) {
    const double v = std::atof(at(r, cv).c_str()), oi = std::atof(at(r, coi).c_str());
    const double bid = std::atof(at(r, cb).c_str()), ask = std::atof(at(r, ca).c_str()), last = std::atof(at(r, cl).c_str());
    const double mid = bid > 0 && ask > 0 ? (bid + ask) / 2 : last;
    const double premium = v * mid * 100;
    if(v < w.flow_min_volume || premium < w.flow_min_premium) continue;
    if(oi > 0 && v < w.flow_volume_oi_x * oi) continue;
    hits.push_back({at(r, co), at(r, cty), at(r, ce), std::atof(at(r, ck).c_str()), v, oi, premium});
  }
  std::sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b) { return a.premium > b.premium; });
  if(static_cast<int>(hits.size()) > w.flow_top) hits.resize(std::max(0, w.flow_top));
  std::vector<Event> out;
  for(const Hit &h : hits) {
    char b[200];
    std::snprintf(b, sizeof b, "%s unusual options flow: %s %s %g, %.0f contracts on %.0f open, $%.0fk premium", symbol.c_str(),
                  h.expiry.c_str(), h.type.c_str(), h.strike, h.volume, h.oi, h.premium / 1000);
    Event e = make("flow", symbol, "flow:" + (h.option.empty() ? symbol + h.expiry + h.type : h.option) + ":" + day, b);
    e.text = "volume over open interest: new positions opening (the side, buyer or seller, is not known from the chain)";
    e.link = "ott options " + symbol + " --chain";
    e.priority = held ? "high" : "normal";
    e.cooldown_min = kDay;
    out.push_back(e);
  }
  return out;
}

std::vector<Event> earnings_events(const data::Table &earnings, const std::set<std::string> &watched,
                                   const std::set<std::string> &held, const WatchSettings &w, const std::string &today) {
  std::vector<Event> out;
  const int cd = col(earnings, "date", 0), cs = col(earnings, "symbol", 1), ch = col(earnings, "hour", 2), ce = col(earnings, "eps_estimate", 3);
  for(const auto &r : earnings.rows) {
    const std::string sym = at(r, cs), date = at(r, cd);
    const bool is_held = held.count(sym) > 0;
    if(!is_held && !watched.count(sym)) continue;
    const int days = days_between(today, date);
    if(days < 0 || days > w.earnings_days) continue;
    const std::string hour = at(r, ch);
    const std::string when = hour == "bmo" ? " before the open" : hour == "amc" ? " after the close" : "";
    Event e = make("earnings", sym, "earnings:" + sym + ":" + date + ":" + today,
                   sym + " reports earnings " + (days == 0 ? "today" : days == 1 ? "tomorrow" : date) + when);
    e.text = (is_held ? "you hold it: an earnings gap can jump a stop" : "on the watch list") +
             (at(r, ce).empty() ? std::string() : "; EPS estimate " + at(r, ce));
    e.link = "ott plan " + sym;
    e.priority = is_held && days <= 1 ? "high" : "normal";
    e.cooldown_min = kDay;
    out.push_back(e);
  }
  return out;
}

std::vector<Event> position_events(const std::vector<PositionInfo> &pos, const WatchSettings &w, const std::string &today) {
  std::vector<Event> out;
  for(const auto &p : pos) {
    if(p.qty == 0) continue;
    const std::string side = p.qty < 0 ? "short" : "long";
    if(p.cost > 0) {
      const double pct = p.unrealized / p.cost * 100;
      if(pct <= -w.position_loss_pct) {
        const int step = static_cast<int>(std::floor(-pct / w.position_loss_pct));
        Event e = make("position", p.symbol, "position:loss:" + p.symbol + ":" + std::to_string(step),
                       p.symbol + " " + side + " down " + fmt("%.1f%%", -pct) + " (" + fmt("%.2f", p.unrealized) + ")");
        e.text = "mark " + price_text(p.mark) + "; is the stop still where the plan put it?";
        e.link = "ott positions";
        e.priority = step >= 2 ? "high" : "normal";
        e.cooldown_min = kDay;
        out.push_back(e);
      } else if(pct >= w.position_gain_pct) {
        const int step = static_cast<int>(std::floor(pct / w.position_gain_pct));
        Event e = make("position", p.symbol, "position:gain:" + p.symbol + ":" + std::to_string(step),
                       p.symbol + " " + side + " up " + fmt("%.1f%%", pct) + " (+" + fmt("%.2f", p.unrealized) + ")");
        e.text = "mark " + price_text(p.mark) + "; a target to sell into, or a stop to raise?";
        e.link = "ott positions";
        e.cooldown_min = kDay;
        out.push_back(e);
      }
    }
    if(!p.expiry.empty()) {
      const int days = days_between(today, p.expiry);
      if(days >= 0 && days <= w.expiry_days) {
        Event e = make("expiry", p.symbol, "expiry:" + p.symbol + ":" + today,
                       p.symbol + " expires " + (days == 0 ? "today" : days == 1 ? "tomorrow" : p.expiry));
        e.text = p.short_option_itm ? "short and in the money: assignment risk; close or roll it"
                                    : p.qty < 0 ? "short option: watch for assignment if it moves in the money"
                                                : "long option: sell it before the close or it expires (worthless if out of the money)";
        e.link = "ott positions";
        e.priority = p.short_option_itm || days == 0 ? "high" : "normal";
        e.cooldown_min = kDay;
        out.push_back(e);
      }
    }
    if(p.liq_price > 0 && p.mark > 0) {
      const double dist = std::fabs(p.mark - p.liq_price) / p.mark * 100;
      if(dist <= w.liquidation_pct) {
        Event e = make("liquidation", p.symbol, "liquidation:" + p.symbol, p.symbol + " " + fmt("%.1f%%", dist) +
                                                                               " from liquidation at " + price_text(p.liq_price));
        e.text = "mark " + price_text(p.mark) + "; add margin, cut the size, or close it";
        e.link = "ott positions";
        e.priority = dist <= w.liquidation_pct / 2 ? "urgent" : "high";
        e.state = "open";
        out.push_back(e);
      } else {
        Event e = make("liquidation", p.symbol, "liquidation:" + p.symbol, p.symbol + " near liquidation");
        e.state = "clear";
        e.priority = "high";
        out.push_back(e);
      }
    }
  }
  return out;
}

std::string short_company_name(const std::string &name) {
  static const char *cut[] = {",", " Inc", " Corp", " Corporation", " Common Stock", " Class ", " Ltd", " Limited", " Holdings",
                              " Holding", " plc", " PLC", " Co.", " Company", " Ordinary", " American Depositary", " N.V.",
                              " S.A.", " AG", " SE", " Group", " Technologies", " Incorporated", " L.P.", " LP", " Trust"};
  std::size_t end = name.size();
  for(const char *c : cut) {
    std::size_t p = name.find(c);
    if(p != std::string::npos && p > 0) end = std::min(end, p);
  }
  std::string s = name.substr(0, end);
  while(!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
  return s.size() >= 3 ? s : "";
}

data::Table read_tsv(const std::string &path) {
  data::Table t;
  std::ifstream f(path);
  std::string line;
  bool head = true;
  while(std::getline(f, line)) {
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(line.empty()) continue;
    std::vector<std::string> v;
    std::stringstream ss(line);
    std::string c;
    while(std::getline(ss, c, '\t')) v.push_back(c);
    if(head) {
      t.columns = v;
      head = false;
    } else {
      t.rows.push_back(v);
    }
  }
  return t;
}

}  // namespace mgr
}  // namespace ott
