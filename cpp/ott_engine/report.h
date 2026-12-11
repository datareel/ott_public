// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 11/27/2026
// Date Last Modified: 11/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// Daily report from a journal: one row per end-of-day snapshot (equity, realized, unrealized, fees, the day's
// fills, a margin call flag), the run's totals, the order outcomes and the largest drawdown of daily equity.
// ----------------------------------------------------------- //
#ifndef OOA_TRADING_REPORT_H
#define OOA_TRADING_REPORT_H

#include <map>
#include <string>
#include <vector>

#include "types.h"

namespace ooa {

struct DayRow {
  std::string date;
  Price equity = 0, cash = 0, realized = 0, unrealized = 0, fees = 0;
  int fills = 0;
  bool margin_call = false;
};

struct RunReport {
  Price starting_cash = 0;
  Price final_equity = 0;
  Price max_drawdown = 0;   // largest fall of end-of-day equity from its running peak
  std::vector<DayRow> days;
  std::map<std::string, int> orders_by_outcome;   // filled, rejected, cancelled, expired, ...
  std::map<std::string, int> events;              // every event's count
  int fills = 0;
};

// Read a journal file; false (and why) when it cannot be read
bool build_report(const std::string &journal_path, RunReport &out, std::string *error = nullptr);
std::string format_report(const RunReport &r);

}  // namespace ooa

#endif  // OOA_TRADING_REPORT_H
