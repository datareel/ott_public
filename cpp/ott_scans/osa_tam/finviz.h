// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// Stand-in for osa_prod cpp/osa_fetch/finviz.h + fetch_common.h, the part fam_fund.h uses: the number parsers
// (parse_number, pandas_xstrtod, to_numeric, unit_scale: copied unchanged), RawTable, FetchError, redact. The two
// network calls go through one hook OTT's command line sets on its own HTTPS layer (cpp/ott_data): http_get (the
// Nasdaq split calendar, and Finviz Elite's export: export_url, csv_rows, fetch_table, export_table_one copied from
// osa_prod with OTT's own User-Agent; the token from `ott keys finviz`). No curl, no environment variables.
// ----------------------------------------------------------- //
#ifndef OTT_OSA_FETCH_FINVIZ_STANDIN_H
#define OTT_OSA_FETCH_FINVIZ_STANDIN_H

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace osafetch {

struct FetchError : std::runtime_error { using std::runtime_error::runtime_error; };

inline std::string trim(const std::string &s) {
  size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

inline std::string redact(std::string text, const std::vector<std::string> &secrets) {
  for(auto &s : secrets) {
    if(s.empty()) continue;
    size_t p;
    while((p = text.find(s)) != std::string::npos) text.replace(p, s.size(), "<redacted>");
  }
  return text;
}

inline double NaNv() { return std::numeric_limits<double>::quiet_NaN(); }

// universe.parse_number / client.parse_number
inline double parse_number(std::string t) {
  t = trim(t);
  std::string o;
  for(char c : t) if(c != ',' && c != '$') o += c;
  if(o.empty() || o == "-" || o == "--" || o == "N/A" || o == "NA" || o == "nan" || o == "NaN" || o == "None") return NaNv();
  double scale = 1.0;
  if(o.back() == '%') { o.pop_back(); scale = 0.01; }
  else if(o.back() == 'K' || o.back() == 'M' || o.back() == 'B' || o.back() == 'T') {
    scale = o.back() == 'K' ? 1e3 : o.back() == 'M' ? 1e6 : o.back() == 'B' ? 1e9 : 1e12;
    o.pop_back();
  }
  char *end = nullptr;
  double v = std::strtod(o.c_str(), &end);
  if(end == o.c_str() || *end) return NaNv();
  return v * scale;
}
// pandas' CSV float parser (tokenizer.c precise_xstrtod): up to 17 digits summed in a double, then one multiply or
// divide by a power of ten. Not always the correctly rounded value (a 17 digit '2126469999.9999998' reads as
// 2126470000.0), so a value pandas read from a CSV is matched only by the same algorithm. NaN when not a number.
inline double pandas_xstrtod(const std::string &text) {
  static double e[309];
  static bool init = false;
  if(!init) { e[0] = 1.0; for(int i = 1; i < 309; i++) e[i] = std::strtod(("1e" + std::to_string(i)).c_str(), nullptr); init = true; }
  const char *p = text.c_str();
  while(*p == ' ' || *p == '\t') p++;
  bool neg = false;
  if(*p == '-') { neg = true; p++; } else if(*p == '+') p++;
  double number = 0;
  int exponent = 0, digits = 0, decimals = 0;
  const int max_digits = 17;
  while(*p >= '0' && *p <= '9') { if(digits < max_digits) { number = number * 10. + (*p - '0'); digits++; } else exponent++; p++; }
  if(*p == '.') {
    p++;
    while(digits < max_digits && *p >= '0' && *p <= '9') { number = number * 10. + (*p - '0'); p++; digits++; decimals++; }
    if(digits >= max_digits) while(*p >= '0' && *p <= '9') p++;
    exponent -= decimals;
  }
  if(digits == 0) return NaNv();
  if(neg) number = -number;
  if(*p == 'e' || *p == 'E') {
    p++;
    bool en = false;
    if(*p == '-') { en = true; p++; } else if(*p == '+') p++;
    if(!(*p >= '0' && *p <= '9')) return NaNv();
    int n = 0;
    while(*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
    exponent += en ? -n : n;
  }
  while(*p == ' ' || *p == '\t') p++;
  if(*p) return NaNv();
  if(exponent > 308) return neg ? -HUGE_VAL : HUGE_VAL;
  if(exponent > 0) number *= e[exponent];
  else if(exponent < -308) { if(exponent < -616) number = 0.; else { number /= e[-308 - exponent]; number /= e[308]; } }
  else number /= e[-exponent];
  return number;
}

// pd.to_numeric(errors='coerce') of a CSV field
inline double to_numeric(const std::string &t) {
  std::string s = trim(t);
  if(s.empty()) return NaNv();
  char *end = nullptr;
  double v = std::strtod(s.c_str(), &end);
  return (end == s.c_str() || *end) ? NaNv() : v;
}

// client._fetch_csv: the export as raw text rows (header first); the Elite magnitude columns scaled to base units
struct RawTable { std::vector<std::string> cols; std::vector<std::vector<std::string>> rows; std::map<std::string, std::vector<double>> scaled; };

// the raw table as pandas would hold it after _scale_units, written back as CSV (the cache file the download
// script writes): Market Cap / Shares Outstanding / Shares Float x 1e6, Average Volume x 1e3, as floats
inline const std::map<std::string, double> &unit_scale() {
  static const std::map<std::string, double> m = {{"Market Cap", 1e6}, {"Shares Outstanding", 1e6}, {"Shares Float", 1e6}, {"Average Volume", 1e3}};
  return m;
}

// The network hooks (OTT's command line sets them; unset: a FetchError)
using HttpGetFn = std::function<std::string(const std::string &url, const std::vector<std::string> &headers, double timeout_sec)>;
inline HttpGetFn &http_get_fn() {
  static HttpGetFn f;
  return f;
}
inline std::string http_get(const std::string &url, const std::vector<std::string> &headers, double timeout_sec,
                            const std::vector<std::string> &secrets) {
  (void)secrets;
  if(!http_get_fn()) throw FetchError("no HTTP reader for " + url.substr(0, url.find('?')));
  return http_get_fn()(url, headers, timeout_sec);
}
// Finviz Elite's export (osa_prod finviz.h: view_code, avg_volume_code, export_url, csv_rows, fetch_table,
// export_table_one; the same URL, filters and retries) read through http_get, with OTT's own User-Agent
static const char *EXPORT_URL = "https://elite.finviz.com/export";
inline int view_code(const std::string &t) {
  static const std::map<std::string, int> m = {{"overview", 111}, {"valuation", 121}, {"ownership", 131}, {"performance", 141},
                                               {"financial", 161}, {"technical", 171}};
  auto it = m.find(t);
  return it == m.end() ? -1 : it->second;
}
inline std::string avg_volume_code(const std::string &label) {
  static const std::map<std::string, std::string> m = {{"Over 50K", "sh_avgvol_o50"}, {"Over 100K", "sh_avgvol_o100"},
    {"Over 200K", "sh_avgvol_o200"}, {"Over 300K", "sh_avgvol_o300"}, {"Over 400K", "sh_avgvol_o400"}, {"Over 500K", "sh_avgvol_o500"},
    {"Over 750K", "sh_avgvol_o750"}, {"Over 1M", "sh_avgvol_o1000"}, {"Over 2M", "sh_avgvol_o2000"}};
  if(trim(label) == "Any") return "";
  auto it = m.find(trim(label));
  if(it != m.end()) return it->second;
  if(label.rfind("sh_avgvol_", 0) == 0) return label;
  throw FetchError("unknown average-volume filter " + label);
}
inline std::string urlencode(const std::string &s) {
  static const char *hex = "0123456789ABCDEF";
  std::string o;
  for(unsigned char c : s) {
    if(std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}
inline std::string export_url(const std::string &table, const std::string &exchange, const std::string &auth,
                              const std::string &avg_volume, const std::vector<std::string> &extra, const std::string &sort,
                              const std::string &geo) {
  static const std::map<std::string, std::string> ex = {{"NASDAQ", "exch_nasd"}, {"NYSE", "exch_nyse"}, {"AMEX", "exch_amex"}};
  std::vector<std::string> parts = {exchange == "ALL" ? std::string() : ex.at(exchange), avg_volume_code(avg_volume),
                                    geo != "all" ? std::string("geo_usa") : std::string()};
  for(auto &c : extra) parts.push_back(c);
  std::string codes;
  for(auto &c : parts) if(!c.empty()) codes += (codes.empty() ? "" : ",") + c;
  std::vector<std::pair<std::string, std::string>> q = {{"v", std::to_string(view_code(table))}, {"f", codes}, {"auth", auth}};
  if(!sort.empty()) q.push_back({"o", sort});
  std::string o;
  for(auto &kv : q) o += (o.empty() ? "" : "&") + urlencode(kv.first) + "=" + urlencode(kv.second);
  return std::string(EXPORT_URL) + "?" + o;
}
inline std::vector<std::vector<std::string>> csv_rows(const std::string &text) {
  std::vector<std::vector<std::string>> out;
  std::vector<std::string> rec;
  std::string f;
  bool q = false, any = false;
  for(size_t i = 0; i < text.size(); i++) {
    char ch = text[i];
    if(q) { if(ch == '"') { if(i + 1 < text.size() && text[i + 1] == '"') { f += '"'; i++; } else q = false; } else f += ch; continue; }
    if(ch == '"') { q = true; any = true; }
    else if(ch == ',') { rec.push_back(f); f.clear(); any = true; }
    else if(ch == '\r') {}
    else if(ch == '\n') { rec.push_back(f); f.clear(); if(!(rec.size() == 1 && rec[0].empty())) out.push_back(rec); rec.clear(); any = false; }
    else { f += ch; any = true; }
  }
  if(any || !f.empty() || !rec.empty()) { rec.push_back(f); out.push_back(rec); }
  return out;
}
inline RawTable fetch_table(const std::string &url, double timeout, const std::string &auth) {
  std::string body = http_get(url, {}, timeout, {auth});
  RawTable t;
  if(trim(body).empty()) throw FetchError("empty Finviz export (no header row)");
  auto rows = csv_rows(body);
  if(rows.empty() || std::find(rows[0].begin(), rows[0].end(), "Ticker") == rows[0].end())
    throw FetchError("no table in the export (check the auth token, subscription or filters)");
  t.cols = rows[0];
  t.rows.assign(rows.begin() + 1, rows.end());
  auto no = std::find(t.cols.begin(), t.cols.end(), "No.");
  if(no != t.cols.end()) {
    size_t k = (size_t)(no - t.cols.begin());
    t.cols.erase(no);
    for(auto &r : t.rows) if(k < r.size()) r.erase(r.begin() + (long)k);
  }
  return t;
}
inline RawTable export_table_one(const std::string &table, const std::string &ex, const std::string &auth, const std::string &avg_volume,
                                 const std::vector<std::string> &extra, const std::string &sort, const std::string &geo,
                                 double sleep_sec, int retries = 3, double retry_wait = 60, double timeout = 60) {
  if(auth.empty()) throw FetchError("no Finviz Elite auth token (ott keys finviz)");
  static bool any = false;
  if(any && sleep_sec > 0) std::this_thread::sleep_for(std::chrono::milliseconds((long)(sleep_sec * 1000)));
  any = true;
  std::string url = export_url(table, ex, auth, avg_volume, extra, sort, geo);
  double wait = retry_wait;
  for(int attempt = 1;; attempt++) {
    try { return fetch_table(url, timeout, auth); }
    catch(const FetchError &e) {
      std::string w = e.what();
      if(w.find("no table in the export") != std::string::npos || attempt > retries)
        throw FetchError(table + " table: " + ex + " could not be downloaded (" + redact(w, {auth}) + ")");
      std::this_thread::sleep_for(std::chrono::milliseconds((long)(wait * 1000)));
      wait *= 2;
    }
  }
}

}  // namespace osafetch

#endif  // OTT_OSA_FETCH_FINVIZ_STANDIN_H
