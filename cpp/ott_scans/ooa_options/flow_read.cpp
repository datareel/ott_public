// OTT STAND-IN (cpp/ott_scans/ooa_options): from ooa_prod cpp/src/trading/strategy.cpp at a0f84dc, only read_tag()
// and options_read(), unchanged.
#include "flow_read.h"

#include <algorithm>
#include <cmath>

#include "calendar.h"

namespace ooa {

std::string read_tag(std::int64_t calls, std::int64_t puts) {
  if(calls + puts < 500) return "thin";
  if(calls >= 3 * std::max<std::int64_t>(puts, 1)) return "heavy_calls";
  if(puts >= 3 * std::max<std::int64_t>(calls, 1)) return "heavy_puts";
  return "balanced";
}

OptionsRead options_read(const std::vector<QuoteUpdate> &quotes, Price spot, Timestamp now, int max_days) {
  OptionsRead r;
  Date today = utc_to_eastern_date(now);
  std::int64_t top_c = -1, top_p = -1, top_n = -1;
  for(const QuoteUpdate &q : quotes) {
    if(q.volume <= 0) continue;
    std::int64_t days = days_from_civil(q.contract.expiry) - days_from_civil(today);
    if(days < 0 || days > max_days) continue;
    bool call = q.contract.right == OptionRight::Call;
    double strike = q.contract.strike_milli * 10.0;
    bool ntm = spot > 0 && std::fabs(strike - spot) <= 0.10 * spot && days <= 14;
    (call ? r.call_volume : r.put_volume) += q.volume;
    if(ntm) (call ? r.ntm_calls : r.ntm_puts) += q.volume;
    if(call && q.volume > top_c) {
      top_c = q.volume;
      r.top_call = q.contract;
      r.has_top_call = true;
    }
    if(!call && q.volume > top_p) {
      top_p = q.volume;
      r.top_put = q.contract;
      r.has_top_put = true;
    }
    if(days <= 7) {
      (call ? r.near_call_volume : r.near_put_volume) += q.volume;
      if(q.volume > top_n) {
        top_n = q.volume;
        r.near_top = q.contract;
        r.has_near_top = true;
        r.near_top_distance_pct = spot > 0 ? (strike - spot) / spot * 100.0 : 0;
      }
    }
  }
  r.call_put_ratio = r.put_volume ? static_cast<double>(r.call_volume) / r.put_volume : (r.call_volume ? 99.0 : 0.0);
  r.put_share = r.call_volume + r.put_volume ? static_cast<double>(r.put_volume) / (r.call_volume + r.put_volume) : 0.0;
  r.tag = read_tag(r.call_volume, r.put_volume);
  r.near_ratio = r.near_put_volume ? static_cast<double>(r.near_call_volume) / r.near_put_volume : (r.near_call_volume ? 99.0 : 0.0);
  r.near_tag = read_tag(r.near_call_volume, r.near_put_volume);
  return r;
}

}  // namespace ooa
