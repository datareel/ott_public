// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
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
// Price alerts (alerts.h).
// ----------------------------------------------------------- //
#include "alerts.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "calendar.h"
#include "json_writer.h"
#include "workspace.h"

namespace ott {

namespace {
const char *kHeader = "id,symbol,op,level,state,created,fired_time,fired_price";

std::vector<std::string> split_csv(const std::string &line) {
  std::vector<std::string> f;
  std::string cur;
  std::istringstream is(line);
  while(std::getline(is, cur, ',')) f.push_back(cur);
  if(!line.empty() && line.back() == ',') f.push_back("");
  return f;
}
}  // namespace

bool load_alerts(const std::string &path, std::vector<Alert> &out, std::string *error) {
  out.clear();
  std::ifstream in(path);
  if(!in) return true;
  std::string line;
  long n = 0;
  while(std::getline(in, line)) {
    n++;
    if(!line.empty() && line.back() == '\r') line.pop_back();
    if(line.empty() || line == kHeader) continue;
    auto f = split_csv(line);
    Alert a;
    bool ok = f.size() == 8;
    if(ok) {
      a.id = std::atoi(f[0].c_str());
      a.symbol = f[1];
      a.op = f[2];
      a.state = f[4];
      a.created = f[5];
      a.fired_time = f[6];
      ok = a.id > 0 && !a.symbol.empty() && (a.op == "above" || a.op == "below") && ooa::parse_money(f[3], a.level) &&
           (a.state == "active" || a.state == "fired") && (f[7].empty() || ooa::parse_money(f[7], a.fired_price));
    }
    if(!ok) {
      if(error) *error = path + ":" + std::to_string(n) + ": malformed alert";
      return false;
    }
    out.push_back(a);
  }
  return true;
}

bool save_alerts(const std::string &path, const std::vector<Alert> &alerts, std::string *error) {
  std::string text = std::string(kHeader) + "\n";
  for(const Alert &a : alerts)
    text += std::to_string(a.id) + "," + a.symbol + "," + a.op + "," + ooa::money_text(a.level) + "," + a.state + "," +
            a.created + "," + a.fired_time + "," + (a.state == "fired" ? ooa::money_text(a.fired_price) : "") + "\n";
  return write_file_atomic(path, text, error);
}

int next_alert_id(const std::vector<Alert> &alerts) {
  int m = 0;
  for(const Alert &a : alerts) m = std::max(m, a.id);
  return m + 1;
}

std::vector<std::size_t> check_alerts(std::vector<Alert> &alerts, const std::function<bool(const std::string &, Price &)> &price_of,
                                      Timestamp now) {
  std::vector<std::size_t> fired;
  for(std::size_t i = 0; i < alerts.size(); i++) {
    Alert &a = alerts[i];
    if(a.state != "active") continue;
    Price p = 0;
    if(!price_of(a.symbol, p) || p <= 0) continue;
    if(a.op == "above" ? p >= a.level : p <= a.level) {
      a.state = "fired";
      a.fired_time = ooa::eastern_iso(now);
      a.fired_price = p;
      fired.push_back(i);
    }
  }
  return fired;
}

}  // namespace ott
