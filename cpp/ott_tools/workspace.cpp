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
// The OTT data folder (workspace.h).
// ----------------------------------------------------------- //
#include "workspace.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "json_writer.h"
#include "nlohmann/json.hpp"
#include "platform.h"

namespace fs = std::filesystem;

namespace ott {

std::string resolve_data_dir(const std::string &option) {
  if(!option.empty()) return option;
  std::string e = platform::env("OTT_DATA");
  return e.empty() ? platform::default_data_dir() : e;
}

std::string write_guard(const std::string &dir) {
  if(dir.empty()) return "no data folder";
  std::error_code ec;
  fs::path p = fs::weakly_canonical(fs::absolute(dir, ec), ec);
  if(ec) p = fs::path(dir);
  for(const fs::path &part : p) {
    const std::string s = part.string();
    if(s == "osa_data" || s == "oca_data" || s == "ooa_data")
      return dir + " is inside " + s + ": OTT keeps its own data folder (--data-dir, $OTT_DATA or ~/ott_data)";
  }
  return "";
}

bool ensure_dirs(const Workspace &ws, std::string *error) {
  std::string why = write_guard(ws.root);
  if(!why.empty()) {
    if(error) *error = why;
    return false;
  }
  // The data folder is the owner's only (mode 700 on Linux, docs/PLAN.md section 12)
  if(!std::filesystem::exists(ws.root) && !platform::make_private_dir(ws.root, error)) return false;
  std::error_code ec;
  fs::create_directories(ws.virtual_dir(), ec);
  if(ec) {
    if(error) *error = "cannot create " + ws.virtual_dir() + ": " + ec.message();
    return false;
  }
  return true;
}

bool write_file_atomic(const std::string &path, const std::string &text, std::string *error) {
  std::string tmp = path + ".tmp." + std::to_string(platform::process_id());
  {
    std::ofstream out(tmp, std::ios::trunc);
    if(!(out << text) || !out.flush()) {
      if(error) *error = "cannot write " + tmp;
      return false;
    }
  }
  if(!platform::replace_file(tmp, path, error)) {
    std::error_code ec;
    fs::remove(tmp, ec);
    return false;
  }
  return true;
}

bool load_settings(const Workspace &ws, AccountSettings &out, std::string *error) {
  out = AccountSettings();
  std::ifstream in(ws.account_json());
  if(!in) return true;
  std::stringstream ss;
  ss << in.rdbuf();
  auto j = nlohmann::json::parse(ss.str(), nullptr, false);
  auto bad = [&](const std::string &why) {
    if(error) *error = ws.account_json() + ": " + why;
    return false;
  };
  if(j.is_discarded() || !j.is_object()) return bad("not a JSON object");
  auto money = [&](const char *k, Price &v) {
    if(!j.contains(k)) return true;
    if(!j[k].is_string() || !ooa::parse_money(j[k].get<std::string>(), v)) return false;
    return true;
  };
  if(!money("starting_cash", out.starting_cash) || out.starting_cash <= 0) return bad("bad starting_cash");
  if(!money("crypto_cash", out.crypto_cash) || out.crypto_cash <= 0) return bad("bad crypto_cash");
  if(!money("per_contract", out.per_contract) || !money("per_share", out.per_share)) return bad("bad fee");
  if(j.contains("borrow_rate")) {
    if(!j["borrow_rate"].is_number() || j["borrow_rate"].get<double>() < 0 || j["borrow_rate"].get<double>() > 5)
      return bad("borrow_rate must be an annual rate from 0 to 5 (0.03 = 3%)");
    out.borrow_rate = j["borrow_rate"].get<double>();
  }
  if(j.contains("type")) {
    if(!j["type"].is_string()) return bad("bad type");
    out.type = j["type"].get<std::string>();
  }
  if(out.type != "cash" && out.type != "margin" && out.type != "portfolio") return bad("type must be cash, margin or portfolio");
  return true;
}

bool save_settings(const Workspace &ws, const AccountSettings &s, std::string *error) {
  // Money as decimal strings, so it reads back exactly
  nlohmann::ordered_json j;
  j["mode"] = "virtual";
  j["starting_cash"] = ooa::money_text(s.starting_cash);
  j["type"] = s.type;
  j["per_contract"] = ooa::money_text(s.per_contract);
  j["per_share"] = ooa::money_text(s.per_share);
  j["borrow_rate"] = s.borrow_rate;
  j["crypto_cash"] = ooa::money_text(s.crypto_cash);
  return write_file_atomic(ws.account_json(), j.dump(2) + "\n", error);
}

}  // namespace ott
