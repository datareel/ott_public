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
// The CIP run parity fixture, made by oca_prod's own run() (cip_run.h) and Coinbase client (providers.h) on the
// made-up market of cip_run_case.h. The run writes its files into a scratch folder (argv[1], made empty first);
// this reads its report files back and prints them with the failures and the log. The public copies are off.
//
//   O=~/git/oca_prod/cpp; g++ -std=c++17 -O2 -ffp-contract=off -I $O/oca_cip -I $O/oca_common -I $O/oca_apis \
//       -I $O/oca_pages -I $O/oca_trader -I $O/3plibs/third_party -I $O/3plibs/datareel/include \
//       -I automate/tests/parity automate/tests/parity/cip_run_gen.cpp -lcurl -lcrypto -o SCRATCH/cip_run_gen && \
//     SCRATCH/cip_run_gen SCRATCH/cip_run_out > automate/tests/fixtures/cip_run.tsv
// ----------------------------------------------------------- //
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

#include "cip_run.h"
#include "cip_run_case.h"

namespace {

struct CaseSource : oca::cip::MarketSource {
  oca::providers::Coinbase cb{parity::cip_run_get()};
  CaseSource() { cb.now = []() { return parity::kCipRunNow; }; }
  std::vector<oca::py::Row> products() override { return cb.products("USD"); }
  std::vector<oca::py::Row> candles(const std::string &product, int) override {
    auto rows = parity::cip_run_candles(product);
    if(rows.empty()) throw std::runtime_error(product + " candles: no data");
    return rows;
  }
  bool book(const std::string &product, oca::py::Row &out, std::string &err) override {
    try { out = cb.book(product, 250); return true; }
    catch(const std::exception &e) { err = e.what(); return false; }
  }
  bool fear_greed(oca::py::Row &out) override { out = parity::cip_run_fear_greed(); return true; }
};

std::string slurp(const std::filesystem::path &p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

}  // namespace

int main(int argc, char **argv) {
  if(argc != 2) { std::cerr << "usage: cip_run_gen SCRATCH_DIR\n"; return 2; }
  namespace fs = std::filesystem;
  setenv("OCA_PUBLIC_FRAGMENTS", "off", 1);
  fs::path out = argv[1];
  fs::remove_all(out);
  oca::cip::Settings st;
  parity::cip_run_settings(st.candidates);
  CaseSource src;
  std::vector<std::string> log;
  auto r = oca::cip::run(parity::cip_run_products_asked(), st, out, src, parity::kCipRunNow,
                         [&](const std::string &m) { log.push_back(m); });
  std::map<std::string, std::string> files;
  for(auto &e : fs::directory_iterator(out / "reports"))
    if(e.is_regular_file() && e.path().extension() != ".html") files[e.path().filename().string()] = slurp(e.path());
  std::string u = (out / "reports" / "archive" / ("cip_universe_" + r.stamp + ".csv")).string();
  if(fs::exists(u)) files["cip_universe.csv"] = slurp(u);
  std::printf("# oca_prod cpp/oca_cip/cip_run.h run() and cpp/oca_apis/providers.h Coinbase on cip_run_case.h\n");
  std::fputs(parity::cip_run_report(files, r.failed, log, r.universe, r.analyzed).c_str(), stdout);
  return 0;
}
