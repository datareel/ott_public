// osa_signals.h - what OSA already collects about the stocks, read by the AI trader (12/06/2026, the owner: "OSA and
// OOA need to work together as options chains is a lead indicator for trading stocks and stock prices are a leading
// indicator for trading options"). No market data calls: OSA's files only.
//
//   read_osa_feed     OSA's market feed ($OSA_DATA/market/feed/<day>/bars.jsonl, osa_prod cpp/osa_market_feed): a
//                     year of daily bars and the 5 minute bars with extended hours of the symbols asked for, from the
//                     newest day folder up to the trader's day, bars up to its clock only
//   feed_history      the daily history from the feed's bars (for a name OSA keeps no all_stocks bars for: SPY, QQQ)
//   feed_intraday     today's session from the 5 minute bars: the move since yesterday's close and the open, the
//                     last 30 / 60 minutes, VWAP, the day's range
//   osa_inputs, short_interest   OSA's profile table ($OSA_DATA/market/inputs/inputs.json): short percent of float,
//                     days to cover (Yahoo's twice-monthly short interest), float
//   flow_side         an underlying's option volume split by each contract's last trade against its quote: at / over
//                     the ask (bought), at / under the bid (sold: covered calls and other premium selling), between
//   publish_osa_watch the cores' underlyings to $OSA_DATA/market/inputs/extra_symbols.txt, so OSA's feed follows
//                     them (live host only; OSA batches its bar requests)
// All are empty / null standalone (OOA_STANDALONE=1) or when OSA has nothing for the name.
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "event_queue.h"
#include "nlohmann/json.hpp"
#include "types.h"

namespace ooa {

struct OsaFeedBar {
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

struct OsaFeedSymbol {
  std::map<std::string, OsaFeedBar> daily;      // by date (YYYY-MM-DD), days before the trader's day only
  std::map<std::int64_t, OsaFeedBar> minutes;   // by bar start (UTC seconds), up to the trader's clock
};

std::string osa_data_dir();   // $OSA_DATA, else ~/osa_data
std::map<std::string, OsaFeedSymbol> read_osa_feed(const std::set<std::string> &symbols, Timestamp now);
nlohmann::json feed_history(const OsaFeedSymbol &s);
nlohmann::json feed_intraday(const OsaFeedSymbol &s, Timestamp now);
nlohmann::json osa_inputs();
nlohmann::json short_interest(const nlohmann::json &inputs, const std::string &sym);
nlohmann::json flow_side(const std::vector<QuoteUpdate> &qs);
// false when nothing was written (standalone, no OSA market folder, unchanged)
bool publish_osa_watch(const std::vector<std::string> &underlyings);

}  // namespace ooa
