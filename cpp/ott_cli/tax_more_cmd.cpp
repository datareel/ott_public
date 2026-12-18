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
// ----------------------------------------------------------- //
// tax_more_cmd.cpp: the year-end tax commands (tax_more_cmd.h): the Chase importer, P&L by ticker, the harvest by
// risk (weakest EPS first) and a broker's fill history. Planning estimates only, not tax advice; nothing here
// places, changes or cancels an order.
// ----------------------------------------------------------- //
#include "tax_more_cmd.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

#include "calendar.h"
#include "clock.h"
#include "http.h"
#include "nlohmann/json.hpp"
#include "platform.h"
#include "sources.h"
#include "workspace.h"

namespace ott {
namespace cli {

namespace {

namespace bk = ott::broker;
using oj = nlohmann::ordered_json;

const char *kDisclaimer = "Planning estimate only, not tax advice: your 1099-B and a tax professional have the final word.\n";

int fail(const std::string &why, int rc = 1) {
  std::cerr << "ott: " << why << "\n";
  return rc;
}
std::string upper(std::string s) {
  for(char &c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}
std::vector<std::string> split_list(const std::string &s) {
  std::vector<std::string> out;
  std::string cur;
  for(char c : s) {
    if(c == ',') {
      if(!cur.empty()) out.push_back(cur);
      cur.clear();
    } else if(c != ' ') {
      cur += c;
    }
  }
  if(!cur.empty()) out.push_back(cur);
  return out;
}
std::string money(double v) {
  if(std::fabs(v) < 0.005) v = 0;
  char b[64];
  std::snprintf(b, sizeof b, "%.2f", std::fabs(v));
  std::string s = b, o;
  // thousands commas
  const std::size_t dot = s.find('.');
  for(std::size_t i = 0; i < dot; i++) {
    if(i && (dot - i) % 3 == 0) o += ',';
    o += s[i];
  }
  return (v < 0 ? "-$" : "$") + o + s.substr(dot);
}
std::string qtxt(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.8f", q);
  std::string s = b;
  while(!s.empty() && s.back() == '0') s.pop_back();
  if(!s.empty() && s.back() == '.') s.pop_back();
  return s;
}
bool write_text(const std::string &path, const std::string &text, std::string &err) {
  std::ofstream f(std::filesystem::u8path(path), std::ios::binary | std::ios::trunc);
  f << text;
  f.flush();
  if(!f) err = "cannot write " + path;
  return static_cast<bool>(f);
}

std::string realized_path(const std::string &tax_dir) { return platform::path_join(tax_dir, "realized.csv"); }
std::string trades_path(const std::string &tax_dir) { return platform::path_join(tax_dir, "trades.csv"); }

// Append trades to trades.csv, skipping exact repeats (the same file imported twice), as `ott tax import`
bool merge_trades(const std::string &tax_dir, const std::vector<tax::Trade> &in, bool replace_account, const std::string &account,
                  int &added, int &skipped, std::size_t &total, std::string &err) {
  std::vector<tax::Trade> have;
  std::error_code ec;
  if(std::filesystem::exists(std::filesystem::u8path(trades_path(tax_dir)), ec) && !tax::read_trades_csv(trades_path(tax_dir), have, &err))
    return false;
  if(replace_account)
    have.erase(std::remove_if(have.begin(), have.end(), [&](const tax::Trade &t) { return t.account == account; }), have.end());
  auto key = [](const tax::Trade &x) {
    return tax::date_text(x.date) + "|" + x.account + "|" + x.symbol + "|" + x.action + "|" + qtxt(x.qty) + "|" + qtxt(x.price) + "|" +
           qtxt(x.fees);
  };
  std::multiset<std::string> seen;
  for(const auto &x : have) seen.insert(key(x));
  added = skipped = 0;
  for(const auto &x : in) {
    auto it = seen.find(key(x));
    if(it != seen.end()) {
      seen.erase(it);
      skipped++;
      continue;
    }
    have.push_back(x);
    added++;
  }
  std::stable_sort(have.begin(), have.end(), [](const tax::Trade &x, const tax::Trade &y) { return x.date < y.date; });
  total = have.size();
  return tax::write_trades_csv(trades_path(tax_dir), have, &err);
}

void print_report(const tax::ImportReport &rep) {
  if(!rep.skipped_types.empty()) {
    std::cout << "  not trades (skipped):";
    for(const auto &kv : rep.skipped_types) std::cout << " " << kv.first << " " << kv.second << ";";
    std::cout << "\n";
  }
  for(const auto &n : rep.notes) std::cout << "  note: " << n << "\n";
}

// ---- EPS ----

bool read_eps_file(const std::string &path, std::map<std::string, double> &out, std::string &err) {
  std::ifstream f(std::filesystem::u8path(path));
  if(!f) {
    err = "cannot read " + path;
    return false;
  }
  std::string line;
  while(std::getline(f, line)) {
    auto v = split_list(line);
    if(v.size() < 2) continue;
    char *end = nullptr;
    const double e = std::strtod(v[1].c_str(), &end);
    if(!end || *end) continue;   // the header
    out[upper(v[0])] = e;
  }
  return true;
}

// The latest fiscal year's diluted EPS (else basic) from SEC EDGAR's XBRL company facts (10-K, fp FY)
bool sec_eps(data::Router &rt, const std::string &sym, double &eps, std::string &label, std::string &why) {
  for(const char *concept_name : {"us-gaap:EarningsPerShareDiluted", "us-gaap:EarningsPerShareBasic"}) {
    data::Table t;
    data::FetchNote n;
    data::Status st = rt.table("company_facts", {{"symbol", sym}, {"concept", concept_name}}, t, n);
    if(!st.ok) {
      why = st.error;
      continue;
    }
    std::size_t ci_end = 0, ci_val = 0, ci_form = 0, ci_fp = 0;
    for(std::size_t i = 0; i < t.columns.size(); i++) {
      if(t.columns[i] == "end") ci_end = i;
      if(t.columns[i] == "value") ci_val = i;
      if(t.columns[i] == "form") ci_form = i;
      if(t.columns[i] == "fp") ci_fp = i;
    }
    std::string best_end;
    for(const auto &r : t.rows) {
      if(r.size() <= std::max({ci_end, ci_val, ci_form, ci_fp})) continue;
      if(r[ci_fp] != "FY" || (r[ci_form].rfind("10-K", 0) != 0 && r[ci_form].rfind("20-F", 0) != 0)) continue;
      if(r[ci_end] >= best_end) {
        best_end = r[ci_end];
        eps = std::atof(r[ci_val].c_str());
      }
    }
    if(!best_end.empty()) {
      label = "SEC FY to " + best_end + (std::string(concept_name).find("Diluted") != std::string::npos ? "" : " (basic)");
      return true;
    }
    why = "no annual EPS in the filings";
  }
  return false;
}

// ---- the broker's fills as trades ----

// UTC ISO time -> the Eastern trading day
bool eastern_day(const std::string &iso, tax::Day &out) {
  ooa::Date d;
  if(iso.size() < 10 || !ooa::parse_date(iso.substr(0, 10), d)) return false;
  int hh = 0, mm = 0, ss = 0;
  if(iso.size() >= 19) std::sscanf(iso.c_str() + 11, "%d:%d:%d", &hh, &mm, &ss);
  const ooa::Timestamp t =
      (static_cast<ooa::Timestamp>(ooa::days_from_civil(d)) * 86400 + hh * 3600 + mm * 60 + ss) * static_cast<ooa::Timestamp>(1000000000);
  return tax::parse_date(ooa::eastern_iso(t), out);
}

struct FillBook {
  std::vector<tax::Trade> trades;
  std::vector<std::string> notes;
  int opening = 0;
};

// Fills (and the positions held now, for lots bought before the history starts) as trades in one account
FillBook fills_to_trades(const std::vector<bk::Fill> &fills, const std::vector<bk::Position> *positions, const std::string &account,
                         tax::Day from) {
  FillBook fb;
  std::map<std::string, double> net;   // symbol -> shares held by the fills (short below 0)
  for(const auto &f : fills) {
    tax::Trade t;
    if(!eastern_day(f.time, t.date)) {
      fb.notes.push_back("a fill with no time (order " + f.order_id + "): left out");
      continue;
    }
    t.account = account;
    t.symbol = upper(f.symbol);
    t.qty = f.qty;
    t.price = f.price;
    t.fees = f.fees;
    t.multiplier = f.multiplier;
    t.kind = f.asset == "option" ? tax::Kind::Option : tax::Kind::Stock;
    t.underlying = f.underlying;
    t.action = f.side == "short" ? "SHORT" : f.side == "sell" ? "SELL" : "BUY";
    t.source = "fill " + f.order_id;
    net[t.symbol] += (t.action == "BUY" ? 1 : -1) * t.qty;
    fb.trades.push_back(t);
  }
  if(positions)
    for(const auto &p : *positions) {
      const std::string sym = upper(p.symbol);
      std::string und;
      char right;
      const bool option = p.asset == "option";
      if(option && !tax::occ_parts(sym, und, right)) {
        fb.notes.push_back("option position " + sym + " has no OCC symbol: add its opening lot by hand");
        continue;
      }
      const double missing = p.qty - net[sym];   // held now beyond what the fills bought (or sold beyond it)
      if(std::fabs(missing) < 1e-9) continue;
      if((p.qty > 0 && missing < 0) || (p.qty < 0 && missing > 0) || (p.qty == 0)) {
        fb.notes.push_back(sym + ": the fills hold " + qtxt(net[sym]) + " but the account holds " + qtxt(p.qty) +
                           " (a transfer, a split or an assignment?): check by hand");
        continue;
      }
      tax::Trade t;
      t.date = from - 1;
      t.account = account;
      t.symbol = sym;
      t.qty = std::fabs(missing);
      t.price = p.avg_price;
      t.kind = option ? tax::Kind::Option : tax::Kind::Stock;
      t.multiplier = option ? 100 : 1;
      t.action = missing > 0 ? "BUY" : "SHORT";
      t.source = "position (bought before " + tax::date_text(from) + ", date unknown)";
      fb.trades.push_back(t);
      fb.opening++;
      fb.notes.push_back(sym + ": " + qtxt(t.qty) + " held from before " + tax::date_text(from) + " at the average cost " +
                         qtxt(p.avg_price) + " (dated " + tax::date_text(t.date) +
                         ": its real date decides short / long term; put it in by hand if it matters)");
    }
  std::stable_sort(fb.trades.begin(), fb.trades.end(), [](const tax::Trade &x, const tax::Trade &y) { return x.date < y.date; });
  return fb;
}

void print_pnl(const std::vector<tax::PnlRow> &rows, int year, bool by_account) {
  std::printf("%-8s %-12s %14s %13s %13s %13s %12s %14s %14s\n", "ticker", by_account ? "account" : "", ("realized " + std::to_string(year)).c_str(),
              "short term", "long term", "of it options", "open shares", "open contracts", "unrealized");
  double tr = 0, tst = 0, tlt = 0, tu = 0;
  int unpriced = 0;
  for(const auto &r : rows) {
    std::printf("%-8s %-12s %14s %13s %13s %13s %12s %14s %14s\n", r.ticker.c_str(), r.account.c_str(), money(r.realized()).c_str(),
                money(r.realized_st + r.realized_1256 * 0.4).c_str(), money(r.realized_lt + r.realized_1256 * 0.6).c_str(),
                money(r.realized_options).c_str(), r.open_shares ? qtxt(r.open_shares).c_str() : "", r.open_contracts ? qtxt(r.open_contracts).c_str() : "",
                r.open_shares || r.open_contracts ? (r.unpriced ? "(no price)" : money(r.unrealized).c_str()) : "");
    if(r.account.find("IRA") != std::string::npos) continue;
    tr += r.realized();
    tst += r.realized_st + r.realized_1256 * 0.4;
    tlt += r.realized_lt + r.realized_1256 * 0.6;
    tu += r.unrealized;
    unpriced += r.unpriced;
  }
  std::printf("%-8s %-12s %14s %13s %13s %13s %12s %14s %14s\n", "total", "", money(tr).c_str(), money(tst).c_str(), money(tlt).c_str(), "",
              "", "", money(tu).c_str());
  if(unpriced) std::cout << unpriced << " open lot(s) with no price are left out of the unrealized total (--prices, --price SYM=P, --fetch)\n";
}

oj pnl_json(const std::vector<tax::PnlRow> &rows, int year) {
  oj l = oj::array();
  for(const auto &r : rows)
    l.push_back({{"ticker", r.ticker}, {"account", r.account}, {"realized", r.realized()}, {"short_term", r.realized_st},
                 {"long_term", r.realized_lt}, {"sec1256", r.realized_1256}, {"from_options", r.realized_options}, {"wash_adj", r.wash_adj},
                 {"sales", r.sales}, {"open_shares", r.open_shares}, {"open_contracts", r.open_contracts}, {"cost", r.cost}, {"value", r.value},
                 {"unrealized", r.unrealized}, {"unpriced_lots", r.unpriced}});
  return {{"schema", "ott_tax_pnl/1"}, {"year", year}, {"rows", l}, {"disclaimer", kDisclaimer}};
}

}  // namespace

bool tax_apply_realized(const std::string &tax_dir, const tax::Settings &s, tax::Book &book, std::string &error, int *superseded) {
  std::error_code ec;
  const std::string p = realized_path(tax_dir);
  if(!std::filesystem::exists(std::filesystem::u8path(p), ec)) return true;
  std::vector<tax::RealizedRow> rows;
  if(!tax::read_realized_csv(p, rows, &error)) return false;
  const int n = tax::apply_realized(book, s, rows);
  if(superseded) *superseded = n;
  return true;
}

// ---- ott tax import-chase ----

int tax_import_chase(const CmdArgs &a, const std::string &data_dir) {
  if(a.pos.size() < 2) return fail("tax import-chase FILE.csv --account chase|chase_ira [--ira] [--replace] [--kind activity|realized]");
  const std::string file = a.pos[1];
  const std::string account = a.get("account", "chase");
  if(account.empty() || account.find(',') != std::string::npos) return fail("--account NAME (chase, chase_ira)");
  const std::string tax_dir = platform::path_join(data_dir, "tax");
  std::string why = write_guard(tax_dir);
  if(!why.empty()) return fail(why);
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::u8path(tax_dir), ec);
  std::string kind = a.get("kind");
  if(kind.empty()) kind = tax::chase_file_kind(file);
  if(kind.empty()) return fail(file + ": neither a Chase activity CSV (trade date, type, quantity) nor a realized gain / loss CSV "
                                      "(date acquired, date sold, proceeds, cost basis); give --kind activity|realized if the header differs");
  std::string err;
  tax::ImportReport rep;
  if(kind == "activity") {
    std::vector<tax::Trade> in;
    if(!tax::read_chase_activity(file, account, in, rep, &err)) return fail(err);
    int added = 0, skipped = 0;
    std::size_t total = 0;
    if(!merge_trades(tax_dir, in, a.has("replace"), account, added, skipped, total, err)) return fail(err);
    std::cout << file << " (Chase activity, account " << account << "): " << rep.rows << " row(s), " << rep.used << " trade(s); imported "
              << added << (skipped ? ", " + std::to_string(skipped) + " already there" : "") << "; " << trades_path(tax_dir) << " now has "
              << total << "\n";
  } else if(kind == "realized") {
    std::vector<tax::RealizedRow> in, have;
    if(!tax::read_chase_realized(file, account, in, rep, &err)) return fail(err);
    if(std::filesystem::exists(std::filesystem::u8path(realized_path(tax_dir)), ec) && !tax::read_realized_csv(realized_path(tax_dir), have, &err))
      return fail(err);
    // the account's rows are replaced by the file's (a new download covers the year so far)
    have.erase(std::remove_if(have.begin(), have.end(), [&](const tax::RealizedRow &r) { return r.account == account; }), have.end());
    have.insert(have.end(), in.begin(), in.end());
    if(!tax::write_realized_csv(realized_path(tax_dir), have, &err)) return fail(err);
    double g = 0;
    for(const auto &r : in) g += r.proceeds - r.cost + r.adjustment;
    std::cout << file << " (Chase realized gain / loss, account " << account << "): " << rep.used << " sale(s), net " << money(g) << "; "
              << realized_path(tax_dir) << " now has " << have.size() << " row(s)\n"
              << "  this account's sales now come from this file (the trades' own sales in the same year are not counted twice)\n";
  } else {
    return fail("--kind activity|realized");
  }
  print_report(rep);
  if(a.has("ira")) {
    tax::Profile p;
    const std::string pj = platform::path_join(tax_dir, "profile.json");
    if(!tax::load_profile(pj, p, &err)) return fail(err);
    if(!p.settings.ira_accounts.count(account)) {
      p.settings.ira_accounts.insert(account);
      if(!tax::save_profile(pj, p, &err)) return fail(err);
      std::cout << "  " << account << " is now an IRA account in " << pj << ": its sales are not taxable; its buys can make a loss "
                << "elsewhere a wash sale that is PERMANENTLY disallowed\n";
    }
  }
  return 0;
}

// ---- ott tax pnl ----

int tax_pnl(const CmdArgs &a, TaxView &v) {
  const int year = v.profile->year;
  const bool by_account = a.has("by-account");
  auto rows = tax::pnl_by_ticker(*v.book, *v.prices, year, by_account, a.has("ira"));
  std::string err;
  if(a.has("csv") && !write_text(a.get("csv"), tax::pnl_csv(rows, year), err)) return fail(err);
  if(a.has("json")) {
    std::cout << pnl_json(rows, year).dump(1) << "\n";
    return 0;
  }
  std::cout << "P&L by ticker " << year << " (every taxable account" << (a.has("ira") ? "; IRA rows apart" : "")
            << "; options under their stock; prices for unrealized: --prices, --price, --fetch)\n";
  print_pnl(rows, year, by_account);
  if(a.has("csv")) std::cout << "wrote " << a.get("csv") << "\n";
  std::cout << kDisclaimer;
  return 0;
}

// ---- ott tax harvest --rank eps ----

int tax_harvest_risk(const CmdArgs &a, TaxView &v) {
  tax::RiskOptions o;
  if(a.has("target-net")) {
    char *end = nullptr;
    const std::string s = a.get("target-net");
    o.target_net = std::strtod(s.c_str(), &end);
    if(s.empty() || !end || *end) return fail("--target-net is a dollar amount (-3000)");
  }
  o.missing_first = a.has("missing-first");
  o.include_gains = a.has("include-gains");
  std::string err;
  if(a.has("eps") && !read_eps_file(a.get("eps"), o.eps, err)) return fail(err);
  for(const auto &kv : split_list(a.get("eps-value"))) {
    auto eq = kv.find('=');
    if(eq == std::string::npos) return fail("--eps-value SYM=X[,SYM=X...]");
    o.eps[upper(kv.substr(0, eq))] = std::atof(kv.substr(eq + 1).c_str());
  }
  std::map<std::string, std::string> eps_label;
  if(a.has("fetch-eps")) {
    std::set<std::string> want;
    for(const tax::Lot &l : v.book->lots) {
      if(l.qty <= 1e-9 || l.ira || l.kind == tax::Kind::Crypto) continue;
      std::string u;
      char r;
      const std::string t = !l.underlying.empty() ? l.underlying : tax::occ_parts(l.symbol, u, r) ? u : l.symbol;
      if(!o.eps.count(t)) want.insert(t);
    }
    data::Sources src(v.sources_dir);
    if(!src.load(err)) return fail(err);
    src.set_keys(v.keys);
    data::TlsTransport net;
    data::Http http(net);
    data::Router rt(src, http);
    for(const auto &t : want) {
      double e = 0;
      std::string label, why;
      if(sec_eps(rt, t, e, label, why)) o.eps[t] = e, eps_label[t] = label;
      else std::cerr << "  " << t << ": no EPS from SEC EDGAR (" << why << "); give it with --eps-value " << t << "=X\n";
    }
  }
  tax::RiskPlan p = tax::harvest_by_risk(*v.book, v.profile->settings, *v.prices, v.today, v.profile->year, o, *v.replacements);
  auto lots_text = [](const std::vector<std::pair<int, double>> &l) {
    std::string s;
    for(const auto &x : l) s += (s.empty() ? "#" : ", #") + std::to_string(x.first) + " x" + qtxt(x.second);
    return s;
  };
  if(a.has("json")) {
    oj picks = oj::array(), skipped = oj::array(), rest = oj::array();
    for(const auto &k : p.picks) {
      oj lots = oj::array();
      for(const auto &l : k.lots) lots.push_back({{"lot", l.first}, {"qty", l.second}});
      picks.push_back({{"rank", k.rank}, {"account", k.account}, {"symbol", k.symbol}, {"ticker", k.ticker}, {"eps", k.has_eps ? oj(k.eps) : oj()},
                       {"action", k.full ? (k.is_short ? "cover all" : "sell all") : (k.is_short ? "cover part" : "trim")}, {"qty", k.qty},
                       {"position_qty", k.position_qty}, {"price", k.price}, {"gain", k.gain}, {"short_term", k.st}, {"long_term", k.lt},
                       {"cash", k.cash}, {"lots", lots}, {"safe_rebuy", k.safe_rebuy ? tax::date_text(k.safe_rebuy) : ""},
                       {"replacements", k.replacements}, {"notes", k.notes}});
    }
    auto sk = [](const tax::RiskSkip &k) {
      return oj{{"account", k.account}, {"symbol", k.symbol}, {"ticker", k.ticker}, {"eps", k.has_eps ? oj(k.eps) : oj()}, {"gain", k.gain},
                {"value", k.value}, {"why", k.why}, {"free_day", k.free_day ? tax::date_text(k.free_day) : ""}};
    };
    for(const auto &k : p.skipped) skipped.push_back(sk(k));
    for(const auto &k : p.not_needed) rest.push_back(sk(k));
    std::cout << oj{{"schema", "ott_tax_harvest_risk/1"}, {"today", tax::date_text(p.today)}, {"year", p.year}, {"deadline", tax::date_text(p.deadline)},
                    {"method", p.method}, {"realized_short", p.realized_st}, {"realized_long", p.realized_lt}, {"realized_1256", p.realized_1256},
                    {"realized_net", p.realized_net}, {"target_net", p.target_net}, {"need", p.need}, {"booked", p.booked}, {"net_after", p.net_after},
                    {"cash", p.cash}, {"picks", picks}, {"skipped", skipped}, {"not_needed", rest}, {"warnings", p.warnings},
                    {"disclaimer", kDisclaimer}}
                     .dump(1)
              << "\n";
    return 0;
  }
  std::cout << "Tax-loss harvest by risk " << tax::date_text(p.today) << " (" << p.year << ", every taxable account together";
  if(!v.profile->settings.ira_accounts.empty()) {
    std::cout << "; IRA accounts left out:";
    for(const auto &x : v.profile->settings.ira_accounts) std::cout << " " << x;
  }
  std::cout << "; lot method " << p.method << ")\n"
            << "  realized " << p.year << ": short " << money(p.realized_st) << ", long " << money(p.realized_lt) << ", 1256 "
            << money(p.realized_1256) << " = net " << money(p.realized_net) << "\n"
            << "  target net " << money(p.target_net) << ": losses needed " << money(std::max(0.0, p.need)) << "\n";
  if(p.need <= 0.005) std::cout << "  the year is already at or below the target: nothing to sell for taxes\n";
  if(!p.picks.empty())
    std::printf("  %-3s %-9s %-24s %-22s %-10s %11s %13s %12s  %s\n", "#", "EPS", "action", "symbol", "account", "price", "gain/loss", "cash", "term");
  for(const auto &k : p.picks) {
    const std::string act = (k.full ? (k.is_short ? "COVER ALL " : "SELL ALL ") : (k.is_short ? "COVER " : "TRIM ")) + qtxt(k.qty) +
                            (k.full ? "" : " of " + qtxt(k.position_qty));
    char eps[32];
    if(k.has_eps) std::snprintf(eps, sizeof eps, "%.2f", k.eps);
    else std::snprintf(eps, sizeof eps, "-");
    const std::string term = k.lt < -0.005 && k.st < -0.005 ? "mixed" : std::fabs(k.lt) > std::fabs(k.st) ? "long" : "short";
    std::printf("  %-3d %-9s %-24s %-22s %-10s %11s %13s %12s  %s\n", k.rank, eps, act.c_str(), k.symbol.c_str(), k.account.c_str(),
                money(k.price).c_str(), money(k.gain).c_str(), money(k.cash).c_str(), term.c_str());
    std::cout << "      lots " << lots_text(k.lots);
    auto el = eps_label.find(k.ticker);
    if(el != eps_label.end()) std::cout << "; EPS " << el->second;
    std::cout << "\n";
    for(const auto &n : k.notes) std::cout << "      " << n << "\n";
    if(!k.replacements.empty()) {
      std::cout << "      to keep the exposure (not substantially identical; check each):";
      for(const auto &r : k.replacements) std::cout << " " << r;
      std::cout << "\n";
    }
  }
  if(!p.picks.empty())
    std::cout << "  booked " << money(p.booked) << " -> net realized " << money(p.net_after) << " (target " << money(p.target_net)
              << "); cash raised about " << money(p.cash) << " before fees\n";
  if(!p.skipped.empty()) std::cout << "Left out:\n";
  for(const auto &k : p.skipped) {
    char eps[32];
    if(k.has_eps) std::snprintf(eps, sizeof eps, "EPS %.2f", k.eps);
    else std::snprintf(eps, sizeof eps, "EPS -");
    std::cout << "  " << k.symbol << " (" << k.account << ", " << eps << ", " << (k.value ? "value " + money(k.value) + ", " : "")
              << "gain " << money(k.gain) << "): " << k.why << "\n";
  }
  if(!p.not_needed.empty()) {
    std::cout << "At a loss, not needed for the target (next in line):";
    for(const auto &k : p.not_needed) std::cout << " " << k.symbol << " " << money(k.gain) << ";";
    std::cout << "\n";
  }
  for(const auto &w : p.warnings) std::cout << "NOTE: " << w << "\n";
  std::cout << "Plans only: every sale is an order you place by hand. EPS ranks risk only roughly (an ETF has none). " << kDisclaimer;
  return 0;
}

// ---- ott broker fills|pnl ----

int broker_fills(const CmdArgs &a, const std::string &broker, const std::string &mode, bk::Broker &b, const std::string &data_dir) {
  (void)data_dir;
  const std::string sub = a.pos.empty() ? "" : a.pos[0];
  tax::Day today = 0;
  tax::parse_date(ooa::eastern_iso(ooa::SimClock::system_wall()), today);
  int y, m, d;
  tax::civil_from_days(today, y, m, d);
  const int year = a.has("year") ? std::atoi(a.get("year").c_str()) : y;
  // the history from the start of the year before (FIFO needs the buys behind this year's sales)
  tax::Day from = tax::days_from_civil(year - 1, 1, 1), to = std::min(today, tax::days_from_civil(year, 12, 31));
  if(a.has("from") && !tax::parse_date(a.get("from"), from)) return fail("--from YYYY-MM-DD");
  if(a.has("to") && !tax::parse_date(a.get("to"), to)) return fail("--to YYYY-MM-DD");
  if(to < from) return fail("--to is before --from");
  const std::string account = a.get("account", broker);
  std::vector<bk::Fill> fills;
  std::vector<std::string> notes;
  std::cerr << "reading " << broker << " " << mode << " fills " << tax::date_text(from) << " to " << tax::date_text(to) << " ...\n";
  bk::Result r = b.fills(tax::date_text(from) + "T00:00:00.000Z", tax::date_text(to + 1) + "T00:00:00.000Z", fills, notes);
  if(!r.ok) return fail(broker + ": " + r.error, r.code == "auth" ? 2 : 1);
  std::vector<bk::Position> ps;
  const bool use_positions = !a.has("no-positions");
  if(use_positions) {
    r = b.positions(ps);
    if(!r.ok) return fail(broker + " positions: " + r.error);
  }
  FillBook fb = fills_to_trades(fills, use_positions ? &ps : nullptr, account, from);
  for(const auto &n : notes) fb.notes.push_back(n);
  std::string err;
  if(sub == "fills") {
    if(a.has("out")) {
      if(!tax::write_trades_csv(a.get("out"), fb.trades, &err)) return fail(err);
      std::cout << "wrote " << fb.trades.size() << " trade(s) (" << fills.size() << " fill(s), " << fb.opening << " opening lot(s) from the positions) to "
                << a.get("out") << "; add them with: ott tax import " << a.get("out") << "\n";
    } else {
      std::cout << "date,account,symbol,action,qty,price,fees,kind,multiplier,underlying\n";
      for(const auto &t : fb.trades)
        std::cout << tax::date_text(t.date) << ',' << t.account << ',' << t.symbol << ',' << t.action << ',' << qtxt(t.qty) << ',' << qtxt(t.price)
                  << ',' << qtxt(t.fees) << ',' << tax::kind_name(t.kind) << ',' << qtxt(t.multiplier) << ',' << t.underlying << "\n";
    }
    for(const auto &n : fb.notes) std::cerr << "  note: " << n << "\n";
    return 0;
  }
  // pnl: the book from these trades alone; the positions' prices for the unrealized part
  tax::Settings s;
  s.method = a.get("method", "fifo");
  tax::Book book;
  if(!tax::build_book(fb.trades, s, book, &err)) return fail(err);
  std::map<std::string, double> prices;
  for(const auto &p : ps) {
    if(std::fabs(p.qty) < 1e-9 || p.market_value == 0) continue;
    const double mult = p.asset == "option" ? 100 : 1;
    prices[upper(p.symbol)] = std::fabs(p.market_value / (p.qty * mult));
  }
  auto rows = tax::pnl_by_ticker(book, prices, year, false, true);
  if(a.has("csv") && !write_text(a.get("csv"), tax::pnl_csv(rows, year), err)) return fail(err);
  if(a.has("json")) {
    oj j = pnl_json(rows, year);
    j["broker"] = broker;
    j["mode"] = mode;
    j["fills"] = fills.size();
    j["notes"] = fb.notes;
    oj flags = oj::array();
    for(const auto &f : book.flags) flags.push_back(tax::date_text(f.day) + " " + f.symbol + ": " + f.text);
    j["flags"] = flags;
    std::cout << j.dump(1) << "\n";
    return 0;
  }
  std::cout << broker << " " << mode << ": " << fills.size() << " fill(s) " << tax::date_text(from) << " to " << tax::date_text(to) << ", "
            << ps.size() << " position(s); P&L " << year << " by ticker (FIFO; options under their stock)\n";
  print_pnl(rows, year, false);
  for(const auto &n : fb.notes) std::cout << "  note: " << n << "\n";
  int unmatched = 0;
  for(const auto &f : book.flags)
    if(tax::year_of(f.day) == year) {
      std::cout << "  flag: " << tax::date_text(f.day) << " " << f.symbol << ": " << f.text << "\n";
      unmatched += f.text.find("more than the open lots") != std::string::npos;
    }
  if(unmatched)
    std::cout << "  " << unmatched << " sale(s) had no buy in the history: start it earlier (--from YYYY-MM-DD) so their gain is counted\n";
  std::cout << "Compare the total with the broker's own YTD figure: a difference is usually a sale whose buy is older than --from, "
               "a multi-leg option order (enter by hand), fees or a wash sale adjustment.\n";
  if(a.has("csv")) std::cout << "wrote " << a.get("csv") << "\n";
  std::cout << kDisclaimer;
  return 0;
}

}  // namespace cli
}  // namespace ott
