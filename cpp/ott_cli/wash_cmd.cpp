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
// wash_cmd.cpp: the wash sale warning before an order and the open wash sale windows (wash_cmd.h)
// ----------------------------------------------------------- //
#include "wash_cmd.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <sstream>

#include "calendar.h"
#include "clock.h"
#include "platform.h"

namespace ott {
namespace cli {

namespace {

std::string g_repo_data;

std::string usd(double v) {
  char b[64];
  std::snprintf(b, sizeof b, "%s$%.2f", v < 0 ? "-" : "", std::fabs(v));
  return b;
}
std::string signed_usd(double v) { return (v > 0 ? "+" : "") + usd(v); }
std::string qty_text(double q) {
  char b[64];
  std::snprintf(b, sizeof b, "%.8f", q);
  std::string s = b;
  while(!s.empty() && s.back() == '0') s.pop_back();
  if(!s.empty() && s.back() == '.') s.pop_back();
  return s;
}
bool exists(const std::string &p) {
  std::error_code ec;
  return std::filesystem::exists(std::filesystem::u8path(p), ec);
}

}  // namespace

void set_wash_repo_data(const std::string &dir) { g_repo_data = dir; }

bool load_wash_records(const std::string &data, std::vector<tax::Trade> &trades, tax::Settings &s, std::string *error) {
  const std::string dir = platform::path_join(data, "tax");
  const std::string tf = platform::path_join(dir, "trades.csv");
  if(!exists(tf)) return false;
  tax::Profile p;
  if(!tax::load_profile(platform::path_join(dir, "profile.json"), p, error)) return false;
  s = p.settings;
  std::string rp = platform::path_join(dir, "replacements.json");
  if(!exists(rp) && !g_repo_data.empty()) rp = platform::path_join(platform::path_join(g_repo_data, "tax"), "replacements.json");
  std::map<std::string, std::vector<std::string>> repl;
  if(exists(rp) && !tax::load_replacements(rp, s, repl, error)) return false;
  return tax::read_trades_csv(tf, trades, error);
}

void print_order_check(const tax::OrderCheck &c, std::ostream &o, const std::string &what) {
  if(c.exempt) return;
  const bool sale = c.action == "SELL" || c.action == "COVER";
  if(!c.washes_any()) {
    if(c.checks.empty()) return;
    o << "WASH SALE CHECK (not blocked): " << what << "\n";
  } else {
    o << "WASH SALE WARNING (not blocked): " << what << " washes " << usd(c.disallowed) << " of loss\n";
  }
  for(const tax::OrderWash &w : c.washes) {
    if(w.role == "replacement")
      o << "  - " << usd(w.disallowed) << " of the loss on " << qty_text(w.qty) << " " << w.sale_symbol << " sold "
        << tax::date_text(w.sold) << " (" << w.sale_account << ", lot #" << w.sale_lot << ")\n";
    else
      o << "  - " << usd(w.disallowed) << " of this sale's loss: " << qty_text(w.qty) << " " << w.repl_symbol << " bought "
        << tax::date_text(w.bought) << " (" << w.repl_account << ", lot #" << w.repl_lot << ") within 30 days before it\n";
    if(w.permanent) {
      o << "    the buy is in an IRA (" << w.repl_account << "): this loss is LOST FOR GOOD, not deferred\n";
    } else {
      o << "    deferred, not lost: +" << usd(w.basis_add_ps) << "/share goes into the "
        << (w.role == "replacement" ? "new" : "kept") << " shares' basis (now " << usd(w.new_basis_ps) << "/share)";
      if(w.hold_carried > 0) o << " and their holding period starts " << w.hold_carried << " days earlier";
      o << "; it comes back when those shares are sold\n";
    }
  }
  if(sale && c.priced && c.washes_any()) o << "  this sale books " << usd(c.realized) << " before the wash sale adjustment\n";
  const int year = tax::year_of(c.day);
  for(const auto &y : c.year_change)
    o << "  effect on " << y.first << "'s net realized gain / loss: " << signed_usd(y.second)
      << (y.first < year ? " (a loss sold last year leaves that year's total and moves into the new shares)"
          : y.second > 0 && !sale ? " (that much less loss counts this year)" : "") << "\n";
  if(c.safe_day) {
    if(sale)
      o << "  buying it back (any account, IRAs included) before " << tax::date_text(c.safe_day) << " washes this loss\n";
    else
      o << "  the first day this buy washes nothing: " << tax::date_text(c.safe_day) << "\n";
  }
  for(const std::string &x : c.checks) o << "  check: " << x << "\n";
  for(const std::string &x : c.notes) o << "  note: " << x << "\n";
}

nlohmann::ordered_json order_check_json(const tax::OrderCheck &c) {
  using oj = nlohmann::ordered_json;
  oj j = {{"schema", "ott_tax_order_check/1"}, {"symbol", c.symbol}, {"action", c.action}, {"account", c.account},
          {"qty", c.qty}, {"price", c.priced ? oj(c.price) : oj()}, {"day", tax::date_text(c.day)}, {"exempt", c.exempt},
          {"exempt_why", c.exempt_why}, {"realized", c.realized}, {"washes_any", c.washes_any()},
          {"disallowed", c.disallowed}, {"permanent", c.permanent},
          {"safe_day", c.safe_day ? tax::date_text(c.safe_day) : ""}, {"washes", oj::array()}, {"year_change", oj::object()},
          {"checks", c.checks}, {"notes", c.notes}};
  for(const auto &w : c.washes)
    j["washes"].push_back({{"role", w.role}, {"sale_symbol", w.sale_symbol}, {"sale_account", w.sale_account}, {"sale_lot", w.sale_lot},
                           {"sold", tax::date_text(w.sold)}, {"repl_symbol", w.repl_symbol}, {"repl_account", w.repl_account},
                           {"repl_lot", w.repl_lot}, {"bought", tax::date_text(w.bought)}, {"qty", w.qty},
                           {"disallowed", w.disallowed}, {"basis_add_ps", w.basis_add_ps}, {"new_basis_ps", w.new_basis_ps},
                           {"hold_carried_days", w.hold_carried}, {"permanent", w.permanent}});
  for(const auto &y : c.year_change) j["year_change"][std::to_string(y.first)] = y.second;
  std::ostringstream text;
  print_order_check(c, text, c.action + " " + qty_text(c.qty) + " " + c.symbol + " (" + c.account + ")");
  j["text"] = text.str();
  return j;
}

nlohmann::ordered_json wash_order_warning(const std::string &data, const std::string &account, const std::string &symbol,
                                          const std::string &action, const std::string &asset, double qty, double price,
                                          const std::string &mode, bool print) {
  std::vector<tax::Trade> trades;
  tax::Settings s;
  std::string err;
  if(!load_wash_records(data, trades, s, &err)) {
    if(!err.empty() && print) std::cerr << "wash sale check skipped: " << err << "\n";
    return nullptr;
  }
  tax::Trade o;
  if(!tax::parse_date(ooa::eastern_iso(ooa::SimClock::system_wall()), o.date)) return nullptr;
  o.account = account;
  o.symbol = symbol;
  o.action = action;
  o.qty = qty;
  o.price = price;
  if(asset == "crypto") o.kind = tax::Kind::Crypto;
  else if(asset == "option") o.kind = tax::Kind::Option, o.multiplier = 100;
  const tax::OrderCheck c = tax::check_order(trades, s, o, {});
  if(c.exempt || (!c.washes_any() && c.checks.empty())) return nullptr;
  if(print) {
    std::string what = action + " " + qty_text(qty) + " " + c.symbol + " at " + account + " (" + mode +
                       (mode == "live" ? ")" : "; checked as if it were your real account)");
    print_order_check(c, std::cerr, what);
  }
  return order_check_json(c);
}

void print_wash_windows(const std::vector<tax::WashWindow> &w, tax::Day today, std::ostream &o) {
  o << "Wash sale windows open on " << tax::date_text(today) << " (30 days either side of each sale; every account)\n";
  if(w.empty()) {
    o << "  none: no loss sold in the last 30 days and no recent buy next to another open lot\n";
    return;
  }
  for(const tax::WashWindow &x : w) {
    const long left = static_cast<long>(x.closes - today);
    if(x.kind == "loss_sale") {
      o << "  LOSS  " << x.symbol << " sold " << tax::date_text(x.day) << " (" << x.account << ", lot #" << x.lot << "): ";
      if(x.qty > 1e-9) o << usd(x.loss) << " on " << qty_text(x.qty) << " units can still be washed";
      else o << "fully washed already";
      if(x.washed > 0.005) o << " (" << usd(x.washed) << " washed" << (x.permanent ? ", some lost to an IRA buy" : "") << ")";
      o << "; window closes " << tax::date_text(x.closes) << ", buy from " << tax::date_text(x.closes + 1) << " (" << left
        << (left == 1 ? " day" : " days") << ")\n";
    } else {
      o << "  BUY   " << x.symbol << " bought " << tax::date_text(x.day) << " (" << x.account << ", lot #" << x.lot << ", "
        << qty_text(x.qty) << " units): selling another " << x.group << " lot at a loss before " << tax::date_text(x.closes + 1)
        << " washes against this buy (" << left << (left == 1 ? " day" : " days") << ")\n";
    }
  }
}

nlohmann::ordered_json wash_windows_json(const std::vector<tax::WashWindow> &w, tax::Day today) {
  using oj = nlohmann::ordered_json;
  oj j = {{"schema", "ott_tax_windows/1"}, {"today", tax::date_text(today)}, {"windows", oj::array()}};
  for(const auto &x : w)
    j["windows"].push_back({{"kind", x.kind}, {"symbol", x.symbol}, {"account", x.account}, {"group", x.group}, {"lot", x.lot},
                            {"day", tax::date_text(x.day)}, {"closes", tax::date_text(x.closes)},
                            {"safe_from", tax::date_text(x.closes + 1)}, {"days_left", x.closes - today}, {"qty", x.qty},
                            {"loss", x.loss}, {"washed", x.washed}, {"permanent", x.permanent}});
  return j;
}

}  // namespace cli
}  // namespace ott
