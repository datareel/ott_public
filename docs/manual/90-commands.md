---
title: Command reference
description: Every ott command, its subcommands and every option, grouped by area, with the global options, the exit codes and the --json schemas.
group: Reference
---
`ott` is one program with a subcommand per task: `ott COMMAND [SUBCOMMAND] [ARGUMENTS] [OPTIONS]`. This page lists
every command and every option. The task pages explain when and why to use them; this page is the place to look
up an exact spelling.

> **Note:** `ott help` (or `ott --help`) prints the usage line and a few examples. Many commands print their own
> usage when you leave out a required word, for example `ott cone` or `ott feed`. `ott docs` opens this manual.

{{example 90-reference}}

## How options work

- An option is `--name VALUE` or `--name=VALUE`. A switch (such as `--yes`, `--json`, `--refresh`) takes no value.
- Options may come before the command: `ott --data-dir ~/test_data positions` is the same as
  `ott positions --data-dir ~/test_data`.
- To pass an empty value, use the `=` form: `ott alerts rule set phone --symbols=`.
- **TIME** (for `--at`): an Eastern time `2026-12-08T09:30:00` (or `2026-12-08T09:30`), UTC with a `Z` at the end,
  a date `2026-12-08`, or integer nanoseconds. The default is the time of the store's last record. A bare date
  means midnight Eastern at the start of that day, so it reads the previous day's last record: give a time
  (`2026-12-08T16:00`) to read that day's close.
- **DAY**: `YYYY-MM-DD`, `today` or `all` where the command says so.
- Money in `--json` answers is in dollars. With `--json`, standard output is the JSON alone; progress lines go to
  standard error.

## Global options

These work on every command that reads the data folder, the store or the keys.

| Option | What it does |
|---|---|
| `--data-dir DIR` | the data folder; without it `$OTT_DATA`, else `~/ott_data` (`%USERPROFILE%\ott_data` on Windows). See [Configuration](config.html) |
| `--db DIR` | read quotes from another quote store in place of `<data>/store` (read only); with `ott data import` and `ott feed run`, the store to write |
| `--json` | the answer as JSON (each command that has it says so below; the windows read these) |
| `--at TIME` | the moment to read the store at, or the time of a virtual order |
| `--source NAME` | ask one data source only, not the fallback order (`ott sources list` names them); `--source cache`: the bar cache alone, offline (bars from `ott review import-bars` or earlier fetches) |
| `--yes` | answer "yes" to the confirmation (orders, cancels, removals) |
| `--preview` | show what would happen and do nothing (orders) |
| `--events FILE` | write what a watcher or scan found as manager events (the process manager adds it) |
| `--help` | the command's own usage, where it has one |

The keys database's unlock options, for every command that reads a key (the keyed data sources, `ott keys`,
`ott manager`, `ott broker`, `ott fetch`, the scans):

| Option | What it does |
|---|---|
| `--keys-db FILE` | another keys database (default `$OTT_KEYS_DB`, else `<data>/keys/ott_keys.ehd`) |
| `--key-file FILE` | unlock with an EPDB key file (`ott keys init` makes it when it is missing) |
| `--password-file FILE` | unlock with the password in a file |
| `--rsa-key` | unlock with your EPDB RSA key |
| `--rsa-passphrase-file FILE` | the RSA key's passphrase, from a file |
| `--epdb-auth-tool PATH` | where `epdb_auth_tool` is (default `$OTT_EPDB_AUTH_TOOL`, the `PATH`, then `/usr/bin/epdb_auth_tool`) |

Without one of them OTT asks for the database password with no echo (with no terminal: the first line of standard
input). See [Keys](keys.html).

## Help and version

### ott help

```console
$ ott help
usage: ott quote|chart|screen|chain|price|order|positions|account|journal|trades|alert|borrow|data|util|keys|sources|fetch|jobs|technicals|cip|scan|plan|tax|watch|watchlist|settings|manager|alerts|feed|review|replay|compare|broker|docs|version [options]
  ott quote SPY            ott chart BTC-USD --1m       ott screen gainers
  ...
```

`ott help`, `ott --help` and `ott -h` print the usage line and examples (exit 0). `ott` with no command prints the
same and exits 1.

### ott version

```
ott version
ott --version
```

Prints the version from `version.txt`, for example `ott 2026.001-beta1 (virtual trading; broker paper and live through
ott broker)`.

### ott docs

```
ott docs [--path]
```

Opens the bundled manual (`docs/html/index.html`) in your browser. OTT looks for it next to the program: the source
tree's `docs/`, or `<prefix>/share/ott/docs` in a package.

| Option | What it does |
|---|---|
| `--path` | only print where the manual is; do not open it |

When the manual is not found, `ott docs` exits 1 and names the online copy: https://ocacore.com/tools/docs/.

## Market data from the store

These read the quote store (`<data>/store`, or `--db DIR`). Fill it with `ott data import` or `ott feed run`. See
[Market data](market-data.html).

### ott quote

```
ott quote SYMBOL... [--at TIME]
```

The last quote of each stock, crypto pair (`BTC-USD`) or OCC option at `--at`.

| Option | What it does |
|---|---|
| `--at TIME` | the moment to read (default: the store's last record) |

### ott chart

```
ott chart SYMBOL [--1m|--5m|--15m|--30m|--1h|--4h|--1d | --interval 5m] [--bars N] [--height H] [--at TIME] [--json]
```

OHLC bars from the store as a text chart: `|` is the bar's range, `o` its close.

| Option | What it does |
|---|---|
| `--1m` `--5m` `--15m` `--30m` `--1h` `--4h` `--1d` | the bar size (default 5m) |
| `--interval 5m` | the same as a value: `1m 5m 15m 30m 1h 4h 1d` |
| `--bars N` | how many bars (default 60) |
| `--height H` | the chart's height in lines (default 12) |
| `--at TIME` | the last moment to chart |
| `--json` | the bars as `ott_bars/1` (`[time, open, high, low, close, volume]`, time in seconds UTC; the volume is the number of prints) |

### ott screen

```
ott screen gainers|losers [--limit N] [--min-price P] [--at TIME]
```

Every underlying's last print against its previous close (or the day's first print when there is no earlier day).

| Option | What it does |
|---|---|
| `--limit N` | how many rows (default 20) |
| `--min-price P` | leave out symbols under this price |
| `--at TIME` | the moment to screen at |

### ott chain

```
ott chain TICKER [--exp YYYY-MM-DD] [--rate R] [--at TIME]
```

The option chain by expiry and strike, with IV and delta (Black-Scholes on the mid).

| Option | What it does |
|---|---|
| `--exp YYYY-MM-DD` | one expiry (default: every expiry in the store) |
| `--rate R` | the risk-free rate (default 0.04) |
| `--at TIME` | the moment to read |

### ott price

```
ott price OCC [--spot S] [--vol V] [--rate R] [--yield Q] [--at TIME]
```

Black-Scholes and binomial (Leisen-Reimer; American when the contract is) price and Greeks of one OCC option. Spot
and volatility come from the store unless you give them.

| Option | What it does |
|---|---|
| `--spot S` | the underlying's price (default: the store) |
| `--vol V` | the volatility, `0.30` = 30% (default: implied by the quote's mid) |
| `--rate R` | the risk-free rate (default 0.04) |
| `--yield Q` | the dividend yield (default 0) |
| `--at TIME` | the moment to price at |

### ott data

```
ott data synth --out FILE.csv [--underlying SYN] [--spot 100] [--vol 0.3] [--days 5] [--seed 1] [--start DATE] [--expiries D,D] [--strikes K,K]
ott data import --csv FILE [--db DIR]
ott data span
```

| Subcommand | What it does |
|---|---|
| `synth` | write seeded synthetic quotes and option quotes (test data, not market data) |
| `import` | load a quotes CSV into the store (the format: [Market data](market-data.html)) |
| `span` | the store's first and last time and its record count |

| Option | What it does |
|---|---|
| `--out FILE.csv` | synth: the file to write |
| `--underlying SYN` | synth: the symbol (default SYN) |
| `--spot 100` | synth: the starting price |
| `--vol 0.3` | synth: the volatility |
| `--days 5` | synth: how many trading days |
| `--seed 1` | synth: the random seed (the same seed gives the same data) |
| `--start DATE` | synth: the first day |
| `--expiries D,D` | synth: the option expiries |
| `--strikes K,K` | synth: the option strikes |
| `--csv FILE` | import: the CSV to load |
| `--db DIR` | import: the store to write (default `<data>/store`) |

## Virtual trading

Orders fill in the virtual account against the store's quotes at realistic prices. Nothing reaches a broker. See
[Virtual trading](virtual-trading.html) and [Options](options.html).

### ott order

```
ott order buy|sell|short|cover SYMBOL QTY [--limit P] [--stop P] [--tif DAY|GTC] [--tag T] [--at TIME] [--preview] [--json] [--yes]
ott order short TICKER QTY [--limit P] [--locate] [--yes]
ott order combo 'BTO:OCC*1|STO:OCC*1' QTY [--limit NET] [--tif DAY|GTC] [--yes]
ott order buy|sell|short|cover PAIR-OR-FUTURE QTY [--limit P] [--leverage N] [--tif GTC|IOC] [--yes]
ott order cancel ID [--yes]
ott order list [--json]
```

| Subcommand | What it does |
|---|---|
| `buy` | buy shares or contracts (buy to cover when the position is short); a crypto buy |
| `sell` | sell what you hold, never more than the long position |
| `short` | sell short (sell to open); a margin account for stock; `short BTC-PERP` for crypto |
| `cover` | buy to cover, never more than the short position |
| `combo LEGS QTY` | a 2 to 4 leg option order; LEGS `'BTO:OCC*1\|STO:OCC*1'` (intents BTO STO BTC STC, ratio 1 to 100) |
| `cancel ID` | cancel a working order (`3` for stock and options, `C3` for crypto) |
| `list` | every order with its state, fills and reason |

| Option | What it does |
|---|---|
| `--limit P` | a limit price; for a combo the net (a debit above 0, a credit below 0); none: a market order |
| `--stop P` | a stop price (options only; with `--limit` a stop limit) |
| `--tif DAY\|GTC` | stock and options: DAY (the default, ends at the 4:00 PM ET close) or GTC |
| `--tif GTC\|IOC` | crypto: GTC (the default) or IOC (a limit that does not fill at once is cancelled) |
| `--tag T` | a tag kept with the order (the trades report groups by it) |
| `--at TIME` | the order's time (default: just after the store's last record and the last order) |
| `--locate` | a hard-to-borrow short: you confirm the locate and the borrow fee |
| `--leverage N` | a crypto future's leverage, 1 to 20 |
| `--preview` | show the preview only (nothing is placed) |
| `--json` | with `--preview`: the preview as `ott_preview/1` (with the payoff curve for options); with `list`: `ott_orders/1` |
| `--yes` | place without asking (with no terminal and no `--yes`, nothing is placed: exit 3) |
| `--mode virtual` | the only mode `ott order` takes; paper and live orders go through [`ott broker`](#ott-broker) |

### ott positions

```
ott positions [--json]
```

The account (cash, buying power, equity, realized and unrealized P&L, fees) and the open positions marked to the
last price; then the crypto account when it has orders. `--json` gives `ott_positions/1`.

### ott account

```
ott account [--json]
ott account init [--cash N] [--type cash|margin|portfolio] [--per-contract P] [--per-share P] [--borrow-rate R] [--crypto-cash N] [--reset]
```

`ott account` alone is `ott positions`. `ott account init` sets the virtual accounts.

| Option | What it does |
|---|---|
| `--cash N` | the stock and options account's starting cash (default 100,000) |
| `--type cash\|margin\|portfolio` | a cash account, Reg T margin, or portfolio margin (default cash) |
| `--per-contract P` | the commission an option contract (default 0.65) |
| `--per-share P` | the commission a share (default 0) |
| `--borrow-rate R` | the general annual borrow rate for short stock (0.03 = 3%) |
| `--crypto-cash N` | the crypto account's starting cash (default 100,000) |
| `--reset` | move both old accounts to `virtual/reset_<date>_<time>/` and start over |

### ott borrow

```
ott borrow [list]
ott borrow set TICKER etb|htb|none [--rate R]
ott borrow rm TICKER
```

The borrow table for virtual shorts (`<data>/borrow.csv`): `etb` easy to borrow, `htb` hard to borrow (the short
needs `--locate`), `none` (no shares: a short is refused). A symbol not in the table is easy to borrow.

| Option | What it does |
|---|---|
| `--rate R` | the symbol's own annual borrow rate (0.25 = 25%) |

### ott alert

```
ott alert add SYMBOL --above P|--below P
ott alert list [--json]
ott alert rm ID
ott alert check [--at TIME]
```

Price alerts (`<data>/alerts.csv`). An alert fires once. The process manager's `prices` job checks them for you.

| Option | What it does |
|---|---|
| `--above P` | fire when the price is at or above P |
| `--below P` | fire when the price is at or below P |
| `--at TIME` | check: the moment to check at |
| `--json` | list: `ott_price_alerts/1` |

## Review

See [Review](review.html).

### ott journal

```
ott journal [today|YYYY-MM-DD|all] [--events all] [--json]
ott journal note TEXT [--kind note|lesson|loss_review|missed] [--symbol SYM] [--at TIME]
ott journal export [DAY|all] --csv FILE
```

The journal's orders, fills, cancels, settlements and borrow fees for a day, with the crypto journal's events
(named `crypto_...`) and your notes, in time order.

| Option | What it does |
|---|---|
| `--events all` | add the account snapshots |
| `--json` | `ott_journal/1` |
| `--kind K` | note: note (default), lesson, loss_review or missed |
| `--symbol SYM` | note: the symbol it is about |
| `--text TEXT` | note: the text, in place of the words after `note` |
| `--at TIME` | note: its time (Eastern, `YYYY-MM-DDTHH:MM`; default now) |
| `--csv FILE` | export: the CSV to write |

### ott trades

```
ott trades [today|YYYY-MM-DD|all] [--json]
ott trades export [DAY|all] --csv FILE
```

The round trips (flat to flat, net of every fee) and what works: win rate, average win and loss, profit factor, the
worst drawdown, the net by day, symbol, instrument, direction, hour and tag.

| Option | What it does |
|---|---|
| `--json` | `ott_trades/1` |
| `--csv FILE` | export: the CSV to write |

### ott review

```
ott review record FILE|- [--at TIME]
ott review picks [DAY|all] [--days N] [--json]
ott review label [DAY|all] [--days N] [--cache-only] [--source NAME] [--now TIME] [--json]
ott review scoreboard [--days N|--from D --to D] [--json]
ott review import-bars FILE
```

| Subcommand | What it does |
|---|---|
| `record FILE\|-` | keep the picks of an `ott scan ... --json` answer (`ott scan ... --record` does it as it runs) |
| `picks` | the kept picks with their outcome labels |
| `label` | label each finished pick on its bars: t2, t1, stop, open or no_fill, R, MFE, MAE |
| `scoreboard` | each method's hit rate and average R by side and asset, the missed wins, your trades by tag |
| `import-bars FILE` | put an `ott fetch bars --json` answer in the bar cache |

| Option | What it does |
|---|---|
| `--at TIME` | record: the answer's time, for an answer with none (swing, long) |
| `--days N` | how many days back (label: two weeks by default) |
| `--from D` `--to D` | scoreboard: a date range |
| `--cache-only` | label: use the bar cache alone, no request |
| `--now TIME` | label: label as of TIME instead of the clock (a fixed answer, as the examples use) |
| `--source NAME` | label: ask one source for bars |
| `--json` | picks, label, scoreboard (`ott_scoreboard/1`) as JSON |

### ott compare

```
ott compare [DAY|all] [--days N|--from D --to D] [--period day|week|month|all] [--platform osa,oca,ooa,me]
            [--mode virtual,paper] [--core NAME,...] [--osa-data DIR] [--oca-data DIR] [--ooa-data DIR] [--json]
```

Your closed trades next to the automated platforms': OSA (stocks), OCA (crypto) and OOA (options), from their own
virtual and paper trade logs, read only. Each row is one platform, core, mode and strategy in one period: trades, win
rate, net, average win and loss, profit factor, expectancy and the largest drawdown; then the whole range per core
and per platform. The last 30 days by default.

| Option | What it does |
|---|---|
| `DAY\|all` `--days N` `--from D` `--to D` | the closing days counted |
| `--period P` | day, week (from its Monday, the default), month or all |
| `--platform LIST` | osa, oca, ooa and me (your OTT journal); every one by default |
| `--mode LIST` | virtual, paper |
| `--core LIST` | only these cores |
| `--osa-data DIR` | OSA's data folder (else `$OSA_DATA`, else `~/osa_data`; `none` skips it); `--oca-data`, `--ooa-data` the same |
| `--json` | `ott_compare/1` |

### ott replay

```
ott replay DAY [--rerun] [--json]
```

The day again: its picks and what they did, the saved scan runs, the journal and the trades. DAY is
`YYYY-MM-DD` or `today`.

| Option | What it does |
|---|---|
| `--rerun` | run OSA's SIP again on each of the day's saved inputs folders and compare the picks |
| `--json` | `ott_replay/1` |

## Data sources and feeds

These use the network. See [Market data](market-data.html) and [Feeds](feeds.html).

### ott sources

```
ott sources [list]
ott sources show NAME
ott sources order [CAP] [--set A,B|--reset]
ott sources test [NAME...]
```

| Subcommand | What it does |
|---|---|
| `list` | every source: free, keyed or bridge, what it gives, its polite rate, its key |
| `show NAME` | one source's settings, limits and terms |
| `order [CAP]` | the fallback order of each capability (or one: `bars_daily`, `news`, ...) |
| `test [NAME...]` | a live check of each source (network) |

| Option | What it does |
|---|---|
| `--set A,B` | order: put these sources first for CAP (`<data>/sources/order.json`) |
| `--reset` | order: back to the built-in order |

### ott fetch

```
ott fetch bars SYMBOL [--interval 1d] [--days N|--from D --to D] [--source NAME] [--refresh] [--no-cache] [--format csv|--json]
ott fetch symbols | filings SYMBOL [--limit N] | facts SYMBOL [--concept C]
ott fetch short-volume [--date D] [--symbol S] | short-interest SYMBOL [--from D] | short-interest --date SETTLEMENT_DATE
ott fetch rates [--year Y] | series ID [--limit N] | earnings [--from D --to D] [--symbol S] [--source fmp|alphavantage]
ott fetch bls ID [--from YYYY --to YYYY] | bea TABLE [--frequency Q] [--year LAST5] | census DATASET [--category C] [--data-type T] [--adjusted yes]
ott fetch fomc | bea-calendar | census-calendar
ott fetch news SYMBOL [--source yahoo_news|finnhub|tiingo|massive|alphavantage]
ott fetch chain SYMBOL [--expiry D] [--source yfinance|cboe]
ott fetch coins [--top N] [--vs usd] | products [--quote USD] | book PAIR | fear-greed
ott fetch rss --feed nasdaq_halts|sec_press|fed_press|prnewswire | rss --url URL [--symbol S] | halts
```

Data from the sources in their fallback order. Tables print tab separated with a heading line; the source and the
row count go to standard error.

| Subcommand | What it gives |
|---|---|
| `bars SYMBOL` | OHLCV bars, through the bar cache (`<data>/cache/bars/`) |
| `symbols` | every listed symbol |
| `filings SYMBOL` | SEC filings with links |
| `facts SYMBOL` | SEC XBRL company facts: each concept's latest value, or one concept's history |
| `short-volume` | FINRA's daily short sale volume |
| `short-interest` | FINRA's short interest: shares short, the change, days to cover |
| `rates` | the Treasury yield curve |
| `series ID` | a FRED series (key `fred`) |
| `earnings` | earnings dates |
| `bls ID`, `bea TABLE`, `census DATASET` | BLS series; BEA NIPA tables (key `bea`); Census time series (key `census`) |
| `fomc`, `bea-calendar`, `census-calendar` | the release calendars (day, time ET, importance) |
| `news SYMBOL` | a stock's latest headlines |
| `chain SYMBOL` | an option chain: bid, ask, last, volume, open interest, IV |
| `coins` | CoinGecko coin markets |
| `products`, `book PAIR`, `fear-greed` | Coinbase's market snapshot, a pair's order book, the Fear & Greed index |
| `rss`, `halts` | RSS / Atom feeds as headlines; Nasdaq's trade halts |

| Option | What it does |
|---|---|
| `--interval 1d` | bars: the bar size (1m 5m 15m 1h 1d; what each source has differs) |
| `--days N` | bars: how many days back (default 30 for daily bars, 2 for intraday) |
| `--from D` `--to D` | bars, earnings: a date range; bls: years; short-interest: from a date |
| `--source NAME` | ask one source only |
| `--refresh` | bars: ask the sources even when the cache has the range |
| `--no-cache` | bars: leave the cache alone |
| `--format csv` | bars: CSV in place of the table |
| `--json` | `ott_bars/1` for bars, `ott_table/1` (columns and rows) for the other tables |
| `--limit N` | filings, series: how many rows |
| `--date D` | short-volume: the day; short-interest: a settlement date (every symbol) |
| `--symbol S` | short-volume, earnings: one symbol; rss: tag the headlines with a symbol |
| `--year Y` | rates: the year; bea: the years (`LAST5`) |
| `--concept C` | facts: one concept's history (`Revenues`) |
| `--expiry D` | chain: the expiry |
| `--top N` | coins: how many |
| `--vs usd` | coins: the quote currency |
| `--quote USD` | products: the quote currency |
| `--frequency Q` | bea: A, Q or M |
| `--category C`, `--data-type T`, `--adjusted yes` | census: the series' filters |
| `--feed NAME` | rss: a built-in feed |
| `--url URL` | rss: any RSS or Atom URL |

### ott feed

```
ott feed run [--pairs P1,P2] [--stocks S1,S2] [--options U1,U2] [--option-every S] [--option-source NAME] [--every S] [--seconds N] [--print] [--no-store] [--alpaca-url URL]
ott feed status [--json]
```

The real time feeds (Coinbase's ticker, Alpaca's IEX stream, the option chain poll) into the quote store. Without
`--pairs`, `--stocks` or `--options` the feed follows the watch list.

| Option | What it does |
|---|---|
| `--pairs P1,P2` | crypto pairs for Coinbase's ticker |
| `--stocks S1,S2` | stocks for Alpaca's IEX stream (key `alpaca_paper`) |
| `--options U1,U2` | underlyings whose option chains are polled |
| `--option-every S` | seconds between option polls (default 60, never under 15) |
| `--option-source NAME` | the chain source to poll |
| `--every S` | seconds between store writes (default 5) |
| `--seconds N` | stop after N seconds (default: until Ctrl-C) |
| `--print` | print each changed quote |
| `--no-store` | only print; write nothing |
| `--alpaca-url URL` | another Alpaca stream (default the IEX one, `wss://stream.data.alpaca.markets/v2/iex`) |
| `--json` | status: `ott_feed_status/1` |

### ott jobs

```
ott jobs [list]
ott jobs run NAME... | run all
ott jobs due
```

The standalone data jobs (symbols, short_volume, rates, earnings, bars_daily, bars_intraday). `run` and `due` run only
with `OTT_STANDALONE=1`; on a node shared with OSA, OCA or OOA they refuse. `list` shows each job's schedule and last
run. They take the keys unlock options (`--key-file` ...).

## Scans and plans

These use the network. See [Scans and plans](scans-and-plans.html). Not financial advice.

### ott technicals

```
ott technicals SYMBOL [--interval 1h] [--days N] [--bars 5] [--source NAME] [--no-cache]
```

OCA's CIP indicators on the symbol's bars.

| Option | What it does |
|---|---|
| `--interval 1h` | the bar size |
| `--days N` | how many days of bars (default 450 daily, 60 hourly, 5 shorter) |
| `--bars 5` | how many of the latest bars to show |
| `--source NAME` | one source |
| `--no-cache` | leave the bar cache alone |

### ott cip

```
ott cip PAIR [--source NAME] [--json]
```

OCA's coins in play for one pair: score, direction, plan, reasons.

### ott scan

```
ott scan cip [PAIR ...] [--candidates N] [--no-book] [--source NAME] [--save] [--top N] [--record] [--events FILE] [--json]
ott scan sip [TICKER ...] [--candidates N] [--gainers N] [--source NAME] [--save] [--top N] [--record] [--events FILE] [--json]
ott scan sip --inputs DIR [--save] [--top N] [--json]
ott scan swing [TICKER ...] [--pool N] [--source NAME] [--top N] [--record] [--events FILE] [--json]
ott scan long [TICKER ...] [--pool N] [--source NAME] [--top N] [--no-elite] [--refresh] [--record] [--events FILE] [--json]
```

| Subcommand | What it runs |
|---|---|
| `cip` | OCA's coins in play: the day trade top 10, every analyzed coin best first (long and short), the gainers |
| `sip` | OSA's stocks in play: the day trade list, this session's list, the short list, every scored stock |
| `swing` | OSA's TAM swing plans: buy range and buy-by date, average-down levels, stop, sell points with dates |
| `long` | OSA's FAM long hold plans: accumulation zone, average-down levels, weekly-close stop, sell points |

| Option | What it does |
|---|---|
| `--candidates N` | cip, sip: how many candidates to analyze |
| `--gainers N` | sip: how many gainers to take from the screen (default 20) |
| `--no-book` | cip: skip the order book reads |
| `--inputs DIR` | sip: run on a saved run inputs folder (offline) |
| `--pool N` | swing, long: the pool size from the Nasdaq screen (default 60 swing, 120 long) |
| `--no-elite` | long: skip the Finviz Elite screen (used when `ott keys` has `finviz`) |
| `--refresh` | long: fetch the fundamentals again (they are cached 72 hours) |
| `--top N` | how many rows to print |
| `--save` | cip, sip: keep the report files in `<data>/scans/` |
| `--record` | keep the picks for the scoreboard (`ott review`) |
| `--events FILE` | the hits as manager events |
| `--source NAME` | one source for the bars |
| `--json` | `ott_scan_cip/1`, `ott_scan_sip/1`, `ott_scan_swing/1`, `ott_scan_long/1` (`--json` saves no files and writes no events) |

### ott plan

```
ott plan SYMBOL [--source NAME] [--json]
```

One stock: OSA's day trade view (the SIP run on it) and its swing plan (TAM); `ott_plan/1`. For a coin use
`ott cip PAIR`.

### ott cone

```
ott cone SYMBOL [--buy P] [--t1 P] [--t2 P] [--t3 P] [--stop P] [--atr-pct N] [--score N] [--model F [--calibration F]] [--day YYYY-MM-DD --at HH:MM] [--source NAME] [--json]
```

OSA's SIP forecast cone: the price range 5 to 60 minutes out from the last closed 5 minute bar, the odds it is
higher, the worst dip to expect. It runs between 4:00 and 20:00 ET (use `--day` and `--at` for a past moment).

| Option | What it does |
|---|---|
| `--buy P` | the entry price |
| `--t1 P` `--t2 P` `--t3 P` | the sell targets |
| `--stop P` | the stop |
| `--atr-pct N` | the ATR as a percent of price, in place of the measured one |
| `--score N` | the SIP score to use |
| `--model F` | an osa_prod fitted model: the odds Sell 1 comes before the stop |
| `--calibration F` | the model's calibration file |
| `--day YYYY-MM-DD` `--at HH:MM` | a past moment (US Eastern) |
| `--source NAME` | one source for the bars |
| `--json` | the answer as JSON |

### ott patterns

```
ott patterns SYMBOL [--day YYYY-MM-DD --at HH:MM] [--tf 1m,5m,15m] [--lookback N|--all] [--patterns-dir DIR] [--general-rules] [--no-daily] [--source NAME] [--json]
```

OSA's candlestick and chart patterns on the 1, 5 and 15 minute bars and the daily bars, each with its stop, target
and back test verdict (EDGE, NEUTRAL, UNTESTED), and OSA's candle checks.

| Option | What it does |
|---|---|
| `--day D` `--at HH:MM` | a past moment |
| `--tf 1m,5m,15m` | the time frames |
| `--lookback N` | how many recent bars to search (default 3) |
| `--all` | search every bar |
| `--patterns-dir DIR` | an osa_prod patterns folder for the back test verdicts |
| `--general-rules` | OSA's general rules in place of the symbol's own |
| `--no-daily` | leave out the daily bars |
| `--source NAME` | one source |
| `--json` | the answer as JSON |

### ott options

```
ott options SYMBOL [--days N] [--expiries N] [--strikes N] [--chain] [--source NAME] [--json]
```

OOA's options plan: the flow read and who is buying, the history and today's session, short interest, the
near-the-money chain with IV and delta, the lean, and defined risk ideas priced at the bid and ask. Read only.

| Option | What it does |
|---|---|
| `--days N` | the longest expiry to read, in days (default 45; the ideas use the same limit) |
| `--expiries N` | how many expiries |
| `--strikes N` | how many strikes each side of the money |
| `--chain` | add the whole chain (the chain and vol surface windows use it) |
| `--source NAME` | one source |
| `--json` | the answer as JSON |

### ott news

```
ott news [SYMBOL ...] [--hours N] [--limit N] [--hot] [--all] [--source NAME] [--json]
```

The latest headlines about each stock rated by OSA's news rules (explode, up_lot, up_little, down_little, down_lot,
dumped), with the rule, its confidence and the catalyst tags. With no symbol: the watch list and holdings.

| Option | What it does |
|---|---|
| `--hours N` | how far back (default 48) |
| `--limit N` | how many headlines a symbol (default 20) |
| `--hot` | only what passes OSA's hot list test |
| `--all` | add the headlines that only mention the company |
| `--source NAME` | one news source |
| `--json` | `ott_news` |

## Watch lists, the manager and alerts

See [Manager and alerts](manager-and-alerts.html).

### ott watchlist

```
ott watchlist [--list NAME] [--quotes] [--json]
ott watchlist add|rm SYMBOL... [--list NAME]
ott watchlist lists
ott watchlist delete --list NAME
```

`default` is `<data>/watchlist.txt` (the one the watchers, the feeds and `ott news` read); the others are
`<data>/watchlists/NAME.txt`.

| Option | What it does |
|---|---|
| `--list NAME` | the list (default `default`) |
| `--quotes` | each symbol's last daily close, change and volume (network, read only) |
| `--source NAME` | with `--quotes`: one source |
| `--json` | `ott_watchlist/1`, `ott_watchlists/1` |

### ott watch

```
ott watch gainers [--crypto] | prices | news | positions | earnings | wash | halts | options [--symbol S] [--events FILE]
```

One of the manager's watchers by hand. Without `--events` it prints what it finds.

| Option | What it does |
|---|---|
| `--crypto` | gainers: Coinbase's USD pairs in place of the Nasdaq screen |
| `--symbol S` | options: one stock, any time |
| `--events FILE` | write manager events in place of printing |
| `--source NAME` | one source |

### ott manager

```
ott manager start | ensure | stop [--force] | status [--json] | run
ott manager run-now JOB | pause JOB | resume JOB | reload | test [low|normal|high|urgent]
ott manager jobs | init | service systemd|cron|windows
```

| Subcommand | What it does |
|---|---|
| `start` | start the manager in the background (output to `<data>/logs/manager.log`) |
| `ensure` | start it only when it is not running (for cron and Task Scheduler) |
| `stop` | ask it to stop |
| `status` | running or not, the market session, each job, the channels, the open problems (exit 3 when not running) |
| `run` | run it in this terminal (Ctrl-C stops it) |
| `run-now JOB`, `pause JOB`, `resume JOB`, `reload` | commands to the running manager |
| `test [PRIORITY]` | a test alert through every channel that is set up |
| `jobs` | the jobs and their schedules |
| `init` | write manager.json, alerts.json and watch.json with the built-in values |
| `service systemd\|cron\|windows` | print a systemd user unit, a crontab line or the Task Scheduler commands (nothing is installed) |

| Option | What it does |
|---|---|
| `--force` | stop: end the process when it has not stopped in 15 s |
| `--json` | status: as JSON |

It also takes the keys unlock options, to read the Pushover and SMTP keys in the background.

### ott alerts

```
ott alerts list [--day YYYY-MM-DD] [--all] [--limit N] [--json]
ott alerts follow
ott alerts rules [--json]
ott alerts rule set NAME [--channels C1,C2] [--min-priority P] [--kinds K1,K2] [--symbols S1,S2] [--cooldown M|default] [--enabled yes|no]
ott alerts rule enable|disable|rm NAME
ott alerts mute WHAT | unmute WHAT
ott alerts test [PRIORITY]
```

The manager's event log and alert rules.

| Option | What it does |
|---|---|
| `--day D` | list: the day (default today) |
| `--all` | list: add the low events that were not sent |
| `--limit N` | list: how many |
| `--json` | list: `ott_events/1`; rules: `ott_alert_rules/1` |
| `--channels C1,C2` | rule set: desktop, pushover, ntfy, email, text (a new rule needs it) |
| `--min-priority P` | rule set: low, normal, high or urgent |
| `--kinds K1,K2` | rule set: the event kinds (`--kinds=`: every kind) |
| `--symbols S1,S2` | rule set: the symbols (`--symbols=`: every symbol) |
| `--cooldown M\|default` | rule set: minutes between repeats, or the settings' cooldown |
| `--enabled yes\|no` | rule set: on or off |

## Brokers

### ott broker

```
ott broker list [--json]
ott broker account|positions BROKER [--mode paper|live] [--json]
ott broker orders BROKER [--all] [--mode paper|live] [--json]
ott broker fills BROKER [--mode paper|live] [--from D] [--to D] [--out FILE] [--account NAME] [--no-positions]
ott broker pnl BROKER [--mode paper|live] [--year Y] [--from D] [--csv FILE] [--json]
ott broker watchlist BROKER --name NAME --symbols A,B,... [--mode paper|live] [--yes]
ott broker order BROKER --symbol S --side buy|sell --qty N [--type market|limit|stop|stop_limit] [--limit P] [--stop P] [--asset stock|option|crypto_spot|crypto_future] [--intent open|close] [--risk-stop P] [--price P] [--tif day|gtc|ioc|fok] [--extended] [--legs SYM:buy:open,SYM:sell:open] [--leverage X] [--class bracket|oco --take-profit P --stop-loss P] [--trail-percent P|--trail-price P] [--client-id ID] [--override-limits "REASON"] [--preview|--yes] [--json]
ott broker cancel BROKER ID --yes
ott broker replace BROKER ID [--qty N] [--limit P] [--stop P] --yes
ott broker enable|disable BROKER --mode paper|live --asset A [--confirm "LIVE BROKER ASSET"]
ott broker risk [--mode paper|live] [--json]
ott broker risk set KEY=VALUE ... --mode paper|live
ott broker log [DAY] [--json]
ott broker halt [BROKER|all] [--mode live|paper|all]
```

The broker accounts (alpaca, schwab, webull, coinbase). Every order passes a switch per broker, mode and asset (all
off at first), the risk gate and `--yes`. `halt` is the kill switch: every switch off at once, no confirmation.
Full details: [Brokers](brokers.html). Not financial advice.

| Option | What it does |
|---|---|
| `--mode paper\|live` | the account (default paper where the broker has one, else live) |
| `--symbol S` | the stock, OCC option or crypto product |
| `--side buy\|sell` | the side (a combo: buy for a debit, sell for a credit) |
| `--qty N` | shares, contracts or coins |
| `--type T` | market, limit, stop, stop_limit (or trailing_stop) |
| `--limit P` | the limit price |
| `--stop P` | the stop price |
| `--asset A` | stock, option, crypto_spot, crypto_future (short has its own switch) |
| `--intent open\|close` | opening or closing; a closing order passes the gate's limits |
| `--risk-stop P` | the planned stop the gate uses to size the loss (required by default) |
| `--price P` | the quote the gate uses for an exit |
| `--tif day\|gtc\|ioc\|fok` | time in force |
| `--extended` | allow extended hours |
| `--legs ...` | a multi-leg option order: `SYMBOL:buy\|sell[:open\|close[:ratio]],...` |
| `--leverage X` | a crypto future's leverage |
| `--class bracket\|oco` | a bracket (entry plus exits) or an OCO exit pair |
| `--take-profit P` `--stop-loss P` | the bracket's or OCO's exits |
| `--trail-percent P` `--trail-price P` | a trailing stop |
| `--override-limits "REASON"` | send this one order (or a replace) past `max_orders_minute` and `max_orders_day`; the reason is logged, every other rule still holds |
| `--client-id ID` | your own order id (default: a new one) |
| `--all` | orders: recent orders of every status |
| `--from D` `--to D` | fills, pnl: the history to read (default from January 1 of the year before; Webull only for now) |
| `--out FILE` `--account NAME` | fills: write trades.csv rows for `ott tax import` (account: the broker's name) |
| `--no-positions` | fills: no opening lots for shares held from before --from |
| `--year Y` `--csv FILE` | pnl: the year; write the P&L rows as CSV |
| `--confirm "LIVE BROKER ASSET"` | enable a live switch: the typed confirmation |
| `--recorded FILE` | answer every request from a recorded answers file (no network, no key; the tests) |
| `--preview` | show the request and the gate's answer; send nothing |
| `--yes` | send it when the switch and the gate pass |
| `--json` | the answer as JSON |

```
ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --risk-stop 11.40 --preview
```

## Keys and settings

### ott keys

```
ott keys init | list | info | path
ott keys set NAME [--fields username,password,...]
ott keys set NAME --from-cdp FILE
ott keys check [NAME...]
ott keys rm NAME [--yes]
ott keys drsecrets [status|list]
ott keys smartcard add [--smartcard-cert-id ID] [--smartcard-slot N] [--smartcard-provider MODULE]
ott keys kms setup --provider aws|gcp|azure|vault|command [--key-id ID | --key NAME | --vault NAME --secret NAME | --kv-path PATH [--field F] | --unlock-command "PROGRAM ARGS"] [--region R] [--profile P] [--tool PATH]
ott keys kms status | test | remove [--yes] | providers
```

The API key database (an EPDB file, `<data>/keys/ott_keys.ehd`). OTT never prints, logs or writes a key's value.
Every key is encrypted.
See [Keys](keys.html).

| Subcommand | What it does |
|---|---|
| `init` | make the database (the folder mode 700) |
| `set NAME` | add a key or change its fields, asked with no echo |
| `set NAME --from-cdp FILE` | a Coinbase CDP key file (JSON `name`, `privateKey`): the key name as the username and the multi-line PEM as the password; delete the file afterwards |
| `list` | the key names |
| `check [NAME...]` | whether each key's username and password are set (exit 3 when one is missing) |
| `rm NAME` | remove a key, after a confirmation |
| `info`, `path` | the database's format, key count and users; its path |
| `smartcard add` | give the smart card in the reader access to the database (unlocked as usual) |
| `kms setup` | keep the database password with AWS KMS, Google Cloud KMS, Azure Key Vault, HashiCorp Vault or a command, and unlock through it (optional; the default is the password, no other service) |
| `kms status\|test\|remove\|providers` | the saved provider; unlock through it and count the keys; remove it; the providers |
| `drsecrets [status\|list]` | the drsecrets copy's settings and record titles (never values); the copy is unlocked by the master key file that `keys/drsecrets.json` names (`master_key`, handed to `epdb_auth_tool --key`) |

| Option | What it does |
|---|---|
| `--fields username,password,...` | set: the fields to ask for (username, password, account-information, website-link, notes) |
| `--yes` | rm: without asking |
| the unlock options | `--keys-db`, `--key-file`, `--password-file`, `--rsa-key`, `--rsa-passphrase-file`, `--epdb-auth-tool` (above) |
| `--smartcard`, `--smartcard-slot N`, `--smartcard-cert-id ID`, `--smartcard-provider MODULE` | unlock with a PKCS#11 smart card or token (the PIN asked with no echo); with `smartcard add`, which card to give access |
| `--unlock-command "PROGRAM ARGS"` | the password is the command's first line of output (no shell); with `kms setup --provider command`, saved |
| `--no-kms` | ask for the password even when `kms setup` saved a provider |
| `--provider aws\|gcp\|azure\|vault\|command` | kms setup: where the password is kept |
| `--key-id ID` | kms setup aws: the KMS key (id, ARN or alias/NAME) |
| `--key NAME` | kms setup gcp: `projects/P/locations/L/keyRings/R/cryptoKeys/K` |
| `--region R`, `--profile P` | kms setup aws: the AWS CLI's region and profile |
| `--vault NAME`, `--secret NAME` | kms setup azure: the Key Vault and the secret's name |
| `--kv-path PATH`, `--field F` | kms setup vault: the KV path and field (default `password`) |
| `--tool PATH` | kms setup: the provider's command line tool when it is not on the PATH |

```
ott keys init
ott keys set alpaca_paper
ott keys check alpaca_paper finnhub
```

### ott settings

```
ott settings [list] [--json]
ott settings show NAME [--at STAMP] [--json]
ott settings set NAME --file FILE
ott settings history NAME [--json]
ott settings diff NAME STAMP [--json]
ott settings restore NAME STAMP
```

The settings files: account, manager, alerts, watch, tax_profile, sources, watchlist, borrow, launcher. Each is checked
by the loader that reads it before it is saved; the version before is kept in `<data>/settings_history/NAME/`.
See [Configuration](config.html).

| Option | What it does |
|---|---|
| `--file FILE` | set: the new contents |
| `--at STAMP` | show: an older version (a stamp from `history`) |
| `--json` | `ott_settings/1`, `ott_setting/1`, `ott_setting_history/1`, `ott_setting_diff/1` |

## Taxes

### ott tax

```
ott tax import FILE.csv [--replace]
ott tax lots [--all] [--symbol S]
ott tax report [--year Y] [--account A]
ott tax estimate [--year Y]
ott tax harvest [--mode st|all|amount] [--amount N]
ott tax wash SYMBOL | wash --all [--events FILE]
ott tax methods SYMBOL QTY --price P [--account A]
ott tax 8949 [--year Y] [--out FILE]
ott tax profile [--status S --other-income N --state-rate R ...]
ott tax import-chase FILE.csv [--account chase|chase_ira] [--kind activity|realized] [--replace] [--ira]
ott tax pnl [--year Y] [--by-account] [--ira] [--csv FILE] [--json]
ott tax harvest --rank eps [--target-net -3000] [--eps FILE] [--eps-value SYM=X,...] [--fetch-eps] [--missing-first] [--include-gains] [--json]
```

Lots and gains, wash sales, the year's estimate, loss harvesting, the wash sale guard and Form 8949 rows. Planning
estimates, not tax advice. See [Taxes](taxes.html).

| Option | What it does |
|---|---|
| `--replace` | import: start the trades file over |
| `--all` | lots: add the closed lots; wash: every recent loss's window |
| `--symbol S` | lots: one symbol |
| `--year Y` | the tax year |
| `--account A` | one account |
| `--mode st\|all\|amount` `--amount N` | harvest: what to offset |
| `--out FILE` | 8949: the CSV to write |
| `--events FILE` | wash --all: as manager events |
| `--virtual` | add the virtual trader's fills (a what-if) |
| `--trades FILE` `--tables FILE` | another trades file or tax tables file |
| `--date YYYY-MM-DD` | the day (default today) |
| `--prices FILE` `--price SYM=P,SYM=P` `--fetch` | prices for the open lots |
| `--method fifo\|lifo\|hifo\|lofo` | the lot method |
| `--status single\|mfj\|mfs\|hoh` | the filing status |
| `--other-income N` `--qualified-dividends N` | profile: income outside OTT |
| `--other-st N` `--other-lt N` | profile: gains outside OTT |
| `--st-carryforward N` `--lt-carryforward N` | profile: losses carried in |
| `--investment-income N` | profile: for the NIIT |
| `--itemized N` | profile: itemized deductions (-1: the standard deduction) |
| `--state-rate R` | profile: the state rate (0.05) |
| `--account NAME` `--kind activity\|realized` | import-chase: the account the file is for (chase, chase_ira), and the file's kind when its header is not recognized |
| `--ira` | import-chase: mark the account as an IRA (put it last); pnl: show the IRA accounts' rows too, apart |
| `--by-account` `--csv FILE` | pnl: one row per ticker and account; write the rows as CSV |
| `--rank eps` `--target-net N` | harvest: sell or trim from the weakest EPS until the year's net realized is N (default -3000) |
| `--eps FILE` `--eps-value SYM=X,...` `--fetch-eps` | harvest --rank eps: the EPS (`symbol,eps` lines; by hand; the latest fiscal year's from SEC EDGAR) |
| `--missing-first` `--include-gains` | harvest --rank eps: positions with no EPS first; sell positions at a gain too |
| `--ira roth,ira` | profile: accounts where a buy makes a loss permanent |
| `--crypto-wash on\|off` | profile: apply the wash sale rule to spot crypto |
| `--json` | the tax answers (`ott_tax_lots/1`, `ott_tax_report/1`, ...) |

## Utilities

### ott util

```
ott util --list [--json]
ott util NAME [--INPUT VALUE ...] [--tsv|--json]
ott util NAME --help
ott util -i [NAME]
```

The standalone calculators: no account, no data folder, no network. `--tsv` prints the result only, tab separated;
`-i` is interactive. See [Utilities](utilities.html).

| Utility | Inputs |
|---|---|
| `average_down` | `--held --avg --add --price [--target]` |
| `price_targets` | `--price --shares [--tp "3 5 7 10"] [--sl "3 5 7"]` |
| `day_trade_targets` | `--price` |
| `percent_change` | `--start --end` |
| `pl_return` | `--buy --shares --sell` |
| `position_size` | `--account --risk --entry --stop [--multiplier 100] [--decimals 8]` |
| `reward_risk` | `--entry --stop --targets "P P"` |
| `short_pl` | `--short --cover --shares [--rate] [--days]` |
| `fees` | `--price --shares [--commission] [--per-share] [--sec-rate] [--taf] [--taf-cap] [--fee-pct]` |
| `option` | `--spot --strike --days [--vol] [--rate] [--yield] [--right call\|put] [--price]` |
| `payoff` | `--legs "buy call 100 2.50, sell call 110 1.00"` |
| `expected_move` | `--price --iv --days` |
| `margin` | `--price --shares [--side long\|short] [--initial] [--maintenance]` |
| `futures` | `--entry --leverage --qty [--side] [--maint-fraction] [--funding] [--hours] [--fee-pct]` |
| `compound` | `--start --rate --periods [--add]` |
| `dca` | `--buys "PRICE:AMOUNT ..." [--price]` |
| `wash_sale` | `--date YYYY-MM-DD` |

### ott-utils

```
ott-utils NAME [--INPUT VALUE ...] [--tsv|--json]
ott-utils NAME --help
ott-utils -i [NAME]
```

The same calculators as their own program, with no DataReel, no data folder, no keys and no network: you can copy
it to any computer on its own (`ott-utils.exe` on Windows).

## Exit codes

| Code | Meaning |
|---|---|
| 0 | success |
| 1 | a usage or data error, or an order the engine would reject (`ott broker`: a broker or network error) |
| 2 | a replay saw an invariant violation (`ott broker`: a bad command) |
| 3 | an order or cancel was not confirmed; `ott keys check` found a missing key; `ott manager status` found it not running; `ott broker` refused (a switch, the gate) |

## The --json schemas

The windows run `ott ... --json` and draw the answer, so the windows and the command line always agree.

| Schema | From |
|---|---|
| `ott_positions/1` | `positions --json` (`stock` and `crypto` accounts) |
| `ott_orders/1`, `ott_preview/1` | `order list --json`, `order ... --preview --json` |
| `ott_journal/1` | `journal --json` |
| `ott_bars/1`, `ott_table/1` | `chart --json`, `fetch bars --json`; the other `fetch` tables |
| `ott_trades/1` | `trades --json` |
| `ott_scan_sip/1`, `ott_scan_swing/1`, `ott_scan_long/1`, `ott_scan_cip/1`, `ott_plan/1` | the scans and plans |
| `ott_news` | `news --json` |
| `ott_watchlist/1`, `ott_watchlists/1` | `watchlist --json` |
| `ott_price_alerts/1` | `alert list --json` |
| `ott_events/1`, `ott_alert_rules/1` | `alerts list --json`, `alerts rules --json` |
| `ott_settings/1`, `ott_setting/1`, `ott_setting_history/1`, `ott_setting_diff/1` | `settings ... --json` |
| `ott_utils/1`, `ott_util/1` | `util --list --json`, `util NAME ... --json` |
| `ott_scoreboard/1`, `ott_replay/1` | `review scoreboard --json`, `replay --json` |
| `ott_compare/1` | `compare --json` |
| `ott_feed_status/1` | `feed status --json` |
| `ott_broker_list/1` | `broker list --json` |
| `ott_tax_lots/1`, `ott_tax_report/1`, `ott_tax_estimate/1`, `ott_tax_harvest/1`, `ott_tax_wash/1` | `tax ... --json` |
