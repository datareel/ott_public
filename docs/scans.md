# Scans: the port log

OTT finds trades with OSA / OCA / OOA's own methods (docs/PLAN.md section 2). Each method is ported alone and is
only used once it matches its source on the same inputs (the parity rule of OSA / OCA): a program compiled against
the source repo writes a fixture from the source's own code (automate/tests/parity), and an OTT test recomputes it
(cpp/ott_scans/tests). Methods are taken in order: the building blocks first (the indicators every scan scores
with), then the scans that use them.

| Method | Source | OTT | Parity | Status |
|---|---|---|---|---|
| Technical checks: SMA 50 / 200, EMA 9 / 20, VWAP, MACD, RSI 14, ADX / DI / ATR 14, Parabolic SAR, Eastern day bars | oca_prod cpp/oca_cip/indicators.h, pd.h at f0a2fbe | cpp/ott_scans/oca_cip (unchanged copy), `ott technicals` | test_scans: 1,500 bars x 16 columns + 64 day bars, equal | ported 12/08 |
| Coins in play (CIP), one coin: measures, score (activity 60 + setup 40), direction votes, swing plan, reasons, peak hours | oca_prod cpp/oca_cip/signals.h, peak.h at f0a2fbe (analyze_coin's order) | cpp/ott_scans/cip_signals.h, `ott cip PAIR` | test_scans: 24 cases (8 coins x 3 moments), rows equal character for character | ported 12/08 (the fixture's actions are all WATCH: no BUY case yet) |
| CIP day trades: daily profile, block levels, day trade score, entry style, plan, exit rules, the list | oca_prod cpp/oca_cip/daytrade.h at f0a2fbe | cpp/ott_scans/cip_signals.h cip_coin(), cip_day_trades() | test_scans: 3 lists (weekday, weekend, one coin with no book), 24 coin rows + 120 block levels, line for line | ported 12/08 (library only: the order book source and `ott cip --daytrade` come with the CIP run) |
| CIP universe: the market snapshot filter, the coin universe and pre-score, the gainers | oca_prod cpp/oca_cip/universe.h at f0a2fbe | cpp/ott_scans/oca_cip/universe.h (library) | test_scans: 80 products, two settings, line for line | ported 12/08 (library only) |
| CIP run: the Coinbase snapshot and order book, the screen, the analyzed coins best first, the market peak hours, BTC 24 h, Fear & Greed, the day trade top 10 with the book check, the gainers, the run's report files | oca_prod cpp/oca_cip/cip_run.h run(), cpp/oca_apis/providers.h Coinbase at f0a2fbe | cpp/ott_scans/cip_run.h (run() step for step), cip_market.h (OCA's Coinbase client on ott_data's coinbase_market and alternative_me), `ott scan cip`, `ott fetch products\|book\|fear-greed` | test_scans: a made-up market (22 products, 12 coins' bars, books, one failing book, a short history, a missing pair), every report file + failures + log byte for byte; the live source's parsing equal to OCA's client | ported 12/08 (left out: OCA's HTML pages and public copies, the watch list file, the archive copies) |
| Stocks in play (SIP) run: the selection (screen, gainers, news hot, picks), the scored rows (OSA's model), the day trade lists (day and session: technical gate, ETF rule, corrections, entry style, exit rules), the short day trade list, the movers, the CSV files | osa_prod cpp/osa_sip_run (osa_sip_run.cpp stages select -> csv), osa_core_eval/osa_core_lib.h, osa_managers/market_calendar.h at 9e0331a | cpp/ott_scans/osa_sip (copies, three stand-ins), cpp/ott_scans/sip_run.h on a run inputs folder | test_scans: osa_prod's own osa_sip_run (built from source with its flags) on a made-up inputs folder (18 stocks, a 3x ETF, one with no bars, a short history, gappers, news, a pick): 17 stage and CSV files byte for byte | ported 12/08 (library: the inputs folder from OTT's data sources and `ott scan sip` are next; the fixture's short list is empty) |
| TAM swing model: the daily analysis (score: trend 30, momentum against SPY 25, setup 25, room to the 52 week high 20; BUY / PULLBACK / WATCH / AVOID; reasons), the levels, the new plan (entry range and buy-by time, average-down levels, stop, sell points with dates, time stop), the sell warnings | osa_prod cpp/osa_hold tam_model.h + hold_model / plans / html / fmt / params / time / universe / text.h, osa_sip_inputs/py_json.h at 9e0331a | cpp/ott_scans/osa_tam (copied; stand-ins hold_fmt.h's file writer, hold_time.h's Eastern time), tam_run.h tam_scan(), `ott scan swing` | test_scans: 19 made-up stocks + SPY (uptrends, pullbacks, a breakout, hot runs, downtrends, flat, a short history), each analysis, plan and warnings in hold's Python JSON byte for byte | ported 12/08 (left out: the TAM pages, the plan book over runs, the earnings dates, the news warnings) |
| Levels, patterns, cone, FAM, options plans | section 2 | | | |

## Coverage: every source component

the owner 12/08: "manually find day trades, swing, and longs using the same methods as OSA, OOA, and OCA"; "short selling
and options trading to cover all types of possible stock trades, for crypto we can include short selling and
futures"; "as comprehensive as possible". This is the whole list of osa_prod, oca_prod and ooa_prod components
(12/08: osa_prod 9e0331a, oca_prod f0a2fbe, ooa_prod a0f84dc), each with what it gives a manual trader and what OTT
does with it. **Port** = a method, ported with a parity test (the table above when done); **have** = OTT already has
it; **OTT's own** = infrastructure OTT builds its own way (GUI, managers, storage); **review** = phase 4 (review and
learning). Every scan gives long and short candidates; every plan names the instrument (shares, short sale, an
option structure, crypto spot or a future: docs/PLAN.md section 1.2).

### Stocks (OSA)

| Component | What it is | Trades | OTT |
|---|---|---|---|
| osa_sip_run, osa_sip_driver, osa_sip_inputs | the in-play scan (SIP): universe, measures, score, day trade lists, publish | day, long + short | the run ported 12/08 (sip_run.h, `ott scan sip`); the inputs from OTT's bars + OSA's pre-screen (sip_inputs.h); the screens, news and profile next |
| osa_core_eval, osa_cores | the SIP rule library and the core rule sets | day | port (with SIP) |
| osa_fetch, osa_legacy_readers | the screens: Finviz Elite, Nasdaq screener, Yahoo screens, the legacy SAR / MACD lists | day, swing | port (free screens first; Finviz Elite keyed) |
| python osa_screener | the screeners, one primary | day | port |
| osa_confidence | the SIP confidence model | day | port |
| osa_sip_validate | the day trade validation of a past day's top 10 | day | port |
| osa_trader | the SIP trader: the gate verdict, entries, stops (tiers), targets, exits, the time-of-day rules | day, long + short | port (as the plan and the verdict; OTT never orders by itself) |
| osa_sip_nextday | the next-day runner scan and the night list | day (tomorrow) | port |
| osa_premium_list | the nightly premium list | day, swing | port |
| osa_bounce_list | multi-day bounce prospects | swing | port |
| osa_sip_cone, osachart, python osa_forecast_classes | the forecast cone, its charts, the class cone | swing, day targets | the SIP bars cone ported 12/08 (cone_model.h copied, cone_run.h, `ott cone`) and the TAM / FAM class cones (hold_cone.py ported to C++, hold_cone.h, on every `ott scan swing` / `long` plan); the SIP spike cone, the charts and the forecast database not ported |
| osa_patterns, osa_analogs | the pattern study; the past setups most like this one and their outcomes | day, swing | the detectors ported 12/08 (osa_trader patterns.h copied, patterns_run.h, `ott patterns`; the verdicts from an osa_prod patterns folder); the pattern study (the back tests that write that folder) and osa_analogs not ported |
| osa_regression_fit, osa_regression | how the picks miss; the bounded corrections | day | port |
| osa_market_regime | the S&P 500 drawdown regime that turns setups on or off | all | port |
| osa_macro, osa_news_calendar, osa_calendar | macro events (CPI, FOMC, ...), earnings dates, early closes | all | port |
| osa_news_hot, osa_managers (news API stack), python osa_news | the news hot list and ratings, the headline APIs | day | the items and ratings ported 12/08 (osa_managers news_items copied, osa_news/; news_run.h, `ott news`) and the hot list test (hot.h qualify); the headlines from OTT's own sources; the hot list worker, its instant check, wakes and runners, the store and the calibration not ported |
| osa_hold, osa_tam_report, osa_ticker_reader | TAM swing trades, hold plans, the TAM detailed reports | swing, long + short | the TAM model and plan engine ported 12/08 (tam_run.h, `ott scan swing`, `ott plan`); the TAM reports and the plan book next |
| osa_fam_report, osa_hold (FAM) | FAM long holds, company reports, the fundamentals summary | long | the FAM model, fundamentals reader and plan engine ported 12/08 (fam_run.h, `ott scan long`); the company reports next |
| python osa_options | unusual options flow | day, options | port |
| python osa_level2 | the level 2 report | day | port |
| osa_asset_names | the ETF guard names (leveraged / inverse ETFs) | all | port (data job) |
| osa_market, osa_market_feed, osa_market_reader, osa_ingest, osa_sip_quotes, python osa_yahoo | bar store, feeds, quote poller, realtime database | data | OTT's own (cpp/ott_data; reads OSA's on a shared node) |
| osa_learn_db, osa_learn, osa_core_scoreboard, osa_trades, osa_trader_flow, osa_validation, osa_journal_app, osa_picks_app | learning, scoreboard, trades, journal views | review | review (phase 4) |
| osa_cockpit, osa_launcher, osa_settings, osamon, osa_news (window), osa_manual_trade, osa_hold_manual_trade | windows | - | OTT's own (phase 3 windows) |
| osa_ops, osa_sip_jobs, osa_oodb, osa_news_db, osa_selftest, python osa_agents / osa_brokers / osa_events / osa_webull* | operations, storage, AI agents, brokers | - | OTT's own (manager, brokers in phase 5) |

### Crypto (OCA)

| Component | What it is | Trades | OTT |
|---|---|---|---|
| oca_cip | coins in play: universe, measures, score, direction, plan, day trade list, gainers | day, long + short | ported 12/08 (`ott scan cip`) |
| oca_trader | the CIP trader: the gate verdict, entries, stops, exits, perps for shorts | day, long + short, futures | port (as the plan and the verdict) |
| oca_hold | OCA TAM swing trades and FAM long holds, the hold plans | swing, long | port |
| oca_winter | the winter book setups (12/08) | swing | port |
| oca_cone | the crypto forecast cone | swing, day targets | port |
| oca_patterns | the four repeating crypto setups | day, swing | port |
| oca_regression | how the CIP picks miss; the corrections | day | port |
| oca_news, oca_learn | crypto news and the news learning (movers vs news) | day | port |
| oca_apis | Coinbase (first), Kraken, CoinGecko, the order book | data | OTT's own (cpp/ott_data: Coinbase candles, snapshot and book; Kraken and CoinGecko backups not yet) |
| oca_market_db, oca_db, oca_common | the market database, object layer, clock | data | OTT's own (copies where a method needs them) |
| oca_journal_app, oca_picks_app, oca_trades, oca_trader_flow, oca_models | journal, picks, trades, model views | review | review (phase 4) |
| oca_cockpit, oca_launcher, oca_settings, ocamon, oca_manual_trade, oca_pages, oca_managers, oca_ops, oca_cores, oca_selftest | windows, pages, managers, operations | - | OTT's own |

### Options (OOA)

| Component | What it is | Trades | OTT |
|---|---|---|---|
| src/pricing | BSM, American binomial (CRR, Leisen-Reimer, dividends), IV, Greeks, the vol surface | options | have (cpp/ott_engine, OOA's own code) |
| src/marketdata, src/store | chains, the quote store | options | have (cpp/ott_engine) |
| src/trading, src/portfolio | orders, fills, ledger, margin, combos | options | have (the virtual trader); the options flow read (options_read, read_tag) copied 12/08 (ooa_options/flow_read.h) and FlowStrategy's rule shown by `ott options` |
| src/agents (osa_signals, cores) | OSA / OOA cross signals (intraday, short interest, flow side) | options, day | ported 12/08 (osa_signals.cpp copied without the osa_data readers, ooa_options/; `ott options`) |
| prompts/options_plan.md | the options plan rules (the AI traders') | options on every stock candidate | ported 12/08 as the manual options plan (options_plan.h, `ott options`: the lean and the defined risk menu) |
| python ooa_oi | open interest | options | port (data job) |
| src/agents (ai_trader, ai_model), src/gui, src/manager, src/api | the AI traders, windows, manager, CLI | - | OTT's own (OTT has no AI trader: everything is manual) |

## Using it

    $ ott technicals BTC-USD --bars 3
    BTC-USD 1h: 1440 bars from coinbase (OCA CIP indicators; VWAP by Eastern day)
    bar (ET)                  close      sma50     sma200       ema9      ema20       vwap       psar sar      macd    signal  rsi14  adx14    +di    -di     atr14
    2026-12-08T12:00:00    46883.93   47173.39   51744.72   46971.21   47147.29   47070.48   48027.19  dn   -89.381    51.570   46.5   13.6   24.6   25.6   598.001
    ...

`ott technicals SYMBOL [--interval 1h] [--days N] [--bars 5] [--source NAME] [--no-cache]`: bars from the data
sources (docs/data_sources.md) through the bar cache; intraday intervals use the Eastern day's VWAP, daily bars the
rolling 20 bar one. Enough history for SMA 200 by default (60 days of hourly bars, 450 of daily).

    $ ott cip SOL-USD
    SOL-USD: 720 hourly bars from coinbase (OCA coins in play: activity up to 60, setup up to 40)
      Product                  SOL-USD
      Close                    60.32
      ...
      Direction                Bullish
      CIP_Score                36.0
      ...

`ott cip PAIR [--json]`: CIP's 30 days of hourly bars from the data sources, the coin's whole CIP row (`--json`: as
oca_prod writes it). The market snapshot's fields (name, 24 hour volume change) are empty here: `ott scan cip` has
them.

    $ ott scan cip --candidates 6 --save
    Coins in play 2026-12-08 14:55:22 ET: 47 coins pass the screen, 7 analyzed, 0 failed; market peak hours: now until Tue 15:00 ET (1h left)

    Day trade top 4 (OCA's day trade list; be out by 23:55 ET):
      #   pair        score risk      entry              buy         add        stop    target 1    target 2  peak hours
      1   TRUST-USD    66.8 Moderate  Scale in     0.0697939   0.0667524   0.0644909   0.0743735    0.076289  now until Tue 16:00 ET (2h left)
      ...
    Candidates, best first (long and short; the swing plan):
      pair        score action       dir      side        close      1h      4h     24h       entry        stop    target 1  reasons
      ZETA-USD       78 SHORT WATCH  Bearish  Short    0.051352  -10.8%  -18.3%   -6.3%      0.0398   0.0555903   0.0240097  24h volume 100.1x an average day; ...
      ...
    Gainers 24h: NOICE-USD +183.9% TRUST-USD +61.2% ENA-USD +23.5% ...
    saved 9 files (OCA's report files) to <data>/scans/cip/20261208_145522

`ott scan cip [PAIR ...] [--candidates N] [--no-book] [--source NAME] [--save] [--top N]`: OCA's whole run on the
live market: Coinbase's snapshot of every product (coinbase_market), the screen (USD pairs, no stablecoins or
wrapped coins, $1M 24 hour volume), the named pairs + BTC and ETH + the N most active (default 40: about 3 bar
requests a coin the first time, then the bar cache), the order book of each day trade pick, Fear & Greed
(alternative_me). `--save` writes OCA's report files (cip_daytrade_top10.csv, cip_candidates.csv, the gainers, the
peak hours, cip_market.json, the universe) to `<data>/scans/cip/<stamp>/`. `ott fetch products [--quote USD]`,
`ott fetch book PAIR` and `ott fetch fear-greed` show the run's inputs as OCA's client reads them.

`ott scan sip --inputs DIR [--save] [--top N]`: OSA's whole stocks in play run (osa_sip_run's stages select ->
score -> lists -> csv, plus the short day trade list) on a run inputs folder: meta.json (the settings, the run's
time, the phase), universe.csv and gainers.csv with their _dtypes.json, bars.jsonl (daily 1y and 5 minute 5 day
bars), news_hot.json, picks.json, inputs.json (profile, news, earnings), corrections.json, bar_sources.json. It is the
folder OSA's osa_sip_inputs writes; the made-up one in automate/tests/parity/sip_run_case.h is an example. It prints
the day trade list (buy, add, stop, targets, window), this session's list outside regular hours, the short list
(settings short_top > 0), every scored stock best first (long and short) and the failures. `--save` writes OSA's
stage files and report CSVs to `<data>/scans/sip/<day>_<phase>/`.

`ott scan swing [TICKER ...] [--pool N] [--source NAME] [--top N]`: OSA's TAM swing trade model on OTT's closed daily
bars (cpp/ott_scans/tam_run.h). With no tickers, TAM's pool from the Nasdaq screen: $10 and up, a $2B market cap,
$20M traded, the most traded first (`--pool`, 60; OSA's own pool is 150). Each BUY or PULLBACK gets OSA's plan: the
buy range and its buy-by date, two average-down levels, the stop, three sell points with their expected dates, the
time stop and the sell warnings; every other stock shows why it has no plan.

`ott scan long [TICKER ...] [--pool N] [--source NAME] [--top N] [--no-elite] [--refresh]`: OSA's FAM long hold model
(cpp/ott_scans/fam_run.h). With no tickers, FAM's pool from the Nasdaq screen: $5 and up, a $10B market cap, $10M
traded, the largest companies first (`--pool`, 120). Each stock needs 1,900 days of daily bars (300 at least) and its
company fundamentals: a cache entry in `<data>/cache/fam/fundamentals/` newer than 72 hours (`--refresh` reads them
again), else OSA's reader (osa_tam/fam_fund.h): Yahoo's company profile through python/ott_yahoo/ticker_serve.py
(and the split history and statements when the toxic checks need them), Finviz Elite's export as the primary source
when `ott keys` holds a finviz token (`--no-elite`: not asked), and Nasdaq's split calendar for upcoming reverse
splits. The score is OSA's: fundamentals 50, value 20, health 30; a toxic company (reverse splits, negative equity,
short cash runway, Altman Z'', under $1) is never a plan. Each BUY or ACCUMULATE gets OSA's long hold plan: the
accumulation zone with its buy-by date, two average-down levels, the weekly-close stop, three sell points with their
expected dates and the sell warnings; ETFs and funds are skipped.

`ott cone SYMBOL [--buy P] [--t1 P] [--t2 P] [--t3 P] [--stop P] [--atr-pct N] [--score N] [--model F [--calibration F]]
[--day YYYY-MM-DD --at HH:MM] [--json]`: OSA's SIP forecast cone (cpp/ott_scans/cone_run.h, osa_cone/cone_model.h
copied) from the last closed 5 minute bar: the price quantiles (10, 25, 50, 75, 90%) 5, 15, 30 and 60 minutes out,
the odds the price is higher, the worst dip to expect in the next hour. Without `--model` it is OSA's baseline cone:
the normal quantiles of the stock's own 5 minute volatility (the last hour's, blended with `--atr-pct`). With a
model osa_prod fitted (var/osa_forecast/forecast_model.json and calibration.json, read only; under 7 days old) the
quantiles, the odds Sell 1 (`--t1`) comes before the stop (`--stop`) and of a new high come from it. `--day` and
`--at` replay a past moment (US Eastern). The free bar sources have no pre or post market bars, so outside 9:30-16:00
the cone starts from the regular session's last bar.

`ott patterns SYMBOL [--day YYYY-MM-DD --at HH:MM] [--tf 1m,5m,15m] [--lookback N | --all] [--patterns-dir DIR]
[--general-rules] [--no-daily] [--json]`: OSA's candlestick and chart pattern detectors (cpp/ott_scans/patterns_run.h,
osa_patterns/patterns.h copied from osa_prod cpp/osa_trader) on the day's 1 minute bars, resampled to 5 and 15
minutes, and on the daily bars: each pattern found in the last `--lookback` bars (3; `--all` the whole day) with its
direction, price, level, the pattern's own stop and target, its strength and the session phase. The verdict comes
from OSA's back tests: with `--patterns-dir` (osa_prod's var/patterns folder, read only: edge_patterns.json,
edges.json, book_refs.json) a pattern is EDGE (a tested edge, scored by its lift), NEUTRAL (tested, no edge) or
UNTESTED, and the book's rules (and with `--general-rules` the general ones) give the entry, stop and target. Without
the folder every verdict is UNTESTED. Then OSA's candle checks of the last 12 one minute bars (close over VWAP,
holding the first low, the last bar's relative volume, higher lows) and the patterns of the last daily bar. `--day`
and `--at` replay a past moment (the free sources keep about 7 days of 1 minute bars).

`ott news [SYMBOL ...] [--hours N] [--limit N] [--hot] [--all] [--source NAME] [--json]`: OSA's news rating
(cpp/ott_scans/news_run.h; osa_news/ copied from osa_prod cpp/osa_managers news_items) on the latest headlines of
OTT's news sources (Yahoo's RSS, and Finnhub's company news with a key; `--source` one of them or Tiingo, Massive,
Alpha Vantage). No symbol: the watch list's and the holdings' stocks. Each headline becomes OSA's news item (the
cleaned title, the id, the catalyst tags) and the same story from two sources one item; OSA's 38 rating rules give
it one of six ratings, explode (+3), up_lot (+2), up_little (+1), down_little (-1), down_lot (-2), dumped (-3), with
the rule that matched and its confidence, and a roundup's strong rating that belongs to another company is little
for this one. By default only the items about the company are listed (OSA's subjects: the ticker or the company's
name, from `<data>/manager/names.tsv`, in the headline), the newest `--limit` (20) of the last `--hours` (48);
`--all` lists those that only mention it too. Each strong item gets OSA's hot list test (osa_news_hot hot.h,
OSA's defaults): a hot rating (explode, up_lot, down_lot, dumped) about this company, confidence 0.5 or more, seen
within 4 hours of its time, $0.01 or more and a 3 month average volume of 300,000 or more (from OTT's daily bars);
an up_little item of a reacting kind (a contract, an FDA filing, a price target raised, a beat, a buyback, regained
compliance, good words) is a reaction watch for 30 minutes. `--hot` lists only the items that pass. OTT has no news
learning, so the confidence is the rule's own (OSA uses its calibrated ones), and the instant check is yours: `ott
plan` and `ott patterns`.

`ott options SYMBOL [--days N] [--expiries N] [--strikes N] [--chain] [--source NAME] [--json]`: OOA's options plan
for one stock (cpp/ott_scans/options_plan.h; ooa_options/ copied from ooa_prod). The chain comes from the
option_chain sources (the coming Fridays too when the first answer has fewer than 3 expiries), the bars from the bar
sources (1 day bars for about 420 days, 5 minute bars for 5 days) and the short interest from FINRA. It prints OOA's
reads: the 30 day flow read (call / put volume, ratio, put share, near the money volume, the busiest strikes, the tag:
heavy calls, heavy puts, balanced or thin) and the near expiry (7 days) read; who is buying (flow_side: each
contract's volume at the ask, at the bid or between); the history (5 to 60 day changes, the 20 day range, RSI,
SMA 50 / 200, the streak) and today's session (against the open, VWAP and the prior close); the short interest. The
lean adds every signal's vote, as OOA's prompt reads them together: heavy calls or puts (30 day and near), call or
put buying, heavy put buying with 5 or more days to cover, a 15% stretch in 20 days (a fade or rebound candidate),
0.5% over or under VWAP; 2 or more is bull, -2 or less bear. OOA's FlowStrategy rule (both reads heavy the same way:
buy the nearest expiry's strike nearest the price, more than 2 days out, sell at +50% or -50%) shows as a
suggestion. The ideas, on the first expiry 7 to 45 days out: long call, bull call spread, bull put credit spread,
long put, bear put spread, bear call credit spread, iron condor and long straddle, each priced as OOA fills (buy at
the ask, sell at the bid) per contract with its net debit or credit, max loss, max gain, break-evens, each leg's IV,
delta, open interest and volume, a liquidity note (OOA's 100 open interest and 10 contracts) and whether it agrees
with the lean. `--chain` prints the near-the-money chain (`--expiries`, `--strikes` each side), `--days` the chain's and
the ideas' window (45 days; the flow read stays 30). Nothing is ordered.

The TAM and FAM class cones (cpp/ott_scans/hold_cone.h, OSA's hold_cone.py in C++): `ott scan swing` and `ott scan
long` fit OSA's class model on the scan's own daily bars (each day of each stock a sample: its volatility, trend,
2 week momentum and drawdown; the cells; the calibration on the last 40 days) and print each plan's cone: the 80%
range 1, 3, 5, 10 and 20 trading days out (TAM) or 5, 10, 20, 40 and 60 (FAM), and the odds Sell 1 comes before the
stop. Not here: the option chain and Level 2 reads of the sale day.

`ott scan sip [TICKER ...] [--candidates N] [--gainers N] [--source NAME] [--save] [--top N]`: the same run with
the inputs gathered by OTT. With no tickers, OSA's free screen picks the stocks: the Nasdaq screener (every listed
stock, one request), OSA's pre-screen ($1 and 1M shares at least, no ETFs, Pre_Score), the best `candidates` (OSA's
default 50) and up to `--gainers` (20) more stocks up 2% or more. With tickers, those stocks. The inputs folder is
gathered from OTT's own bar sources (cpp/ott_scans/sip_inputs.h): each stock's daily (1 year) and 5 minute (5 day)
bars plus SPY, QQQ and SOXX for the premium regime, a screen row a stock with Finviz's columns computed from the bars
(price, change, volume, 3 month average volume, relative volume, ATR 14, gap, change from open, week and month
performance, 52 week distances, volatility), then OSA's pre-screen (osa_fetch screens.h prescreen, copied: price
and volume filters, Pre_Score, order). The folder is kept in `<data>/scans/sip/inputs/<stamp>/`. The settings are OSA's SIP defaults
(osa_sip/osa_sip_driver/sip_settings_defaults.h, unchanged) with short_top 10 and no charts. Not there yet: Finviz
Elite and the Yahoo screens, the news, the profile (company, float, short interest), the picks
and the regression's corrections, so the scores lean on the bars alone.

## Build flags

OCA's copied headers are a system include (oca_cip/), and GCC's -Wformat-truncation is off for the code that uses
them (a false positive on oca_clock.h's date strings after inlining): OTT does not edit the copies.


The fixtures are made, and OTT is built, with no floating point contraction (`-ffp-contract=off`, MSVC
`/fp:contract-`), as oca_prod and osa_prod are: RHEL 10's GCC targets x86-64-v3 and would fuse multiply-adds
otherwise, which changes the last bits (seen 12/08 in MACD's signal line).
