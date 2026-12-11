# ott_public plan: Open Trading Tools

The full feature plan for OTT (the owner, 12/08/2026: "the goal is to manually find day trades, swing, and longs using the same methods as OSA, OOA, and OCA"; "as comprehensive as possible"). OTT is a manual toolset, command line and GUI: it finds trades with the OSA / OCA / OOA methods, shows a full plan for each, and lets a person trade it by hand in virtual, paper or live mode. Nothing trades by itself.

| | |
|---|---|
| License | GPL-3.0-or-later with the additional terms in NOTICE (the ocacore license, shared with OSA, OCA and OOA); bundled: DataReel 7.5 LGPL 3, nlohmann/json MIT (THIRD_PARTY_NOTICES.txt) |
| Platforms | Linux (RHEL 9, 10 and any x86_64) and Windows (11, Server 2022 / 2025), from one source tree |
| Language | C++17 on DataReel 7.5 (object databases, B-tree and vector indexes), wxWidgets windows; Python only where an API exists only in Python (the Webull SDK) |
| Layout | the OSA layout: automate/, bash/, bin/, cpp/, data/, docs/, python/, a README.md in every directory |
| Remote | GitHub `datareel/ott_public` (branch master), private until everything works, then public |
| Data | `$OTT_DATA` (default `~/ott_data`), set only in bash/env/set_vars.sh; reads `osa_data` / `oca_data` / `ooa_data` on a shared node, or runs standalone with its own feeds |

Source names in brackets are where each method comes from: OSA = osa_prod / osa_public, OCA = oca_prod / oca_public, OOA = ooa_prod / ooa_public.

## 1. Assets and trade types

| Asset | Long | Short | Derivatives |
|---|---|---|---|
| Stocks and ETFs | shares: day, swing, long-term hold | short sale: borrow / locate check, hard-to-borrow fee, Reg T 150% short margin, SSR (rule 201), squeeze risk (short interest, days to cover, float) | options on the stock (section 1.1) |
| Leveraged and inverse ETFs | with the leverage overrides and decay warning [OSA data/] | the inverse ETF as a short alternative | options |
| Crypto | spot | perpetual and dated futures shorts | futures long and short: leverage, initial / maintenance margin, funding, liquidation price [OCA: Coinbase] |
| Index options | | | cash-settled, European (SPX, XSP, NDX) [OOA contract terms] |

### 1.1 Option structures

Single legs (long / short call and put), covered call, cash-secured put, protective put, collar, vertical spreads (debit and credit), calendar and diagonal spreads, straddle and strangle (long and short), butterfly, iron butterfly, iron condor, ratio spreads and back spreads, synthetic long / short, and rolls (out, up, down). Each structure shows its payoff at expiry and today, the max profit / loss, break-evens, the probability of profit, the net Greeks, the margin or buying power it uses, and early assignment risk (ex-dividend calls, deep ITM puts).

### 1.2 Instrument picker

Every plan says which instrument fits the setup best, with the reason: shares or a short sale (high liquidity, tight stop), a defined-risk option spread (high IV, binary event such as earnings), a long option (low IV, big expected move), a covered call or cash-secured put (long-term holds), spot or a future (crypto, with the funding cost over the planned hold).

## 2. Finding trades (the scans)

Every scan runs when asked, finds long and short setups, and gives each candidate a plan (section 3).

    ott scan day   --asset stock|crypto|option [--side long|short|both]
    ott scan swing --asset ...
    ott scan long  --asset ...

### 2.1 Day trades

| Method | What it does | From |
|---|---|---|
| In play scan (SIP) | the universe of movers: gap, relative volume, float, price band, news; the screens from Finviz Elite and Alpaca | OSA osa_sip_run, osa_sip_inputs, osa_fetch |
| Coins in play (CIP) | the crypto universe, indicators, peak hours, the 24/7 OCA day | OCA oca_cip |
| Technical checks and points | VWAP, EMAs, MACD, SAR, RSI, ATR, relative strength, the points total | OSA osa_core_eval, OCA oca_cip/signals.h |
| Gate verdict | the trader's go / no-go with the reason for every refusal | OSA osa_trader, OCA oca_trader |
| Levels | support / resistance, premarket high / low, prior day levels, the level map | OSA osa_sip_level_map |
| Validation and confidence | the day trade validation model and confidence score | OSA osa_sip_validate, osa_confidence |
| Fast gainers | the 5 minute gainer pickup | OSA osa_sip_fast_gainers |
| Next day runners | the overnight scan for tomorrow's runners, the night list | OSA osa_sip_nextday, osa_sip_night_list |
| Premium list | the nightly premium list | OSA osa_premium_list |
| Bounce list | oversold bounces | OSA osa_bounce_list |
| High-risk screen | the high-risk screener | OSA highrisk_screener |
| Patterns | flush reclaim, VWAP hold / break, range breakout, flush | OCA oca_patterns, OSA osa_patterns |
| Analogs | similar past setups from the pattern database's candles and their outcomes | OSA osa_analogs, osa_similar |
| Regression | how the picks miss, the bounded corrections, the walk-forward check | OSA osa_regression, OCA oca_regression |
| Options flow | unusual options activity on the day's names | OSA python/osa_options/options_flow.py |
| Level 2 | the order book report | OSA python/osa_level2 |

### 2.2 Swing trades

| Method | What it does | From |
|---|---|---|
| TAM | the technical analysis model: trend, swing trade plans, the watch list reports | OSA osa_tam, osa_hold (osa_tam_swing), OCA oca_hold/tam.h |
| Forecast cone | the fitted cone, backtest and score for each name | OSA osa_sip_cone, osa_forecast, OCA oca_cone |
| Class cone | the cone by asset class | OSA osa_class_cone |
| Patterns and analogs | as day trades, on daily bars | OSA, OCA |
| Market regime | the shared regime that turns setups on or off | OSA osa_market_regime |
| Macro events | the CPI / FOMC calendar, readings, surprise scale | OSA osa_macro, osa_news_calendar |

### 2.3 Longs

| Method | What it does | From |
|---|---|---|
| FAM | the fundamentals model: company reports, the fundamentals summary, long holds, FAM swing | OSA osa_fam, osa_fam_report, OCA oca_hold/fam.h |
| Hold plans | the hold plan engine and the plan book | OSA osa_hold, OCA oca_hold/plans.h |
| Income overlays | covered calls and cash-secured puts on the long holds | OOA pricing |

### 2.4 Options plans on every scan

| Method | What it does | From |
|---|---|---|
| Pricing | Black-Scholes-Merton, American binomial (CRR, Leisen-Reimer, cash dividends) | OOA src/pricing |
| Greeks and IV | delta, gamma, theta, vega, rho; implied volatility; IV rank and percentile | OOA |
| Vol surface | by strike and expiry, skew, term structure | OOA vol_surface |
| Chains | the option chains, open interest | OOA chain store, python/ooa_oi |
| Expected move | from the straddle and the IV, against the cone | OOA, OSA cone |
| Options plan | the AI traders' options plan rules, as a manual plan | OOA prompts/options_plan.md |

### 2.5 News

The news database and hot list, ratings, coin and ticker match, catalysts, the learning cases (did the news see the movers), the economic calendar, earnings dates. [OSA osa_news, osa_news_hot, osa_news_learn; OCA oca_news]

## 3. The plan for each candidate

Entry (price and trigger), stop, targets (1, 2, 3), position size from the account risk (percent of equity per trade, ATR-based stops), reward / risk, the instrument (section 1.2), the checks passed and failed, the gate verdict, the cone, the analogs' outcomes, the headlines, the time of day rules (open, peak hours, the flatten). `ott plan <SYM>` shows the plan for any symbol, not only scan results.

## 4. Trading

| Feature | What it does |
|---|---|
| Order ticket | market, limit, stop, stop-limit, trailing stop, bracket (entry + stop + target), OCO; time in force (day, GTC, IOC, FOK, extended hours); multi-leg option orders |
| Change and cancel | working orders by hand [OSA / OCA manual trade] |
| Modes | virtual (realistic fills), paper (the broker's paper account), live (risk gate + confirmation, each broker turned on separately) |
| Virtual fills | at the ask / bid, slippage, size cap, liquidity floor, partial fills, borrow and funding costs, early assignment, expiry [OOA fill simulator] |
| Accounts | cash, Reg T margin, portfolio margin (risk based, phase 7: docs/engine.md), PDT rule tracking, buying power, settlement |
| Ledger | double-entry, FIFO lots, realized / unrealized P&L, fees, Greek attribution [OOA portfolio] |
| What-if | price / vol / time scenarios on a position or the portfolio [OOA analytics] |
| Risk gate | max loss per trade and per day, max position size, max open positions, max delta / gamma, concentration, no live order without confirmation |
| Alerts | price, level, percent move, IV, news; to the desktop, mail and push [OSA osa_alert*] |

### 4.1 Brokers

Status: built 12/09 (phases 5 and 6): `ott broker` with the Alpaca, Schwab, Webull and Coinbase adapters, the paper
mode, the switches (per broker, mode and asset, all off) and the risk gate, tested on recorded answers; live is built
and off ([brokers.md](brokers.md)). Webull signs in C++ (the SDK's signature, as osa_prod), with no Python bridge.

| Broker | Assets | From |
|---|---|---|
| Alpaca | stocks, short sales, options (OPRA quotes) | OSA, OOA |
| Webull | stocks, short sales (options later) | OSA (C++ signing) |
| Schwab | stocks, options | OSA |
| Coinbase | crypto spot, futures | OCA |

Keys only through drsecrets / EPDB (`/usr/bin/epdb_auth_tool`), never in files or the environment.

## 5. Process manager and alerts

Status: built 12/08 on request (phase 2): `ott manager`, `ott alerts`, `ott watch`, the alert router with the desktop,
Pushover and ntfy channels, and the Monitor window `ott_monitor` (cpp/ott_manager, cpp/ott_monitor, [manager.md](manager.md)).
Phase 7 (12/09) added the e-mail and text channels (SMTP over TLS, credentials through `ott keys`), the real time
feeds (`ott feed`: Coinbase's ticker, Alpaca's IEX stream, the option chain poll), the halt, IV and options flow
watchers, and the rules editor (`ott alerts rule ...` and the Alerts window's Rules page). Not yet: the event log in a
DataReel database (a JSON lines file for now).

`ott_manager`, one C++ process manager (as OSA's osa_sip_manager / osa_news_manager / osa_hold_manager and OCA's oca_*_manager) that runs every automated job on a schedule, watches every real time event, and raises alerts. It only watches and alerts: it never places an order. `ott manager start|stop|status|reload|ensure`.

| Part | What it does | From |
|---|---|---|
| Jobs | each scan (day, swing, long; stocks, crypto, options) on its own schedule: the market clock for stocks (premarket, open, the session, after hours, the NYSE calendar and early closes), the 24/7 OCA day for crypto; the fast gainer pickup every 5 minutes, the night list, the next day scan, the premium list | OSA osa_sip_manager jobs, osa_calendar; OCA oca_common clock |
| Real time feeds | the quote poller and the bar feed (Alpaca stocks and OPRA options, Coinbase), the news feed and hot list, the economic calendar | OSA osa_sip_quotes, osa_market_feed, osa_news_manager; OCA oca_news |
| Watchers | a scan hit (a new name in play, a gainer, a pattern firing), a price or level cross, a percent move, a volume spike, a halt / resume, an IV jump, unusual options flow, a breaking headline on a held or watched name, a macro release, an earnings date; for positions: a stop or target hit, a trailing stop, a margin or liquidation warning, option assignment / expiry risk, a futures funding change, a wash sale window opening or closing | new, from OSA / OCA / OOA methods |
| Supervision | starts, restarts and health checks each job and feed; a stale-data alarm when a feed or list stops updating; the process check (every job's last run, duration, errors) | OSA osa_list_alarm, osa_sip_process_check; OCA oca_supervise, oca_ops |
| Rules | every alert is a rule from the settings window or `ott alert add`: what, which symbols or watch lists, when (sessions, days), where to send it, priority, cooldown | new |
| De-duplication | one alert per key: open, event, clear ("recovered"); quiet windows, mute, cooldowns, a daily cap, priority that passes the quiet hours | OSA osa_alert.sh |
| Event log | every event and alert in a DataReel database, searchable and replayable | new |

### 5.1 Where alerts go

| Channel | Linux | Windows |
|---|---|---|
| Desktop notification | the notification area (wxNotificationMessage, libnotify), with a sound and a click that opens the plan window | Windows toast notifications (wxNotificationMessage), with a sound and a click that opens the plan window |
| Push to a phone | Pushover (keys from the EPDB record, as OSA's osa_alert_push.sh); ntfy as an option | same |
| E-mail and text | SMTP over TLS (DataReel's gxsSMTP), the carrier's e-mail-to-text gateway | same |
| The GUI | the Monitor window (below) and a badge on the launcher tile | same |
| Command line | `ott alerts --follow` (a live tail), `ott alerts list --since` | same |

Keys and passwords only from EPDB, never in a file, an argument or a log. 12/10: every key is encrypted (no plain text keys file shipped; the owner 12/10 later: an agent may change the code for a person who wants flat file keys, with the warning that a flat file should be encrypted if at all possible). OTT is a manual trading platform: every trade is made by a person; an AI agent may configure, never trade (SEC, CFTC; FINRA and NFA rules). Also 12/10: optional unlock by smart card (`--smartcard`, EPDB PKCS#11), an unlock command, or `ott keys kms setup` (AWS KMS, Google Cloud KMS, Azure Key Vault, HashiCorp Vault through their own CLIs, no SDKs); the default stays the password with no other service.

### 5.2 Monitor window

One window over the manager, in real time: every job and feed with its state, last run and next run (start, stop, run now); the live alert feed with filters (asset, kind, priority) and a click through to the plan, the chart or the order ticket; the watchers on each position; the rules (add, change, mute, test-send); the health (stale feeds, errors, the load). A tray / notification-area icon keeps it running with the windows closed.

### 5.3 Running it

Linux: a systemd user service (and the cron `ensure` line, as OSA). Windows: a Windows service or a Task Scheduler task at log on, with the tray icon. One instance per user, a lock file, logs in `$OTT_DATA/logs` with rotation.

## 6. Review and learning

Status: built 12/09 (phase 4): picks, outcome labels, the scoreboard, replay, notes and the CSV exports (`ott review`,
`ott replay`, the scoreboard and replay windows; [review.md](review.md)); the journal, trades and trader flow came with
phase 3.

| Feature | What it does | From |
|---|---|---|
| Journal | trades, fills, lessons, refusals, missed wins, loss reviews by day, notes | OSA osa_journal_app, OCA oca_journal_app |
| Trades | cards, net by day, round trips, days, what works (by setup, time of day, instrument) | OSA osa_trades, OCA oca_trades |
| Trader flow | one lane per symbol over the day, replay slider, event log | OSA / OCA trader_flow |
| Outcome labels | what each scan candidate did afterwards, so every method is scored | OSA osa_outcome_labels |
| Scoreboard | each method's hit rate, average R, by asset and horizon | OSA osa_core_scoreboard, OOA scoreboard |
| Replay | rerun a past day's scans and plans from the stored bars | OOA replay |
| Export | journal and trades to CSV | OSA osa_journal_export |
| Compare (done 12/10) | `ott compare` and a Compare page in the Review window: OSA, OCA and OOA virtual and paper trade logs, read only, scored next to the person's own trades by strategy and period (OTT's purpose: human trading against rule-based bots and AI traders) | OSA, OCA, OOA trade logs |

## 7. Taxes

Status: the `ott tax` command is built (12/08, cpp/ott_tax, [tax.md](tax.md)) and the Taxes window (phase 3, ott_taxes).

`ott tax` and a Taxes window. Estimates for planning, from the ledger's lots; not tax advice, and the broker's 1099s and a tax professional have the final word. Rules and tables live in reviewed data files per tax year (data/tax/<year>/), so a law change is a data change, not a code change.

| Feature | What it does |
|---|---|
| Realized gains | every closed lot: short term (held one year or less) or long term, proceeds, basis, adjusted basis, gain / loss; by account and in total |
| Unrealized gains | every open lot's gain / loss today, the days until it turns long term |
| Lot methods | FIFO, LIFO, highest cost, specific lot; shows which lot a sale would close under each method and the tax difference |
| Tax estimate | federal (ordinary brackets, 0 / 15 / 20% long-term rates, the 3.8% NIIT), state, from the year's tables and the person's filing status and other income |
| Loss limit | the $3,000 a year net capital loss against ordinary income and the carryforward |
| Section 1256 | index options (SPX, XSP, NDX) and regulated futures: 60% long term / 40% short term, marked to market at year end |
| Wash sales | sales at a loss with a buy of the same or a substantially identical security 30 days before or after: the disallowed loss, the basis added to the replacement lot, the holding period carried over; across every account in OTT (an IRA buy makes the loss permanently disallowed); options on the same stock and the same index fund held by two names flagged as possible matches |
| Wash sale guard | before an order: "buying this now makes the loss on <lot> a wash sale" and the first safe date; after a loss sale: the window's end date |
| Crypto | spot crypto is property, not a security: no wash sale rule under current law (2026), so a loss can be harvested and bought back at once; a setting turns the rule on for crypto if the law changes. Crypto ETFs (securities) and futures follow their own rules |
| Short sales and straddles | short against the box (constructive sale), offsetting positions (straddle loss deferral) flagged |
| Tax-loss harvesting | recommends lots to sell or trim to offset the year's realized gains: the loss each would book, the tax saved, the wash sale window, and a replacement that is not substantially identical (a different fund on the same index family, a sector ETF) to keep the exposure; the target can be "offset all gains", "offset short-term gains first" or "a dollar amount" |
| Gain management | trims that take gains in the 0% long-term bracket, lots about to turn long term (wait N days to save X), year-end planning by date |
| Reports | Form 8949 lines (with wash sale code W and the adjustment), Schedule D totals, Form 6781 for 1256 contracts, CSV export; checked against the broker's 1099-B / 1099-DA |
| Trader status | notes for the trader tax status and the section 475(f) mark-to-market election (no wash sales, no $3,000 limit) with a what-if for this year's trades |

Recommendations only: every sale is an order the person places by hand.

## 8. Standalone utilities

`ott util <name>` and a Utilities window: calculators that need no account, no data feed and no database, the same as the OSA site's Utility Programs page (/openstock/utils/), so they run on any computer. Each one shows its inputs, its result and the formula. `ott-utils` is also built as a separate small program with no DataReel dependency.

| Utility | Inputs, result | From |
|---|---|---|
| Average down | shares held, average cost, shares to add, price to add at, target price: the new average cost, the break-even move, the gain at the target | OSA site average_down.php |
| Price targets | starting price, shares, take-profit %, stop-loss %: the take-profit and stop prices and their dollar gain / loss; the day trade targets (+10% / -7%) | OSA site price_targets.php |
| Percent change | starting and ending value: the percent change, and the move needed to get back (a 50% loss needs 100%) | OSA site percent_change.php |
| Profit / loss return | purchase price, shares, sale price: the dollar and percent return | OSA site pl_return.php |
| Position size | account size, risk %, entry, stop: shares (or contracts, or coins), dollar risk, percent of the account | new |
| Reward / risk | entry, stop, targets: R multiples, the win rate needed to break even | new |
| Short sale P/L | short price, cover price, shares, borrow rate, days: the return after the borrow fee | new |
| Fees and break-even | commission, per-share and regulatory fees, crypto maker / taker: the round trip cost and the break-even price | new |
| Option calculator | Black-Scholes and binomial price, Greeks, implied volatility from a price | OOA pricing |
| Option payoff | the legs of any structure (section 1.1): payoff at expiry, max profit / loss, break-evens | OOA |
| Expected move | price, IV, days: the one standard deviation move and its range | new |
| Margin | Reg T long and short margin, the maintenance call price | OOA margin |
| Futures | entry, leverage, size, maintenance margin: the liquidation price, the funding cost over a hold | OCA |
| Compound growth | start, rate per period, periods, additions: the ending value | new |
| Dollar cost average | buys over time: the average cost and the return | new |
| Wash sale dates | a loss sale date: the window's first and last day, the first safe buy date | section 7 |
| Tax on a sale | gain, holding period, bracket, state: the estimated tax and what waiting for long term would save | section 7 |

## 9. Command line

`ott` with one subcommand per task, `--json` on every read command:

    ott quote SYM...            ott chart SYM [--1m|--5m|--1d]   ott levels SYM
    ott scan day|swing|long     ott plan SYM                      ott news [SYM]
    ott chain SYM --exp DATE    ott price OCC_SYMBOL              ott surface SYM
    ott strategy build ...      ott whatif ...                    ott cone SYM
    ott order buy|sell|short|cover ...   ott orders   ott cancel ID   ott replace ID ...
    ott positions               ott account                       ott risk
    ott alert add|list|rm ...   ott journal [today|DATE]          ott trades
    ott watch add|list|rm ...   ott replay DATE                   ott settings ...
    ott util average_down|price_targets|percent_change|pl_return|size|rr|... (ott util --list)
    ott manager start|stop|status|reload|ensure   ott alerts [--follow|list]
    ott tax gains|unrealized|estimate|washsales|harvest|8949 [--year YYYY]

## 10. Windows (the GUI)

Status: built 12/08 (phase 3): the launcher and 18 windows, each C++ wxWidgets on `ott ... --json`, with a snapshot test each (the monitor: phase 2's tests) ([windows.md](windows.md)).

A launcher (tiles from a plain text config, GNOME menu entries), and: cockpit (every account, positions, orders, today, health), scanner (day / swing / long, long and short), plan (one symbol's full plan), chart (bars, levels, indicators, the cone), order ticket (single and multi-leg), option chain with payoff and Greeks, vol surface, positions and P&L, watch lists, news, journal, trades, trader flow, alerts, taxes (gains, wash sales, harvest list), utilities, the monitor (section 5.2), settings (with change history and restore). Every window is C++ (wxWidgets), never Python: the C++ windows run much faster (the owner, 12/08/2026). The shared window layer comes from osamon / ocamon.

## 11. Data

Shared node: reads the bar feeds, news database, screener files and chain files of OSA, OCA and OOA (no feed paid for twice). Standalone (`OTT_STANDALONE=1`): Alpaca stock, option and news feeds, Coinbase market data, Finviz Elite screens, Yahoo for open interest and fundamentals. Every database is a DataReel 7.5 object database.

### 11.1 The first sources

Coinbase (candles, the products snapshot, the order book), alternative.me (Fear & Greed), Nasdaq Trader (symbols), the Nasdaq screener (OSA's free screen), SEC EDGAR (tickers, filings), FINRA Reg SHO short volume, the Treasury yield curve, yfinance (the Python bridge), Yahoo RSS headlines; keyed: Alpaca IEX bars, FRED, Finnhub. docs/data_sources.md has each one.

### 11.2 All the free sources, optional

Every other free source, and every free plan, as an optional provider the same way as the first ones: in the fallback order after them, or asked by name (`--source NAME`). Each one's free plan limits and terms of use are in data/sources/NAME.json (`limits`, `terms`); the keyed ones read their keys only through `ott keys`.

| Source | Gives | Key |
|---|---|---|
| Stooq | daily bars | none (off: the CSV link asks for a browser check, 12/2026) |
| Tiingo | daily and IEX intraday bars, news | tiingo |
| Alpha Vantage | daily bars (the latest 100), earnings calendar, news | alphavantage |
| Twelve Data | stock and crypto bars | twelvedata |
| Massive (Polygon) free tier | stock and crypto aggregates, news | massive |
| Financial Modeling Prep free tier | daily bars, earnings calendar | fmp |
| Kraken public data | crypto candles (OCA's backup) | none |
| CoinGecko | coin markets (price, change, volume, market cap) | optional demo key coingecko |
| Cboe delayed quotes | option chains with the greeks | none (off: Cboe's CDN answers browsers only, 12/2026) |
| yfinance option chains | option chains (the yfinance bridge) | none |
| FINRA short interest | consolidated short interest, twice a month | none |
| SEC company tickers, XBRL company facts | the ticker / CIK list; reported financials | none (a User-Agent naming the user) |
| BLS | CPI, payrolls, unemployment and the other series | optional v2 key bls |
| BEA | the release schedule; NIPA tables | the tables: bea |
| Census | the economic indicator calendar; time series | the series: census |
| The Fed's FOMC calendar | meeting decisions and minutes days | none |
| Company and exchange RSS | Nasdaq trade halts, SEC / Fed press releases, PR Newswire, any company feed | none |

Status: built on branch free-sources (phase 2), with offline tests on each format and a read-only live check of the free ones (`ott sources test NAME`).

## 12. Platforms and distribution

OTT is distributed for Linux and Windows from one source tree. Both are built and tested from phase 1 on, so nothing Linux-only creeps in.

OTT's home and download page is https://ocacore.com/tools/ (the owner 12/09; websites repo datareel/ocacore/tools).

| | Linux | Windows |
|---|---|---|
| Systems | RHEL 9 and 10 (RPMs; no RHEL 8), any x86_64 Linux (tar.gz with an install script, as EPDB); Linux installs go in `/opt/ott` (bin/, share/ott/), with only the menu entries and icons outside it; no links, each user runs `/opt/ott/bin/ott_add_path` for the PATH | Windows 11, Windows Server 2022 and 2025, 64-bit |
| Compiler | GCC 11 or later (RHEL 9) | Visual Studio 2022 or 2026 |
| Build | CMake | CMake (`-G "Visual Studio 17 2022" -A x64`) |
| GUI | wxWidgets 3.3.4 (GTK) | wxWidgets 3.3.4 (native Win32), static |
| TLS | the system OpenSSL 3.5 | OpenSSL 3.5 LTS (DataReel's Schannel backend as the fallback) |
| Package | RPM per RHEL version, `linux_x86_64` tar.gz with `linux_install.sh`, `.sha256sum` for each | Inno Setup installer (own AppId) and a zip of the binaries, `.sha256sum` for each; static: the MSVC runtime is linked in (/MT), each program needs only Windows system DLLs |
| Menus | GNOME desktop files and icons | Start menu shortcuts, the launcher pinned |
| Data folder | `~/ott_data` (mode 700) | `%USERPROFILE%\ott_data` |
| Secrets | EPDB `epdb_auth_tool` / drsecrets | EPDB `epdb_auth_tool.exe` |
| Scripts | bash (automate/) | PowerShell (automate/windows/); the scripts stay thin and every real step is a C++ program, so both call the same code |

Rules for the code: C++17 and the standard library (std::filesystem, std::thread, std::chrono) and DataReel 7.5 for files, network and databases; no POSIX-only or Win32-only calls outside one platform layer (cpp/ott_common/platform); no hard-coded paths or `/` separators; UTF-8 everywhere (the Windows build uses the UTF-8 code page); every database is written with the same DataReel settings (64-bit engine, native types) on both, so a database copied between Linux and Windows opens on either. The Webull bridge is the one Python part: optional on Windows, the rest works without Python.

## 13. Phases

1. The base: the layout, the Linux and Windows builds, DataReel 7.5, the selftest, the `ott` CLI and the virtual trader from OOA's engine (stocks long and short, options, crypto spot and futures); the standalone utilities.
2. The scans and plans: day (SIP / CIP), swing (TAM, cone, patterns), long (FAM), options plans, news; the process manager, its watchers and alerts (desktop, push, e-mail).
3. The windows.
4. Review and learning: journal, trades, outcome labels, scoreboard, replay; the tax tools.
5. Paper trading with each broker.
6. Live trading behind the risk gate, each broker and each asset (stocks, short sales, options, crypto spot, futures) turned on separately by the owner.
7. The follow-ups (the owner 12/09), each on its own branch and merged after the full suite on Linux and Windows
   (all merged 12/09):
   bracket, trailing-stop and OCO orders at the brokers; Webull options; a broker mode in the Ticket window;
   e-mail and text alerts (SMTP over TLS with DataReel's gxsSMTP, credentials only through `ott keys`); real-time
   quote and options feeds; halt, IV and options-flow watchers; an alert rules editor window; portfolio margin.
   Windows programs are built static (the MSVC runtime linked in, /MT): no DLL but Windows' own.
8. The documentation (the owner 12/09), after phase 7 is merged (built 12/09: docs/manual -> docs/html, `ott docs`,
   docs/examples, automate/docs, ctest test_docs; the web set on the websites branch, live after review):
   * The bundled set in docs/, installed by the RPM, the tarball, the zip and the installer (with a Windows Start
     menu entry): install (Linux and Windows), a quick start, a user's guide per area (scans and plans for day,
     swing and long trades; options plans; the virtual trader; brokers, paper and live, with the risk gate; the
     process manager and alerts; review and learning; taxes; utilities; data sources and keys; every window), the
     full command reference, the configuration file reference, troubleshooting, an FAQ and a glossary.
   * Several worked examples per area, each with its exact command and real output from a scratch data folder, and
     runnable as scripts under docs/examples/ (bash and PowerShell). Every example that touches a broker is
     virtual or preview only, and says so.
   * The web set: HTML pages at https://ocacore.com/tools/docs/ (websites datareel/ocacore/tools/docs/), generated
     from the same sources so the two never disagree, in the ocacore.com layout and look, with an index and
     search-friendly titles, linked from /tools/. Sticky table of contents, in-page section links, client-side
     search, copy buttons on commands and code, Linux and Windows tabs, breadcrumbs and next and previous links,
     callouts for warnings (live trading, the risk gate), example output in terminal-style panels, screenshots of
     the windows; it works on phones and from the keyboard, with sensible contrast. The bundled HTML carries the same
     look offline, beside the Markdown sources.
   * A docs check in the suite: every command and option in the reference exists in `ott --help`, and every
     example runs.

Each phase ports a method only once it matches its source's output on the same inputs (the parity rule of OSA / OCA).

## 14. Notice

OTT is for data analysis. Its output is not financial advice; the person using it takes the entire risk of their trades.
