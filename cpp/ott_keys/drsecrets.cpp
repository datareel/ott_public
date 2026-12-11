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
// OTT's keys from a copy of the drsecrets database (drsecrets.h).
// ----------------------------------------------------------- //
#include "drsecrets.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "keystore.h"
#include "nlohmann/json.hpp"
#include "platform.h"

namespace ott {
namespace keys {

const std::vector<DrsEntry> &drsecrets_map() {
  static const std::vector<DrsEntry> m = {
      {"alpaca_paper", "username", "alpaca/paper/*", "username", "Alpaca market data (IEX): the paper account's key id"},
      {"alpaca_paper", "password", "alpaca/paper/*", "password", "Alpaca market data (IEX): the paper account's secret"},
      {"coinbase", "username", "coinbase/view", "username", "Coinbase, the view-only key's name"},
      {"coinbase", "notes", "coinbase/view", "notes", "Coinbase, the view-only key's private key"},
      {"finviz", "password", "finviz", "password", "Finviz Elite's export token"},
      {"sec_edgar", "password", "news/sec", "password", "the SEC User-Agent (name and e-mail)"},
      {"news_alpaca", "username", "news/alpaca", "username", "Alpaca news: the key id"},
      {"news_alpaca", "password", "news/alpaca", "password", "Alpaca news: the secret"},
      {"massive", "password", "news/massive", "password", "Massive news"},
      {"finnhub", "password", "news/finnhub", "password", "Finnhub (earnings, news)"},
      {"alphavantage", "password", "news/alphavantage", "password", "Alpha Vantage"},
      {"marketaux", "password", "news/marketaux", "password", "Marketaux news"},
      {"benzinga", "password", "news/benzinga", "password", "Benzinga news"},
      {"polygon", "password", "news/polygon", "password", "Polygon"},
      {"tiingo", "password", "news/tiingo", "password", "Tiingo"},
      {"fred", "password", "news/fred", "password", "FRED economic series"},
      {"twelvedata", "password", "news/twelvedata", "password", "Twelve Data bars"},
      {"fmp", "password", "news/fmp", "password", "Financial Modeling Prep"},
      {"coingecko", "password", "news/coingecko", "password", "CoinGecko (an optional demo key)"},
      {"bls", "password", "news/bls", "password", "BLS (an optional v2 key)"},
      {"bea", "password", "news/bea", "password", "BEA (the UserID)"},
      {"census", "password", "news/census", "password", "Census Bureau API"},
      {"databento", "password", "databento", "password", "Databento market data (level 2)"},
      {"pushover", "username", "alerts/pushover", "username", "Pushover alerts: the user key"},
      {"pushover", "password", "alerts/pushover", "password", "Pushover alerts: the app token"}};
  return m;
}

const std::vector<std::string> &drsecrets_blocked() {
  static const std::vector<std::string> b = {"coinbase/trade", "alpaca/live", "webull/paper", "webull/live",
                                             "schwab/live", "alerts/gmail"};
  return b;
}

bool drsecrets_is_blocked(const std::string &record) {
  const auto &b = drsecrets_blocked();
  return std::find(b.begin(), b.end(), record) != b.end();
}

bool drsecrets_settings(const std::string &keys_dir, DrsSettings &s, std::string &error) {
  s = DrsSettings();
  error.clear();
  std::string path = platform::env("OTT_DRSECRETS");
  if(path.empty()) path = platform::path_join(keys_dir, "drsecrets.json");
  std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
  if(!f) {
    if(!platform::env("OTT_DRSECRETS").empty()) error = "cannot read " + path + " ($OTT_DRSECRETS)";
    return false;
  }
  std::stringstream ss;
  ss << f.rdbuf();
  nlohmann::json j = nlohmann::json::parse(ss.str(), nullptr, false, true);
  if(j.is_discarded() || !j.is_object()) {
    error = path + ": not a JSON object";
    return false;
  }
  for(auto it = j.begin(); it != j.end(); ++it) {
    if(!it.key().empty() && it.key()[0] == '_') continue;
    if(!it.value().is_string()) {
      error = path + ": " + it.key() + " is text";
      return false;
    }
    const std::string v = it.value().get<std::string>();
    if(it.key() == "database") s.database = v;
    else if(it.key() == "master_key") s.master_key = v;
    else if(it.key() == "alpaca_paper") s.alpaca_paper = v;
    else {
      error = path + ": unknown setting " + it.key() + " (database, master_key, alpaca_paper)";
      return false;
    }
  }
  if(s.database.empty()) s.database = platform::path_join(keys_dir, "drtrade_secrets.ehd");
  if(!s.alpaca_paper.empty() && (!valid_name("alpaca/paper/" + s.alpaca_paper) || s.alpaca_paper.find('/') != std::string::npos)) {
    error = path + ": alpaca_paper is one record name (letters, digits, _ - .)";
    return false;
  }
  s.file = path;
  return true;
}

bool drsecrets_lookup(const DrsSettings &s, const std::string &ott, const std::string &field, std::string &record,
                      std::string &drs_field, std::string &why) {
  record.clear();
  drs_field.clear();
  why.clear();
  if(drsecrets_is_blocked(ott)) {
    why = ott + " is a trade, live or mail record: OTT does not read it";
    return false;
  }
  for(const auto &e : drsecrets_map()) {
    if(e.ott != ott || e.field != field) continue;
    record = e.record;
    if(record == "alpaca/paper/*") {
      if(s.alpaca_paper.empty()) {
        why = "set \"alpaca_paper\" (the alpaca/paper/<name> record) in " + (s.file.empty() ? std::string("drsecrets.json") : s.file);
        record.clear();
        return false;
      }
      record = "alpaca/paper/" + s.alpaca_paper;
    }
    drs_field = e.drs_field;
    if(drsecrets_is_blocked(record)) {   // never: the map has no trade or live record (checked again)
      why = record + " is a trade or live record";
      record.clear();
      return false;
    }
    return true;
  }
  why = "no drsecrets record for " + ott + " " + field + " (OTT reads only the view and data keys)";
  return false;
}

}  // namespace keys
}  // namespace ott
