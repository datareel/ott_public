// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// The real time feeds' messages (feeds.h).
// ----------------------------------------------------------- //
#include "feeds.h"

#include <cctype>
#include <cstdlib>

#include <nlohmann/json.hpp>

#include "provider_util.h"

namespace ott {
namespace data {

using json = nlohmann::json;

namespace {

// 2026-12-09T14:30:00.123456789Z -> UTC ns (0: not a time)
std::int64_t iso_ns(const std::string &s) {
  std::int64_t sec = 0;
  if(!detail::parse_iso(s, sec)) return 0;
  std::int64_t ns = 0;
  if(s.size() > 19 && s[19] == '.') {
    std::int64_t scale = 100000000;
    for(std::size_t i = 20; i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])) && scale > 0; i++, scale /= 10)
      ns += (s[i] - '0') * scale;
  }
  return sec * 1000000000LL + ns;
}

// A number that may come as text ("97123.45") or as a number; d when neither
double num(const json &j, const char *k, double d = 0) {
  if(!j.contains(k)) return d;
  const json &v = j[k];
  if(v.is_number()) return v.get<double>();
  if(v.is_string()) {
    const std::string s = v.get<std::string>();
    char *end = nullptr;
    double x = std::strtod(s.c_str(), &end);
    if(end && end != s.c_str()) return x;
  }
  return d;
}

std::string str(const json &j, const char *k) {
  return j.contains(k) && j[k].is_string() ? j[k].get<std::string>() : std::string();
}

}  // namespace

std::string coinbase_subscribe(const std::vector<std::string> &pairs) {
  return json{{"type", "subscribe"}, {"product_ids", pairs}, {"channels", json::array({"ticker"})}}.dump();
}

bool parse_coinbase_message(const std::string &msg, std::vector<FeedQuote> &out, std::string &status) {
  status.clear();
  json j = json::parse(msg, nullptr, false);
  if(j.is_discarded() || !j.is_object()) return false;
  const std::string type = str(j, "type");
  if(type == "subscriptions") {
    status = "subscribed";
    return true;
  }
  if(type == "error") {
    status = "error: " + str(j, "message") + (str(j, "reason").empty() ? "" : " (" + str(j, "reason") + ")");
    return true;
  }
  if(type != "ticker") return true;
  FeedQuote q;
  q.symbol = str(j, "product_id");
  if(q.symbol.empty()) return false;
  q.t_ns = iso_ns(str(j, "time"));
  q.bid = num(j, "best_bid");
  q.ask = num(j, "best_ask");
  q.last = num(j, "price");
  q.bid_size = num(j, "best_bid_size", -1);
  q.ask_size = num(j, "best_ask_size", -1);
  q.last_size = num(j, "last_size", -1);
  q.volume = num(j, "volume_24h", -1);
  const std::string side = str(j, "side");   // the taker's side
  q.aggressor = side == "buy" ? 'B' : (side == "sell" ? 'S' : 0);
  out.push_back(q);
  return true;
}

std::string alpaca_auth(const std::string &key_id, const std::string &secret) {
  return json{{"action", "auth"}, {"key", key_id}, {"secret", secret}}.dump();
}

std::string alpaca_subscribe(const std::vector<std::string> &symbols) {
  return json{{"action", "subscribe"}, {"quotes", symbols}, {"trades", symbols}}.dump();
}

bool parse_alpaca_message(const std::string &msg, std::vector<FeedQuote> &out, std::string &status) {
  status.clear();
  json j = json::parse(msg, nullptr, false);
  if(j.is_discarded()) return false;
  if(j.is_object()) j = json::array({j});
  if(!j.is_array()) return false;
  for(const auto &m : j) {
    if(!m.is_object()) continue;
    const std::string t = str(m, "T");
    if(t == "success") {
      status = str(m, "msg");   // connected, authenticated
    } else if(t == "subscription") {
      status = "subscribed";
    } else if(t == "error") {
      status = "error: " + std::to_string(static_cast<int>(num(m, "code"))) + " " + str(m, "msg");
    } else if(t == "q" || t == "t") {
      FeedQuote q;
      q.symbol = str(m, "S");
      if(q.symbol.empty()) continue;
      q.t_ns = iso_ns(str(m, "t"));
      if(t == "q") {
        q.bid = num(m, "bp");
        q.ask = num(m, "ap");
        q.bid_size = num(m, "bs", -1);
        q.ask_size = num(m, "as", -1);
      } else {
        q.last = num(m, "p");
        q.last_size = num(m, "s", -1);
      }
      out.push_back(q);
    }
  }
  return true;
}

std::vector<FeedQuote> chain_quotes(const Table &chain, std::int64_t t_ns) {
  std::vector<FeedQuote> out;
  auto col = [&](const char *name) {
    for(std::size_t i = 0; i < chain.columns.size(); i++)
      if(chain.columns[i] == name) return static_cast<int>(i);
    return -1;
  };
  const int c_opt = col("option"), c_bid = col("bid"), c_ask = col("ask"), c_last = col("last"), c_vol = col("volume"),
            c_oi = col("open_interest");
  if(c_opt < 0) return out;
  auto val = [](const std::vector<std::string> &r, int c, double d) {
    if(c < 0 || static_cast<std::size_t>(c) >= r.size() || r[c].empty()) return d;
    char *end = nullptr;
    double x = std::strtod(r[c].c_str(), &end);
    return end && end != r[c].c_str() ? x : d;
  };
  for(const auto &r : chain.rows) {
    if(static_cast<std::size_t>(c_opt) >= r.size() || r[c_opt].empty()) continue;
    FeedQuote q;
    q.symbol = r[c_opt];
    q.option = true;
    q.t_ns = t_ns;
    q.bid = val(r, c_bid, 0);
    q.ask = val(r, c_ask, 0);
    q.last = val(r, c_last, 0);
    q.volume = val(r, c_vol, -1);
    q.open_interest = val(r, c_oi, -1);
    out.push_back(q);
  }
  return out;
}

void merge_quote(FeedQuote &into, const FeedQuote &q) {
  if(into.symbol.empty()) {
    into = q;
    return;
  }
  if(q.t_ns > into.t_ns) into.t_ns = q.t_ns;
  if(q.bid > 0 || q.ask > 0) {
    into.bid = q.bid;
    into.ask = q.ask;
    into.bid_size = q.bid_size;
    into.ask_size = q.ask_size;
  }
  if(q.last > 0) {
    into.last = q.last;
    into.last_size = q.last_size;
    into.aggressor = q.aggressor;
    if(!q.aggressor && into.bid > 0 && into.ask > 0)   // a trade without a side: against the quote it met
      into.aggressor = q.last >= into.ask ? 'B' : (q.last <= into.bid ? 'S' : 'M');
  }
  if(q.volume >= 0) into.volume = q.volume;
  if(q.open_interest >= 0) into.open_interest = q.open_interest;
}

}  // namespace data
}  // namespace ott
