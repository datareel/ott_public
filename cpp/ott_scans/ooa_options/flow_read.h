// OTT STAND-IN (cpp/ott_scans/ooa_options): from ooa_prod cpp/src/trading/strategy.h at a0f84dc, only OOA's
// options flow read (OptionsRead, options_read, read_tag), unchanged; the Strategy hook and FlowStrategy are not
// copied (OTT never orders by itself; its options plan shows FlowStrategy's rule as a suggestion).
//
// OptionsRead: OSA's per-stock options flow reads (python/osa_options/options_flow.py read(), from the handoff),
// computed from the session's latest quotes of an underlying:
//   call / put volume, call_put_ratio, put_share       contracts expiring within max_days (30)
//   ntm calls / puts                                    strikes within 10% of the price, expiring within 14 days
//   top call / top put                                  the busiest strike and expiry of each side
//   tag                                                 heavy_calls (calls / puts >= 3), heavy_puts (puts / calls
//                                                       >= 3), balanced, thin (under 500 contracts)
//   near expiry (7 days)                                the same volumes, ratio and tag, the busiest strike and
//                                                       its distance from the price
//
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "event_queue.h"
#include "types.h"

namespace ooa {

struct OptionsRead {
  std::int64_t call_volume = 0, put_volume = 0;
  double call_put_ratio = 0, put_share = 0;
  std::int64_t ntm_calls = 0, ntm_puts = 0;
  OccSymbol top_call, top_put;
  bool has_top_call = false, has_top_put = false;
  std::string tag = "thin";
  std::int64_t near_call_volume = 0, near_put_volume = 0;
  double near_ratio = 0;
  std::string near_tag = "thin";
  OccSymbol near_top;
  bool has_near_top = false;
  double near_top_distance_pct = 0;
};

OptionsRead options_read(const std::vector<QuoteUpdate> &quotes, Price spot, Timestamp now, int max_days = 30);
std::string read_tag(std::int64_t calls, std::int64_t puts);

}  // namespace ooa
