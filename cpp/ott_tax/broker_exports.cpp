// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/18/2026
// Date Last Modified: 12/18/2026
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
// broker_exports.cpp: a broker's realized gain / loss rows (realized.csv) and the J.P. Morgan Self-Directed
// Investing (Chase) CSV exports (tax.h). Planning estimates only, not tax advice.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

#include "tax.h"

namespace ott {
namespace tax {

namespace {

void set_err(std::string *e, const std::string &m) {
  if(e) *e = m;
}
std::string upper(std::string s) {
  for(char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
std::string trim(const std::string &s) {
  std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
// A header's key: lower case letters and digits only ("Price USD" -> priceusd, "Gain/Loss ($)" -> gainloss)
std::string key_of(const std::string &s) {
  std::string o;
  for(char c : s)
    if(std::isalnum(static_cast<unsigned char>(c))) o += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return o;
}

std::vector<std::string> csv_split(const std::string &line0) {
  std::string line = line0;
  if(line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF && static_cast<unsigned char>(line[1]) == 0xBB &&
     static_cast<unsigned char>(line[2]) == 0xBF)
    line = line.substr(3);   // a UTF-8 byte order mark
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

// $1,234.50  (1,234.50)  -1234.5  1234.50-   (empty, "--" or "N/A": false)
bool parse_money(const std::string &s0, double &v) {
  std::string s;
  for(char c : s0)
    if(c != '$' && c != ',' && c != ' ') s += c;
  if(s.empty() || s == "--" || s == "-" || upper(s) == "N/A") return false;
  bool neg = false;
  if(s.front() == '(' && s.back() == ')') neg = true, s = s.substr(1, s.size() - 2);
  if(!s.empty() && s.back() == '-') neg = !neg, s.pop_back();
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

int month_of(const std::string &w) {
  static const char *m[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  const std::string u = upper(w).substr(0, 3);
  for(int i = 0; i < 12; i++)
    if(u == m[i]) return i + 1;
  return 0;
}

// YYYY-MM-DD[...], M/D/YYYY, M/D/YY, MM-DD-YYYY, "Jan 16 2026", "Jan 16, 2026", "16-Jan-2026"
bool any_date(const std::string &s0, Day &out) {
  std::string s = trim(s0);
  if(s.empty()) return false;
  if(parse_date(s, out)) return true;
  // the date part only (a time after a space or a T is ignored)
  auto cut = s.find_first_of(" T");
  std::string d = cut == std::string::npos ? s : s.substr(0, cut);
  int a = 0, b = 0, c = 0;
  char s1 = 0, s2 = 0;
  if(std::sscanf(d.c_str(), "%d%c%d%c%d", &a, &s1, &b, &s2, &c) == 5 && s1 == s2 && (s1 == '/' || s1 == '-')) {
    int y, m, dd;
    if(a > 31) y = a, m = b, dd = c;   // YYYY/MM/DD
    else m = a, dd = b, y = c < 100 ? 2000 + c : c;
    if(m >= 1 && m <= 12 && dd >= 1 && dd <= 31) {
      out = days_from_civil(y, m, dd);
      return true;
    }
  }
  // words: "Jan 16 2026", "Jan 16, 2026", "16-Jan-2026", "16 Jan 2026"
  std::string t;
  for(char ch : s) t += (ch == ',' || ch == '-') ? ' ' : ch;
  std::istringstream in(t);
  std::vector<std::string> w;
  std::string x;
  while(in >> x) w.push_back(x);
  if(w.size() >= 3) {
    int m = month_of(w[0]), dd = std::atoi(w[1].c_str()), y = std::atoi(w[2].c_str());
    if(!m) m = month_of(w[1]), dd = std::atoi(w[0].c_str());
    if(y < 100 && y > 0) y += 2000;
    if(m && dd >= 1 && dd <= 31 && y > 1900) {
      out = days_from_civil(y, m, dd);
      return true;
    }
  }
  return false;
}

// The columns by name: the first header key found in `names` wins
struct Cols {
  std::map<std::string, std::size_t> at;
  long find(std::initializer_list<const char *> names) const {
    for(const char *n : names) {
      auto it = at.find(n);
      if(it != at.end()) return static_cast<long>(it->second);
    }
    return -1;
  }
};
std::string cell(const std::vector<std::string> &v, long i) { return i >= 0 && static_cast<std::size_t>(i) < v.size() ? v[i] : ""; }

const std::initializer_list<const char *> kDate = {"tradedate", "transactiondate", "activitydate", "date", "rundate", "executiondate",
                                                   "postdate", "settlementdate"};
const std::initializer_list<const char *> kType = {"type", "transactiontype", "activitytype", "action", "transaction",
                                                   "activity", "transactiondescription"};
const std::initializer_list<const char *> kDesc = {"description", "securitydescription", "security", "securityname", "name"};
const std::initializer_list<const char *> kSym = {"ticker", "symbol", "tickersymbol", "securitysymbol", "symbolcusip"};
const std::initializer_list<const char *> kQty = {"quantity", "shares", "qty", "units", "sharesquantity"};
const std::initializer_list<const char *> kPrice = {"price", "priceusd", "executionprice", "shareprice", "pricepershare", "unitprice"};
const std::initializer_list<const char *> kAmount = {"amount", "amountusd", "netamount", "totalamount", "value", "principal"};
const std::initializer_list<const char *> kComm = {"commission", "commissions", "commissionusd", "commissionsusd", "commissionsandfees"};
const std::initializer_list<const char *> kFees = {"fees", "fee", "feesusd", "otherfees", "secfee", "regulatoryfees"};
const std::initializer_list<const char *> kSecType = {"securitytype", "assettype", "assetclass", "producttype", "type2"};
const std::initializer_list<const char *> kAcq = {"dateacquired", "acquireddate", "acquired", "opendate", "dateopened", "purchasedate",
                                                  "acquisitiondate", "openeddate"};
const std::initializer_list<const char *> kSold = {"datesold", "solddate", "closedate", "closeddate", "dateclosed", "saledate",
                                                   "datedisposed", "disposaldate"};
const std::initializer_list<const char *> kProceeds = {"proceeds", "saleproceeds", "totalproceeds", "proceedsusd", "grossproceeds"};
const std::initializer_list<const char *> kCost = {"costbasis", "cost", "adjustedcostbasis", "totalcost", "costbasisusd", "adjustedcost"};
const std::initializer_list<const char *> kGain = {"gainloss", "realizedgainloss", "gainlossusd", "totalgainloss", "realizedgainlossusd",
                                                   "gain", "netgainloss"};
const std::initializer_list<const char *> kTerm = {"term", "holdingperiod", "longshort", "gaintype", "shortlongterm", "termtype",
                                                   "shorttermlongterm"};
const std::initializer_list<const char *> kWash = {"washsale", "washsaleloss", "washsalelossdisallowed", "disallowedloss",
                                                   "washsaleadjustment", "washsalelossdisallowedusd", "disallowedwashsaleloss"};

// The header line (a file may start with a title and the account lines)
bool find_header(std::ifstream &f, Cols &c, int &line_no, std::initializer_list<std::initializer_list<const char *>> need) {
  std::string line;
  while(std::getline(f, line)) {
    line_no++;
    std::vector<std::string> v = csv_split(line);
    Cols t;
    for(std::size_t i = 0; i < v.size(); i++) {
      const std::string k = key_of(v[i]);
      if(!k.empty() && !t.at.count(k)) t.at[k] = i;
    }
    bool ok = true;
    for(const auto &n : need)
      if(t.find(n) < 0) ok = false;
    if(ok) {
      c = t;
      return true;
    }
  }
  return false;
}

// An option's OCC symbol from a description such as "CALL AAPL 01/16/2026 200.00", "AAPL Jan 16 2026 200 Call",
// "PUT (SPY) SPDR S&P 500 ETF $550 EXP 12/19/26"; the symbol column (when it holds the underlying) helps
bool option_from_text(const std::string &desc, const std::string &sym_col, std::string &occ) {
  const std::string u = upper(desc);
  std::string und;
  char right;
  if(occ_parts(upper(trim(sym_col)), und, right)) {
    occ = upper(trim(sym_col));
    return true;
  }
  std::vector<std::string> w;
  {
    std::string t;
    for(char ch : u) t += (ch == ',' || ch == '(' || ch == ')' || ch == '$') ? ' ' : ch;
    std::istringstream in(t);
    std::string x;
    while(in >> x) w.push_back(x);
  }
  right = 0;
  for(const auto &x : w)
    if(x == "CALL" || x == "CALLS") right = 'C';
    else if(x == "PUT" || x == "PUTS") right = 'P';
  if(!right) return false;
  // the expiry: a slash date, or month day year words
  Day exp = 0;
  std::size_t exp_at = std::string::npos, exp_words = 0;
  for(std::size_t i = 0; i < w.size() && !exp; i++) {
    if(w[i].find('/') != std::string::npos && any_date(w[i], exp)) exp_at = i, exp_words = 1;
    else if(i + 2 < w.size() && month_of(w[i]) && w[i].size() <= 4 && std::isdigit(static_cast<unsigned char>(w[i + 1][0])) &&
            any_date(w[i] + " " + w[i + 1] + " " + w[i + 2], exp))
      exp_at = i, exp_words = 3;
  }
  if(!exp) return false;
  // the strike: a number that is not part of the date
  double strike = 0;
  for(std::size_t i = 0; i < w.size(); i++) {
    if(exp_at != std::string::npos && i >= exp_at && i < exp_at + exp_words) continue;
    double v;
    if(w[i].find('/') == std::string::npos && parse_money(w[i], v) && v > 0 && v < 100000) {
      strike = v;
      if(w[i].find('.') != std::string::npos) break;   // a decimal number is the strike for sure
    }
  }
  if(strike <= 0) return false;
  // the underlying: the symbol column, else the first word that looks like a ticker
  und = upper(trim(sym_col));
  if(und.empty() || und.size() > 6) {
    und.clear();
    for(const auto &x : w) {
      if(x == "CALL" || x == "PUT" || x == "CALLS" || x == "PUTS" || x == "EXP" || month_of(x) || x.size() > 5) continue;
      bool letters = !x.empty();
      for(char ch : x)
        if(!std::isalpha(static_cast<unsigned char>(ch)) && ch != '.') letters = false;
      if(letters) {
        und = x;
        break;
      }
    }
  }
  if(und.empty()) return false;
  occ = occ_symbol(und, exp, right, strike);
  return true;
}

// BUY SELL SHORT COVER EXPIRE from Chase's type and description; "" = not a trade
std::string chase_action(const std::string &type, const std::string &desc, std::string &special) {
  special.clear();
  for(const std::string &s0 : {type, desc}) {
    const std::string s = upper(s0);
    if(s.empty()) continue;
    auto has = [&](const char *x) { return s.find(x) != std::string::npos; };
    // a whole word (FEE is not in COFFEE)
    auto word = [&](const char *x) {
      const std::string w = x;
      for(std::size_t at = s.find(w); at != std::string::npos; at = s.find(w, at + 1)) {
        const bool left = at == 0 || !std::isalpha(static_cast<unsigned char>(s[at - 1]));
        const std::size_t e = at + w.size();
        const bool right = e >= s.size() || !std::isalpha(static_cast<unsigned char>(s[e])) || s[e] == 'S';
        if(left && right) return true;
      }
      return false;
    };
    if(has("ASSIGN") || has("EXERCISE")) {
      special = "assignment";
      return "";
    }
    if(has("SPLT") || has("SPLIT") || s == "EXCHANGE" || has("MERGER") || has("SPINOFF") || has("SPIN-OFF")) {
      special = "corporate";
      return "";
    }
    if(has("BUY TO COVER") || has("BOUGHT TO COVER") || has("COVER SHORT")) return "COVER";
    if(has("SELL SHORT") || has("SOLD SHORT") || has("SHORT SALE")) return "SHORT";
    if(has("BUY TO OPEN") || has("BOUGHT TO OPEN") || has("BUY TO CLOSE") || has("BOUGHT TO CLOSE")) return "BUY";
    if(has("SELL TO OPEN") || has("SOLD TO OPEN") || has("SELL TO CLOSE") || has("SOLD TO CLOSE")) return "SELL";
    if(has("EXPIRE")) return "EXPIRE";
    if(has("REINVEST")) {
      special = "reinvest";
      return "BUY";
    }
    if(word("DIVIDEND") || word("INTEREST") || word("CONTRIBUTION") || word("DEPOSIT") || has("WITHDRAW") || word("TRANSFER") ||
       word("JOURNAL") || word("FEE") || word("DISTRIBUTION") || word("ACH") || word("WIRE") || word("SWEEP"))
      return "";
    if(has("BUY") || has("BOUGHT") || has("PURCHASE")) return "BUY";
    if(has("SELL") || has("SOLD") || has("REDEMPTION") || has("REDEEM")) return "SELL";
  }
  return "";
}

}  // namespace

std::string occ_symbol(const std::string &underlying, Day expiry, char right, double strike) {
  int y, m, d;
  civil_from_days(expiry, y, m, d);
  char b[64];
  std::snprintf(b, sizeof b, "%02d%02d%02d%c%08lld", y % 100, m, d, right, static_cast<long long>(std::llround(strike * 1000)));
  std::string u;
  for(char c : upper(underlying))
    if(c != ' ' && c != '.') u += c;
  return u + b;
}

// ---- realized.csv ----

bool read_realized_csv(const std::string &path, std::vector<RealizedRow> &out, std::string *error) {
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
      for(std::size_t i = 0; i < v.size(); i++) col[key_of(v[i])] = i;
      for(const char *k : {"account", "symbol", "qty", "acquired", "sold", "proceeds", "cost"})
        if(!col.count(k)) {
          set_err(error, path + ": no " + k + " column (account,symbol,underlying,kind,qty,acquired,sold,proceeds,cost,wash_adj,term)");
          return false;
        }
      continue;
    }
    auto at = [&](const char *k) { return col.count(k) && col[k] < v.size() ? v[col[k]] : std::string(); };
    RealizedRow r;
    r.account = at("account");
    r.symbol = upper(at("symbol"));
    r.underlying = upper(at("underlying"));
    if(!at("kind").empty() && !parse_kind(at("kind"), r.kind)) {
      set_err(error, path + ":" + std::to_string(n) + ": bad kind " + at("kind"));
      return false;
    }
    if(!parse_money(at("qty"), r.qty) || !any_date(at("sold"), r.sold) || !parse_money(at("proceeds"), r.proceeds) ||
       !parse_money(at("cost"), r.cost)) {
      set_err(error, path + ":" + std::to_string(n) + ": a row needs qty, sold, proceeds and cost");
      return false;
    }
    any_date(at("acquired"), r.acquired);
    parse_money(at("washadj"), r.adjustment);
    const std::string term = upper(at("term"));
    r.long_term = term.rfind("L", 0) == 0 || (term.empty() && r.acquired && is_long_term(r.acquired, r.sold));
    r.source = path + ":" + std::to_string(n);
    out.push_back(r);
  }
  return true;
}

bool write_realized_csv(const std::string &path, const std::vector<RealizedRow> &rows, std::string *error) {
  std::ofstream f(path, std::ios::binary | std::ios::trunc);
  if(!f) {
    set_err(error, "cannot write " + path);
    return false;
  }
  f << "account,symbol,underlying,kind,qty,acquired,sold,proceeds,cost,wash_adj,term\n";
  for(const auto &r : rows)
    f << csv_field(r.account) << ',' << csv_field(r.symbol) << ',' << csv_field(r.underlying) << ',' << kind_name(r.kind) << ','
      << qty_str(r.qty) << ',' << (r.acquired ? date_text(r.acquired) : "") << ',' << date_text(r.sold) << ',' << num(r.proceeds) << ','
      << num(r.cost) << ',' << num(r.adjustment) << ',' << (r.long_term ? "long" : "short") << '\n';
  f.flush();
  if(!f) {
    set_err(error, "cannot write " + path);
    return false;
  }
  return true;
}

int apply_realized(Book &b, const Settings &s, const std::vector<RealizedRow> &rows) {
  std::set<std::pair<std::string, int>> covered;   // account, year
  for(const auto &r : rows) covered.insert({r.account, year_of(r.sold)});
  int superseded = 0;
  for(Sale &x : b.sales)
    if(covered.count({x.account, year_of(x.sold)}) && !x.superseded) x.superseded = true, superseded++;
  for(const auto &r : rows) {
    Sale x;
    x.account = r.account;
    x.symbol = r.symbol;
    x.kind = r.kind;
    std::string und;
    char right;
    if(r.kind == Kind::Stock && occ_parts(r.symbol, und, right)) x.kind = Kind::Option;
    x.underlying = !r.underlying.empty() ? r.underlying : (occ_parts(r.symbol, und, right) ? und : "");
    x.qty = r.qty;
    x.acquired = r.acquired ? r.acquired : r.sold;
    x.hold_start = x.acquired;
    x.sold = r.sold;
    x.proceeds = r.proceeds;
    x.cost = r.cost;
    x.adjustment = r.adjustment;
    if(r.adjustment > 0.005) x.code = "W";
    x.long_term = r.long_term;
    x.ira = s.ira_accounts.count(r.account) > 0;
    x.source = r.source;
    b.sales.push_back(x);
  }
  return superseded;
}

// ---- Chase ----

std::string chase_file_kind(const std::string &path) {
  std::ifstream f(path);
  if(!f) return "";
  std::string line;
  for(int i = 0; i < 40 && std::getline(f, line); i++) {
    std::vector<std::string> v = csv_split(line);
    Cols c;
    for(std::size_t k = 0; k < v.size(); k++) c.at[key_of(v[k])] = k;
    if(c.find(kSold) >= 0 && (c.find(kProceeds) >= 0 || c.find(kCost) >= 0)) return "realized";
    if(c.find(kQty) >= 0 && (c.find(kType) >= 0 || c.find(kDesc) >= 0) && c.find(kDate) >= 0) return "activity";
  }
  return "";
}

bool read_chase_activity(const std::string &path, const std::string &account, std::vector<Trade> &out, ImportReport &rep,
                         std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  rep = ImportReport();
  rep.format = "activity";
  std::vector<Trade> mine;
  Cols c;
  int n = 0;
  if(!find_header(f, c, n, {kDate, kQty})) {
    set_err(error, path + ": no header with a trade date and a quantity column (is this the account's activity / "
                          "transaction history CSV?)");
    return false;
  }
  const long cd = c.find(kDate), ct = c.find(kType), cdesc = c.find(kDesc), cs = c.find(kSym), cq = c.find(kQty), cp = c.find(kPrice),
             ca = c.find(kAmount), cc = c.find(kComm), cf = c.find(kFees), cst = c.find(kSecType);
  std::string line;
  while(std::getline(f, line)) {
    n++;
    if(trim(line).empty()) continue;
    std::vector<std::string> v = csv_split(line);
    Day day;
    if(!any_date(cell(v, cd), day)) continue;   // totals, notes and the disclaimer at the end
    rep.rows++;
    const std::string type = cell(v, ct), desc = cell(v, cdesc);
    {
      // the cash sweep (Money Market), bank transfers and the like are not trades
      const std::string st = upper(cell(v, cst));
      if(st.find("MONEY MARKET") != std::string::npos || st == "CASH" || st.find("SWEEP") != std::string::npos) {
        rep.skipped++;
        rep.skipped_types[(trim(type).empty() ? "(no type)" : trim(type)) + " (money market)"]++;
        continue;
      }
    }
    std::string special;
    std::string action = chase_action(type, desc, special);
    const std::string where = path + ":" + std::to_string(n);
    if(special == "corporate") {
      rep.notes.push_back(where + ": " + trim(type) + " " + cell(v, cs) + " (" + trim(desc) +
                          "): a split, reverse split or exchange changes the shares and the cost per share: adjust that "
                          "ticker's lots by hand");
      rep.skipped++;
      rep.skipped_types[trim(type)]++;
      continue;
    }
    if(special == "assignment") {
      rep.notes.push_back(where + ": an assignment or exercise (" + trim(type + " " + desc) +
                          "): enter the stock side by hand (its basis includes the premium)");
      rep.skipped++;
      continue;
    }
    if(action.empty()) {
      rep.skipped++;
      rep.skipped_types[trim(type).empty() ? "(no type)" : trim(type)]++;
      continue;
    }
    double qty = 0, price = 0, amount = 0, comm = 0, fee = 0;
    parse_money(cell(v, cq), qty);
    const bool have_price = parse_money(cell(v, cp), price);
    const bool have_amount = parse_money(cell(v, ca), amount);
    parse_money(cell(v, cc), comm);
    parse_money(cell(v, cf), fee);
    qty = std::fabs(qty);
    if(qty <= 0) {
      rep.skipped++;
      rep.notes.push_back(where + ": " + action + " with no quantity; skipped");
      continue;
    }
    Trade t;
    t.date = day;
    t.account = account;
    t.action = action;
    t.qty = qty;
    t.fees = std::fabs(comm) + std::fabs(fee);
    t.source = where;
    const std::string sym = upper(trim(cell(v, cs)));
    const std::string sectype = upper(cell(v, cst));
    if(sectype.find("BOND") != std::string::npos || sectype.find("TREASUR") != std::string::npos || sectype.find("CD") == 0) {
      rep.skipped++;
      rep.notes.push_back(where + ": a bond (" + trim(desc) + "): priced per 100 of face value; enter its sale by hand if it was sold at a "
                          "gain or loss");
      continue;
    }
    std::string occ;
    const bool option_hint = sectype.find("OPTION") != std::string::npos || upper(desc).find(" CALL") != std::string::npos ||
                             upper(desc).find(" PUT") != std::string::npos || upper(desc).rfind("CALL", 0) == 0 ||
                             upper(desc).rfind("PUT", 0) == 0;
    std::string und;
    char right;
    if(occ_parts(sym, und, right) || (option_hint && option_from_text(desc, sym, occ))) {
      t.kind = Kind::Option;
      t.symbol = occ.empty() ? sym : occ;
      t.multiplier = 100;
      if(action == "EXPIRE") price = 0;
    } else if(option_hint) {
      rep.skipped++;
      rep.notes.push_back(where + ": an option row OTT cannot read (" + desc + "): enter it by hand");
      continue;
    } else {
      if(sym.empty()) {
        rep.skipped++;
        rep.notes.push_back(where + ": " + action + " with no ticker (" + desc + "): enter it by hand");
        continue;
      }
      t.kind = Kind::Stock;
      t.symbol = sym;
    }
    if(!have_price || price <= 0) {
      if(have_amount && action != "EXPIRE") {
        // the amount is the cash: a buy pays price * qty + fees, a sale gets price * qty - fees
        const double gross = std::fabs(amount) + (action == "BUY" || action == "COVER" ? -t.fees : t.fees);
        price = gross / (qty * t.multiplier);
      } else if(action != "EXPIRE") {
        rep.skipped++;
        rep.notes.push_back(where + ": no price or amount; skipped");
        continue;
      }
    }
    t.price = std::fabs(price);
    // regulatory fees often show only in the amount: a sale's amount is the gross less fees, a buy's the gross plus
    if(have_price && have_amount && action != "EXPIRE") {
      const double gross = t.price * qty * t.multiplier, net = std::fabs(amount);
      const double diff = (action == "BUY" || action == "COVER") ? net - gross : gross - net;
      if(diff > t.fees + 0.004 && diff < 0.05 * gross + 50) t.fees = std::round(diff * 100) / 100;
    }
    if(special == "reinvest")
      rep.notes.push_back(where + ": a dividend reinvestment in " + t.symbol + " (a buy: it can be a wash sale replacement)");
    mine.push_back(t);
    rep.used++;
  }
  // Chase lists the newest first and gives no time of day: read in the order the trades happened (oldest first,
  // and within a day the bottom row first)
  if(!mine.empty() && mine.front().date > mine.back().date) std::reverse(mine.begin(), mine.end());
  // and a same-day round trip whose sell comes first (more than held) gets its buys moved ahead of the sell
  std::map<std::string, double> held;   // symbol -> shares, from this file
  for(std::size_t i = 0; i < mine.size(); i++) {
    const std::string sym = mine[i].symbol;
    const double qty = mine[i].qty;
    const Day day = mine[i].date;
    if(mine[i].kind == Kind::Stock && mine[i].action == "SELL" && held[sym] + 1e-9 < qty) {
      for(std::size_t k = i + 1; k < mine.size() && mine[k].date == day && held[sym] + 1e-9 < qty; k++)
        if(mine[k].symbol == sym && mine[k].action == "BUY") {
          const Trade b = mine[k];
          mine.erase(mine.begin() + static_cast<long>(k));
          mine.insert(mine.begin() + static_cast<long>(i), b);
          rep.notes.push_back(b.source + ": " + sym + " bought and sold on " + date_text(day) + ": the buy is put first");
          held[sym] += b.qty;
          i++;
        }
    }
    const Trade &y = mine[i];
    if(y.action == "BUY") held[y.symbol] += y.qty;
    else if(y.action == "SELL") held[y.symbol] = std::max(0.0, held[y.symbol] - y.qty);
  }
  out.insert(out.end(), mine.begin(), mine.end());
  return true;
}

bool read_chase_realized(const std::string &path, const std::string &account, std::vector<RealizedRow> &out, ImportReport &rep,
                         std::string *error) {
  std::ifstream f(path);
  if(!f) {
    set_err(error, "cannot read " + path);
    return false;
  }
  rep = ImportReport();
  rep.format = "realized";
  Cols c;
  int n = 0;
  if(!find_header(f, c, n, {kSold, kQty})) {
    set_err(error, path + ": no header with a date sold (closed) and a quantity column (is this the realized gain / loss CSV?)");
    return false;
  }
  const long cs = c.find(kSym), cdesc = c.find(kDesc), cq = c.find(kQty), ca = c.find(kAcq), cso = c.find(kSold), cp = c.find(kProceeds),
             cc = c.find(kCost), cg = c.find(kGain), ct = c.find(kTerm), cw = c.find(kWash);
  std::string line;
  while(std::getline(f, line)) {
    n++;
    if(trim(line).empty()) continue;
    std::vector<std::string> v = csv_split(line);
    RealizedRow r;
    if(!any_date(cell(v, cso), r.sold)) continue;   // totals and notes
    rep.rows++;
    const std::string where = path + ":" + std::to_string(n);
    r.account = account;
    r.source = where;
    std::string sym = upper(trim(cell(v, cs))), occ;
    const std::string desc = cell(v, cdesc);
    std::string und;
    char right;
    if(occ_parts(sym, und, right)) {
      r.kind = Kind::Option;
      r.underlying = und;
    } else if(option_from_text(desc, sym, occ)) {
      r.kind = Kind::Option;
      occ_parts(occ, und, right);
      r.underlying = und;
      sym = occ;
    }
    if(sym.empty()) {
      rep.skipped++;
      rep.notes.push_back(where + ": no ticker (" + desc + "): enter it by hand");
      continue;
    }
    r.symbol = sym;
    parse_money(cell(v, cq), r.qty);
    r.qty = std::fabs(r.qty);
    any_date(cell(v, ca), r.acquired);
    double proceeds = 0, cost = 0, gain = 0, wash = 0;
    const bool hp = parse_money(cell(v, cp), proceeds), hc = parse_money(cell(v, cc), cost), hg = parse_money(cell(v, cg), gain);
    parse_money(cell(v, cw), wash);
    if(!hp && hc && hg) proceeds = cost + gain - std::fabs(wash);
    if(!hc && hp && hg) cost = proceeds - gain + std::fabs(wash);
    if(!(hp || hc) || (!hp && !hg) || (!hc && !hg)) {
      rep.skipped++;
      rep.notes.push_back(where + ": " + sym + " has no proceeds / cost; skipped");
      continue;
    }
    r.proceeds = proceeds;
    r.cost = cost;
    r.adjustment = std::fabs(wash);
    const std::string term = upper(cell(v, ct));
    if(term.find("LONG") != std::string::npos || term == "LT" || term == "L") r.long_term = true;
    else if(term.find("SHORT") != std::string::npos || term == "ST" || term == "S") r.long_term = false;
    else r.long_term = r.acquired && is_long_term(r.acquired, r.sold);
    if(hg && std::fabs((r.proceeds - r.cost + r.adjustment) - gain) > 0.02 + 1e-6 * std::fabs(gain))
      rep.notes.push_back(where + ": " + sym + " proceeds - cost + wash adjustment is " + num(r.proceeds - r.cost + r.adjustment) +
                          " but the file's gain / loss is " + num(gain) + ": check the row");
    out.push_back(r);
    rep.used++;
  }
  return true;
}

}  // namespace tax
}  // namespace ott
