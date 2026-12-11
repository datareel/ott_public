# ooa_options

OOA's options flow reads and its OSA cross signals, copied from ooa_prod at a0f84dc. OTT's ../options_plan.h runs
them (`ott options`); test_scans checks them against ooa_prod's own build byte for byte
(automate/tests/parity/options_case.h).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | the `ott_options` library (with ../options_plan.cpp), on ooa_pricing and ooa_core |
| Development version | ooa_prod cpp/src/trading, cpp/src/agents |

## Files

| File | What it is for |
|---|---|
| flow_read.h | OptionsRead, options_read, read_tag: OSA's per-stock options flow read (call / put volume, ratio, put share, near the money, the busiest strikes, heavy_calls / heavy_puts / balanced / thin, the near expiry read) (stand-in: from strategy.h, only the read; the Strategy hook and FlowStrategy are not copied) |
| flow_read.cpp | the read's code, from strategy.cpp unchanged |
| osa_signals.h | OsaFeedBar, OsaFeedSymbol and the cross signals' declarations (unchanged) |
| osa_signals.cpp | feed_history (5 to 60 day changes, the 20 day range, RSI 14, SMA 50 / 200, the streak), feed_intraday (today's session against the open, VWAP and the prior close), short_interest, flow_side (call and put volume at the ask, at the bid, between: who is buying) (stand-in: OSA's data folder readers, osa_inputs and publish_osa_watch left out; OTT gives the bars itself) |

## Notes

Not copied: FlowStrategy and the other strategies (OTT never orders by itself; `ott options` shows FlowStrategy's rule
as a suggestion), the AI traders and their prompt (options_plan.md; its defined risk menu is what options_plan.h
prices), reading osa_data.
