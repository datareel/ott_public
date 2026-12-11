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
// The standalone utilities (utils.h).
// ----------------------------------------------------------- //
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>

#include "nlohmann/json.hpp"
#include "binomial.h"
#include "bsm.h"
#include "calendar.h"
#include "iv.h"
#include "js_format.h"

namespace ott {
namespace utils {

namespace {

const double kNaN = std::numeric_limits<double>::quiet_NaN();

std::string get(const Values &v, const std::string &k, const std::string &def = "") {
  auto it = v.find(k);
  return it == v.end() ? def : it->second;
}
double num(const Values &v, const std::string &k, const std::string &def = "") { return js_num(get(v, k, def)); }
bool fin(double x) { return std::isfinite(x); }

Result none(const std::string &why) {
  Result r;
  r.error = why;
  return r;
}

std::string fmt(const char *f, double x) {
  char b[64];
  std::snprintf(b, sizeof(b), f, x);
  return b;
}
std::string pct_plain(double x) { return js_fixed(x, 2) + "%"; }

// ---- the OSA site calculators (osa_utils.js: the same rows and text) ----------------------------------------------

Result average_down(const Values &v) {
  double held = num(v, "held"), avg = num(v, "avg"), add = num(v, "add"), price = num(v, "price"), target = num(v, "target");
  if(!(fin(held) && fin(avg) && fin(add) && fin(price)) || (held + add) <= 0 || price <= 0)
    return none("enter --held, --avg, --add and --price (the add price above 0)");
  double total_shares = held + add;
  double total_cost = held * avg + add * price;
  double new_avg = total_cost / total_shares;
  double cash_to_add = add * price;
  double be_before = (avg / price - 1) * 100;
  double be_after = (new_avg / price - 1) * 100;
  Result r;
  r.ok = true;
  r.rows = {{"New average cost", js_money(new_avg) + " / share"},
            {"Total shares", js_n2(total_shares)},
            {"Total cost basis", js_money(total_cost)},
            {"Cash to add", js_money(cash_to_add)},
            {"Break-even price", js_money(new_avg)},
            {"Move to break even - before", js_pct(be_before)},
            {"Move to break even - after", js_pct(be_after)}};
  if(price < avg)
    r.note = "Averaging down lowers your break-even from " + js_money(avg) + " to " + js_money(new_avg) +
             " - the price has to rise " + js_pct(be_after) + " to break even instead of " + js_pct(be_before) + ".";
  else
    r.note = "The add price is at or above your current average, so this raises your average cost. Averaging down "
             "means buying below your average.";
  if(fin(target) && target > 0) {
    double pl_before = (target - avg) * held;
    double pl_after = (target - new_avg) * total_shares;
    r.rows.push_back({"At target " + js_money(target) + " - P/L before", js_money(pl_before) + " (" + js_pct((target / avg - 1) * 100) + ")"});
    r.rows.push_back({"At target " + js_money(target) + " - P/L after", js_money(pl_after) + " (" + js_pct((target / new_avg - 1) * 100) + ")"});
  }
  r.formula = {"new average = (held x avg + add x price) / (held + add)",
               "move to break even = (average / price - 1) x 100",
               "P/L at target = (target - average) x shares"};
  return r;
}

Result price_targets(const Values &v) {
  double price = num(v, "price"), shares = num(v, "shares");
  std::vector<double> tps = js_list(get(v, "tp")), sls = js_list(get(v, "sl"));
  if(tps.empty()) tps = {3, 5, 7, 10};
  if(sls.empty()) sls = {3, 5, 7};
  if(!fin(price) || price <= 0 || !fin(shares) || shares <= 0) return none("enter --price and --shares (above 0)");
  Result r;
  r.ok = true;
  r.head = {"Level", "Price", "Size", "Gain / loss"};
  r.table.push_back({"Start", js_money(price), js_n2(shares) + " shares", js_money(price * shares) + " cost"});
  for(double tp : tps) {
    double t = price + (tp / 100) * price, gain = (t - price) * shares;
    r.table.push_back({"Take profit +" + js_number(tp) + "%", js_money(t), js_n2(shares) + " shares", js_money(gain)});
  }
  for(double sl : sls) {
    double s = price - (sl / 100) * price, loss = (s - price) * shares;
    r.table.push_back({"Stop loss -" + js_number(sl) + "%", js_money(s), js_n2(shares) + " shares", js_money(loss)});
  }
  r.formula = {"take profit = price + tp% x price, gain = (take profit - price) x shares",
               "stop = price - sl% x price, loss = (stop - price) x shares"};
  return r;
}

Result day_trade_targets(const Values &v) {
  double price = num(v, "price");
  if(!fin(price) || price <= 0) return none("enter --price (above 0)");
  double tp = price + price * 0.10, sl = price - price * 0.07;
  Result r;
  r.ok = true;
  r.rows = {{"Current price", js_money(price)}, {"Take profit (+10%)", js_money(tp)}, {"Stop loss (-7%)", js_money(sl)}};
  r.note = "The OSA day trade defaults: take profit at +10%, stop out at -7%.";
  r.formula = {"take profit = price + price x 0.10", "stop = price - price x 0.07"};
  return r;
}

Result percent_change(const Values &v) {
  double start = num(v, "start"), end = num(v, "end");
  if(!fin(start) || !fin(end) || start == 0) return none("enter --start (not 0) and --end");
  double diff = end - start;
  double change = (diff / start) * 100;
  const char *word = diff > 0 ? "increase" : (diff < 0 ? "decrease" : "no change");
  Result r;
  r.ok = true;
  r.rows = {{"Starting value", js_n2(start)},
            {"Ending value", js_n2(end)},
            {"Difference", (diff >= 0 ? "+" : "") + js_n2(diff)},
            {"Percent change", js_pct(change)},
            {"Ending as % of start", js_n2((end / start) * 100) + "%"}};
  r.note = "From " + js_n2(start) + " to " + js_n2(end) + " is a " + js_fixed(std::fabs(change), 2) + "% " + word + ".";
  // OTT's addition (docs/PLAN.md section 8): the move from the end back to the start (a 50% loss needs +100%)
  if(end != 0) r.extra.push_back({"Move to get back to the start", js_pct((start / end - 1) * 100)});
  r.formula = {"percent change = (end - start) / start x 100", "move back = (start / end - 1) x 100"};
  return r;
}

Result pl_return(const Values &v) {
  double buy = num(v, "buy"), shares = num(v, "shares"), sell = num(v, "sell");
  if(!fin(buy) || buy <= 0 || !fin(shares) || shares <= 0 || !fin(sell))
    return none("enter --buy and --shares (above 0) and --sell");
  double per_share = sell - buy, total = per_share * shares, pct_ret = ((sell - buy) / buy) * 100;
  Result r;
  r.ok = true;
  r.rows = {{"Purchase price", js_money(buy)},
            {"Shares", js_n2(shares)},
            {"Sale price", js_money(sell)},
            {"Cost basis", js_money(buy * shares)},
            {"Proceeds", js_money(sell * shares)},
            {"Profit / loss per share", js_money(per_share)},
            {"Profit / loss total", js_money(total)},
            {"Return", js_pct(pct_ret)}};
  r.formula = {"P/L = (sale - purchase) x shares", "return = (sale - purchase) / purchase x 100"};
  return r;
}

// ---- OTT's own calculators ---------------------------------------------------------------------------------

Result position_size(const Values &v) {
  double account = num(v, "account"), risk = num(v, "risk", "1"), entry = num(v, "entry"), stop = num(v, "stop");
  double mult = num(v, "multiplier", "1"), decimals = num(v, "decimals", "0");
  if(!fin(account) || account <= 0 || !fin(risk) || risk <= 0 || !fin(entry) || entry <= 0 || !fin(stop) || stop <= 0 || stop == entry)
    return none("enter --account, --risk (% of the account), --entry and --stop (not the entry)");
  if(!fin(mult) || mult <= 0 || !fin(decimals) || decimals < 0 || decimals > 8) return none("--multiplier above 0, --decimals 0 to 8");
  double risk_dollars = account * risk / 100;
  double per_unit = std::fabs(entry - stop) * mult;
  double scale = std::pow(10.0, std::floor(decimals));
  double units = std::floor(risk_dollars / per_unit * scale + 1e-9) / scale;
  double value = units * entry * mult;
  Result r;
  r.ok = true;
  r.rows = {{"Side", stop < entry ? "long (stop below the entry)" : "short (stop above the entry)"},
            {"Risk budget", js_money(risk_dollars) + " (" + pct_plain(risk) + " of " + js_money(account) + ")"},
            {"Risk per unit", js_money(per_unit)},
            {"Size", js_number(units) + (mult == 100 ? " contracts" : decimals > 0 ? " coins" : " shares")},
            {"Position value", js_money(value)},
            {"Percent of the account", pct_plain(value / account * 100)},
            {"Loss at the stop", js_money(units * per_unit)}};
  if(value > account) r.note = "The position is larger than the account: it needs margin or leverage.";
  if(units == 0) r.note = "The risk budget is smaller than the risk of one unit: no position.";
  r.formula = {"size = floor(account x risk% / (|entry - stop| x multiplier))", "value = size x entry x multiplier"};
  return r;
}

Result reward_risk(const Values &v) {
  double entry = num(v, "entry"), stop = num(v, "stop");
  std::vector<double> targets = js_list(get(v, "targets"));
  if(!fin(entry) || entry <= 0 || !fin(stop) || stop <= 0 || stop == entry || targets.empty())
    return none("enter --entry, --stop (not the entry) and --targets (one or more prices)");
  bool lng = stop < entry;
  double risk = std::fabs(entry - stop);
  Result r;
  r.ok = true;
  r.head = {"Target", "Reward", "R multiple", "Win rate to break even"};
  for(double t : targets) {
    double reward = lng ? t - entry : entry - t;
    double R = reward / risk;
    r.table.push_back({js_money(t), js_money(reward), fmt("%.2fR", R), R > 0 ? pct_plain(100 / (1 + R)) : "never (no reward)"});
  }
  r.note = std::string(lng ? "Long" : "Short") + ": risk " + js_money(risk) + " a unit (" + pct_plain(risk / entry * 100) + " of the entry).";
  r.formula = {"R = reward / risk, risk = |entry - stop|", "break-even win rate = 1 / (1 + R)"};
  return r;
}

Result short_pl(const Values &v) {
  double sp = num(v, "short"), cover = num(v, "cover"), shares = num(v, "shares"), rate = num(v, "rate", "3"), days = num(v, "days", "1");
  if(!fin(sp) || sp <= 0 || !fin(cover) || cover <= 0 || !fin(shares) || shares <= 0 || !fin(rate) || rate < 0 || !fin(days) || days < 0)
    return none("enter --short, --cover, --shares, and --rate (% a year) and --days held");
  double proceeds = sp * shares, gross = (sp - cover) * shares;
  double borrow = shares * sp * rate / 100 * days / 360;
  double net = gross - borrow;
  Result r;
  r.ok = true;
  r.rows = {{"Proceeds of the short", js_money(proceeds)},
            {"Cost to cover", js_money(cover * shares)},
            {"Gross P/L", js_money(gross)},
            {"Borrow fee", js_money(borrow) + " (" + pct_plain(rate) + " a year, " + js_number(days) + " days)"},
            {"Net P/L", js_money(net)},
            {"Return on the proceeds", js_pct(net / proceeds * 100)},
            {"Return on the margin (Reg T 50%)", js_pct(net / (proceeds * 0.5) * 100)},
            {"Break-even cover price", js_money(sp - borrow / shares)}};
  r.note = "A short needs a margin account: Reg T holds the proceeds plus 50% (150%); the loss has no limit if the price rises.";
  r.formula = {"P/L = (short - cover) x shares - borrow", "borrow = shares x short price x rate x days / 360"};
  return r;
}

Result fees(const Values &v) {
  double price = num(v, "price"), shares = num(v, "shares"), commission = num(v, "commission", "0"), per_share = num(v, "per-share", "0");
  double sec = num(v, "sec-rate", "0"), taf = num(v, "taf", "0"), taf_cap = num(v, "taf-cap", "0"), fee_pct = num(v, "fee-pct", "0");
  if(!fin(price) || price <= 0 || !fin(shares) || shares <= 0 || !fin(commission) || !fin(per_share) || !fin(sec) || !fin(taf) ||
     !fin(taf_cap) || !fin(fee_pct) || commission < 0 || per_share < 0 || sec < 0 || taf < 0 || taf_cap < 0 || fee_pct < 0)
    return none("enter --price and --shares, and the fees that apply: --commission (an order), --per-share, --sec-rate "
                "($ per million sold), --taf ($ a share sold) [--taf-cap], --fee-pct (crypto maker / taker, each side)");
  double taf_d = shares * taf;
  if(taf_cap > 0) taf_d = std::min(taf_d, taf_cap);
  double fixed = 2 * commission + 2 * shares * per_share + taf_d;
  double buy_pct = price * shares * fee_pct / 100;
  double a = sec / 1e6 + fee_pct / 100;   // the costs that grow with the sale value
  double be = (price * shares + buy_pct + fixed) / (shares * (1 - a));
  double sell_side = be * shares * a;
  Result r;
  r.ok = true;
  r.rows = {{"Commissions (both sides)", js_money(2 * commission + 2 * shares * per_share)},
            {"Percent fees on the buy", js_money(buy_pct)},
            {"Regulatory fees on the sale", js_money(be * shares * sec / 1e6 + taf_d)},
            {"Round trip cost at break-even", js_money(fixed + buy_pct + sell_side)},
            {"Break-even sale price", js_money(be)},
            {"Move to break even", js_pct((be / price - 1) * 100)}};
  r.note = "Fee rates change: enter your broker's commission and the current SEC fee rate and FINRA TAF.";
  r.formula = {"break-even = (price x shares + buy fees + fixed fees) / (shares x (1 - sale rate))",
               "sale rate = SEC rate / 1,000,000 + fee%"};
  return r;
}

Result option_calc(const Values &v) {
  double spot = num(v, "spot"), strike = num(v, "strike"), days = num(v, "days"), vol = num(v, "vol", "30"), rate = num(v, "rate", "4"),
         q = num(v, "yield", "0"), price = num(v, "price");
  std::string right = get(v, "right", "call");
  if(!fin(spot) || spot <= 0 || !fin(strike) || strike <= 0 || !fin(days) || days <= 0 || !fin(vol) || vol <= 0 || !fin(rate) || !fin(q) ||
     (right != "call" && right != "put"))
    return none("enter --spot, --strike, --days, --vol (%), [--rate %] [--yield %] [--right call|put] [--price P for the implied vol]");
  ooa::pricing::BsmInputs in;
  in.spot = spot;
  in.strike = strike;
  in.t = days / 365.0;
  in.r = rate / 100;
  in.q = q / 100;
  in.sigma = vol / 100;
  in.right = right == "call" ? ooa::OptionRight::Call : ooa::OptionRight::Put;
  Result r;
  r.ok = true;
  if(fin(price) && price > 0) {
    auto iv = ooa::pricing::bsm_implied_vol(price, in);
    if(iv.status == ooa::pricing::IvStatus::Ok) {
      in.sigma = iv.sigma;
      r.rows.push_back({"Implied vol (from " + js_money(price) + ")", pct_plain(iv.sigma * 100)});
    } else {
      r.rows.push_back({"Implied vol", std::string("none: ") + ooa::pricing::to_string(iv.status)});
    }
  }
  auto g = ooa::pricing::bsm_greeks(in);
  ooa::pricing::TreeInputs ti;
  ti.spot = spot;
  ti.strike = strike;
  ti.t = in.t;
  ti.r = in.r;
  ti.q = in.q;
  ti.sigma = in.sigma;
  ti.right = in.right;
  ti.american = true;
  double am = ooa::pricing::binomial_price(ti);
  r.rows.push_back({"Black-Scholes (European)", fmt("%.4f", g.price)});
  r.rows.push_back({"Binomial (American, LR 201 steps)", fmt("%.4f", am)});
  r.rows.push_back({"Delta", fmt("%.4f", g.delta)});
  r.rows.push_back({"Gamma", fmt("%.4f", g.gamma)});
  r.rows.push_back({"Theta a day", fmt("%.4f", g.theta_per_day)});
  r.rows.push_back({"Vega a vol point", fmt("%.4f", g.vega_per_point)});
  r.rows.push_back({"Rho a rate point", fmt("%.4f", g.rho_per_point)});
  r.rows.push_back({"One contract (x100)", js_money(g.price * 100)});
  r.formula = {"Black-Scholes-Merton with a continuous yield; Leisen-Reimer binomial tree for early exercise",
               "t = days / 365; OOA's pricing code (cpp/ott_engine/bsm.h, binomial.h, iv.h)"};
  return r;
}

struct Leg {
  int sign = 1;          // buy +1, sell -1
  double qty = 1;
  char kind = 'C';       // C, P, S (stock)
  double strike = 0;     // or the stock price
  double premium = 0;
};

Result payoff(const Values &v) {
  std::string spec = get(v, "legs");
  std::vector<Leg> legs;
  std::string item;
  std::stringstream ss(spec);
  while(std::getline(ss, item, ',')) {
    std::stringstream is(item);
    std::vector<std::string> w;
    std::string x;
    while(is >> x) w.push_back(x);
    if(w.empty()) continue;
    Leg l;
    std::size_t i = 0;
    if(w[i] == "buy" || w[i] == "long") l.sign = 1;
    else if(w[i] == "sell" || w[i] == "short") l.sign = -1;
    else return none("leg \"" + item + "\": start with buy or sell");
    i++;
    bool counted = i < w.size() && !w[i].empty() && w[i].find_first_not_of("0123456789.") == std::string::npos;
    if(counted) l.qty = js_num(w[i++]);
    if(i >= w.size()) return none("leg \"" + item + "\": call, put or stock");
    if(w[i] == "call") l.kind = 'C';
    else if(w[i] == "put") l.kind = 'P';
    else if(w[i] == "stock") l.kind = 'S';
    else return none("leg \"" + item + "\": call, put or stock");
    i++;
    if(l.kind == 'S') {
      if(i + 1 != w.size() || !fin(l.strike = js_num(w[i])) || l.strike <= 0) return none("leg \"" + item + "\": buy|sell [shares] stock PRICE");
      if(!counted) l.qty = 100;   // no count: 100 shares
    } else {
      if(i + 2 != w.size()) return none("leg \"" + item + "\": buy|sell [contracts] call|put STRIKE PREMIUM");
      l.strike = js_num(w[i]);
      l.premium = js_num(w[i + 1]);
      if(!fin(l.strike) || l.strike <= 0 || !fin(l.premium) || l.premium < 0) return none("leg \"" + item + "\": bad strike or premium");
    }
    if(!(l.qty > 0)) return none("leg \"" + item + "\": the count must be above 0");
    legs.push_back(l);
  }
  if(legs.empty())
    return none("enter --legs, for example \"buy call 100 2.50, sell call 110 1.00\" or \"buy stock 95, sell call 100 1.20\"");
  auto pl = [&](double s) {
    double t = 0;
    for(const Leg &l : legs) {
      if(l.kind == 'S') t += l.sign * l.qty * (s - l.strike);
      else {
        double intrinsic = l.kind == 'C' ? std::max(0.0, s - l.strike) : std::max(0.0, l.strike - s);
        t += l.sign * l.qty * 100 * (intrinsic - l.premium);
      }
    }
    return t;
  };
  double slope_up = 0;   // dP/dS above every strike
  for(const Leg &l : legs) slope_up += l.sign * l.qty * (l.kind == 'S' ? 1 : l.kind == 'C' ? 100 : 0);
  std::set<double> pts = {0};
  for(const Leg &l : legs) pts.insert(l.strike);
  std::vector<double> xs(pts.begin(), pts.end());
  double hi = xs.back() * 1.5;
  xs.push_back(hi);
  Result r;
  r.ok = true;
  r.head = {"Price at expiry", "P/L"};
  double maxp = -1e300, minp = 1e300;
  std::vector<double> bes;
  for(std::size_t i = 0; i < xs.size(); i++) {
    double p = pl(xs[i]);
    r.table.push_back({js_money(xs[i]), js_money(p)});
    maxp = std::max(maxp, p);
    minp = std::min(minp, p);
    if(i > 0) {
      double p0 = pl(xs[i - 1]);
      if((p0 < 0 && p >= 0) || (p0 > 0 && p <= 0) || (p0 == 0 && i == 1)) {
        double be = p0 == p ? xs[i - 1] : xs[i - 1] + (0 - p0) * (xs[i] - xs[i - 1]) / (p - p0);
        if(bes.empty() || std::fabs(bes.back() - be) > 1e-9) bes.push_back(be);
      }
    }
  }
  if(slope_up > 0 && pl(hi) < 0) bes.push_back(hi - pl(hi) / slope_up);   // the break-even above the table
  std::string be_text;
  for(double b : bes) be_text += (be_text.empty() ? "" : ", ") + js_money(b);
  r.rows = {{"Max profit", slope_up > 0 ? "unlimited (above " + js_money(xs[xs.size() - 2]) + ")" : js_money(maxp)},
            {"Max loss", slope_up < 0 ? "unlimited (the price rising)" : js_money(minp)},
            {"Break-even", be_text.empty() ? "none" : be_text}};
  double net = 0;
  for(const Leg &l : legs)
    if(l.kind != 'S') net += -l.sign * l.qty * 100 * l.premium;
  r.rows.push_back({"Net premium", js_money(net) + (net < 0 ? " (debit)" : net > 0 ? " (credit)" : "")});
  r.formula = {"P/L at expiry = sum of legs: option (intrinsic - premium) x 100 x contracts, stock (price - entry) x shares",
               "the P/L is straight between strikes: break-evens are where it crosses 0"};
  return r;
}

Result expected_move(const Values &v) {
  double price = num(v, "price"), iv = num(v, "iv"), days = num(v, "days");
  if(!fin(price) || price <= 0 || !fin(iv) || iv <= 0 || !fin(days) || days <= 0) return none("enter --price, --iv (%) and --days");
  double m = price * iv / 100 * std::sqrt(days / 365.0);
  Result r;
  r.ok = true;
  r.rows = {{"One standard deviation move", js_money(m) + " (" + pct_plain(m / price * 100) + ")"},
            {"68% range", js_money(price - m) + " to " + js_money(price + m)},
            {"95% range (two)", js_money(price - 2 * m) + " to " + js_money(price + 2 * m)}};
  r.formula = {"move = price x IV x sqrt(days / 365)"};
  return r;
}

Result margin(const Values &v) {
  double price = num(v, "price"), shares = num(v, "shares"), init = num(v, "initial", "50");
  std::string side = get(v, "side", "long");
  double maint = num(v, "maintenance", side == "short" ? "30" : "25");
  if(!fin(price) || price <= 0 || !fin(shares) || shares <= 0 || !fin(init) || init <= 0 || init > 100 || !fin(maint) || maint <= 0 ||
     maint >= 100 || (side != "long" && side != "short"))
    return none("enter --price, --shares, [--side long|short] [--initial %] [--maintenance %]");
  double value = price * shares, m = maint / 100;
  Result r;
  r.ok = true;
  if(side == "long") {
    double own = value * init / 100, loan = value - own;
    double call = loan / (shares * (1 - m));
    r.rows = {{"Position value", js_money(value)},
              {"Initial margin (your cash)", js_money(own) + " (" + pct_plain(init) + ")"},
              {"Loan", js_money(loan)},
              {"Maintenance call price", js_money(call) + " (" + js_pct((call / price - 1) * 100) + ")"}};
    r.formula = {"call price = loan / (shares x (1 - maintenance))"};
  } else {
    double total = value * (1 + init / 100);
    double call = total / (shares * (1 + m));
    r.rows = {{"Short proceeds", js_money(value)},
              {"Initial requirement", js_money(total) + " (" + pct_plain(100 + init) + " of the proceeds)"},
              {"Your margin", js_money(total - value)},
              {"Maintenance call price", js_money(call) + " (" + js_pct((call / price - 1) * 100) + ")"}};
    r.formula = {"call price = proceeds x (1 + initial) / (shares x (1 + maintenance))"};
  }
  r.note = "Reg T: 50% initial; FINRA's minimum maintenance is 25% long, 30% short (brokers often ask more).";
  return r;
}

Result futures(const Values &v) {
  double entry = num(v, "entry"), lev = num(v, "leverage"), qty = num(v, "qty"), mf = num(v, "maint-fraction", "0.5"),
         funding = num(v, "funding", "0.01"), hours = num(v, "hours", "24"), fee = num(v, "fee-pct", "0.05");
  std::string side = get(v, "side", "long");
  if(!fin(entry) || entry <= 0 || !fin(lev) || lev < 1 || !fin(qty) || qty <= 0 || !fin(mf) || mf <= 0 || mf >= 1 || !fin(funding) ||
     !fin(hours) || hours < 0 || !fin(fee) || fee < 0 || (side != "long" && side != "short"))
    return none("enter --entry, --leverage, --qty, [--side long|short] [--maint-fraction 0.5] [--funding % per 8h] [--hours] [--fee-pct]");
  double notional = entry * qty, margin = notional / lev, m = mf / lev;
  // as the virtual crypto account (crypto_account.h)
  double liq = side == "long" ? (entry * qty - margin) / (qty * (1 - m)) : (entry * qty + margin) / (qty * (1 + m));
  double periods = std::floor(hours / 8);
  double fund = notional * funding / 100 * periods * (side == "long" ? 1 : -1);
  Result r;
  r.ok = true;
  r.rows = {{"Notional", js_money(notional)},
            {"Initial margin", js_money(margin) + " (" + js_number(lev) + "x)"},
            {"Maintenance rate", pct_plain(m * 100)},
            {"Liquidation price", js_money(std::max(liq, 0.0)) + " (" + js_pct((liq / entry - 1) * 100) + ")"},
            {"Funding over " + js_number(hours) + " hours", js_money(std::fabs(fund)) + (fund > 0 ? " paid" : fund < 0 ? " received" : "")},
            {"Round trip fees", js_money(2 * notional * fee / 100)}};
  r.note = "Funding: longs pay shorts when the rate is positive, every 8 hours. At the liquidation price the whole margin is lost.";
  r.formula = {"margin = entry x qty / leverage, maintenance rate m = maint-fraction / leverage",
               "liquidation (long) = (entry x qty - margin) / (qty x (1 - m)); (short) = (entry x qty + margin) / (qty x (1 + m))"};
  return r;
}

Result compound(const Values &v) {
  double start = num(v, "start"), rate = num(v, "rate"), periods = num(v, "periods"), add = num(v, "add", "0");
  if(!fin(start) || start < 0 || !fin(rate) || rate <= -100 || !fin(periods) || periods < 0 || periods > 10000 || !fin(add))
    return none("enter --start, --rate (% a period), --periods, [--add per period]");
  double g = 1 + rate / 100, n = std::floor(periods);
  double end = start * std::pow(g, n) + (rate == 0 ? add * n : add * (std::pow(g, n) - 1) / (rate / 100));
  double put_in = start + add * n;
  Result r;
  r.ok = true;
  r.rows = {{"Ending value", js_money(end)}, {"Put in", js_money(put_in)}, {"Growth", js_money(end - put_in)}};
  r.formula = {"end = start x (1 + r)^n + add x ((1 + r)^n - 1) / r (additions at each period's end)"};
  return r;
}

Result dca(const Values &v) {
  std::string spec = get(v, "buys");
  double current = num(v, "price");
  std::string item;
  std::stringstream ss(spec);
  double spent = 0, units = 0;
  int n = 0;
  while(ss >> item) {
    auto c = item.find(':');
    if(c == std::string::npos) return none("each buy is PRICE:AMOUNT (dollars), for example --buys \"50:1000 40:1000\"");
    double p = js_num(item.substr(0, c)), a = js_num(item.substr(c + 1));
    if(!fin(p) || p <= 0 || !fin(a) || a <= 0) return none("bad buy \"" + item + "\"");
    spent += a;
    units += a / p;
    n++;
  }
  if(n == 0) return none("enter --buys \"PRICE:AMOUNT ...\" [--price NOW]");
  Result r;
  r.ok = true;
  r.rows = {{"Buys", std::to_string(n)},
            {"Invested", js_money(spent)},
            {"Units", fmt("%.8g", units)},
            {"Average cost", js_money(spent / units)}};
  if(fin(current) && current > 0) {
    r.rows.push_back({"Value at " + js_money(current), js_money(units * current)});
    r.rows.push_back({"Return", js_money(units * current - spent) + " (" + js_pct((units * current / spent - 1) * 100) + ")"});
  }
  r.formula = {"units = sum of amount / price; average cost = invested / units"};
  return r;
}

Result wash_sale(const Values &v) {
  ooa::Date d;
  if(!ooa::parse_date(get(v, "date"), d)) return none("enter --date YYYY-MM-DD (the day of the sale at a loss)");
  Result r;
  r.ok = true;
  r.rows = {{"Sale at a loss", ooa::date_text(d)},
            {"Window starts", ooa::date_text(ooa::add_days(d, -30))},
            {"Window ends", ooa::date_text(ooa::add_days(d, 30))},
            {"First buy that keeps the loss", ooa::date_text(ooa::add_days(d, 31))}};
  r.note = "Buying the same or a substantially identical security (options on it included) 30 days before or after the "
           "sale defers the loss into the new shares' basis. Not tax advice.";
  r.formula = {"window = sale date - 30 days .. sale date + 30 days (61 days)"};
  return r;
}

std::vector<Utility> make_all() {
  return {
      {"average_down", "Average down", "OSA site average_down.php",
       {{"held", "shares you hold now", ""}, {"avg", "your average cost a share", ""}, {"add", "shares to add", ""},
        {"price", "price to add at", ""}, {"target", "target price (optional)", ""}},
       average_down},
      {"price_targets", "Take profit and stop loss", "OSA site price_targets.php",
       {{"price", "starting price a share", ""}, {"shares", "number of shares", ""}, {"tp", "take-profit percents", "3 5 7 10"},
        {"sl", "stop-loss percents", "3 5 7"}},
       price_targets},
      {"day_trade_targets", "Day trade targets (+10% / -7%)", "OSA site price_targets.php", {{"price", "current price a share", ""}},
       day_trade_targets},
      {"percent_change", "Percent change", "OSA site percent_change.php", {{"start", "starting value", ""}, {"end", "ending value", ""}},
       percent_change},
      {"pl_return", "Profit / loss return", "OSA site pl_return.php",
       {{"buy", "purchase price a share", ""}, {"shares", "number of shares", ""}, {"sell", "sale price a share", ""}},
       pl_return},
      {"position_size", "Position size", "new",
       {{"account", "account size", ""}, {"risk", "risk, % of the account", "1"}, {"entry", "entry price", ""}, {"stop", "stop price", ""},
        {"multiplier", "100 for option contracts", "1"}, {"decimals", "8 for crypto coins", "0"}},
       position_size},
      {"reward_risk", "Reward / risk", "new",
       {{"entry", "entry price", ""}, {"stop", "stop price", ""}, {"targets", "target prices", ""}}, reward_risk},
      {"short_pl", "Short sale P/L", "new",
       {{"short", "short sale price", ""}, {"cover", "cover price", ""}, {"shares", "shares", ""}, {"rate", "borrow rate, % a year", "3"},
        {"days", "days held", "1"}},
       short_pl},
      {"fees", "Fees and break-even", "new",
       {{"price", "buy price", ""}, {"shares", "shares (or coins)", ""}, {"commission", "commission an order", "0"},
        {"per-share", "commission a share", "0"}, {"sec-rate", "SEC fee, $ per million sold", "0"}, {"taf", "FINRA TAF, $ a share sold", "0"},
        {"taf-cap", "TAF cap an order", "0"}, {"fee-pct", "crypto maker / taker %, each side", "0"}},
       fees},
      {"option", "Option calculator", "OOA pricing",
       {{"spot", "underlying price", ""}, {"strike", "strike", ""}, {"days", "calendar days to expiry", ""}, {"vol", "volatility %", "30"},
        {"rate", "risk-free rate %", "4"}, {"yield", "dividend yield %", "0"}, {"right", "call or put", "call"},
        {"price", "option price (for the implied vol)", ""}},
       option_calc},
      {"payoff", "Option payoff at expiry", "OOA",
       {{"legs", "\"buy call 100 2.50, sell call 110 1.00\" (buy|sell [count] call|put STRIKE PREMIUM, buy|sell [shares] stock PRICE)", ""}},
       payoff},
      {"expected_move", "Expected move", "new", {{"price", "price", ""}, {"iv", "implied vol %", ""}, {"days", "calendar days", ""}},
       expected_move},
      {"margin", "Margin (Reg T)", "OOA margin",
       {{"price", "price", ""}, {"shares", "shares", ""}, {"side", "long or short", "long"}, {"initial", "initial margin %", "50"},
        {"maintenance", "maintenance % (25 long, 30 short)", ""}},
       margin},
      {"futures", "Futures liquidation and funding", "OCA",
       {{"entry", "entry price", ""}, {"leverage", "leverage", ""}, {"qty", "contracts or coins", ""}, {"side", "long or short", "long"},
        {"maint-fraction", "maintenance rate x leverage", "0.5"}, {"funding", "funding % per 8 hours", "0.01"},
        {"hours", "hours held", "24"}, {"fee-pct", "fee % each side", "0.05"}},
       futures},
      {"compound", "Compound growth", "new",
       {{"start", "starting value", ""}, {"rate", "% a period", ""}, {"periods", "periods", ""}, {"add", "added each period", "0"}},
       compound},
      {"dca", "Dollar cost average", "new", {{"buys", "\"PRICE:AMOUNT ...\"", ""}, {"price", "price now (optional)", ""}}, dca},
      {"wash_sale", "Wash sale dates", "section 7", {{"date", "the sale at a loss, YYYY-MM-DD", ""}}, wash_sale},
  };
}

void print_text(const Utility &u, const Values &v, const Result &r, std::ostream &out) {
  out << u.title << "  (" << u.from << ")\n";
  std::string in;
  for(const Input &i : u.inputs) {
    std::string x = get(v, i.name, i.def);
    if(!x.empty()) in += (in.empty() ? "" : ", ") + i.name + " " + x;
  }
  out << "  inputs: " << in << "\n";
  std::size_t w = 0;
  for(const auto &row : r.rows) w = std::max(w, row.first.size());
  for(const auto &row : r.extra) w = std::max(w, row.first.size());
  for(const auto &row : r.rows) out << "  " << row.first << std::string(w - row.first.size() + 2, ' ') << row.second << "\n";
  for(const auto &row : r.extra) out << "  " << row.first << std::string(w - row.first.size() + 2, ' ') << row.second << "\n";
  if(!r.head.empty()) {
    std::vector<std::size_t> cw(r.head.size(), 0);
    for(std::size_t c = 0; c < r.head.size(); c++) cw[c] = r.head[c].size();
    for(const auto &row : r.table)
      for(std::size_t c = 0; c < row.size() && c < cw.size(); c++) cw[c] = std::max(cw[c], row[c].size());
    auto line = [&](const std::vector<std::string> &cells) {
      out << " ";
      for(std::size_t c = 0; c < cells.size(); c++) {
        bool left = c == 0;
        std::string pad(cw[c] - cells[c].size(), ' ');
        out << " " << (left ? cells[c] + pad : pad + cells[c]);
      }
      out << "\n";
    };
    line(r.head);
    for(const auto &row : r.table) line(row);
  }
  if(!r.note.empty()) out << "  " << r.note << "\n";
  for(const auto &f : r.formula) out << "  formula: " << f << "\n";
}

void print_tsv(const Result &r, std::ostream &out) {
  for(const auto &row : r.rows) out << row.first << "\t" << row.second << "\n";
  if(!r.head.empty()) {
    for(std::size_t c = 0; c < r.head.size(); c++) out << (c ? "\t" : "") << r.head[c];
    out << "\n";
  }
  for(const auto &row : r.table) {
    for(std::size_t c = 0; c < row.size(); c++) out << (c ? "\t" : "") << row[c];
    out << "\n";
  }
  if(!r.note.empty()) out << "note\t" << r.note << "\n";
  for(const auto &row : r.extra) out << "extra\t" << row.first << "\t" << row.second << "\n";
}

}  // namespace

const std::vector<Utility> &all() {
  static const std::vector<Utility> u = make_all();
  return u;
}

const Utility *find(const std::string &name) {
  std::string n = name;
  std::replace(n.begin(), n.end(), '-', '_');
  for(const Utility &u : all())
    if(u.name == n) return &u;
  return nullptr;
}

namespace {

bool read_line(std::istream &in, std::string &line) {
  if(!std::getline(in, line)) return false;
  while(!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
  std::size_t a = line.find_first_not_of(" \t");
  line = a == std::string::npos ? "" : line.substr(a);
  return true;
}

// One utility, its inputs asked one by one (Enter takes the default, or leaves an optional input out)
bool ask_and_run(const Utility &u, std::istream &in, std::ostream &out) {
  out << "\n" << u.title << "  (" << u.from << ")\n";
  Values v;
  for(const Input &x : u.inputs) {
    out << "  " << x.help << (x.def.empty() ? "" : " [" + x.def + "]") << ": " << std::flush;
    std::string line;
    if(!read_line(in, line)) return false;
    if(line == "q" || line == "quit") return false;
    if(!line.empty()) v[x.name] = line;
  }
  out << "\n";
  Result r = u.run(v);
  if(!r.ok) out << "  no result: " << r.error << "\n";
  else print_text(u, v, r, out);
  return true;
}

}  // namespace

int run_interactive(const std::string &name, std::istream &in, std::ostream &out, std::ostream &err, const std::string &prog) {
  const auto &list = all();
  if(!name.empty()) {
    const Utility *u = find(name);
    if(!u) {
      err << prog << ": no utility " << name << " (" << prog << " --list)\n";
      return 2;
    }
    while(ask_and_run(*u, in, out)) {
      out << "\nagain? (Enter = yes, m = menu, q = quit): " << std::flush;
      std::string line;
      if(!read_line(in, line) || line == "q" || line == "quit") return 0;
      if(line == "m" || line == "menu") return run_interactive("", in, out, err, prog);
    }
    return 0;
  }
  for(;;) {
    out << "\n" << prog << ": the standalone utilities (no account, no data feed, no network)\n";
    for(std::size_t i = 0; i < list.size(); i++) {
      char num[8];
      std::snprintf(num, sizeof num, "%2d", static_cast<int>(i + 1));
      out << "  " << num << "  " << list[i].title << "  (" << list[i].from << ")\n";
    }
    out << "pick a number or a name (q = quit): " << std::flush;
    std::string line;
    if(!read_line(in, line) || line == "q" || line == "quit") return 0;
    const Utility *u = nullptr;
    int n = std::atoi(line.c_str());
    if(n >= 1 && n <= static_cast<int>(list.size())) u = &list[n - 1];
    else u = find(line);
    if(!u) {
      out << "  no utility " << line << "\n";
      continue;
    }
    if(!ask_and_run(*u, in, out)) return 0;
    out << "\nEnter for the menu (q = quit): " << std::flush;
    if(!read_line(in, line) || line == "q" || line == "quit") return 0;
  }
}

int run_command(const std::vector<std::string> &args, std::ostream &out, std::ostream &err, const std::string &prog) {
  // -i / --interactive: the website's way: pick a calculator, fill in its boxes, see the answer, again
  for(std::size_t i = 0; i < args.size(); i++)
    if(args[i] == "-i" || args[i] == "--interactive")
      return run_interactive(i == 0 ? (args.size() > 1 ? args[1] : "") : args[0], std::cin, out, err, prog);
  const bool json = std::find(args.begin(), args.end(), "--json") != args.end();   // the utilities window
  if(json && (args.empty() || args[0] == "--list" || args[0] == "list" || args[0] == "--json")) {
    nlohmann::ordered_json j = {{"schema", "ott_utils/1"}, {"utilities", nlohmann::ordered_json::array()}};
    for(const Utility &u : all()) {
      nlohmann::ordered_json in = nlohmann::ordered_json::array();
      for(const Input &x : u.inputs) in.push_back({{"name", x.name}, {"help", x.help}, {"default", x.def}});
      j["utilities"].push_back({{"name", u.name}, {"title", u.title}, {"from", u.from}, {"inputs", in}});
    }
    out << j.dump(1) << "\n";
    return 0;
  }
  if(args.empty() || args[0] == "--list" || args[0] == "list" || args[0] == "--help" || args[0] == "help") {
    out << "usage: " << prog << " NAME [--input VALUE ...] [--tsv|--json]   (" << prog << " NAME --help: its inputs)\n"
        << "       " << prog << " -i [NAME]   (interactive: pick a calculator and fill in its inputs, as on the OSA site)\n";
    for(const Utility &u : all()) out << "  " << u.name << std::string(20 - std::min<std::size_t>(19, u.name.size()), ' ') << u.title << "  (" << u.from << ")\n";
    return args.empty() ? 2 : 0;
  }
  const Utility *u = find(args[0]);
  if(!u) {
    err << prog << ": no utility " << args[0] << " (" << prog << " --list)\n";
    return 2;
  }
  Values v;
  bool tsv = false;
  for(std::size_t i = 1; i < args.size(); i++) {
    std::string a = args[i];
    if(a == "--tsv") {
      tsv = true;
      continue;
    }
    if(a == "--json") continue;
    if(a == "--help" || a == "-h") {
      out << u->title << "  (" << u->from << ")\n";
      for(const Input &in : u->inputs)
        out << "  --" << in.name << std::string(16 - std::min<std::size_t>(15, in.name.size()), ' ') << in.help
            << (in.def.empty() ? "" : " (default " + in.def + ")") << "\n";
      return 0;
    }
    if(a.rfind("--", 0) != 0) {
      err << prog << ": " << a << ": expected --input VALUE\n";
      return 2;
    }
    std::string k = a.substr(2), val;
    auto eq = k.find('=');
    if(eq != std::string::npos) {
      val = k.substr(eq + 1);
      k = k.substr(0, eq);
    } else if(i + 1 < args.size()) {
      val = args[++i];
    } else {
      err << prog << ": --" << k << " needs a value\n";
      return 2;
    }
    bool known = false;
    for(const Input &in : u->inputs) known = known || in.name == k;
    if(!known) {
      err << prog << ": " << u->name << " has no input --" << k << " (" << prog << " " << u->name << " --help)\n";
      return 2;
    }
    v[k] = val;
  }
  Result r = u->run(v);
  if(json) {
    nlohmann::ordered_json j = {{"schema", "ott_util/1"}, {"name", u->name}, {"title", u->title}, {"ok", r.ok}, {"error", r.error},
                                {"rows", nlohmann::ordered_json::array()}, {"head", r.head}, {"table", r.table}, {"note", r.note},
                                {"extra", nlohmann::ordered_json::array()}, {"formula", r.formula}};
    for(const auto &kv : r.rows) j["rows"].push_back({kv.first, kv.second});
    for(const auto &kv : r.extra) j["extra"].push_back({kv.first, kv.second});
    out << j.dump(1) << "\n";
    return r.ok ? 0 : 1;
  }
  if(!r.ok) {
    if(tsv) out << "none\n";
    err << prog << ": " << u->name << ": " << r.error << "\n";
    return 1;
  }
  if(tsv) print_tsv(r, out);
  else print_text(*u, v, r, out);
  return 0;
}

}  // namespace utils
}  // namespace ott
