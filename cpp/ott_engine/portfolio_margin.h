// ----------------------------------------------------------- //
// C++ Header File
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
// Portfolio margin for the virtual account (OTT, phase 7; docs/engine.md "Portfolio margin"): a risk-based
// requirement in the manner of the OCC's TIMS, not Reg T's strategy rules. Each underlying's positions (shares and
// options) are revalued at moves of the underlying across a range, -15% to +15% in 3% steps for a stock or a narrow
// index and -8% to +6% in 2% steps for a broad-based index, each option at its implied volatility (from its mark)
// with Black-Scholes; the requirement is the largest loss across the moves, and at least $37.50 a contract
// (0.375 x the multiplier) for each option contract held. A broker's own portfolio margin can differ (house rules,
// concentration and volatility add-ons): this is the estimate of the method, for practice.
// ----------------------------------------------------------- //
#ifndef OTT_PORTFOLIO_MARGIN_H
#define OTT_PORTFOLIO_MARGIN_H

#include <cstdint>
#include <vector>

#include "margin.h"

namespace ooa {

// The moves (fractions) for one underlying
std::vector<double> portfolio_moves(const std::string &underlying);

// in: the positions and spots (the same as compute_margin); today: days since 1970-01-01 (Eastern date); rate: the
// risk-free rate. initial = maintenance; one line per underlying (kind "portfolio", detail: the worst move).
MarginResult compute_portfolio_margin(const MarginInputs &in, std::int64_t today, double rate);

}  // namespace ooa

#endif  // OTT_PORTFOLIO_MARGIN_H
