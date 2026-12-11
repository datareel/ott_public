# ott_scans

The scan methods (docs/PLAN.md section 2), ported one at a time from OSA / OCA / OOA, each with a parity test against
its source's own output (docs/scans.md). Ported so far: OCA's CIP technical indicators (`ott technicals`), OCA's coins in play for one coin (`ott cip`) and
OCA's whole coins in play run (`ott scan cip`).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | `ott_scans` (header-only library) |
| Runs from | `ott technicals SYMBOL`, `ott cip PAIR`, `ott scan cip`, `ott fetch products\|book\|fear-greed` |
| Reads | bars, Coinbase's snapshot and order books, Fear & Greed through ott_data (the sources and the bar cache) |

## Files

| File | What it is for |
|---|---|
| cip_market.h | the CIP run's live market: OCA's Coinbase client on ott_data's coinbase_market source, the hourly bars from the bar sources, Fear & Greed |
| cip_run.h | OCA's whole CIP run (cip_run.h run() step for step): the screen, the analyzed coins, the market, the day trade list, the gainers, OCA's report files as text |
| cip_signals.h | one coin's CIP row (measures, score, direction, plan, reasons, peak hours), the whole analyzed coin (daily profile, block levels) and the day trade list, in oca_prod's analyze_coin / daytrade.build order |
| sip_run.h | OSA's SIP run (osa_sip_run stages select -> csv) on a run inputs folder: the selection, scored rows, day trade and short lists, OSA's CSV files as text |
| sip_inputs.h | the SIP run inputs folder gathered from OTT's bar sources for named stocks: the bars, a Finviz-style screen row from the bars, OSA's pre-screen (copied), the meta settings |
| cone_run.h | OSA's SIP forecast cone (osa_cone/, copied) on 5 minute bars: OTT's bars to the cone's (US Eastern date and minute, final when ended), each row's cone (`ott cone`) |
| fam_run.h | OSA's FAM long hold model (osa_tam/, copied) on bars and company fundamentals the caller gives: each stock's analysis, plan (BUY / ACCUMULATE) and warnings; fam_fundamentals(): the fundamentals cache (72 hours) or the reader |
| news_run.h | OSA's news rating on OTT's headlines (`ott news`): rows to OSA's items (osa_news/, copied), merged across sources, each symbol's rating, OSA's hot list test (rating, about the company, age, liquidity, the reaction watch) |
| news_run.cpp | the news run's code (the hot list test is osa_prod hot.h qualify step for step) |
| options_plan.h | OOA's options plan for one stock (`ott options`): OOA's reads (ooa_options/, copied) on OTT's chain and bars, the near-the-money chain with IV and delta, the lean from every signal's vote, OOA's FlowStrategy rule as a suggestion and the defined risk ideas (long call / put, debit and credit spreads, iron condor, straddle) priced at the bid / ask |
| options_plan.cpp | the plan's code; quotes_from_rows(): option chain table rows to OOA's quotes |
| patterns_run.h | OSA's pattern detectors (osa_patterns/, copied): OTT's 1 minute and daily bars to the detectors' (naive US Eastern) (`ott patterns`) |
| hold_cone.h | OSA's TAM and FAM class cones, a C++ port of osa_prod's python/osa_forecast_classes/hold_cone.py: the model fitted on the scan's daily bars, each plan's cone (1-20 / 5-60 trading days) and odds of Sell 1 before the stop (`ott scan swing`, `ott scan long`) |
| tam_run.h | OSA's TAM swing model (osa_tam/, copied) on bars the caller gives: each stock's analysis, plan (BUY / PULLBACK) and warnings, best score first |
| technicals.h | bars from the data sources -> OCA's indicator frame (SMA, EMA, VWAP, MACD, RSI, ADX / DI / ATR, SAR) |

## Directories

| Directory | What it is for |
|---|---|
| oca_cip/ | OCA's CIP headers, copied unchanged from oca_prod, and the stand-ins for its platform code (it has its own README.md) |
| ooa_options/ | OOA's options flow reads and OSA cross signals, copied from ooa_prod (it has its own README.md) |
| osa_news/ | OSA's news item and rating code, copied from osa_prod cpp/osa_managers (it has its own README.md) |
| osa_cone/ | OSA's SIP forecast cone model, copied unchanged from osa_prod (it has its own README.md) |
| osa_patterns/ | OSA's candlestick and chart pattern detectors and the headers they need, copied from osa_prod cpp/osa_trader (it has its own README.md) |
| osa_sip/ | OSA's SIP run headers, copied from osa_prod, and three stand-ins (it has its own README.md) |
| osa_tam/ | OSA's TAM and FAM models and the hold plan engine headers, copied from osa_prod, and their stand-ins (it has its own README.md) |
| tests/ | test_scans.cpp: the parity tests (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_scans && cpp/build/tests/test_scans automate/tests/fixtures
