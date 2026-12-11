// ----------------------------------------------------------- //
// C++ Header File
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
// FAM company fundamentals parity case: made-up Yahoo company profiles (a quality compounder, a cheap value name, a
// distressed small cap with reverse splits and cash burn, a thin profile, an ETF), with made-up split histories and
// balance / income statements, run through fam_fund.h the way Reader::company does: extract, merge (no Finviz Elite
// row), is_fund, fam_score, the toxic assessment (with a Nasdaq split calendar entry for one), the row. One line a
// company in hold's Python JSON. Compiled twice: against osa_prod cpp/osa_hold (fam_fund_gen.cpp ->
// fixtures/fam_fund.tsv) and against OTT's stand-in copy (test_scans).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_FAM_FUND_CASE_H
#define OTT_PARITY_FAM_FUND_CASE_H

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "fam_fund.h"

namespace parity {

inline hold::J fam_profile(const std::string &which) {
  using hold::J;
  if(which == "QLTY")
    return J::parse(R"({"longName": "Quality Compounders Inc.", "exchange": "NMS", "sector": "Technology", "industry": "Software",
      "country": "United States", "quoteType": "EQUITY", "currentPrice": 412.5, "trailingEps": 11.2, "forwardEps": 13.1,
      "trailingPE": 36.8, "forwardPE": 31.5, "trailingPegRatio": 2.1, "priceToBook": 12.4, "bookValue": 33.2,
      "priceToSalesTrailing12Months": 12.9, "enterpriseToEbitda": 25.1, "returnOnEquity": 0.38, "returnOnAssets": 0.17,
      "profitMargins": 0.35, "operatingMargins": 0.44, "grossMargins": 0.69, "revenueGrowth": 0.15, "earningsGrowth": 0.19,
      "freeCashflow": 7.1e10, "operatingCashflow": 1.2e11, "currentRatio": 1.3, "quickRatio": 1.1, "totalCash": 7.5e10,
      "totalDebt": 9.7e10, "totalRevenue": 2.6e11, "ebitda": 1.3e11, "enterpriseValue": 3.1e12, "marketCap": 3.07e12,
      "trailingAnnualDividendYield": 0.008, "payoutRatio": 0.25, "targetMeanPrice": 470.0, "targetHighPrice": 550.0,
      "targetLowPrice": 380.0, "recommendationMean": 1.7, "recommendationKey": "buy", "numberOfAnalystOpinions": 48,
      "fiftyTwoWeekHigh": 440.0, "fiftyTwoWeekLow": 330.0, "beta": 0.9, "fullTimeEmployees": 220000, "debtToEquity": 41.0,
      "financialCurrency": "USD", "heldPercentInsiders": 0.01, "heldPercentInstitutions": 0.74})");
  if(which == "VALU")
    return J::parse(R"({"longName": "Value Industrials Corp", "exchange": "NYQ", "sector": "Industrials", "industry": "Machinery",
      "quoteType": "EQUITY", "currentPrice": 48.2, "trailingEps": 5.1, "forwardEps": 5.6, "trailingPE": 9.45, "forwardPE": 8.6,
      "priceToBook": 1.4, "bookValue": 34.0, "returnOnEquity": 0.14, "returnOnAssets": 0.06, "profitMargins": 0.08,
      "operatingMargins": 0.11, "grossMargins": 0.27, "revenueGrowth": -0.02, "earningsGrowth": 0.03, "freeCashflow": 1.9e9,
      "operatingCashflow": 2.8e9, "currentRatio": 1.6, "quickRatio": 0.9, "totalCash": 2.1e9, "totalDebt": 8.5e9,
      "totalRevenue": 2.4e10, "ebitda": 3.4e9, "marketCap": 1.6e10, "targetMeanPrice": 55.0, "recommendationMean": 2.6,
      "recommendationKey": "hold", "numberOfAnalystOpinions": 14, "debtToEquity": 112.0, "currency": "USD"})");
  if(which == "DSTR")
    return J::parse(R"({"longName": "Distressed Biotech Holdings", "exchange": "NCM", "sector": "Healthcare", "industry": "Biotechnology",
      "quoteType": "EQUITY", "currentPrice": 0.82, "trailingEps": -3.4, "priceToBook": -0.6, "bookValue": -1.3,
      "returnOnEquity": -1.9, "returnOnAssets": -0.7, "profitMargins": -4.2, "operatingMargins": -3.9, "grossMargins": 0.12,
      "revenueGrowth": -0.4, "freeCashflow": -4.1e7, "operatingCashflow": -3.6e7, "currentRatio": 0.6, "quickRatio": 0.4,
      "totalCash": 9.0e6, "totalDebt": 3.1e7, "totalRevenue": 8.0e6, "ebitda": -3.9e7, "marketCap": 1.8e7,
      "lastSplitFactor": "1:25", "lastSplitDate": 1785542400, "sharesShort": 2.0e6, "floatShares": 1.6e7, "currency": "USD"})");
  if(which == "THIN") return J::parse(R"({"shortName": "Thin Data Co", "exchange": "NYQ", "quoteType": "EQUITY", "regularMarketPrice": 22.0})");
  if(which == "ETFQ") return J::parse(R"({"longName": "Some Index ETF", "quoteType": "ETF", "currentPrice": 101.0})");
  return J::object();
}

inline hold::famfund::Statement fam_statement(bool balance) {
  using hold::J;
  if(balance)
    return hold::famfund::statement_of(J::parse(R"({"index": ["Total Assets", "Total Liabilities Net Minority Interest",
      "Stockholders Equity", "Retained Earnings", "Current Assets", "Current Liabilities"],
      "rows": [[5.2e7, 6.0e7], [8.4e7, 7.9e7], [-3.2e7, -1.9e7], [-6.1e8, -5.7e8], [1.3e7, 1.9e7], [2.2e7, 2.0e7]]})"));
  return hold::famfund::statement_of(J::parse(R"({"index": ["Total Revenue", "Operating Income"], "rows": [[8.0e6, 1.3e7], [-3.8e7, -2.9e7]]})"));
}

// One line a company: ticker TAB {"row", "checks", "signals"} (or the reason it has none)
inline std::string fam_fund_case_run() {
  using namespace hold;
  using namespace hold::famfund;
  const Day today = day_of_ymd(2026, 12, 8);
  std::string out;
  for(const char *t : {"QLTY", "VALU", "DSTR", "THIN", "ETFQ"}) {
    J info = fam_profile(t);
    J funds = merge_fundamentals(extract(info), J());
    out += t;
    if(is_fund(funds)) {
      out += "\tfund\n";
      continue;
    }
    auto sc = fam_score(funds, 0.5);
    J score = sc.first, checks = sc.second;
    std::optional<SplitEntry> cal;
    if(std::string(t) == "DSTR") cal = SplitEntry{day_of_ymd(2026, 12, 15), 0.1};
    ToxicInputs in;
    in.splits = [&]() -> std::optional<std::vector<std::pair<std::string, J>>> {
      std::vector<std::pair<std::string, J>> v = {{"2023-05-02", J(0.05)}, {"2025-08-01", J(0.04)}};
      return v;
    };
    in.statements = [&]() -> std::optional<std::pair<Statement, Statement>> { return std::make_pair(fam_statement(true), fam_statement(false)); };
    auto tx = assess(funds, info, today, cal, in);
    for(auto it = tx.first.begin(); it != tx.first.end(); ++it) score[it.key()] = it.value();
    if(tx.first["Toxic_Status"] == "Toxic") score["FAM_Rating"] = "Toxic";
    J row = J::object();
    row["Ticker"] = t;
    for(auto it = score.begin(); it != score.end(); ++it) row[it.key()] = it.value();
    for(auto it = funds.begin(); it != funds.end(); ++it) row[it.key()] = it.value();
    out += "\t" + dumps(clean_json(J{{"row", row}, {"checks", checks}, {"signals", tx.second}})) + "\n";
  }
  return out;
}

}  // namespace parity

#endif  // OTT_PARITY_FAM_FUND_CASE_H
