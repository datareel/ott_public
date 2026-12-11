# ott_scans/oca_cip

OCA's CIP code, copied unchanged from oca_prod at f0a2fbe (12/08/2026), so OTT computes what OCA's coins-in-play run
does (OCA's own port is number for number with oca_public's Python). Three files are OTT's stand-ins: model_settings.h, records.h, providers.h.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 (header only) |
| Builds | through `ott_scans` |
| Development version | oca_prod cpp/oca_cip, cpp/oca_common, cpp/oca_apis; oca_public python/oca_cip |

## Files

| File | What it is for |
|---|---|
| indicators.h | oca_prod oca_cip/indicators.h, unchanged: calculate_indicators (SMA 50 / 200, EMA 9 / 20, VWAP, MACD, RSI 14, ADX / +DI / -DI / ATR 14, Parabolic SAR, the warm-up blanking) and daily_bars |
| pd.h | oca_prod oca_cip/pd.h, unchanged: the pandas arithmetic (ewm, rolling, Kahan and pairwise sums) |
| peak.h | oca_prod oca_cip/peak.h, unchanged: each coin's busy hours by hour of the week, the peak windows, in / next / none now |
| signals.h | oca_prod oca_cip/signals.h, unchanged: the CIP settings, a coin's measures, the score (activity 60 + setup 40), the direction votes, the swing plan, the reasons |
| daytrade.h | oca_prod oca_cip/daytrade.h, unchanged: the daily profile, block levels, the day trade score, entry style, plan, exit rules and the day trade list (build) |
| frame.h | oca_prod oca_cip/frame.h, unchanged: pandas-equal CSV writing, np_round, the JSON tree |
| universe.h | oca_prod oca_cip/universe.h, unchanged: the market snapshot filter, the coin universe (quotes, stablecoins, wrapped coins, floors, the pre-score), the gainers |
| oca_clock.h | oca_prod oca_common/oca_clock.h, unchanged: US Eastern time, the OCA day, hours of the week (no C library time zone calls) |
| py_json.h | oca_prod oca_apis/py_json.h, unchanged: Python-typed values and rows, Python's float repr |
| py_fmt.h | oca_prod oca_apis/py_fmt.h, unchanged: Python's number formatting |
| records.h | OTT's stand-in for oca_prod oca_apis/records.h: unchanged except utc_iso and parse_utc, rewritten on oca_clock.h's civil dates (oca_prod's use POSIX-only C library calls); the parity test checks both on edge dates |
| providers.h | OTT's stand-in for oca_prod oca_apis/providers.h (OCA's market data clients): the Provider base, the JSON helpers, upper() and the Coinbase Advanced Trade client copied unchanged; the Coinbase constructor needs its Get (OTT's is cpp/ott_data: ../cip_market.h) instead of OCA's libcurl transport; Kraken, CoinGecko and MarketData left out |
| model_settings.h | OTT's stand-in for oca_prod oca_common/model_settings.h: Field, Error and apply_doc copied unchanged; the rest uses a POSIX-only local time call and signals.h does not use it |

## Notes

To take an OCA change: copy the files again (not the stand-ins: model_settings.h takes only Field / Error / apply_doc, records.h keeps OTT's utc_iso and parse_utc, providers.h the base, helpers and Coinbase), rebuild
the fixtures (automate/tests/parity) and run test_scans. `diff` against oca_prod's files must show no change.
