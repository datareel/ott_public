// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/10/2026
// Date Last Modified: 12/10/2026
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
// ott_review/compare.cpp: the person's trades next to OSA's, OCA's and OOA's (compare.h). Read only.
// ----------------------------------------------------------- //
#include "compare.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <tuple>

namespace ott::review {

namespace fs = std::filesystem;
using J = nlohmann::json;

namespace {

double Num(const J &j, const char *k, double d = 0) {
  auto it = j.find(k);
  if(it == j.end()) return d;
  if(it->is_number()) return it->get<double>();
  if(it->is_string()) {
    const std::string s = it->get<std::string>();
    char *end = nullptr;
    const double x = std::strtod(s.c_str(), &end);
    return end != s.c_str() ? x : d;
  }
  return d;
}

std::string Str(const J &j, const char *k) {
  auto it = j.find(k);
  return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool IsDay(const std::string &s) {
  if(s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
  for(int i : {0, 1, 2, 3, 5, 6, 8, 9})
    if(s[i] < '0' || s[i] > '9') return false;
  return true;
}

bool IsOcc(const std::string &s) {   // NVDA261218C00130000
  if(s.size() < 16) return false;
  const std::string t = s.substr(s.size() - 15);
  if(t[6] != 'C' && t[6] != 'P') return false;
  for(int i = 0; i < 15; i++)
    if(i != 6 && (t[i] < '0' || t[i] > '9')) return false;
  return true;
}

// The day files of a folder in date order: DAY.jsonl (suffix "") or DAY_short.jsonl (suffix "_short"), up to `to`
std::vector<std::pair<std::string, std::string>> DayFiles(const std::string &dir, const std::string &suffix,
                                                          const std::string &to) {
  std::vector<std::pair<std::string, std::string>> v;
  std::error_code ec;
  for(fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
    const std::string n = it->path().filename().u8string();
    if(n.size() != 10 + suffix.size() + 6 || n.compare(n.size() - 6, 6, ".jsonl") != 0) continue;
    const std::string day = n.substr(0, 10);
    if(!IsDay(day) || n.compare(10, suffix.size(), suffix) != 0) continue;
    if(!to.empty() && day > to) continue;
    v.emplace_back(day, it->path().u8string());
  }
  std::sort(v.begin(), v.end());
  return v;
}

// Each line of a JSONL file that holds one of the words (a quick test before the parse), parsed
// Python's json writes NaN, Infinity and -Infinity bare (not JSON): those become null outside strings, so a line with
// one is still read (its other fields count) instead of being dropped whole
J ParseLenient(const std::string &line) {
  J j = J::parse(line, nullptr, false);
  if(!j.is_discarded()) return j;
  std::string s;
  s.reserve(line.size());
  bool in_str = false;
  for(std::size_t i = 0; i < line.size(); i++) {
    const char c = line[i];
    if(in_str) {
      s += c;
      if(c == '\\' && i + 1 < line.size()) s += line[++i];
      else if(c == '"') in_str = false;
      continue;
    }
    if(c == '"') {
      in_str = true;
      s += c;
    } else if(line.compare(i, 3, "NaN") == 0) {
      s += "null";
      i += 2;
    } else if(line.compare(i, 9, "-Infinity") == 0) {
      s += "null";
      i += 8;
    } else if(line.compare(i, 8, "Infinity") == 0) {
      s += "null";
      i += 7;
    } else {
      s += c;
    }
  }
  return J::parse(s, nullptr, false);
}

template <class Fn>
void Lines(const std::string &path, const std::vector<std::string> &words, Fn fn) {
  std::ifstream in(fs::u8path(path), std::ios::binary);
  std::string line;
  while(std::getline(in, line)) {
    bool hit = words.empty();
    for(const auto &w : words)
      if(line.find(w) != std::string::npos) {
        hit = true;
        break;
      }
    if(!hit) continue;
    J j = ParseLenient(line);
    if(j.is_object()) fn(j);
  }
}

std::vector<std::string> SubDirs(const std::string &dir) {
  std::vector<std::string> v;
  std::error_code ec;
  for(fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec))
    if(it->is_directory(ec)) v.push_back(it->path().filename().u8string());
  std::sort(v.begin(), v.end());
  return v;
}

bool IsDir(const std::string &p) {
  std::error_code ec;
  return fs::is_directory(fs::u8path(p), ec);
}

std::string Join(const std::string &a, const std::string &b) { return (fs::u8path(a) / fs::u8path(b)).u8string(); }

bool Want(const std::set<std::string> &s, const std::string &v) { return s.empty() || s.count(v); }

std::string CodeName(const std::string &platform_dir, const std::string &core);

// --core: a core's code name or its folder name
bool WantCore(const CompareOptions &opt, const std::string &platform_dir, const std::string &core) {
  return opt.cores.empty() || opt.cores.count(core) || opt.cores.count(CodeName(platform_dir, core));
}

// The order logs OSA and OCA share: "placed" names the order, "status" carries its cumulative fill; a fill is the
// change since the last status (its price from the change of the filled value)
struct OrderLog {
  struct Ord {
    std::string symbol, side;
    double cum = 0, avg = 0, fee = 0;
  };
  std::map<std::string, Ord> orders;
  std::map<std::string, double> pos;   // the position the fills built, by symbol
  std::vector<Fill> fills;
  bool short_book = false;
  std::string tag, kind;

  void line(const J &j, const char *sym_key, const char *qty_key) {
    const std::string ev = Str(j, "event");
    if(ev == "placed") {
      auto it = j.find("intent");
      if(it == j.end() || !it->is_object()) return;
      const std::string id = Str(*it, "client_order_id");
      if(id.empty()) return;
      Ord &o = orders[id];
      o.symbol = Str(*it, sym_key);
      o.side = Str(*it, "side");
      (void)qty_key;
    } else if(ev == "status") {
      const std::string id = Str(j, "client_order_id");
      auto it = orders.find(id);
      if(it == orders.end()) return;
      Ord &o = it->second;
      const double cum = Num(j, "filled_qty"), avg = Num(j, "filled_price"), fee = Num(j, "fee", o.fee);
      if(cum <= o.cum + 1e-12) return;
      if(!(avg > 0)) return;   // a fill with no price (null or 0) would make a fake P/L: wait for a status that has it
      const double dq = cum - o.cum;
      const double px = (cum * avg - o.cum * o.avg) / dq;
      Fill f;
      f.time = Str(j, "time");
      f.symbol = o.symbol.empty() ? Str(j, sym_key) : o.symbol;
      f.kind = kind;
      f.tag = tag;
      f.order_id = id;
      std::string s = o.side;
      std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
      f.qty = s == "BUY" || s == "COVER" || s == "BUY_TO_COVER" ? dq : -dq;
      f.price = px > 0 ? px : avg;
      f.fee = std::max(0.0, fee - o.fee);
      o.cum = cum;
      o.avg = avg;
      o.fee = std::max(o.fee, fee);
      pos[f.symbol] += f.qty;
      fills.push_back(f);
    } else if(ev == "adopted_carry") {   // a position carried in from a day not on file: open it at its cost
      const std::string t = Str(j, "ticker");
      if(t.empty() || std::fabs(pos[t]) > 1e-9) return;
      const double n = std::fabs(Num(j, "shares"));
      if(n <= 0) return;
      Fill f;
      f.time = Str(j, "time");
      f.symbol = t;
      f.kind = kind;
      f.tag = tag;
      f.order_id = "carry";
      f.qty = short_book ? -n : n;
      f.price = Num(j, "avg_cost");
      pos[t] += f.qty;
      fills.push_back(f);
    }
  }
};

void AddTrips(std::vector<Fill> fills, const std::string &platform, const std::string &core, const std::string &mode,
              std::vector<CompareTrade> &out, CompareSource &src) {
  price_realized(fills);
  const TradeBook b = build_trades(fills);
  for(const RoundTrip &r : b.trips) {
    if(r.open) {
      src.open++;
      continue;
    }
    out.push_back({platform, core, mode, r.tag, r});
    src.trades++;
  }
}

// --- the calendar (days from 1970-01-01, no time zone) ---
long long DaysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  const long long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + static_cast<long long>(doe) - 719468;
}

std::string CivilFromDays(long long z) {
  z += 719468;
  const long long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long long y = static_cast<long long>(yoe) + era * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  const unsigned d = doy - (153 * mp + 2) / 5 + 1;
  const unsigned m = mp < 10 ? mp + 3 : mp - 9;
  y += m <= 2;
  char buf[48];
  std::snprintf(buf, sizeof buf, "%04lld-%02u-%02u", y, m, d);
  return buf;
}

struct Acc {
  Summary s;
  double peak = 0, run = 0;
  void add(const RoundTrip &r) {
    s.trades++;
    s.net += r.net;
    s.fees += r.fees;
    if(r.net > 0) s.wins++, s.won += r.net;
    else if(r.net < 0) s.losses++, s.lost += r.net;
    s.best = s.trades == 1 ? r.net : std::max(s.best, r.net);
    s.worst = s.trades == 1 ? r.net : std::min(s.worst, r.net);
    run += r.net;
    peak = std::max(peak, run);
    s.max_drawdown = std::max(s.max_drawdown, peak - run);
  }
};

int PlatformRank(const std::string &p) {
  static const char *order[] = {"you", "osa", "oca", "ooa"};
  for(int i = 0; i < 4; i++)
    if(p == order[i]) return i;
  return 9;
}

using Key = std::tuple<std::string, int, std::string, std::string, std::string, std::string>;

Key MakeKey(const std::string &period, const std::string &platform, const std::string &core, const std::string &mode,
            const std::string &strategy) {
  return Key(period, PlatformRank(platform), platform, core, mode, strategy);
}

CompareRow Row(const Key &k, const Acc &a) {
  CompareRow r;
  r.period = std::get<0>(k);
  r.platform = std::get<2>(k);
  r.core = std::get<3>(k);
  r.mode = std::get<4>(k);
  r.strategy = std::get<5>(k);
  r.s = a.s;
  return r;
}

nlohmann::ordered_json SummaryJson(const Summary &m) {
  return {{"trades", m.trades}, {"wins", m.wins}, {"losses", m.losses}, {"win_rate", m.win_rate()}, {"net", m.net},
          {"fees", m.fees}, {"avg_win", m.avg_win()}, {"avg_loss", m.avg_loss()}, {"profit_factor", m.profit_factor()},
          {"expectancy", m.expectancy()}, {"best", m.best}, {"worst", m.worst}, {"max_drawdown", m.max_drawdown}};
}

}  // namespace

std::string core_code_name(const std::string &platform_dir, const std::string &core) { return CodeName(platform_dir, core); }

namespace {
std::string CodeName(const std::string &platform_dir, const std::string &core) {
  if(platform_dir.empty() || core.empty()) return "";
  {   // the core's own core.json "public_name" (OCA, OOA)
    std::ifstream in(fs::u8path(Join(Join(Join(platform_dir, "cores"), core), "core.json")), std::ios::binary);
    const J j = in ? J::parse(in, nullptr, false) : J();
    if(j.is_object() && !Str(j, "public_name").empty()) return Str(j, "public_name");
  }
  // else the site config's map, etc/ocacore_site.json "code_names" {core: code name} (OSA)
  std::ifstream in(fs::u8path(Join(Join(platform_dir, "etc"), "ocacore_site.json")), std::ios::binary);
  if(!in) return "";
  const J j = J::parse(in, nullptr, false);
  auto it = j.is_object() ? j.find("code_names") : j.end();
  return j.is_object() && it != j.end() && it->is_object() ? Str(*it, core.c_str()) : "";
}
}  // namespace

std::string period_key(const std::string &day, const std::string &period) {
  if(period == "all" || !IsDay(day.substr(0, 10))) return period == "all" ? "all" : day.substr(0, 10);
  if(period == "month") return day.substr(0, 7);
  if(period == "week") {
    const long long z = DaysFromCivil(std::atoi(day.substr(0, 4).c_str()), std::atoi(day.substr(5, 2).c_str()),
                                      std::atoi(day.substr(8, 2).c_str()));
    const long long wd = ((z % 7) + 7 + 3) % 7;   // 1970-01-01 was a Thursday: 0 = Monday
    return CivilFromDays(z - wd);
  }
  return day.substr(0, 10);
}

void price_realized(std::vector<Fill> &fills) {
  struct P {
    double pos = 0, avg = 0;
  };
  std::map<std::string, P> book;
  const double eps = 1e-9;
  for(Fill &f : fills) {
    P &p = book[f.symbol];
    double q = f.qty;
    double realized = 0;
    if(std::fabs(p.pos) > eps && (p.pos > 0) != (q > 0)) {   // reduces (or flips) the position
      const double n = std::min(std::fabs(q), std::fabs(p.pos));
      realized = (f.price - p.avg) * n * f.multiplier * (p.pos > 0 ? 1 : -1);
      p.pos += q > 0 ? n : -n;
      q += q > 0 ? -n : n;
      if(std::fabs(p.pos) < eps) p.pos = 0, p.avg = 0;
    }
    if(std::fabs(q) > eps) {   // adds (or the rest of a flip opens)
      const double was = std::fabs(p.pos);
      p.avg = (p.avg * was + f.price * std::fabs(q)) / (was + std::fabs(q));
      p.pos += q;
    }
    f.realized = realized;
  }
}

void read_osa(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings) {
  if(opt.osa.empty()) return;
  if(!IsDir(opt.osa)) {
    warnings.push_back("osa: no folder " + opt.osa);
    return;
  }
  const std::vector<std::string> words = {"\"placed\"", "\"status\"", "\"adopted_carry\""};
  auto book = [&](const std::string &dir, const std::string &core, const std::string &mode) {
    for(const std::string suffix : {"", "_short"}) {
      const auto files = DayFiles(dir, suffix, opt.to);
      if(files.empty()) continue;
      CompareSource s{"osa", core, mode, dir, static_cast<int>(files.size()), 0, 0, ""};
      OrderLog log;
      log.short_book = !suffix.empty();
      log.kind = "stock";
      log.tag = suffix.empty() ? "sip" : "sip short";
      for(const auto &f : files) Lines(f.second, words, [&](const J &j) { log.line(j, "ticker", "quantity"); });
      AddTrips(log.fills, "osa", core, mode, out, s);
      src.push_back(s);
    }
  };
  if(Want(opt.modes, "paper") && WantCore(opt, opt.osa, "public")) book(Join(opt.osa, "trading/webull/paper"), "public", "paper");
  if(Want(opt.modes, "virtual"))
    for(const auto &core : SubDirs(Join(opt.osa, "cores")))
      if(WantCore(opt, opt.osa, core)) book(Join(Join(opt.osa, "cores"), core + "/trading/webull/virtual"), core, "virtual");
}

void read_oca(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings) {
  if(opt.oca.empty()) return;
  if(!IsDir(opt.oca)) {
    warnings.push_back("oca: no folder " + opt.oca);
    return;
  }
  if(!Want(opt.modes, "virtual")) return;   // OCA's books are virtual (live_preview is not a trade log)
  auto one = [&](const std::string &base, const std::string &core) {
    for(const std::string bk : {"virtual", "virtual_tam", "virtual_fam", "virtual_futures", "virtual_winter"}) {
      const std::string dir = Join(base, bk);
      const auto files = DayFiles(dir, "", opt.to);
      if(files.empty()) continue;
      CompareSource s{"oca", core, "virtual", dir, static_cast<int>(files.size()), 0, 0, ""};
      if(bk == "virtual_futures") {   // entry_filled, then closed with the broker's P/L
        struct Entry {
          std::string time, id;
          double contracts = 0, price = 0, fee = 0;
        };
        std::map<std::string, Entry> open;
        for(const auto &f : files)
          Lines(f.second, {"\"entry_filled\"", "\"closed\""}, [&](const J &j) {
            const std::string ev = Str(j, "event"), p = Str(j, "product");
            if(ev == "entry_filled") {
              open[p] = {Str(j, "time"), Str(j, "client_order_id"), Num(j, "contracts"), Num(j, "price"), Num(j, "fee")};
              return;
            }
            if(ev != "closed") return;
            auto it = open.find(p);
            RoundTrip r;
            r.symbol = p;
            r.kind = "crypto_future";
            r.tag = "futures";
            const std::string id = it == open.end() ? "" : it->second.id;
            r.direction = id.size() >= 2 && id.compare(id.size() - 2, 2, "le") == 0 ? "long" : "short";
            r.opened = it == open.end() ? Str(j, "time") : it->second.time;
            r.closed = Str(j, "time");
            r.size = it == open.end() ? 0 : it->second.contracts;
            r.entry = it == open.end() ? 0 : it->second.price;
            r.exit = Num(j, "price");
            r.gross = Num(j, "pnl");
            r.fees = Num(j, "fee") + (it == open.end() ? 0 : it->second.fee);
            r.net = r.gross - r.fees;
            r.fills = 2;
            r.open = false;
            if(it != open.end()) open.erase(it);
            out.push_back({"oca", core, "virtual", r.tag, r});
            s.trades++;
          });
        s.open += static_cast<int>(open.size());
      } else if(bk == "virtual_winter") {   // opened, then closed with its net (both fees)
        std::map<std::string, std::string> opened;
        for(const auto &f : files)
          Lines(f.second, {"\"opened\"", "\"closed\""}, [&](const J &j) {
            const std::string ev = Str(j, "event"), p = Str(j, "product");
            if(ev == "opened") {
              opened[p] = Str(j, "opened").empty() ? Str(j, "time") : Str(j, "opened");
              return;
            }
            if(ev != "closed") return;
            RoundTrip r;
            r.symbol = p;
            r.kind = "crypto_future";
            r.tag = "winter" + (Str(j, "setup").empty() ? std::string() : " " + Str(j, "setup"));
            r.direction = Str(j, "side") == "long" ? "long" : "short";
            auto it = opened.find(p);
            r.opened = it == opened.end() ? Str(j, "time") : it->second;
            r.closed = Str(j, "time");
            r.size = Num(j, "qty");
            r.entry = Num(j, "entry");
            r.exit = Num(j, "price");
            r.gross = Num(j, "gross");
            r.net = j.contains("net") ? Num(j, "net") : r.gross - Num(j, "fee");
            r.fees = r.gross - r.net;
            r.fills = 2;
            r.open = false;
            if(it != opened.end()) opened.erase(it);
            out.push_back({"oca", core, "virtual", r.tag, r});
            s.trades++;
          });
        s.open += static_cast<int>(opened.size());
      } else {   // spot: the order log
        OrderLog log;
        log.kind = "crypto_spot";
        log.tag = bk == "virtual" ? "spot" : bk.substr(8);
        for(const auto &f : files)
          Lines(f.second, {"\"placed\"", "\"status\""}, [&](const J &j) { log.line(j, "product", "base_size"); });
        AddTrips(log.fills, "oca", core, "virtual", out, s);
      }
      src.push_back(s);
    }
  };
  if(WantCore(opt, opt.oca, "public")) one(Join(opt.oca, "trading/coinbase"), "public");
  for(const auto &core : SubDirs(Join(opt.oca, "cores")))
    if(core != "public" && WantCore(opt, opt.oca, core)) one(Join(Join(opt.oca, "cores"), core + "/trading/coinbase"), core);   // public: above
}

void read_ooa(const CompareOptions &opt, std::vector<CompareTrade> &out, std::vector<CompareSource> &src,
              std::vector<std::string> &warnings) {
  if(opt.ooa.empty()) return;
  if(!IsDir(opt.ooa)) {
    warnings.push_back("ooa: no folder " + opt.ooa);
    return;
  }
  if(!Want(opt.modes, "virtual")) return;   // OOA's cores are virtual
  // One trade = one position from open to flat: a single contract (or shares), or a combo's legs together (an iron
  // condor is one trade). Its P/L is the journal's realized (OOA's ledger, before fees) less every fee paid on it; a
  // leg closed on its own, expired worthless, exercised or assigned closes into the trade that opened it.
  struct Group {
    RoundTrip r;
    std::map<std::string, double> legs;   // symbol -> position
  };
  for(const auto &core : SubDirs(Join(opt.ooa, "cores"))) {
    if(!WantCore(opt, opt.ooa, core)) continue;
    const std::string path = Join(Join(Join(opt.ooa, "cores"), core), "journal.jsonl");
    std::error_code ec;
    if(!fs::is_regular_file(fs::u8path(path), ec)) continue;
    CompareSource s{"ooa", core, "virtual", path, 1, 0, 0, ""};
    std::vector<Group> groups;
    std::map<std::string, std::size_t> owner;   // leg symbol -> its open group
    auto apply = [&](const std::vector<std::pair<std::string, double>> &legs, const std::string &time, const std::string &method,
                     const std::string &direction, double realized, double fee) {
      std::size_t g = groups.size();
      for(const auto &l : legs) {
        auto it = owner.find(l.first);
        if(it == owner.end()) continue;
        if(g == groups.size()) {
          g = it->second;
        } else if(it->second != g) {   // the fill's legs belong to two open trades: they are one trade now
          Group &from = groups[it->second];
          Group &into = groups[g];
          into.r.gross += from.r.gross;
          into.r.fees += from.r.fees;
          into.r.fills += from.r.fills;
          into.r.size = std::max(into.r.size, from.r.size);
          if(!from.r.opened.empty() && (into.r.opened.empty() || from.r.opened < into.r.opened)) into.r.opened = from.r.opened;
          const std::size_t old = it->second;
          for(const auto &kv : from.legs) {
            into.legs[kv.first] += kv.second;
            owner[kv.first] = g;
          }
          from.legs.clear();
          from.r = RoundTrip();
          for(auto &o : owner)
            if(o.second == old) o.second = g;
        }
      }
      if(g == groups.size()) {   // a new trade
        Group n;
        std::string key;
        for(const auto &l : legs) key += (key.empty() ? "" : "/") + l.first;
        n.r.symbol = legs.size() > 1 ? "COMBO " + key : key;
        n.r.kind = legs.size() > 1 ? "combo" : (IsOcc(key) ? "option" : "stock");
        n.r.direction = direction;
        n.r.tag = method.empty() ? "(no method)" : method;
        n.r.opened = time;
        groups.push_back(n);
      }
      Group &G = groups[g];
      G.r.gross += realized;
      G.r.fees += fee;
      G.r.fills++;
      for(const auto &l : legs) {
        G.legs[l.first] += l.second;
        G.r.size = std::max(G.r.size, std::fabs(G.legs[l.first]));
        owner[l.first] = g;
      }
      bool flat = true;
      for(const auto &kv : G.legs) flat = flat && std::fabs(kv.second) < 1e-9;
      if(flat) {
        G.r.open = false;
        G.r.closed = time;
        G.r.net = G.r.gross - G.r.fees;
        for(const auto &kv : G.legs) owner.erase(kv.first);
        out.push_back({"ooa", core, "virtual", G.r.tag, G.r});
        s.trades++;
      }
    };
    auto signed_qty = [](const J &leg) {
      const std::string in = Str(leg, "intent");
      const double q = std::fabs(Num(leg, "qty"));
      return in == "BTO" || in == "BTC" ? q : -q;
    };
    Lines(path, {"\"fill\"", "\"expired_worthless\"", "\"exercise\"", "\"assignment\"", "\"cash_settlement\""}, [&](const J &j) {
      const std::string ev = Str(j, "event"), time = Str(j, "time");
      if(ev == "fill") {
        std::string method;
        auto d = j.find("decision");
        if(d != j.end() && d->is_object()) method = Str(*d, "method").empty() ? Str(*d, "trader") : Str(*d, "method");
        std::vector<std::pair<std::string, double>> legs;
        std::string direction;
        if(Str(j, "intent") == "COMBO" && j.contains("legs") && j["legs"].is_array()) {
          for(const J &l : j["legs"]) legs.emplace_back(Str(l, "symbol"), signed_qty(l));
          direction = Num(j, "net") < 0 ? "credit" : "debit";
        } else {
          legs.emplace_back(Str(j, "symbol"), signed_qty(j));
          direction = legs[0].second > 0 ? "long" : "short";
        }
        std::sort(legs.begin(), legs.end());
        if(!legs.empty()) apply(legs, time, method, direction, Num(j, "realized"), Num(j, "fee"));
      } else {   // expired worthless, exercised, assigned or cash settled: the leg's position closes
        const std::string sym = Str(j, "symbol");
        const double q = Num(j, "qty");   // the position it closes (+ long, - short)
        if(!sym.empty() && std::fabs(q) > 0) apply({{sym, -q}}, time, "", q > 0 ? "long" : "short", Num(j, "realized"), Num(j, "fee"));
        if(ev != "expired_worthless" && ev != "cash_settlement" && Num(j, "shares") != 0)
          warnings.push_back("ooa " + core + ": " + time.substr(0, 10) + " " + ev + " of " + sym +
                             ": the shares it made are not followed");
      }
    });
    for(const auto &g : groups)
      if(g.r.open) s.open++;
    src.push_back(s);
  }
}

void add_person(const std::vector<Fill> &fills, std::vector<CompareTrade> &out, std::vector<CompareSource> &src) {
  CompareSource s{"you", "journal", "virtual", "the OTT journal", 1, 0, 0, ""};
  std::vector<Fill> v = fills;
  for(Fill &f : v)
    if(f.tag.empty()) f.tag = "(no tag)";
  const TradeBook b = build_trades(v);   // the journal carries its own realized P/L
  for(const RoundTrip &r : b.trips) {
    if(r.open) {
      s.open++;
      continue;
    }
    out.push_back({"you", "journal", "virtual", r.tag, r});
    s.trades++;
  }
  src.insert(src.begin(), s);
}

Comparison build_compare(const CompareOptions &opt, std::vector<CompareTrade> trades, std::vector<CompareSource> src,
                         std::vector<std::string> warnings) {
  Comparison c;
  c.opt = opt;
  c.sources = std::move(src);
  c.warnings = std::move(warnings);
  std::stable_sort(trades.begin(), trades.end(),
                   [](const CompareTrade &a, const CompareTrade &b) { return a.trip.closed < b.trip.closed; });
  std::map<Key, Acc> rows, totals;
  for(const CompareTrade &t : trades) {
    if(t.trip.open) continue;
    const std::string day = t.trip.closed.substr(0, 10);
    if((!opt.from.empty() && day < opt.from) || (!opt.to.empty() && day > opt.to)) continue;
    rows[MakeKey(period_key(day, opt.period), t.platform, t.core, t.mode, t.strategy)].add(t.trip);
    totals[MakeKey("all", t.platform, t.core, t.mode, "")].add(t.trip);
    totals[MakeKey("all", t.platform, "", "", "")].add(t.trip);
  }
  std::map<std::pair<std::string, std::string>, std::string> codes;
  for(const auto &s : c.sources)
    if(!s.code_name.empty()) codes[{s.platform, s.core}] = s.code_name;
  auto code = [&](CompareRow r) {
    auto it = codes.find({r.platform, r.core});
    if(it != codes.end()) r.code_name = it->second;
    r.folder = r.core;
    if(!r.code_name.empty()) r.core = r.code_name;   // every core is referenced by its code name
    return r;
  };
  for(const auto &kv : rows) c.rows.push_back(code(Row(kv.first, kv.second)));
  for(const auto &kv : totals) c.totals.push_back(code(Row(kv.first, kv.second)));
  auto order = [](const CompareRow &x, const CompareRow &y) {   // by the names shown (the code names)
    return MakeKey(x.period, x.platform, x.core, x.mode, x.strategy) < MakeKey(y.period, y.platform, y.core, y.mode, y.strategy);
  };
  std::stable_sort(c.rows.begin(), c.rows.end(), order);
  std::stable_sort(c.totals.begin(), c.totals.end(), order);
  return c;
}

Comparison compare_all(const CompareOptions &opt, const std::vector<Fill> &person) {
  std::vector<CompareTrade> trades;
  std::vector<CompareSource> src;
  std::vector<std::string> warnings;
  if(Want(opt.platforms, "osa")) read_osa(opt, trades, src, warnings);
  if(Want(opt.platforms, "oca")) read_oca(opt, trades, src, warnings);
  if(Want(opt.platforms, "ooa")) read_ooa(opt, trades, src, warnings);
  if(Want(opt.platforms, "you") && Want(opt.modes, "virtual")) add_person(person, trades, src);
  for(auto &s : src)
    if(s.code_name.empty())
      s.code_name = core_code_name(s.platform == "osa" ? opt.osa : s.platform == "oca" ? opt.oca : s.platform == "ooa" ? opt.ooa : "", s.core);
  return build_compare(opt, std::move(trades), std::move(src), std::move(warnings));
}

nlohmann::ordered_json compare_json(const Comparison &c) {
  using oj = nlohmann::ordered_json;
  oj out = {{"schema", "ott_compare/1"}, {"from", c.opt.from}, {"to", c.opt.to}, {"period", c.opt.period},
            {"sources", oj::array()}, {"rows", oj::array()}, {"totals", oj::array()}, {"warnings", c.warnings}};
  for(const auto &s : c.sources)
    out["sources"].push_back({{"platform", s.platform}, {"core", s.code_name.empty() ? s.core : s.code_name}, {"mode", s.mode}, {"path", s.path},
                              {"files", s.files}, {"trades", s.trades}, {"open", s.open}, {"folder", s.core}});
  auto row = [](const CompareRow &r) {
    oj j = {{"period", r.period}, {"platform", r.platform}, {"core", r.core}, {"folder", r.folder}, {"mode", r.mode},
            {"strategy", r.strategy}};
    const nlohmann::ordered_json m = SummaryJson(r.s);
    for(auto it = m.begin(); it != m.end(); ++it) j[it.key()] = it.value();
    return j;
  };
  for(const auto &r : c.rows) out["rows"].push_back(row(r));
  for(const auto &r : c.totals) out["totals"].push_back(row(r));
  return out;
}

}  // namespace ott::review
