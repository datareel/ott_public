---
title: Market data
description: Where OTT's prices come from and how to read them - the quote store, quotes, charts, screens, option chains and pricing, the free data sources and ott fetch.
group: Data
---
OTT works from two kinds of market data:

- **The quote store** (`<data>/store`): quotes with a time, for stocks, crypto pairs and options. `ott quote`,
  `ott chart`, `ott screen`, `ott chain`, `ott price`, the virtual fills and the price alerts all read it. You fill it
  with `ott data import` (a CSV file), with the [real time feeds](feeds.html), or by reading the store another
  program keeps (`--db`).
- **The data sources**: free and keyed web services that `ott fetch` reads on demand (daily and intraday bars, option
  chains, short volume and short interest, filings, rates, economic calendars, coins, news). Bars are kept in a local
  bar cache. The scans, the plans and the tax tools read the same sources.

Everything on this page is read only: nothing here sends an order.

## The data folder

Every command works in one data folder:

| How | The folder |
|---|---|
| `--data-dir DIR` on the command | `DIR` |
| `OTT_DATA` set in the environment | `$OTT_DATA` |
| neither | `ott_data` in your home folder (`~/ott_data`; Windows: `%USERPROFILE%\ott_data`) |

Options may come before the command (`ott --data-dir DIR quote SPY`) or after it.

```linux
export OTT_DATA=~/ott_test
ott data span
ott --data-dir ~/ott_test quote SPY
```
```windows
$env:OTT_DATA = "$HOME\ott_test"
ott data span
ott --data-dir "$HOME\ott_test" quote SPY
```

What the market data commands keep there:

| Path | What it holds |
|---|---|
| `<data>/store/` | the quote store (DataReel 7.5, OOA's format) |
| `<data>/cache/bars/` | the bar cache: every bar `ott fetch bars` was answered |
| `<data>/sources/` | your changes to the data sources' settings (`NAME.json`) and their order (`order.json`) |
| `<data>/watchlist.txt` | the watch list (one symbol a line, `#` comments): the data jobs and the feeds follow it |
| `<data>/ref/`, `<data>/jobs/` | the standalone data jobs' files and state |
| `<data>/feed/status.json` | the real time feeds' state ([Real time feeds](feeds.html)) |

> **Note:** OTT never writes inside a folder named `osa_data`, `oca_data` or `ooa_data`. A `--data-dir` or `--db`
> inside one of them stops the command with "... is inside ooa_data: OTT keeps its own data folder".

### Reading another store: --db

`--db DIR` reads quotes from another quote store in place of `<data>/store`, read only. Use it to look at the store
a node running OSA, OCA or OOA already keeps, or a second test store, without copying it:

```console
$ ott --db /path/of/another/store quote SPY
$ ott --db /path/of/another/store chain SPY --exp 2026-12-18
```

Your virtual account, orders and settings stay in your own data folder.

## Standalone or on a shared node

OTT can run in two ways:

| Node | Where quotes come from | Switch |
|---|---|---|
| a shared node (OSA, OCA or OOA run there) | their data, read where it is (`--db`), so no feed is paid for twice | none (the default) |
| a standalone node (OTT alone) | OTT's own data jobs, feeds and sources | `OTT_STANDALONE=1` |

On a shared node `ott jobs run` and `ott jobs due` refuse to run: the other programs already fetch the data. On a
standalone node they fill `<data>/ref/` and the bar cache (see [The standalone data jobs](#the-standalone-data-jobs)
below). `ott fetch` works on either.

## The quote store

### Times and --at

The store has a "now": the time of its last record. `ott quote`, `ott chart`, `ott screen`, `ott chain` and `ott price`
read the store as of that moment unless you give `--at TIME`. A TIME is any of:

| Form | Example | Meaning |
|---|---|---|
| Eastern ISO text | `2026-12-08T09:30:00` or `2026-12-08T09:30` | New York time |
| UTC ISO text | `2026-12-08T14:30:00Z` | UTC |
| a date | `2026-12-08` | that day's start (midnight Eastern), so the answer is the day before's last record |
| integer nanoseconds | `1796740200000000000` | UTC, since 1970 |

`--at` answers with the last record **at or before** that moment, so a quote can be older than the time you asked for
(the output always shows the record's own time).

### Test data: ott data synth

`ott data synth` writes seeded **synthetic** quotes (test data, not market data): an underlying's price every few
minutes over the session and option quotes around it. The same seed always gives the same file.

| Option | Default | What |
|---|---|---|
| `--out FILE.csv` | (required) | the file to write |
| `--underlying SYM` | `SYN` | the symbol |
| `--spot P` | `100` | the starting price |
| `--vol V` | `0.3` | the volatility (0.3 = 30% a year) |
| `--days N` | `5` | the number of trading days |
| `--start DATE` | `2026-12-07` | the first day |
| `--expiries D,D` | `2026-12-11,2026-12-18` | the option expiries |
| `--strikes K,K` | a few around the spot | the option strikes |
| `--seed N` | `1` | the random seed |

### Loading quotes: ott data import

`ott data import --csv FILE` adds a quotes CSV to the store (`--db DIR` to load another store). `ott data span` (or
`ott data` alone) prints the store's first and last time and its record count.

The CSV format is OOA's: a header line, then one record a line. `kind` is `U` (an underlying: a stock, ETF, index or
crypto pair) or `O` (an option, by its OCC symbol). `time` is Eastern ISO text or integer nanoseconds UTC. An empty
field is unknown. Lines starting with `#` are comments.

```
time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest
2026-12-08T23:00:00,U,BTC-USD,89990,90010,90000,,,,
2026-12-09T09:30:00,U,AAPL,195.10,195.14,195.12,300,200,1500,
2026-12-09T09:30:00,O,AAPL261218C00200000,1.10,1.16,1.12,40,25,310,5200
```

This is how you bring in your own history: write your quotes in this format and import them.

## Quotes, charts and screens

| Command | What it prints |
|---|---|
| `ott quote SYMBOL...` | the last quote of each stock, crypto pair (`BTC-USD`) or OCC option: time, last, and bid / ask (options: sizes, volume, open interest) |
| `ott chart SYMBOL [--1m\|--5m\|--15m\|--30m\|--1h\|--4h\|--1d] [--bars N] [--height H] [--json]` | the bars built from the store's prints as a text chart (default `--5m`, 60 bars, 12 rows high) |
| `ott screen gainers\|losers [--limit N] [--min-price P]` | every underlying's last print against its previous close (or the day's first print when there is no earlier day); default 20 rows |

All three take `--at TIME`. Symbols are not case sensitive (`ott quote btc-usd` works).

In the chart, `|` is a bar's range (high to low) and `o` its close; the two numbers on the left are the chart's top
and bottom. The last line is the last bar's open, high, low and close and how many prints it was built from. A bar
from the store's records has as many prints as the store has records in it, so a store with a record every few
minutes makes short `--1m` bars.

{{example 10-quotes-charts}}

What it shows: two stocks in one store (780 records), the quote at the store's "now" and at an earlier moment (the
11:40 print is the last at or before 12:00), an hourly chart, the daily bars as JSON, and the screens. The losers
screen with `--min-price 550` keeps only underlyings priced at 550 or more.

## Option chains and pricing

### OCC symbols

An option is named by its OCC symbol: the root, the expiry as `YYMMDD`, `C` or `P`, and the strike times 1,000 in
eight digits.

| Symbol | Means |
|---|---|
| `SPY261218C00600000` | SPY, 2026-12-18, call, strike 600 |
| `AAPL270115P00187500` | AAPL, 2027-01-15, put, strike 187.50 |

`ott quote` and `ott price` take the symbol in this form, in upper or lower case.

### ott chain

`ott chain TICKER [--exp YYYY-MM-DD] [--rate R] [--at TIME]` prints the chain from the store, expiry by expiry and
strike by strike: each side's bid and ask, its implied volatility and its delta (Black-Scholes on the mid, rate `R`,
default 0.04). Without `--exp` every expiry in the store is shown. A `-` means no two-sided quote to work from.

### ott price

`ott price OCC [--spot S] [--vol V] [--rate R] [--yield Q] [--at TIME]` prices one contract two ways:

- **Black-Scholes** (European exercise).
- **The binomial tree** (Leisen-Reimer), American when the contract is (US equity options are), European otherwise.

Each line gives the price and the Greeks: delta, gamma, theta per day, vega per volatility point, and rho per rate
point. The inputs, and where each came from, are on the second line:

| Input | From |
|---|---|
| spot | `--spot`, else the underlying's last price in the store (without either the command asks for `--spot`) |
| vol | `--vol` (0.25 = 25%), else the volatility implied by the quote's mid, else 30% with a note to give `--vol` |
| rate | `--rate`, default 0.04 |
| yield | `--yield` (the dividend yield), default 0 |

An expired contract (at `--at`) is refused. The binomial price can be higher than Black-Scholes for an American put
or for a call on a stock that pays a dividend: that is the value of exercising early.

{{example 11-chains-pricing}}

Reading it: with the store's own spot and the vol implied by the quote, the model price sits at the quote's mid
(5.855 between 5.74 and 5.97). With `--spot 595 --vol 0.25` you ask "what if": the call is worth 7.31. The put with a
1.3% dividend yield shows the American binomial price above Black-Scholes.

## JSON output

These market data commands print JSON with `--json`, for scripts and the windows:

| Command | Schema |
|---|---|
| `ott chart SYMBOL --json` | `ott_bars/1`: `{"schema", "symbol", "interval", "source": "store", "bars": [[time, open, high, low, close, prints], ...]}`, time in seconds UTC |
| `ott fetch bars SYMBOL --json` | `ott_bars/1`, the same shape, `source` the source that answered, the last field the volume |
| `ott fetch symbols\|filings\|short-volume\|...  --json` | `ott_table/1`: `{"schema", "table", "source", "columns", "rows"}` |
| `ott feed status --json` | `ott_feed_status/1` ([Real time feeds](feeds.html)) |

`ott quote`, `ott screen`, `ott chain` and `ott price` print text only. `ott fetch products`, `book` and
`fear-greed` print tab-separated rows only.

## The data sources

### What is there

Free sources come first in every fallback order, keyed ones last. Every request is a read (GET; FINRA's query API
takes its filters in a read-only POST) over HTTPS with the certificate and host name checked, through one polite
layer: a minimum gap between two requests to the same source, retries with a doubling back-off on a network error,
429 or 5xx, and `Retry-After` honored.

The limits and terms below are as each provider states them for its free plan (12/2026). They are also in each
source's settings (`ott sources show NAME`: `limits`, `terms`). The terms are personal use for nearly every one: OTT
reads for the person running it and redistributes nothing.

| Source | What it gives | Key | Free plan limits | Terms |
|---|---|---|---|---|
| coinbase | crypto candles (`BTC-USD`), 1m to 1d | none | about 10 requests a second; 300 candles a request | market data for your own use |
| coinbase_market | every product's 24 hour snapshot, a pair's order book | none | about 10 requests a second | market data for your own use |
| alternative_me | the crypto Fear & Greed index | none | 60 requests a minute; changes once a day | free; credit alternative.me |
| nasdaq_trader | the listed symbols, ETF and test issue flags | none | no stated limit; changes once a night | information only |
| nasdaq_screener | every listed stock's last sale, change, volume, market cap, sector | none | no stated limit; one request answers every stock | personal, non-commercial; no redistribution |
| sec_edgar | the ticker / CIK list, filings, XBRL company facts | none, but a User-Agent with your name and e-mail is required | 10 requests a second | SEC fair access policy |
| finra | Reg SHO daily short sale volume | none | one file a trading day (after 6 PM ET) | your own use, credit FINRA |
| finra_short_interest | consolidated short interest, twice a month | none | 5,000 rows a request | your own use, credit FINRA |
| treasury | the daily par yield curve | none | no stated limit | public domain |
| yfinance | stock and ETF bars; an option chain (no Greeks) | none | unofficial; limited by IP with no stated number | personal use only |
| yahoo_news | a stock's RSS headlines | none | a few times an hour a symbol | personal, non-commercial |
| kraken | crypto candles (the latest 720) | none | about 1 request a second | market data for your own use |
| coingecko | coin markets: price, change, volume, market cap, rank | optional `coingecko` | no key: 5 to 15 a minute; demo key: 30 a minute | attribution required |
| bls | CPI, payrolls, unemployment, PPI series | optional `bls` | no key: 25 queries a day; key: 500 a day | public domain; cite BLS |
| fed_fomc | the FOMC meetings and minutes days | none | once a day at most | public domain |
| bea | the release schedule; NIPA tables | `bea` for tables | 100 requests a minute | public domain; BEA API terms |
| census | the economic indicator calendar; time series | `census` for series | a key is required for series | public domain; credit line required |
| rss | Nasdaq trade halts, SEC and Fed press releases, PR Newswire, any RSS / Atom URL | none | a few times an hour a feed | each publisher's terms |
| alpaca | stock bars from the IEX feed | `alpaca_paper` | 200 requests a minute | personal use; no redistribution |
| fred | economic series (DGS10, CPIAUCSL, FEDFUNDS) | `fred` | 120 requests a minute | cite FRED |
| finnhub | the earnings calendar, company news | `finnhub` | 60 calls a minute | personal, non-commercial |
| tiingo | daily and intraday bars, news | `tiingo` | 50 an hour, 1,000 a day | personal use; no redistribution |
| twelvedata | stock and crypto bars | `twelvedata` | 8 a minute, 800 a day | personal, non-commercial |
| massive | stock and crypto bars, news | `massive` | 5 calls a minute, 2 years | personal, non-commercial |
| fmp | daily bars, the earnings calendar | `fmp` | 250 calls a day | personal use; no redistribution |
| alphavantage | daily bars (the latest 100 days), earnings, news | `alphavantage` | 25 requests a day | personal use |
| cboe | delayed option quotes with IV and Greeks | none | **off by default**: answers browsers only (12/2026) | personal, non-commercial |
| stooq | daily bars | none | **off by default**: asks for a browser check (12/2026) | personal use |

A keyed source reads its key from [the key database](keys.html) only when it sends a request; without the key it is
skipped with the reason and the next source in the order answers. The gap OTT keeps between two requests is in
`ott sources list` ("one request every N ms").

### ott sources

| Command | What it does |
|---|---|
| `ott sources list` | every source: its kind (free, keyed, bridge), what it gives, its assets, its request gap and retries, its key; `(off)` when turned off |
| `ott sources show NAME` | one source's whole settings as JSON, with its `limits` and `terms` |
| `ott sources order [CAPABILITY]` | the fallback order of each capability (`bars_daily`, `bars_intraday`, `option_chain`, `news`, ...) |
| `ott sources order CAPABILITY --set A,B` | put these sources first for that capability (`<data>/sources/order.json`); the rest follow in the built-in order |
| `ott sources order CAPABILITY --reset` | back to the built-in order |
| `ott sources test [NAME...]` | one small live request to each source named (default: every source that is on) |

Everything but `test` works offline:

{{example 12-sources-offline}}

`ott sources test` needs the network; a keyed source needs its key. Illustrative output (yours differs):

```console
$ ott sources test coinbase finra sec_edgar
coinbase  ok    server time 2026-12-08T19:03:48.004Z
finra  ok    SPY 2026-12-07 short 4021906.644677 of 11562023.472726
sec_edgar  FAIL  SEC asks for a User-Agent with your name and e-mail: set "user_agent": ... in <data>/sources/sec_edgar.json
```

It exits 1 when any source fails.

### Changing a source's settings

Write `<data>/sources/NAME.json` with only the settings to change:

```
{"enabled": false}
{"min_interval_ms": 2000, "retries": 5}
{"user_agent": "<your name> <your e-mail address>"}
```

The settings: `enabled`, `min_interval_ms`, `retries`, `backoff_ms`, `timeout_s`, `user_agent`, `base_url`, `key` (the
key database record), `caps`, `assets`, `title`, `docs`, `limits`, `terms`. Keys starting with `_` are comments.

> **Note:** SEC EDGAR sends no request until it has a User-Agent with your name and an e-mail address: put it in
> `<data>/sources/sec_edgar.json` as above, or store it as the `sec_edgar` key (password field) with
> `ott keys set sec_edgar`.

A source answers only the symbols of its assets: crypto sources take `BASE-QUOTE` pairs (`BTC-USD`), stock sources
take tickers.

## ott fetch

`ott fetch` reads the sources in their fallback order and prints what the first one to answer gave. Every kind needs
the network; nothing is written but the bar cache. The rows go to standard output and a summary line (the source, the
row count, the sources tried and why they did not answer) to standard error, so a pipe gets only the data.

Common options: `--source NAME` asks that source only; `--json` prints JSON (see [JSON output](#json-output)); a keyed
source takes the key database's unlock options (`--key-file`, `--password-file`, `--rsa-key`; else the password is
asked with no echo; see [Keys](keys.html)).

### Bars and the bar cache

`ott fetch bars SYMBOL [--interval 1d] [--days N | --from D [--to D]] [--source NAME] [--refresh] [--no-cache]
[--format csv | --json]`

| Option | What |
|---|---|
| `--interval` | `1m`, `5m`, `15m`, `1h`, `6h` or `1d` (default `1d`); each source has its own subset |
| `--days N` | how far back (default 30 for daily bars, 2 for intraday) |
| `--from D --to D` | a date range (`YYYY-MM-DD`; `--to` defaults to now) |
| `--format csv` | `time,open,high,low,close,volume` lines in place of the table |
| `--refresh` | ask the sources even when the cache has the range |
| `--no-cache` | neither read nor write the cache |

Every bar answered is kept in `<data>/cache/bars/`. A range the cache already holds is answered with no request; a
range that reaches a bar still open (today's during the session) always asks again for its end. When every source
fails, the cached bars are shown and the summary says so.

```console
$ ott fetch bars SPY --days 7
$ ott fetch bars BTC-USD --interval 1h --days 2 --source coinbase
$ ott fetch bars AAPL --from 2026-01-02 --to 2026-06-30 --format csv > aapl.csv
$ ott fetch bars NVDA --interval 5m --days 1 --json
```

Illustrative output (the last two lines of the first command):

```console
2026-12-08                 722.79       725.82       719.36       724.33       17939721
SPY 1d: 6 bars from yfinance (6 fetched); tried: coinbase: not for SPY 1d
```

`ott review import-bars FILE` puts an `ott fetch bars --json` answer back in the cache (for a computer with no
network).

### Every other kind

| Command | What it prints | Sources |
|---|---|---|
| `ott fetch symbols` | every listed symbol | nasdaq_trader, sec_edgar |
| `ott fetch filings SYMBOL [--limit N]` | the company's recent SEC filings with links | sec_edgar |
| `ott fetch facts SYMBOL [--concept C]` | XBRL company facts: each concept's latest value, or one concept's history (`--concept Revenues`) | sec_edgar |
| `ott fetch short-volume [--date D] [--symbol S]` | FINRA's daily short sale volume (the latest file, up to 7 days back) | finra |
| `ott fetch short-interest SYMBOL [--from D]`, `ott fetch short-interest --date D` | consolidated short interest: shares short, the change, days to cover | finra_short_interest |
| `ott fetch rates [--year Y]` | the Treasury par yield curve | treasury |
| `ott fetch series ID [--limit N]` | a FRED series (`DGS10`, `CPIAUCSL`, `FEDFUNDS`) | fred (key) |
| `ott fetch bls ID [--from YYYY --to YYYY]` | a BLS series (`CUUR0000SA0`, `LNS14000000`) | bls |
| `ott fetch bea TABLE [--frequency Q] [--year LAST5]` | a BEA NIPA table (`T10101`) | bea (key) |
| `ott fetch census DATASET [--category C] [--data-type T] [--adjusted yes]` | a Census time series (`eits/marts`) | census (key) |
| `ott fetch fomc`, `bea-calendar`, `census-calendar` | the release calendars: day, time ET, importance | fed_fomc, bea, census |
| `ott fetch earnings [--from D --to D] [--symbol S]` | earnings dates | finnhub, fmp, alphavantage (keys) |
| `ott fetch news SYMBOL [--source yahoo_news\|finnhub\|tiingo\|massive\|alphavantage]` | a stock's latest headlines | yahoo_news free, the rest keyed |
| `ott fetch chain SYMBOL [--expiry D] [--source yfinance\|cboe]` | an option chain: bid, ask, last, volume, open interest, IV | yfinance (cboe off by default) |
| `ott fetch coins [--top N] [--vs usd]` | coin markets: price, 24 h change, volume, market cap, ATH | coingecko |
| `ott fetch rss --feed nasdaq_halts\|sec_press\|fed_press\|prnewswire`, `ott fetch rss --url URL [--symbol S]` | an RSS / Atom feed as headlines | rss |
| `ott fetch halts` | Nasdaq's trade halts and resumptions | rss |
| `ott fetch products [--quote USD]` | Coinbase's snapshot of every product (OCA's client) | coinbase_market |
| `ott fetch book PAIR` | a pair's order book summary | coinbase_market |
| `ott fetch fear-greed` | the crypto Fear & Greed index | alternative_me |

The tables are tab-separated with a heading line, so they work with `cut`, `sort` and a spreadsheet:

```console
$ ott fetch short-volume --symbol AAPL
$ ott fetch short-interest GME | tail -2
$ ott fetch fomc | grep 2026-12
$ ott fetch chain AAPL --expiry 2027-01-15
$ ott fetch facts AAPL --concept Revenues
$ ott fetch coins --top 20 --json
```

## The standalone data jobs

On a standalone node (`OTT_STANDALONE=1`) the data jobs keep `<data>/ref/` and the bar cache current:

| Job | What it writes | When (Eastern time) |
|---|---|---|
| symbols | `<data>/ref/symbols.tsv` | once a day, weekdays from 07:00 |
| short_volume | `<data>/ref/short_volume/DATE.tsv` | once a day, weekdays from 18:30 |
| rates | `<data>/ref/rates/YEAR.tsv` | once a day, weekdays from 18:00 |
| earnings | `<data>/ref/earnings.tsv`, the next 14 days (finnhub key) | once a day from 07:00 |
| bars_daily | the watch list's daily bars into the bar cache | once a day from 16:30 |
| bars_intraday | the watch list's 5 minute bars (the last 2 days) | every 30 minutes |

`ott jobs list` shows each job, its schedule and its last result; `ott jobs run NAME...` or `ott jobs run all` runs
them now; `ott jobs due` runs the ones whose time has come. The process manager's `data_jobs` job runs `ott jobs due`
for you when `OTT_STANDALONE=1` ([Manager and alerts](manager-and-alerts.html)). `<data>/jobs.json` changes a
schedule, for example `{"bars_intraday": {"every_minutes": 15}, "earnings": {"enabled": false}}`.

```linux
OTT_STANDALONE=1 ott jobs run all
OTT_STANDALONE=1 ott jobs list
```
```windows
$env:OTT_STANDALONE = "1"
ott jobs run all
ott jobs list
```

## Pitfalls

- **"no quote store at ..."**: the data folder has no store yet. Import quotes (`ott data import --csv FILE`), run a
  feed, or point `--db` at a store.
- **A quote older than you expect**: `--at` gives the last record at or before that time; the record's own time is
  printed. Check `ott data span`.
- **A `-` in a chain**: that side has no two-sided quote at that moment, so there is no IV or delta.
- **"vol 30.00% (the default ...)" in `ott price`**: there was no bid and ask to imply a volatility from. Give
  `--vol`.
- **A source that "FAILs"**: read the reason. A missing key names the `ott keys set` command; a 429 means the
  source's limit was reached (OTT backs off and retries, then moves to the next source).
- **SEC EDGAR answers nothing**: set your User-Agent first (see above).
- **Synthetic data is not market data**: `ott data synth` is for learning and tests only.

## Next

- Store the keys the keyed sources need: [Keys](keys.html).
- Stream live quotes into the store: [Real time feeds](feeds.html).
- Trade against the store: [Virtual trading](virtual-trading.html); options in depth: [Options](options.html).
- Every option of every command: [Commands](commands.html).
