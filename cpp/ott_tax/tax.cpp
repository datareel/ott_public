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
// OTT's tax tools: lots, wash sales, the estimate, harvesting, the wash sale guard, Form 8949 (tax.h).
// ----------------------------------------------------------- //
#include "tax.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>

#include "nlohmann/json.hpp"

namespace ott {
namespace tax {

using json = nlohmann::json;

namespace {

void set_err(std::string *e, const std::string &m) {
  if(e) *e = m;
}

std::string upper(std::string s) {
  for(char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
std::string lower(std::string s) {
  for(char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}
std::string trim(const std::string &s) {
  std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

// One CSV line (double quotes may hold commas; "" is a quote)
std::vector<std::string> csv_split(const std::string &line) {
  std::vector<std::string> out;
  std::string cur;
  bool q = false;
  for(std::size_t i = 0; i < line.size(); i++) {
    char c = line[i];
    if(q) {
      if(c == '"' && i + 1 < line.size() && line[i + 1] == '"') cur += '"', i++;
      else if(c == '"') q = false;
      else cur += c;
    } else if(c == '"') {
      q = true;
    } else if(c == ',') {
      out.push_back(trim(cur));
      cur.clear();
    } else {
      cur += c;
    }
  }
  out.push_back(trim(cur));
  return out;
}

bool parse_num(const std::string &s0, double &v) {
  std::string s;
  for(char c : s0)
    if(c != '$' && c != ',' && c != ' ') s += c;
  if(s.empty()) return false;
  bool neg = false;
  if(s.front() == '(' && s.back() == ')') neg = true, s = s.substr(1, s.size() - 2);
  char *end = nullptr;
  v = std::strtod(s.c_str(), &end);
  if(!end || *end) return false;
  if(neg) v = -v;
  return std::isfinite(v);
}

std::string num(double v, int dp = 2) {
  if(std::fabs(v) < 0.5 * std::pow(10.0, -dp)) v = 0;
  char b[64];
  std::snprintf(b, sizeof b, "%.*f", dp, v);
  return b;
}
std::string qty_str(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.8f", q);
  std::string s = b;
  while(!s.empty() && s.back() == '0') s.pop_back();
  if(!s.empty() && s.back() == '.') s.pop_back();
  return s;
}

std::string csv_field(const std::string &s) {
  if(s.find_first_of(",\"\n") == std::string::npos) return s;
  std::string o = "\"";
  for(char c : s) o += c == '"' ? std::string("\"\"") : std::string(1, c);
  return o + "\"";
}

double jnum(const json &j, const char *k, double d = 0) {
  auto it = j.find(k);
  if(it == j.end() || it->is_null()) return d;
  if(it->is_number()) return it->get<double>();
  if(it->is_string()) {
    double v;
    if(parse_num(it->get<std::string>(), v)) return v;
  }
  return d;
}
std::string jstr(const json &j, const char *k) {
  auto it = j.find(k);
  return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

const double kEps = 1e-9;
const double kBig = std::numeric_limits<double>::infinity();

}  // namespace

// ---- days ----

Day days_from_civil(int y, int m, int d) {
  y -= m <= 2;
  const Day era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<Day>(doe) - 719468;
}

void civil_from_days(Day z, int &y, int &m, int &d) {
  z += 719468;
  const Day era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = static_cast<int>(static_cast<Day>(yoe) + era * 400 + (m <= 2));
}

int year_of(Day d) {
  int y, m, dd;
  civil_from_days(d, y, m, dd);
  return y;
}

bool parse_date(const std::string &s0, Day &out) {
  std::string s = trim(s0);
  int y = 0, m = 0, d = 0;
  if(s.size() >= 10 && s[4] == '-' && s[7] == '-') {
    y = std::atoi(s.substr(0, 4).c_str());
    m = std::atoi(s.substr(5, 2).c_str());
    d = std::atoi(s.substr(8, 2).c_str());
  } else {
    std::size_t a = s.find('/'), b = a == std::string::npos ? a : s.find('/', a + 1);
    if(b == std::string::npos) return false;
    m = std::atoi(s.substr(0, a).c_str());
    d = std::atoi(s.substr(a + 1, b - a - 1).c_str());
    y = std::atoi(s.substr(b + 1, 4).c_str());
    if(y < 100) y += 2000;
  }
  if(y < 1900 || y > 2200 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  out = days_from_civil(y, m, d);
  int yy, mm, dd;
  civil_from_days(out, yy, mm, dd);
  return yy == y && mm == m && dd == d;
}

std::string date_text(Day v) {
  int y, m, d;
  civil_from_days(v, y, m, d);
  char b[16];
  std::snprintf(b, sizeof b, "%04d-%02d-%02d", y, m, d);
  return b;
}

Day add_years(Day v, int n) {
  int y, m, d;
  civil_from_days(v, y, m, d);
  y += n;
  if(m == 2 && d == 29) {
    const bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    if(!leap) d = 28;
  }
  return days_from_civil(y, m, d);
}

bool is_long_term(Day hold_start, Day sold) { return sold > add_years(hold_start, 1); }
Day long_term_day(Day hold_start) { return add_years(hold_start, 1) + 1; }

// ---- kinds ----

const char *kind_name(Kind k) {
  switch(k) {
    case Kind::Stock: return "stock";
    case Kind::Option: return "option";
    case Kind::Crypto: return "crypto";
    case Kind::Sec1256: return "1256";
  }
  return "stock";
}

bool parse_kind(const std::string &s0, Kind &k) {
  std::string s = lower(trim(s0));
  if(s.empty() || s == "stock" || s == "etf" || s == "equity" || s == "fund") k = Kind::Stock;
  else if(s == "option" || s == "opt") k = Kind::Option;
  else if(s == "crypto" || s == "coin" || s == "spot") k = Kind::Crypto;
  else if(s == "1256" || s == "future" || s == "futures" || s == "index_option" || s == "sec1256") k = Kind::Sec1256;
  else return false;
  return true;
}

bool occ_parts(const std::string &sym0, std::string &underlying, char &right) {
  std::string s;
  for(char c : sym0)
    if(c != ' ') s += c;
  // root (1-6 letters, maybe a digit), yymmdd, C or P, 8 strike digits
  if(s.size() < 16) return false;
  const std::size_t tail = s.size() - 15;
  for(std::size_t i = tail; i < tail + 6; i++)
    if(!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  char r = static_cast<char>(std::toupper(static_cast<unsigned char>(s[tail + 6])));
  if(r != 'C' && r != 'P') return false;
  for(std::size_t i = tail + 7; i < s.size(); i++)
    if(!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
  underlying = upper(s.substr(0, tail));
  // weekly / mini roots that share the index (SPXW -> SPX, NDXP -> NDX)
  if(underlying == "SPXW") underlying = "SPX";
  if(underlying == "NDXP") underlying = "NDX";
  right = r;
  return !underlying.empty();
}

// ---- trades in ----

namespace {

std::string norm_action(const std::string &a0) {
  std::string a = upper(trim(a0));
  for(char &c : a)
    if(c == ' ' || c == '-') c = '_';
  if(a == "BTO" || a == "BUY_TO_OPEN" || a == "B" || a == "BOUGHT") return "BUY";
  if(a == "STC" || a == "SELL_TO_CLOSE" || a == "S" || a == "SOLD") return "SELL";
  if(a == "STO" || a == "SELL_TO_OPEN" || a == "SELL_SHORT" || a == "SS") return "SHORT";
  if(a == "BTC" || a == "BUY_TO_COVER" || a == "BUY_TO_CLOSE") return "COVER";
  if(a == "EXPIRED" || a == "EXPIRE") return "EXPIRE";
  return a;
}

bool valid_action(const std::string &a) {
  return a == "BUY" || a == "SELL" || a == "SHORT" || a == "COVER" || a == "EXPIRE";
}

}  // namespace

bool read_trades_csv(const std::string &path, std::vector<Trade> &out, std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  std::string line;
  std::map<std::string, std::size_t> col;
  int n = 0;
  while(std::getline(f, line)) {
    n++;
    if(trim(line).empty() || trim(line)[0] == '#') continue;
    std::vector<std::string> v = csv_split(line);
    if(col.empty()) {
      for(std::size_t i = 0; i < v.size(); i++) col[lower(v[i])] = i;
      for(const char *need : {"date", "symbol", "action", "qty", "price"})
        if(!col.count(need)) {
          set_err(error, path + ": the header needs date,account,symbol,action,qty,price,fees,kind (no " + need + ")");
          return false;
        }
      continue;
    }
    auto get = [&](const char *k) -> std::string {
      auto it = col.find(k);
      return it == col.end() || it->second >= v.size() ? std::string() : v[it->second];
    };
    const std::string where = path + ":" + std::to_string(n);
    Trade t;
    if(!parse_date(get("date"), t.date)) {
      set_err(error, where + ": bad date '" + get("date") + "'");
      return false;
    }
    t.account = get("account").empty() ? "default" : get("account");
    t.symbol = upper(get("symbol"));
    t.action = norm_action(get("action"));
    if(t.symbol.empty() || !valid_action(t.action)) {
      set_err(error, where + ": bad symbol or action (BUY SELL SHORT COVER EXPIRE)");
      return false;
    }
    if(!parse_num(get("qty"), t.qty) || t.qty <= 0) {
      set_err(error, where + ": bad qty");
      return false;
    }
    t.qty = std::fabs(t.qty);
    if(!parse_num(get("price"), t.price)) {
      if(t.action != "EXPIRE") {
        set_err(error, where + ": bad price");
        return false;
      }
      t.price = 0;
    }
    if(!get("fees").empty() && !parse_num(get("fees"), t.fees)) {
      set_err(error, where + ": bad fees");
      return false;
    }
    t.fees = std::fabs(t.fees);
    if(!parse_kind(get("kind"), t.kind)) {
      set_err(error, where + ": bad kind '" + get("kind") + "' (stock option crypto 1256)");
      return false;
    }
    std::string und;
    char right = 0;
    if(get("kind").empty() && occ_parts(t.symbol, und, right)) t.kind = Kind::Option;
    t.multiplier = t.kind == Kind::Option || (t.kind == Kind::Sec1256 && occ_parts(t.symbol, und, right)) ? 100 : 1;
    if(!get("multiplier").empty() && (!parse_num(get("multiplier"), t.multiplier) || t.multiplier <= 0)) {
      set_err(error, where + ": bad multiplier");
      return false;
    }
    t.underlying = upper(get("underlying"));
    if(t.underlying.empty() && occ_parts(t.symbol, und, right)) t.underlying = und;
    if(!get("lot").empty()) t.lot = std::atoi(get("lot").c_str());
    t.seq = n;
    t.source = where;
    out.push_back(t);
  }
  if(col.empty()) {
    set_err(error, path + ": empty (no header)");
    return false;
  }
  return true;
}

bool write_trades_csv(const std::string &path, const std::vector<Trade> &trades, std::string *error) {
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f) {
      set_err(error, "cannot write " + tmp);
      return false;
    }
    f << "date,account,symbol,action,qty,price,fees,kind,multiplier,underlying,lot\n";
    for(const Trade &t : trades)
      f << date_text(t.date) << ',' << csv_field(t.account) << ',' << csv_field(t.symbol) << ',' << t.action << ','
        << qty_str(t.qty) << ',' << qty_str(t.price) << ',' << qty_str(t.fees) << ',' << kind_name(t.kind) << ','
        << qty_str(t.multiplier) << ',' << csv_field(t.underlying) << ',' << (t.lot ? std::to_string(t.lot) : "") << '\n';
    if(!f) {
      set_err(error, "cannot write " + tmp);
      return false;
    }
  }
  std::remove(path.c_str());
  if(std::rename(tmp.c_str(), path.c_str()) != 0) {
    set_err(error, "cannot rename " + tmp);
    return false;
  }
  return true;
}

bool read_virtual_journal(const std::string &path, bool crypto, std::vector<Trade> &out, std::vector<std::string> &notes,
                          std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  std::string line;
  int n = 0;
  const std::string account = crypto ? "virtual-crypto" : "virtual";
  auto add = [&](const std::string &time, std::string symbol, const std::string &action, double qty, double price, double fee,
                 Kind kind, double mult) {
    Trade t;
    if(!parse_date(time, t.date)) return;
    t.account = account;
    t.symbol = upper(symbol);
    if(t.symbol.rfind("S:", 0) == 0) t.symbol = t.symbol.substr(2);
    t.action = norm_action(action);
    t.qty = std::fabs(qty);
    t.price = price;
    t.fees = std::fabs(fee);
    t.kind = kind;
    t.multiplier = mult;
    std::string und;
    char right;
    if(kind == Kind::Option && occ_parts(t.symbol, und, right)) t.underlying = und;
    t.seq = n;
    t.source = path + ":" + std::to_string(n);
    if(t.qty > 0 && valid_action(t.action)) out.push_back(t);
  };
  while(std::getline(f, line)) {
    n++;
    if(trim(line).empty()) continue;
    json j = json::parse(line, nullptr, false);
    if(j.is_discarded() || !j.is_object()) continue;
    const std::string ev = jstr(j, "event"), time = jstr(j, "time");
    if(ev == "fill") {
      if(crypto) {
        add(time, jstr(j, "symbol"), jstr(j, "action"), jnum(j, "qty"), jnum(j, "price"), jnum(j, "fee"), Kind::Crypto, 1);
        if(jstr(j, "kind") != "spot" && !jstr(j, "kind").empty())
          notes.push_back(time.substr(0, 10) + " " + jstr(j, "symbol") + ": a " + jstr(j, "kind") +
                          " (not spot): read as crypto; check how your broker reports it");
      } else if(j.contains("stock") && j["stock"].is_boolean() && j["stock"].get<bool>()) {
        add(time, jstr(j, "symbol"), jstr(j, "intent"), jnum(j, "qty"), jnum(j, "price"), jnum(j, "fee"), Kind::Stock, 1);
      } else if(jstr(j, "intent") == "COMBO" && j.contains("legs") && j["legs"].is_array()) {
        for(const auto &l : j["legs"])
          add(time, jstr(l, "symbol"), jstr(l, "intent"), jnum(l, "qty"), jnum(l, "price"), jnum(l, "fee"), Kind::Option,
              jnum(l, "multiplier", 100));
      } else {
        add(time, jstr(j, "symbol"), jstr(j, "intent"), jnum(j, "qty"), jnum(j, "price"), jnum(j, "fee"), Kind::Option,
            jnum(j, "multiplier", 100));
      }
    } else if(ev == "expired_worthless") {
      add(time, jstr(j, "symbol"), "EXPIRE", jnum(j, "qty"), 0, 0, Kind::Option, 100);
    } else if(ev == "exercise" || ev == "assignment" || ev == "cash_settlement") {
      notes.push_back(time.substr(0, 10) + " " + ev + " " + jstr(j, "symbol") +
                      ": not imported; enter the option's close and the stock side by hand");
    }
  }
  return true;
}

// ---- the books ----

std::string wash_group(const Settings &s, const std::string &symbol) {
  auto it = s.identical.find(symbol);
  return it == s.identical.end() ? symbol : it->second;
}

namespace {

// One opening or closing step after the BUY / SELL split
struct Step {
  Trade t;
  bool open = false;
  bool short_side = false;
};

// +1 a long exposure to the underlying, -1 a short one
int exposure(const Lot &l) {
  int s = l.is_short ? -1 : 1;
  if(l.kind == Kind::Option) {
    std::string u;
    char r = 'C';
    if(occ_parts(l.symbol, u, r) && r == 'P') s = -s;
  }
  return s;
}
std::string underlying_of(const Lot &l) { return l.underlying.empty() ? l.symbol : l.underlying; }

bool wash_exempt(const Settings &s, Kind k) { return k == Kind::Sec1256 || (k == Kind::Crypto && !s.crypto_wash); }

class Builder {
 public:
  Builder(const Settings &s, Book &b) : s_(s), b_(b) {}

  bool run(std::vector<Trade> trades, std::string *error) {
    std::stable_sort(trades.begin(), trades.end(), [](const Trade &a, const Trade &b) { return a.date < b.date; });
    for(std::size_t i = 0; i < trades.size(); i++) trades[i].seq = static_cast<int>(i + 1) * 4;
    split(trades);
    // every opening step is a lot from the start (a later buy can be a wash sale replacement); a lot takes part
    // in sales only after its own step
    for(const Step &st : steps_)
      if(st.open) make_lot(st);
    int year = steps_.empty() ? 0 : year_of(steps_.front().t.date);
    for(const Step &st : steps_) {
      while(year && year_of(st.t.date) > year) mark_year(year++);
      if(!st.open) close(st);
      else opened(st);
    }
    int last = s_.marks.empty() ? 0 : s_.marks.rbegin()->first;
    while(year && year <= last) mark_year(year++);
    (void)error;
    return true;
  }

 private:
  const Settings &s_;
  Book &b_;
  std::vector<Step> steps_;
  std::map<int, std::size_t> lot_of_step_;   // trade_seq -> first lot index

  // BUY / SELL / EXPIRE into explicit opens and closes from the running position
  void split(const std::vector<Trade> &trades) {
    std::map<std::string, double> pos;   // account|symbol -> signed units
    for(const Trade &t0 : trades) {
      Trade t = t0;
      if(t.action == "EXPIRE") t.price = 0, t.fees = 0;   // closes at 0 with no fee
      const std::string key = t.account + "|" + t.symbol;
      double &p = pos[key];
      auto push = [&](double q, bool open, bool short_side, int sub) {
        if(q <= kEps) return;
        Step st;
        st.t = t;
        st.t.fees = t.qty > 0 ? t.fees * q / t.qty : 0;
        st.t.qty = q;
        st.t.seq = t.seq + sub;
        st.open = open;
        st.short_side = short_side;
        steps_.push_back(st);
      };
      if(t.action == "SHORT") {
        if(p > kEps)
          flag(t.date, t.symbol, "short sale while holding the stock long (short against the box): a possible constructive "
                                 "sale (section 1259)");
        push(t.qty, true, true, 0);
        p -= t.qty;
      } else if(t.action == "COVER") {
        push(t.qty, false, true, 0);
        p += t.qty;
      } else if(t.action == "BUY") {
        double c = p < -kEps ? std::min(t.qty, -p) : 0;
        push(c, false, true, 0);
        push(t.qty - c, true, false, 1);
        p += t.qty;
      } else if(t.action == "SELL") {
        double c = p > kEps ? std::min(t.qty, p) : 0;
        push(c, false, false, 0);
        double rest = t.qty - c;
        if(rest > kEps) {
          if(t.kind == Kind::Option || t.kind == Kind::Sec1256 || upper(t.symbol).find("PERP") != std::string::npos) {
            push(rest, true, true, 1);   // sell to open
          } else {
            push(rest, false, false, 1);   // more than held: reported as unmatched by close()
          }
        }
        p -= t.qty;
      } else if(t.action == "EXPIRE") {
        if(p > kEps) push(std::min(t.qty, p), false, false, 0), p -= std::min(t.qty, p);
        else if(p < -kEps) push(std::min(t.qty, -p), false, true, 0), p += std::min(t.qty, -p);
      }
    }
  }

  void flag(Day d, const std::string &sym, const std::string &text) {
    for(const Flag &f : b_.flags)
      if(f.day == d && f.symbol == sym && f.text == text) return;
    b_.flags.push_back({d, sym, text});
  }

  void make_lot(const Step &st) {
    Lot l;
    l.id = static_cast<int>(b_.lots.size()) + 1;
    l.trade_seq = st.t.seq;
    l.account = st.t.account;
    l.symbol = st.t.symbol;
    l.underlying = st.t.underlying;
    l.kind = st.t.kind;
    l.is_short = st.short_side;
    l.opened = l.hold_start = st.t.date;
    l.qty = l.orig_qty = l.repl_left = st.t.qty;
    l.mult = st.t.multiplier;
    const double gross = st.t.price * st.t.multiplier * st.t.qty;
    l.basis_ps = (st.short_side ? gross - st.t.fees : gross + st.t.fees) / st.t.qty;
    lot_of_step_[l.trade_seq] = b_.lots.size();
    b_.lots.push_back(l);
  }

  bool active(const Lot &l, int seq) const { return l.trade_seq < seq && l.qty > kEps; }

  void opened(const Step &st) {
    // offsetting positions open on the same underlying: a straddle (flag only)
    const Lot &me = b_.lots[lot_of_step_[st.t.seq]];
    for(const Lot &o : b_.lots)
      if(active(o, st.t.seq) && o.id != me.id && underlying_of(o) == underlying_of(me) && exposure(o) != exposure(me) &&
         !(o.symbol == me.symbol && o.account == me.account))
        flag(st.t.date, me.symbol, "offsetting position with " + o.symbol + " (lot #" + std::to_string(o.id) +
                                       "): a possible straddle; a loss on one side may be deferred (section 1092)");
  }

  std::vector<std::size_t> order_lots(const Step &st) {
    std::vector<std::size_t> v;
    for(std::size_t i = 0; i < b_.lots.size(); i++) {
      const Lot &l = b_.lots[i];
      if(l.account == st.t.account && l.symbol == st.t.symbol && l.is_short == st.short_side && active(l, st.t.seq))
        v.push_back(i);
    }
    std::string m = lower(s_.method);
    auto by_open = [&](std::size_t a, std::size_t b) {
      const Lot &x = b_.lots[a], &y = b_.lots[b];
      if(x.opened != y.opened) return x.opened < y.opened;
      if(x.trade_seq != y.trade_seq) return x.trade_seq < y.trade_seq;
      return x.id < y.id;
    };
    std::stable_sort(v.begin(), v.end(), by_open);
    if(m == "lifo") std::stable_sort(v.begin(), v.end(), [&](std::size_t a, std::size_t b) { return by_open(b, a); });
    // highest cost first lowers the gain; for a short the "basis" is the proceeds, so the lowest proceeds first
    if(m == "hifo")
      std::stable_sort(v.begin(), v.end(), [&](std::size_t a, std::size_t b) {
        return st.short_side ? b_.lots[a].basis_ps < b_.lots[b].basis_ps : b_.lots[a].basis_ps > b_.lots[b].basis_ps;
      });
    if(m == "lofo")
      std::stable_sort(v.begin(), v.end(), [&](std::size_t a, std::size_t b) {
        return st.short_side ? b_.lots[a].basis_ps > b_.lots[b].basis_ps : b_.lots[a].basis_ps < b_.lots[b].basis_ps;
      });
    if(st.t.lot) {   // a specific lot first
      auto it = std::find_if(v.begin(), v.end(), [&](std::size_t i) { return b_.lots[i].id == st.t.lot; });
      if(it != v.end()) {
        std::size_t x = *it;
        v.erase(it);
        v.insert(v.begin(), x);
      } else {
        flag(st.t.date, st.t.symbol, "lot #" + std::to_string(st.t.lot) + " is not open: the lot method was used");
      }
    }
    return v;
  }

  void close(const Step &st) {
    double left = st.t.qty;
    std::vector<std::size_t> sale_ix;
    std::set<int> closed_seqs;
    for(std::size_t i : order_lots(st)) {
      if(left <= kEps) break;
      Lot &l = b_.lots[i];
      double q = std::min(left, l.qty);
      Sale s;
      s.lot_id = l.id;
      s.account = l.account;
      s.symbol = l.symbol;
      s.underlying = l.underlying;
      s.kind = l.kind;
      s.is_short = l.is_short;
      s.qty = q;
      s.acquired = l.opened;
      s.hold_start = l.hold_start;
      s.sold = st.t.date;
      s.close_seq = st.t.seq;
      const double gross = st.t.price * l.mult * q, fee = st.t.qty > 0 ? st.t.fees * q / st.t.qty : 0;
      if(l.is_short) {
        s.proceeds = l.basis_ps * q;
        s.cost = gross + fee;
      } else {
        s.proceeds = gross - fee;
        s.cost = l.basis_ps * q;
      }
      s.long_term = !l.is_short && l.kind != Kind::Sec1256 && is_long_term(l.hold_start, st.t.date);
      if(l.kind == Kind::Sec1256) s.code = "1256";
      l.qty -= q;
      l.repl_left = std::min(l.repl_left, l.qty);
      if(l.qty < kEps) l.qty = 0;
      left -= q;
      closed_seqs.insert(l.trade_seq);
      sale_ix.push_back(b_.sales.size());
      b_.sales.push_back(s);
    }
    if(left > kEps)
      flag(st.t.date, st.t.symbol, std::string(st.short_side ? "cover" : "sale") + " of " + qty_str(left) +
                                       " more than the open lots (" + st.t.account +
                                       "): left out of the report; import the earlier buys");
    for(std::size_t si : sale_ix) {
      if(b_.sales[si].gain() < -0.005) {
        loss_checks(si, st);
        if(!wash_exempt(s_, b_.sales[si].kind)) wash(si, closed_seqs, st);
      }
    }
  }

  // A loss: straddle and look-alike flags
  void loss_checks(std::size_t si, const Step &st) {
    const Sale s = b_.sales[si];
    const std::string und = s.underlying.empty() ? s.symbol : s.underlying;
    for(const Lot &o : b_.lots) {
      if(o.symbol == s.symbol) continue;
      const bool in_window = std::llabs(o.opened - s.sold) <= 30;
      // options on the same stock bought around the loss (or the stock around an option's loss)
      if(in_window && underlying_of(o) == und && !wash_exempt(s_, o.kind) && exposure(o) == (s.is_short ? -1 : 1) &&
         (o.kind == Kind::Option || s.kind == Kind::Option))
        flag(s.sold, s.symbol, "loss with " + o.symbol + " opened " + date_text(o.opened) +
                                   " on the same stock: a possible wash sale (options); check with your broker");
      auto a = s_.similar.find(s.symbol), b = s_.similar.find(o.symbol);
      if(in_window && !o.is_short && a != s_.similar.end() && b != s_.similar.end() && a->second == b->second &&
         wash_group(s_, o.symbol) != wash_group(s_, s.symbol))
        flag(s.sold, s.symbol, "loss with " + o.symbol + " bought " + date_text(o.opened) +
                                   ": may be substantially identical (same index); not adjusted");
      if(active(o, st.t.seq) && underlying_of(o) == und && exposure(o) != (s.is_short ? -1 : 1))
        flag(s.sold, s.symbol, "loss while " + o.symbol + " (lot #" + std::to_string(o.id) +
                                   ") offsets it: a possible straddle loss deferral (section 1092)");
    }
  }

  // The wash sale rule: replacement units bought 30 days before or after the loss sale, in any account
  void wash(std::size_t si, const std::set<int> &closed_seqs, const Step &st) {
    const std::string group = wash_group(s_, b_.sales[si].symbol);
    const Day day = b_.sales[si].sold;
    double need = b_.sales[si].qty;
    const double loss_ps = -b_.sales[si].gain() / b_.sales[si].qty;
    const Day held = day - b_.sales[si].hold_start;
    std::vector<std::size_t> cand;
    for(std::size_t i = 0; i < b_.lots.size(); i++) {
      const Lot &l = b_.lots[i];
      if(l.is_short != b_.sales[si].is_short || wash_group(s_, l.symbol) != group || closed_seqs.count(l.trade_seq)) continue;
      if(std::llabs(l.opened - day) > 30 || wash_exempt(s_, l.kind)) continue;
      if(avail(l, st.t.seq) > kEps) cand.push_back(i);
    }
    std::stable_sort(cand.begin(), cand.end(), [&](std::size_t a, std::size_t b) {
      const Lot &x = b_.lots[a], &y = b_.lots[b];
      return x.opened != y.opened ? x.opened < y.opened : x.trade_seq != y.trade_seq ? x.trade_seq < y.trade_seq : x.id < y.id;
    });
    for(std::size_t ci : cand) {
      if(need <= kEps) break;
      double q = std::min(need, avail(b_.lots[ci], st.t.seq));
      if(q <= kEps) continue;
      const double dis = loss_ps * q;
      const bool ira = s_.ira_accounts.count(b_.lots[ci].account) > 0;
      std::size_t target = ci;
      if(!ira) target = carve(ci, q, st.t.seq);
      else b_.lots[ci].repl_left -= q;
      Lot &r = b_.lots[target];
      if(!ira) {
        r.basis_ps += r.is_short ? -loss_ps : loss_ps;
        r.wash_ps += loss_ps;
        if(!r.is_short) r.hold_start -= held;
        r.repl_left = 0;
      }
      Sale &s = b_.sales[si];
      s.adjustment += dis;
      s.code = "W";
      if(ira) s.permanent = true;
      WashEvent w;
      w.sale = si;
      w.replacement_lot = r.id;
      w.replacement_account = r.account;
      w.replacement_symbol = r.symbol;
      w.replacement_day = r.opened;
      w.qty = q;
      w.disallowed = dis;
      w.permanent = ira;
      b_.washes.push_back(w);
      need -= q;
    }
  }

  // Units of a lot that can still be a replacement: an open lot's unused units; a later lot (not bought yet) all of
  // its unused units
  double avail(const Lot &l, int seq) const {
    if(l.trade_seq < seq) return std::min(l.qty, l.repl_left);
    return l.repl_left;
  }

  // q units of lot i as their own lot (the wash sale adjustment goes on them only); returns its index
  std::size_t carve(std::size_t i, double q, int seq) {
    Lot &l = b_.lots[i];
    const bool later = l.trade_seq >= seq;
    const double units = later ? l.orig_qty : l.qty;
    if(q >= units - kEps) return i;
    Lot n = l;
    n.id = static_cast<int>(b_.lots.size()) + 1;
    n.qty = q;
    n.orig_qty = q;
    n.repl_left = 0;
    n.split_from = l.id;
    b_.lots[i].qty -= q;
    if(later) b_.lots[i].orig_qty -= q;
    b_.lots[i].repl_left = std::max(0.0, std::min(b_.lots[i].repl_left - q, b_.lots[i].qty));
    b_.lots.push_back(n);
    return b_.lots.size() - 1;
  }

  // Section 1256: every open contract marked to market at the year's last price; the next year starts from it
  void mark_year(int year) {
    auto it = s_.marks.find(year);
    const Day dec31 = days_from_civil(year, 12, 31);
    for(Lot &l : b_.lots) {
      if(l.kind != Kind::Sec1256 || l.qty <= kEps || l.opened > dec31) continue;
      const bool have = it != s_.marks.end() && it->second.count(l.symbol) > 0;
      if(!have) {
        flag(dec31, l.symbol, "Section 1256 contract open at year end with no year-end price (marks.csv): not marked");
        continue;
      }
      Sale s;
      s.lot_id = l.id;
      s.account = l.account;
      s.symbol = l.symbol;
      s.underlying = l.underlying;
      s.kind = l.kind;
      s.is_short = l.is_short;
      s.qty = l.qty;
      s.acquired = l.opened;
      s.hold_start = l.hold_start;
      s.sold = dec31;
      const double px = it->second.at(l.symbol);
      const double mark = px * l.mult * l.qty;
      if(l.is_short) s.proceeds = l.basis_ps * l.qty, s.cost = mark;
      else s.proceeds = mark, s.cost = l.basis_ps * l.qty;
      s.code = "1256 MTM";
      b_.sales.push_back(s);
      l.basis_ps = px * l.mult;
    }
  }
};

}  // namespace

bool build_book(std::vector<Trade> trades, const Settings &s, Book &out, std::string *error) {
  out = Book();
  Builder b(s, out);
  return b.run(std::move(trades), error);
}

Totals year_totals(const Book &b, int year, const std::string &account) {
  Totals t;
  for(std::size_t i = 0; i < b.sales.size(); i++) {
    const Sale &s = b.sales[i];
    if(year_of(s.sold) != year || (!account.empty() && s.account != account)) continue;
    t.sales++;
    if(s.kind == Kind::Sec1256) {
      t.s1256 += s.gain();
    } else if(s.long_term) {
      t.lt += s.gain();
      t.lt_proceeds += s.proceeds;
      t.lt_cost += s.cost;
      t.lt_adj += s.adjustment;
    } else {
      t.st += s.gain();
      t.st_proceeds += s.proceeds;
      t.st_cost += s.cost;
      t.st_adj += s.adjustment;
    }
    t.wash_disallowed += s.adjustment;
    if(s.permanent) t.wash_permanent += s.adjustment;
  }
  return t;
}

// ---- tables, profile ----

bool valid_status(const std::string &s) { return s == "single" || s == "mfj" || s == "mfs" || s == "hoh"; }

bool load_tables(const std::string &path, Tables &t, std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    set_err(error, path + ": not JSON");
    return false;
  }
  t = Tables();
  t.year = j.value("year", 0);
  t.source = jstr(j, "source");
  t.checked = jstr(j, "checked");
  const char *st[] = {"single", "mfj", "mfs", "hoh"};
  try {
    for(const char *s : st) {
      for(const auto &b : j.at("brackets").at(s))
        t.brackets[s].push_back({b.at(0).is_null() ? kBig : b.at(0).get<double>(), b.at(1).get<double>()});
      t.standard_deduction[s] = j.at("standard_deduction").at(s).get<double>();
      t.ltcg_zero_max[s] = j.at("ltcg").at(s).at("zero_max").get<double>();
      t.ltcg_15_max[s] = j.at("ltcg").at(s).at("fifteen_max").get<double>();
      t.niit_threshold[s] = j.at("niit").at("threshold").at(s).get<double>();
      t.loss_limit[s] = j.at("capital_loss_limit").at(s).get<double>();
    }
    t.niit_rate = j.at("niit").value("rate", 0.038);
    t.rate_15 = j.at("ltcg").value("rate_15", 0.15);
    t.rate_20 = j.at("ltcg").value("rate_20", 0.20);
    if(j.contains("section_1256")) t.sec1256_lt = j["section_1256"].value("long_term", 0.60);
  } catch(const std::exception &e) {
    set_err(error, path + ": " + e.what());
    return false;
  }
  for(const auto &kv : t.brackets)
    if(kv.second.empty() || kv.second.back().first != kBig) {
      set_err(error, path + ": " + kv.first + " brackets must end with [null, top rate]");
      return false;
    }
  return true;
}

bool load_profile(const std::string &path, Profile &p, std::string *error) {
  std::ifstream f(path);
  if(!f) return true;   // the defaults
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    set_err(error, path + ": not JSON");
    return false;
  }
  try {
    p.year = j.value("year", p.year);
    p.status = j.value("filing_status", p.status);
    p.other_income = j.value("other_income", p.other_income);
    p.qualified_dividends = j.value("qualified_dividends", p.qualified_dividends);
    p.other_investment_income = j.value("other_investment_income", p.other_investment_income);
    p.other_st = j.value("other_short_term", p.other_st);
    p.other_lt = j.value("other_long_term", p.other_lt);
    p.st_carryforward = std::fabs(j.value("short_term_carryforward", p.st_carryforward));
    p.lt_carryforward = std::fabs(j.value("long_term_carryforward", p.lt_carryforward));
    p.deductions = j.contains("itemized_deductions") && j["itemized_deductions"].is_number()
                       ? j["itemized_deductions"].get<double>()
                       : -1;
    p.state_rate = j.value("state_rate", p.state_rate);
    p.box_st = j.value("box_short_term", p.box_st);
    p.box_lt = j.value("box_long_term", p.box_lt);
    p.box_crypto_st = j.value("box_crypto_short_term", p.box_crypto_st);
    p.box_crypto_lt = j.value("box_crypto_long_term", p.box_crypto_lt);
    p.settings.method = lower(j.value("lot_method", p.settings.method));
    p.settings.crypto_wash = j.value("crypto_wash_sales", p.settings.crypto_wash);
    if(j.contains("ira_accounts"))
      for(const auto &a : j["ira_accounts"]) p.settings.ira_accounts.insert(a.get<std::string>());
  } catch(const std::exception &e) {
    set_err(error, path + ": " + e.what());
    return false;
  }
  if(!valid_status(p.status)) {
    set_err(error, path + ": filing_status must be single, mfj, mfs or hoh");
    return false;
  }
  const std::string m = p.settings.method;
  if(m != "fifo" && m != "lifo" && m != "hifo" && m != "lofo") {
    set_err(error, path + ": lot_method must be fifo, lifo, hifo or lofo");
    return false;
  }
  return true;
}

bool save_profile(const std::string &path, const Profile &p, std::string *error) {
  json j = json::object();
  j["year"] = p.year;
  j["filing_status"] = p.status;
  j["other_income"] = p.other_income;
  j["qualified_dividends"] = p.qualified_dividends;
  j["other_investment_income"] = p.other_investment_income;
  j["other_short_term"] = p.other_st;
  j["other_long_term"] = p.other_lt;
  j["short_term_carryforward"] = p.st_carryforward;
  j["long_term_carryforward"] = p.lt_carryforward;
  j["itemized_deductions"] = p.deductions < 0 ? json(nullptr) : json(p.deductions);
  j["state_rate"] = p.state_rate;
  j["lot_method"] = p.settings.method;
  j["crypto_wash_sales"] = p.settings.crypto_wash;
  j["ira_accounts"] = json::array();
  for(const auto &a : p.settings.ira_accounts) j["ira_accounts"].push_back(a);
  j["box_short_term"] = p.box_st;
  j["box_long_term"] = p.box_lt;
  j["box_crypto_short_term"] = p.box_crypto_st;
  j["box_crypto_long_term"] = p.box_crypto_lt;
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f) {
      set_err(error, "cannot write " + tmp);
      return false;
    }
    f << j.dump(2) << "\n";
  }
  std::remove(path.c_str());
  if(std::rename(tmp.c_str(), path.c_str()) != 0) {
    set_err(error, "cannot rename " + tmp);
    return false;
  }
  return true;
}

// ---- the estimate ----

double bracket_tax(const Tables &t, const std::string &status, double taxable) {
  auto it = t.brackets.find(status);
  if(it == t.brackets.end() || taxable <= 0) return 0;
  double tax = 0, lo = 0;
  for(const auto &b : it->second) {
    if(taxable <= lo) break;
    tax += (std::min(taxable, b.first) - lo) * b.second;
    lo = b.first;
  }
  return tax;
}

namespace {

double overlap(double a0, double a1, double b0, double b1) { return std::max(0.0, std::min(a1, b1) - std::max(a0, b0)); }

double map_at(const std::map<std::string, double> &m, const std::string &k) {
  auto it = m.find(k);
  return it == m.end() ? 0 : it->second;
}

Estimate core(const Tables &t, const Profile &p, double st_in, double lt_in, double s1256, double extra_ordinary = 0,
              bool no_loss_limit = false) {
  Estimate e;
  double st = st_in + p.other_st + (1 - t.sec1256_lt) * s1256 - p.st_carryforward;
  double lt = lt_in + p.other_lt + t.sec1256_lt * s1256 - p.lt_carryforward;
  if(st < 0 && lt > 0) {
    if(lt + st >= 0) lt += st, st = 0;
    else st += lt, lt = 0;
  } else if(lt < 0 && st > 0) {
    if(st + lt >= 0) st += lt, lt = 0;
    else lt += st, st = 0;
  }
  e.st = st;
  e.lt = lt;
  e.net = st + lt;
  if(e.net < 0) {
    const double limit = no_loss_limit ? kBig : map_at(t.loss_limit, p.status);
    e.loss_deduction = std::min(limit, -e.net);
    const double stl = st < 0 ? -st : 0, ltl = lt < 0 ? -lt : 0;
    const double use_st = std::min(stl, e.loss_deduction);
    e.carry_st = stl - use_st;
    e.carry_lt = std::max(0.0, ltl - (e.loss_deduction - use_st));
  }
  const double other = p.other_income + extra_ordinary;
  e.agi = other + p.qualified_dividends + (e.net > 0 ? e.net : -e.loss_deduction);
  const double ded = p.deductions >= 0 ? p.deductions : map_at(t.standard_deduction, p.status);
  e.taxable = std::max(0.0, e.agi - ded);
  const double lt_pref = e.net > 0 && lt > 0 ? std::min(lt, e.net) : 0;
  e.preferential = std::min(e.taxable, lt_pref + p.qualified_dividends);
  e.ordinary_taxable = e.taxable - e.preferential;
  e.ordinary_tax = bracket_tax(t, p.status, e.ordinary_taxable);
  const double z = map_at(t.ltcg_zero_max, p.status), f = map_at(t.ltcg_15_max, p.status);
  const double a = e.ordinary_taxable, b = e.taxable;
  e.at0 = overlap(a, b, 0, z);
  e.at15 = overlap(a, b, z, f);
  e.at20 = overlap(a, b, f, kBig);
  e.gains_tax = e.at15 * t.rate_15 + e.at20 * t.rate_20;
  e.regular_tax = std::min(bracket_tax(t, p.status, e.taxable), e.ordinary_tax + e.gains_tax);
  e.zero_room = std::max(0.0, z - e.taxable);
  const double nii = std::max(0.0, e.net) + p.qualified_dividends + p.other_investment_income +
                     (extra_ordinary > 0 ? extra_ordinary : 0);
  e.niit = t.niit_rate * std::max(0.0, std::min(nii, e.agi - map_at(t.niit_threshold, p.status)));
  e.state = p.state_rate * ((e.net > 0 ? e.net : -e.loss_deduction) + extra_ordinary);
  e.total = e.regular_tax + e.niit + e.state;
  return e;
}

}  // namespace

Estimate estimate(const Tables &t, const Profile &p, const Totals &g) {
  Estimate e = core(t, p, g.st, g.lt, g.s1256);
  e.without_trades = core(t, p, 0, 0, 0).total;
  e.trades_tax = e.total - e.without_trades;
  const double d = 100;
  e.marginal_st = (core(t, p, g.st + d, g.lt, g.s1256).total - e.total) / d;
  e.marginal_lt = (core(t, p, g.st, g.lt + d, g.s1256).total - e.total) / d;
  return e;
}

double trader_whatif_total(const Tables &t, const Profile &p, const Totals &g) {
  // Mark-to-market: the trades' gains (wash sale adjustments undone) are ordinary income, losses unlimited
  const double trading = g.st + g.lt + g.s1256 - g.wash_disallowed;
  return core(t, p, 0, 0, 0, trading, true).total;
}

// ---- open lots ----

namespace {

bool price_of(const std::map<std::string, double> &prices, const std::string &sym, double &px) {
  auto it = prices.find(sym);
  if(it == prices.end()) return false;
  px = it->second;
  return true;
}

double lot_gain(const Lot &l, double px, double q) {
  const double v = px * l.mult * q;
  return l.is_short ? l.basis_ps * q - v : v - l.basis_ps * q;
}

}  // namespace

std::vector<OpenView> open_lots(const Book &b, const std::map<std::string, double> &prices, Day today) {
  std::vector<OpenView> v;
  for(const Lot &l : b.lots) {
    if(l.qty <= kEps || l.opened > today) continue;
    OpenView o;
    o.lot = &l;
    o.long_term = !l.is_short && l.kind != Kind::Sec1256 && is_long_term(l.hold_start, today);
    o.long_term_on = l.is_short || l.kind == Kind::Sec1256 ? 0 : long_term_day(l.hold_start);
    if(price_of(prices, l.symbol, o.price)) {
      o.priced = true;
      o.value = o.price * l.mult * l.qty;
      o.gain = lot_gain(l, o.price, l.qty);
    }
    v.push_back(o);
  }
  return v;
}

std::vector<MethodRow> compare_methods(const Book &b, const std::string &account, const std::string &symbol, double qty,
                                       double price, Day day) {
  std::vector<MethodRow> rows;
  std::vector<const Lot *> open;
  for(const Lot &l : b.lots)
    if(l.qty > kEps && !l.is_short && l.symbol == symbol && (account.empty() || l.account == account) && l.opened <= day)
      open.push_back(&l);
  for(const char *m : {"fifo", "lifo", "hifo", "lofo"}) {
    std::vector<const Lot *> v = open;
    std::string ms = m;
    std::stable_sort(v.begin(), v.end(), [&](const Lot *x, const Lot *y) {
      if(ms == "hifo") return x->basis_ps > y->basis_ps;
      if(ms == "lofo") return x->basis_ps < y->basis_ps;
      if(x->opened != y->opened) return ms == "lifo" ? x->opened > y->opened : x->opened < y->opened;
      return ms == "lifo" ? x->id > y->id : x->id < y->id;
    });
    MethodRow r;
    r.method = m;
    double left = qty;
    for(const Lot *l : v) {
      if(left <= kEps) break;
      double q = std::min(left, l->qty);
      r.lots.push_back({l->id, q});
      double g = lot_gain(*l, price, q);
      if(l->kind != Kind::Sec1256 && is_long_term(l->hold_start, day)) r.gain_lt += g;
      else r.gain_st += g;
      left -= q;
    }
    rows.push_back(r);
  }
  return rows;
}

// ---- harvest ----

HarvestPlan harvest(const Book &b, const Tables &t, const Profile &p, const std::map<std::string, double> &prices, Day today,
                    const std::string &mode, double amount, const std::map<std::string, std::vector<std::string>> &replacements) {
  HarvestPlan plan;
  plan.mode = mode;
  Totals tot = year_totals(b, p.year);
  plan.realized_st = tot.st;
  plan.realized_lt = tot.lt;
  plan.realized_1256 = tot.s1256;
  Estimate before = estimate(t, p, tot);
  plan.tax_before = before.total;
  const double limit = map_at(t.loss_limit, p.status);
  if(mode == "st") plan.target = std::max(0.0, before.st);
  else if(mode == "amount") plan.target = std::max(0.0, amount);
  else plan.target = before.net >= 0 ? before.net + limit : std::max(0.0, limit + before.net);

  struct Cand {
    const Lot *lot;
    double price, loss_ps;
    bool lt, exempt;
  };
  std::vector<Cand> cands;
  for(const OpenView &o : open_lots(b, prices, today)) {
    const Lot &l = *o.lot;
    if(!o.priced || o.gain >= -0.005 || l.kind == Kind::Sec1256) continue;
    const bool exempt = wash_exempt(p.settings, l.kind);
    if(!exempt) {
      // a buy of the same security in the last 30 days (not this lot): selling this lot at a loss now washes into it
      const Lot *recent = nullptr;
      for(const Lot &m : b.lots)
        if(m.id != l.id && m.trade_seq != l.trade_seq && m.qty > kEps && m.is_short == l.is_short &&
           wash_group(p.settings, m.symbol) == wash_group(p.settings, l.symbol) && m.opened <= today && m.opened >= today - 30 &&
           (!recent || m.opened > recent->opened))
          recent = &m;
      if(recent) {
        HarvestBlocked x;
        x.lot_id = l.id;
        x.symbol = l.symbol;
        x.loss = o.gain;
        x.free_day = recent->opened + 31;
        x.why = "lot #" + std::to_string(recent->id) + " (" + recent->account + ") was bought " + date_text(recent->opened) +
                ": a sale at a loss before " + date_text(x.free_day) + " is a wash sale unless that lot is sold too";
        plan.blocked.push_back(x);
        continue;
      }
    }
    cands.push_back({&l, o.price, -o.gain / l.qty, o.long_term, exempt});
  }
  // Greedy: each step the lot whose whole loss saves the most tax a dollar (short term first when that is what
  // the gains are), trimmed to the loss still needed
  double need = plan.target;
  Totals run = tot;
  std::vector<bool> used(cands.size(), false);
  while(need > 0.005) {
    int best = -1;
    double best_rate = -1, best_loss = 0;
    const double now_total = estimate(t, p, run).total;
    for(std::size_t i = 0; i < cands.size(); i++) {
      if(used[i]) continue;
      const Cand &c = cands[i];
      const double loss = std::min(need, c.loss_ps * c.lot->qty);
      Totals x = run;
      (c.lt ? x.lt : x.st) -= loss;
      const double rate = (now_total - estimate(t, p, x).total) / loss;
      // ties: the bigger loss, then short term (worth more against later short-term gains)
      const bool tie = std::fabs(rate - best_rate) <= 1e-9;
      if(rate > best_rate + 1e-9 || (tie && loss > best_loss + 0.005) ||
         (tie && std::fabs(loss - best_loss) <= 0.005 && best >= 0 && !c.lt && cands[best].lt))
        best = static_cast<int>(i), best_rate = rate, best_loss = loss;
    }
    if(best < 0) break;
    used[best] = true;
    const Cand &c = cands[best];
    double q = need / c.loss_ps;
    const bool whole_units = c.lot->kind != Kind::Crypto;
    if(whole_units) q = std::ceil(q - 1e-9);
    else q = std::ceil(q * 1e8) / 1e8;
    q = std::min(q, c.lot->qty);
    HarvestPick pk;
    pk.lot_id = c.lot->id;
    pk.account = c.lot->account;
    pk.symbol = c.lot->symbol;
    pk.kind = c.lot->kind;
    pk.is_short = c.lot->is_short;
    pk.qty = q;
    pk.lot_qty = c.lot->qty;
    pk.price = c.price;
    pk.loss = -c.loss_ps * q;
    pk.long_term = c.lt;
    pk.wash_exempt = c.exempt;
    pk.safe_rebuy = c.exempt ? today : today + 31;
    // replacements for shares and coins (an option is closed for its loss; another strike or expiry may be
    // substantially identical, so none is suggested)
    auto r = replacements.find(c.lot->symbol);
    if(c.lot->kind != Kind::Option && r != replacements.end()) pk.replacements = r->second;
    if(c.exempt) pk.note = "spot crypto: no wash sale rule under 2026 law; can be bought back at once";
    else if(p.settings.ira_accounts.size())
      pk.note = "don't buy it in any account, IRAs included, until " + date_text(pk.safe_rebuy);
    else pk.note = "don't buy it (or options on it) until " + date_text(pk.safe_rebuy);
    (c.lt ? run.lt : run.st) += pk.loss;
    need += pk.loss;
    plan.total_loss += pk.loss;
    plan.picks.push_back(pk);
  }
  plan.tax_after = estimate(t, p, run).total;
  // Gains: lots about to turn long term, and room at 0%
  for(const OpenView &o : open_lots(b, prices, today)) {
    if(!o.priced || o.gain <= 0 || o.long_term || !o.long_term_on) continue;
    const Day wait = o.long_term_on - today;
    if(wait > 60) continue;
    const double save = o.gain * std::max(0.0, before.marginal_st - before.marginal_lt);
    plan.gain_notes.push_back("lot #" + std::to_string(o.lot->id) + " " + o.lot->symbol + ": a $" + num(o.gain, 0) +
                              " gain turns long term on " + date_text(o.long_term_on) + " (" + std::to_string(wait) +
                              " days); waiting saves about $" + num(save, 0));
  }
  if(before.zero_room > 1)
    plan.gain_notes.push_back("about $" + num(before.zero_room, 0) +
                              " more long-term gain this year is taxed at 0% federal (the 0% bracket's room)");
  return plan;
}

// ---- the wash sale guard ----

std::vector<GuardLine> wash_guard(const Book &b, const Settings &s, const std::string &symbol0, Day day,
                                  const std::map<std::string, double> &prices) {
  std::vector<GuardLine> out;
  const std::string symbol = upper(symbol0);
  const std::string group = wash_group(s, symbol);
  Kind kind = Kind::Stock;
  for(const Lot &l : b.lots)
    if(l.symbol == symbol) kind = l.kind;
  std::string und;
  char right;
  if(occ_parts(symbol, und, right)) kind = Kind::Option;
  if(wash_exempt(s, kind)) {
    out.push_back({"flag", kind == Kind::Crypto ? "spot crypto: no wash sale rule under 2026 law (crypto_wash_sales off)"
                                                : "Section 1256 contract: marked to market, no wash sale rule",
                   day, 0});
    return out;
  }
  for(std::size_t i = 0; i < b.sales.size(); i++) {
    const Sale &x = b.sales[i];
    const double raw = x.proceeds - x.cost;
    if(raw >= -0.005 || x.is_short || x.sold > day || x.sold < day - 30) continue;
    const bool same = wash_group(s, x.symbol) == group;
    const std::string xu = x.underlying.empty() ? x.symbol : x.underlying;
    auto a = s.similar.find(x.symbol), bb = s.similar.find(symbol);
    const bool similar = a != s.similar.end() && bb != s.similar.end() && a->second == bb->second;
    const bool option_link = (kind == Kind::Option && und == xu) || (x.kind == Kind::Option && xu == symbol);
    if(!same && !similar && !option_link) continue;
    double replaced = 0;
    for(const WashEvent &w : b.washes)
      if(w.sale == i) replaced += w.qty;
    const double open_units = x.qty - replaced;
    if(open_units <= 1e-9) continue;
    const double amount = -raw / x.qty * open_units;
    GuardLine g;
    g.safe_day = x.sold + 31;
    g.amount = amount;
    if(same) {
      g.kind = "loss_sale";
      g.text = "buying " + symbol + " on " + date_text(day) + " makes up to $" + num(amount) + " of the loss on the sale of " +
               qty_str(open_units) + " " + x.symbol + " on " + date_text(x.sold) + " (lot #" + std::to_string(x.lot_id) +
               ", " + x.account + ") a wash sale; the first safe day is " + date_text(g.safe_day);
    } else {
      g.kind = "flag";
      g.text = std::string(similar ? "possibly substantially identical: " : "option on the same stock: ") + "the $" +
               num(amount) + " loss on " + x.symbol + " sold " + date_text(x.sold) +
               " may become a wash sale; to be safe wait until " + date_text(g.safe_day);
    }
    out.push_back(g);
  }
  for(const Lot &l : b.lots) {
    if(l.qty <= kEps || l.is_short || wash_group(s, l.symbol) != group || l.opened > day) continue;
    double px;
    if(!price_of(prices, l.symbol, px)) continue;
    const double g = lot_gain(l, px, l.qty);
    if(g >= -0.005) continue;
    GuardLine x;
    x.kind = "open_loss";
    x.amount = -g;
    x.safe_day = day + 31;
    x.text = "lot #" + std::to_string(l.id) + " (" + l.account + ", " + qty_str(l.qty) + " " + l.symbol + ") is down $" +
             num(-g) + ": buying more now means a sale of that lot at a loss before " + date_text(x.safe_day) +
             " is a wash sale; to harvest it, sell it first and buy after " + date_text(day + 30);
    out.push_back(x);
  }
  return out;
}

// ---- one order's what-if ----

OrderCheck check_order(const std::vector<Trade> &trades, const Settings &s, Trade order,
                       const std::map<std::string, double> &prices) {
  OrderCheck c;
  order.symbol = upper(order.symbol);
  order.action = upper(order.action);
  std::string und;
  char right;
  if(occ_parts(order.symbol, und, right)) {
    order.kind = Kind::Option;
    if(order.underlying.empty()) order.underlying = und;
    if(order.multiplier <= 1) order.multiplier = 100;
  }
  if(order.qty <= 0) order.qty = 1;
  c.symbol = order.symbol;
  c.action = order.action;
  c.account = order.account;
  c.qty = order.qty;
  c.day = order.date;
  c.price = order.price;
  c.priced = order.price > 0;
  if(!c.priced) price_of(prices, order.symbol, order.price), c.priced = order.price > 0, c.price = order.price;
  if(wash_exempt(s, order.kind)) {
    c.exempt = true;
    c.exempt_why = order.kind == Kind::Crypto ? "spot crypto: no wash sale rule under 2026 law (crypto_wash off)"
                                              : "Section 1256 contract: marked to market, no wash sale rule";
    return c;
  }
  const bool selling = order.action == "SELL" || order.action == "COVER";
  if(selling && !c.priced) c.notes.push_back("no price for the sale: give one to see its gain or loss and any wash sale");
  Book before, after;
  build_book(trades, s, before, nullptr);
  std::vector<Trade> all = trades;
  all.push_back(order);
  build_book(all, s, after, nullptr);
  // the order's own steps: build_book numbers the trades in date order (stable), 4 apart
  std::vector<std::size_t> ix(all.size());
  for(std::size_t i = 0; i < ix.size(); i++) ix[i] = i;
  std::stable_sort(ix.begin(), ix.end(), [&](std::size_t a, std::size_t b) { return all[a].date < all[b].date; });
  int hseq = 0;
  for(std::size_t p = 0; p < ix.size(); p++)
    if(ix[p] == all.size() - 1) hseq = static_cast<int>(p + 1) * 4;
  auto mine = [&](int seq) { return seq >= hseq && seq < hseq + 4; };
  for(const Sale &x : after.sales)
    if(mine(x.close_seq) && (c.priced || !selling)) c.realized += x.proceeds - x.cost;
  for(const WashEvent &w : after.washes) {
    const Sale &x = after.sales[w.sale];
    const Lot *r = nullptr;
    for(const Lot &l : after.lots)
      if(l.id == w.replacement_lot) r = &l;
    if(!r) continue;
    const bool own_sale = mine(x.close_seq), own_buy = mine(r->trade_seq);
    if(!own_sale && !own_buy) continue;
    if(own_sale && !c.priced) continue;
    OrderWash o;
    o.role = own_sale ? "loss_sale" : "replacement";
    o.sale_symbol = x.symbol;
    o.sale_account = x.account;
    o.sale_lot = x.lot_id;
    o.repl_symbol = r->symbol;
    o.repl_account = r->account;
    o.repl_lot = r->id;
    o.sold = x.sold;
    o.bought = r->opened;
    o.qty = w.qty;
    o.disallowed = w.disallowed;
    o.permanent = w.permanent;
    const double mult = r->mult > 0 ? r->mult : 1;
    if(!w.permanent) {
      o.basis_add_ps = w.qty > 0 ? w.disallowed / w.qty / mult : 0;
      o.new_basis_ps = r->basis_ps / mult;
      if(!x.is_short) o.hold_carried = x.sold - x.hold_start;
    }
    c.disallowed += o.disallowed;
    if(o.permanent) c.permanent += o.disallowed;
    c.washes.push_back(o);
  }
  // what the order does to each year's net realized gain (a December loss washed by a January buy leaves December's year)
  std::set<int> years;
  for(const Sale &x : after.sales) years.insert(year_of(x.sold));
  for(int y : years) {
    const Totals a = year_totals(after, y), b0 = year_totals(before, y);
    const double d = (a.st + a.lt + a.s1256) - (b0.st + b0.lt + b0.s1256);
    if(std::fabs(d) > 0.005) c.year_change[y] = d;
  }
  // flags the order adds (options on the stock, look-alike funds, straddles, short against the box)
  for(const Flag &f : after.flags) {
    bool old = false;
    for(const Flag &g : before.flags)
      if(g.day == f.day && g.symbol == f.symbol && g.text == f.text) old = true;
    // a sale of more than the records hold: the records are behind the broker (import the trades); not a wash sale matter
    if(!old && f.text.find("more than the open lots") != std::string::npos) c.notes.push_back(f.text);
    else if(!old) c.checks.push_back(date_text(f.day) + " " + f.symbol + ": " + f.text);
  }
  if(!selling) {
    for(const GuardLine &g : wash_guard(before, s, order.symbol, c.day, prices)) {
      if(g.kind == "flag") c.checks.push_back(g.text);
      if(g.kind == "loss_sale") c.safe_day = std::max(c.safe_day, g.safe_day);
    }
  } else if(c.priced && c.realized < -0.005) {
    c.safe_day = c.day + 31;
  }
  return c;
}

// ---- the wash sale windows open today ----

std::vector<WashWindow> wash_windows(const Book &b, const Settings &s, Day today) {
  std::vector<WashWindow> out;
  for(std::size_t i = 0; i < b.sales.size(); i++) {
    const Sale &x = b.sales[i];
    const double raw = x.proceeds - x.cost;
    if(raw >= -0.005 || x.sold > today || today - x.sold > 30 || wash_exempt(s, x.kind) || x.code == "1256 MTM") continue;
    double used = 0;
    bool perm = false;
    for(const WashEvent &w : b.washes)
      if(w.sale == i) used += w.qty, perm = perm || w.permanent;
    WashWindow w;
    w.kind = "loss_sale";
    w.symbol = x.symbol;
    w.account = x.account;
    w.group = wash_group(s, x.symbol);
    w.lot = x.lot_id;
    w.day = x.sold;
    w.closes = x.sold + 30;
    w.qty = std::max(0.0, x.qty - used);
    w.loss = -raw / x.qty * w.qty;
    w.washed = x.adjustment;
    w.permanent = perm;
    out.push_back(w);
  }
  for(const Lot &l : b.lots) {
    if(l.split_from || l.opened > today || today - l.opened > 30 || wash_exempt(s, l.kind)) continue;
    // a buy matters only while another lot of the same group is open: selling that one at a loss washes against it
    const std::string g = wash_group(s, l.symbol);
    bool other = false;
    for(const Lot &m : b.lots)
      if(m.qty > kEps && m.trade_seq != l.trade_seq && m.is_short == l.is_short && wash_group(s, m.symbol) == g) other = true;
    double left = 0;
    for(const Lot &m : b.lots)
      if(m.trade_seq == l.trade_seq) left += m.repl_left;
    if(!other || left <= kEps) continue;
    WashWindow w;
    w.kind = "recent_buy";
    w.symbol = l.symbol;
    w.account = l.account;
    w.group = g;
    w.lot = l.id;
    w.day = l.opened;
    w.closes = l.opened + 30;
    w.qty = left;
    out.push_back(w);
  }
  std::stable_sort(out.begin(), out.end(), [](const WashWindow &a, const WashWindow &b) {
    return a.closes != b.closes ? a.closes < b.closes : a.symbol < b.symbol;
  });
  return out;
}

// ---- Form 8949 ----

std::string form8949_csv(const Book &b, const Profile &p, int year) {
  std::ostringstream o;
  o << "form,part,box,description,date_acquired,date_sold,proceeds,cost,code,adjustment,gain,account,lot\n";
  auto us = [](Day d) {
    int y, m, dd;
    civil_from_days(d, y, m, dd);
    char buf[16];
    std::snprintf(buf, sizeof buf, "%02d/%02d/%04d", m, dd, y);
    return std::string(buf);
  };
  for(const Sale &s : b.sales) {
    if(year_of(s.sold) != year) continue;
    std::string desc = qty_str(s.qty) + (s.kind == Kind::Stock ? " sh " : " ") + s.symbol + (s.is_short ? " (short sale)" : "");
    if(s.kind == Kind::Sec1256) {
      o << "6781,I,," << csv_field(desc) << ',' << us(s.acquired) << ',' << us(s.sold) << ',' << num(s.proceeds) << ','
        << num(s.cost) << ',' << csv_field(s.code) << ",0.00," << num(s.gain()) << ',' << csv_field(s.account) << ','
        << s.lot_id << '\n';
      continue;
    }
    const bool crypto = s.kind == Kind::Crypto;
    const std::string box = s.long_term ? (crypto ? p.box_crypto_lt : p.box_lt) : (crypto ? p.box_crypto_st : p.box_st);
    o << "8949," << (s.long_term ? "II" : "I") << ',' << box << ',' << csv_field(desc) << ',' << us(s.acquired) << ','
      << us(s.sold) << ',' << num(s.proceeds) << ',' << num(s.cost) << ',' << s.code << ',' << num(s.adjustment) << ','
      << num(s.gain()) << ',' << csv_field(s.account) << ',' << s.lot_id << '\n';
  }
  return o.str();
}

// ---- prices, replacements ----

bool read_prices(const std::string &path, std::map<std::string, double> &out, std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  std::string line;
  while(std::getline(f, line)) {
    std::vector<std::string> v = csv_split(line);
    double px;
    if(v.size() < 2 || !parse_num(v[1], px)) continue;   // the header and blank lines
    out[upper(v[0])] = px;
  }
  return true;
}

bool load_replacements(const std::string &path, Settings &s, std::map<std::string, std::vector<std::string>> &repl,
                       std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  json j = json::parse(f, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    set_err(error, path + ": not JSON");
    return false;
  }
  try {
    for(const char *k : {"identical", "similar"}) {
      if(!j.contains(k)) continue;
      auto &m = std::string(k) == "identical" ? s.identical : s.similar;
      for(const auto &g : j[k]) {
        if(!g.is_array() || g.empty()) continue;
        const std::string name = upper(g[0].get<std::string>());
        for(const auto &x : g) m[upper(x.get<std::string>())] = name;
      }
    }
    if(j.contains("replacements"))
      for(auto it = j["replacements"].begin(); it != j["replacements"].end(); ++it)
        for(const auto &x : it.value()) repl[upper(it.key())].push_back(x.get<std::string>());
  } catch(const std::exception &e) {
    set_err(error, path + ": " + e.what());
    return false;
  }
  return true;
}

}  // namespace tax
}  // namespace ott
