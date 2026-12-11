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
// The manual options plan (docs/PLAN.md section 2.2; docs/scans.md "Options plans"): what OOA's options traders read
// about a stock (ooa_prod cpp/src/agents/ai_trader.cpp build_context, prompts/options_plan.md) and the trades its
// rules point at, for a person to decide on. OOA's own code does the reads (ooa_options/, copied):
//
//   history         the moves over 5, 10, 20 and 60 trading days, the up / down streak, the 20 day range, RSI 14,
//                   the 50 / 200 day averages (osa_signals history_of, on OTT's daily bars)
//   intraday        today's move since yesterday and the open, the last 30 / 60 minutes, VWAP, the day's range
//                   (osa_signals feed_intraday, on OTT's 5 minute bars)
//   short interest  FINRA's days to cover (OOA reads Yahoo's percent of float through OSA; OTT has FINRA's)
//   flow read       call / put volume, ratio, near expiry read, the busiest strikes, the tag (options_read)
//   flow side       calls and puts traded at the ask (bought) and at the bid (sold) (osa_signals flow_side)
//   chain           the near-the-money chain of the first expiries: bid, ask, open interest, volume, IV, delta
//
// Then the plan (OTT's, from OOA's rules; never an order):
//   lean            bull / bear / neutral, with every vote behind it (the flow tags, who is buying, the stretch over
//                   20 days, the price against VWAP): the prompt's "read them together; one alone is weak"
//   flow signal     OOA's FlowStrategy rule: heavy calls with the near expiry agreeing -> one near-the-money call of
//                   the nearest expiry more than 2 days out (puts the same way); +50% / -50% / 1 day before expiry
//   ideas           defined risk structures of the prompt's menu on one expiry (the first 7 to 45 days out): long call
//                   / put, debit verticals, credit verticals, iron condor, long straddle; each priced as OOA fills
//                   (buy at the ask, sell at the bid), with its net, max loss, max gain, break-evens and OOA's
//                   liquidity gate (open interest >= 100, volume >= 10 on every leg)
// ----------------------------------------------------------- //
#ifndef OTT_SCANS_OPTIONS_PLAN_H
#define OTT_SCANS_OPTIONS_PLAN_H

#include <cstdint>
#include <string>
#include <vector>

#include "event_queue.h"
#include "nlohmann/json.hpp"
#include "osa_signals.h"
#include "types.h"

namespace ott {
namespace scans {

struct OptionsPlanSettings {
  int read_days = 30;          // options_read's window (OOA: 30)
  int chain_days = 45;         // the chain's window (OOA's max_days)
  int chain_expiries = 3;      // OOA's chain_expiries
  int chain_strikes = 6;       // strikes each side of the price (OOA's chain_strikes)
  int idea_min_days = 7;       // the ideas' expiry: the first at least this many days out ...
  int idea_max_days = 45;      // ... and at most this many
  std::int64_t min_open_interest = 100;   // OOA's RiskLimits
  std::int64_t min_volume = 10;
  double rate = 0.04;          // OOA's rate for IV and delta
};

struct OptionsPlanInput {
  std::string symbol;
  double spot = 0;
  ooa::Timestamp now = 0;
  std::vector<ooa::QuoteUpdate> quotes;   // the chain (prices in ooa::Price units)
  ooa::OsaFeedSymbol bars;                // daily bars before today, today's 5 minute bars (UTC start seconds)
  nlohmann::json short_interest;          // null, or {"days_to_cover", "short_interest", "settlement_date", ...}
};

// The chain's table rows (data::option_chain_columns()) as OOA's quotes; rows without an OCC symbol are skipped
std::vector<ooa::QuoteUpdate> quotes_from_rows(const std::vector<std::string> &columns,
                                               const std::vector<std::vector<std::string>> &rows);

nlohmann::json options_plan(const OptionsPlanInput &in, const OptionsPlanSettings &s = OptionsPlanSettings());

}  // namespace scans
}  // namespace ott

#endif  // OTT_SCANS_OPTIONS_PLAN_H
