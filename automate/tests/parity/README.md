# automate/tests/parity

The programs that make the scan methods' parity fixtures from their source repo's own code: each one is compiled
against a checkout of the source (oca_prod, osa_prod, ooa_prod) and writes a fixture into ../fixtures/, which the
OTT test then recomputes with OTT's port (docs/scans.md: a method is ported only once it matches its source).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | by hand (the command is in each file): they need the source repo, so cmake does not build them |
| Runs from | by hand, when the source method changes |
| Writes | automate/tests/fixtures/<name>.tsv |

## Files

| File | What it is for |
|---|---|
| cip_run_case.h | the CIP run's made-up market (Coinbase's /products and /product_book answers, 12 coins' hourly bars, Fear & Greed), OCA's Get on it, the fixture's text, shared by the fixture maker and test_scans |
| cip_run_gen.cpp | oca_prod's cip_run.h run() and providers.h Coinbase client on that market -> fixtures/cip_run.tsv |
| sip_run_case.h | the SIP run's made-up inputs folder (universe, gainers, news hot, a pick, daily and 5 minute bars, settings) and the fixture's text, shared by the fixture maker and test_scans |
| sip_run_gen.cpp | writes that folder; collects what osa_sip_run wrote as the fixture's text |
| sip_run_gen.sh | builds osa_prod's osa_sip_run from source (its flags, its DataReel build), runs it on the folder (OSAdata empty: no OSA settings read) -> fixtures/sip_run.tsv |
| tam_case.h | TAM's made-up daily bars (SPY + 19 stocks) and the run the way osa_prod's hold_run.h does it (context, analyze, levels, plan, warnings), shared by the fixture maker and test_scans |
| tam_gen.cpp | builds tam_case.h against osa_prod cpp/osa_hold -> fixtures/tam.tsv |
| cone_case.h | the SIP cone's made-up 5 minute bars (SPY + 4 stocks, two days), list rows and three models (none, a made-up fitted one, a stale one), every row at seven moments, shared by the fixture maker and test_scans |
| cone_gen.cpp | builds cone_case.h against osa_prod cpp/osa_sip_cone -> fixtures/cone.tsv |
| news_case.h | OSA's news items: 40 made-up headlines setting off the rating rules (and two without a title or symbol), the times as the APIs give them, made-up company names; make_item, subjects, rate_for, set_symbol_ratings, the rule hits, merge, the text, symbol, time (both daylight saving changes, 2006 rules) and id helpers |
| news_gen.cpp | builds news_case.h against osa_prod cpp/osa_managers/news_items.cpp (the company names from a temp facts.json) -> fixtures/news.tsv |
| options_case.h | OOA's options flow reads: made-up quote sets of four stocks (call heavy at the ask, put heavy at the bid, balanced and mixed, thin), read_tag's edges, made-up short interest inputs, 220 day and 1 minute feed bars (up, down, flat) and short ones; options_read at 30 / 7 / 60 days, flow_side, short_interest, feed_history, feed_intraday |
| options_gen.cpp | builds options_case.h against ooa_prod's strategy.cpp and agents/osa_signals.cpp -> fixtures/options.tsv |
| patterns_case.h | the pattern detectors' made-up 1 minute days (5 stocks: a gap and go, an opening range fade, a VWAP reclaim, a fade, a drift) and 300 day daily bars (3), a made-up patterns folder; every detection, the verdicts at three moments with the general rules off and on, the candle checks, the daily detections |
| patterns_gen.cpp | builds patterns_case.h against osa_prod cpp/osa_trader (the environment's patterns folder and general rules switch) -> fixtures/patterns.tsv |
| hold_cone_case.h | the TAM / FAM class cones' made-up daily bars (14 stocks, 760 days) and top list rows; writes them as osa_prod's hold_cone.py reads them, and test_scans runs OTT's port on them |
| hold_cone_files.cpp | writes hold_cone_case.h's data folder (hold_cone_gen.sh) |
| hold_cone_gen.sh | runs osa_prod's python/osa_forecast_classes/hold_cone.py (empty environment, scratch folder) on that folder -> fixtures/hold_cone_tam.json, hold_cone_fam.json |
| fam_case.h | FAM's made-up daily bars (SPY + 16 stocks) and fundamentals cache rows, and the run the way osa_prod's hold_run.h does it, shared by the fixture maker and test_scans |
| fam_gen.cpp | builds fam_case.h against osa_prod cpp/osa_hold -> fixtures/fam.tsv |
| fam_fund_case.h | FAM's made-up company profiles, split histories and statements run through fam_fund.h (extract, fam_score, the toxic assessment), shared by the fixture maker and test_scans |
| fam_fund_gen.cpp | builds fam_fund_case.h against osa_prod cpp/osa_hold and osa_fetch (no network) -> fixtures/fam_fund.tsv |
| cip_signals_case.h | the CIP cases (8 synthetic coins x 3 moments) and the day trade cases built on them, shared by the fixture makers and test_scans |
| cip_daytrade_gen.cpp | OTT's cip_coin() and cip_day_trades() compiled against oca_prod's headers -> fixtures/cip_daytrade.tsv |
| cip_signals_gen.cpp | OTT's cip_signals() compiled against oca_prod's headers on those cases -> fixtures/cip_signals.tsv |
| cip_universe_case.h | the CIP universe cases (80 made-up products, two settings, the UTC text), shared by the fixture maker and test_scans |
| cip_universe_gen.cpp | oca_prod's universe.h and records.h on those cases -> fixtures/cip_universe.tsv |
| cip_indicators_gen.cpp | OCA's CIP indicators (oca_prod cpp/oca_cip/indicators.h) on seeded synthetic hourly bars -> fixtures/cip_indicators.tsv |
