# Data sources

OTT's own data feeds, for running without OSA / OCA / OOA (`OTT_STANDALONE=1`): each source is a provider in
cpp/ott_data, read over HTTPS on DataReel 7.5's TLS (the certificate and host name checked), read only (GET; FINRA's
query API takes its filters in a POST body), through one
polite layer (a minimum gap between two requests to the same source, retries with a doubling back-off on a network
error, 429 or 5xx, Retry-After honored). Free sources come first in every fallback order, keyed ones last.

## The sources

| Name | What it gives | Capabilities | Key | Limits OTT keeps | API |
|---|---|---|---|---|---|
| coinbase | Coinbase Exchange public candles, crypto pairs (`BTC-USD`) | bars_daily, bars_intraday (1m 5m 15m 1h 6h 1d) | none | 350 ms gap; 300 candles a request | [docs](https://docs.cdp.coinbase.com/exchange/reference/exchangerestapi_getproductcandles) |
| coinbase_market | Coinbase Advanced Trade public market data: every product's 24 hour snapshot (price, change, volume, status), a product's order book; the answer as sent, read by OCA's own client (cpp/ott_scans/cip_market.h) | market_products, market_book | none | 250 ms gap (Coinbase allows 10 a second) | [docs](https://docs.cdp.coinbase.com/coinbase-app/advanced-trade-apis/rest-api) |
| alternative_me | the crypto Fear & Greed index, today's value | fear_greed | none | 2 s gap; one request a run | [docs](https://alternative.me/crypto/fear-and-greed-index/) |
| nasdaq_trader | the Nasdaq Trader symbol directory: Nasdaq and other listed symbols, ETF and test-issue flags | symbols | none | 1 s gap; two files | [docs](https://www.nasdaqtrader.com/trader.aspx?id=symboldirdefs) |
| nasdaq_screener | the Nasdaq stock screener (OSA's free screen, osa_fetch free_screens.h nasdaq_universe): every listed stock's last sale, change, volume, market cap, sector, industry | stock_screener | none | 2 s gap; one request a scan, OSA's browser headers (the API refuses other clients) | [docs](https://www.nasdaq.com/market-activity/stocks/screener) |
| sec_edgar | SEC EDGAR: the ticker / CIK list, each company's recent filings with links | symbols, filings | none, but SEC asks for a User-Agent with your name and e-mail (no request is sent until `user_agent` is set) | 250 ms gap (SEC allows 10 a second) | [docs](https://www.sec.gov/search-filings/edgar-application-programming-interfaces) |
| finra | FINRA Reg SHO daily short sale volume (consolidated NMS file) | short_volume | none | 1 s gap; walks back up to 7 days to the latest file | [docs](https://www.finra.org/finra-data/browse-catalog/short-sale-volume-data/daily-short-sale-volume-files) |
| treasury | US Treasury daily par yield curve, a year at a time | rates | none | 1 s gap | [docs](https://home.treasury.gov/treasury-daily-interest-rate-xml-feed) |
| yfinance | Yahoo through yfinance (python/ott_yahoo, as osa_prod python/osa_yahoo): stock and ETF bars | bars_daily, bars_intraday (1m 5m 15m 1h 1d) | none | one child at a time, 1 s gap; retries 3 in the child | [yfinance](https://github.com/ranaroussi/yfinance) |
| alpaca | Alpaca market data, the free plan's IEX feed: stock bars | bars_daily, bars_intraday | `ott keys set alpaca_paper` (username = key id, password = secret) | 350 ms gap (the free plan allows 200 a minute) | [docs](https://docs.alpaca.markets/reference/stockbars) |
| fred | FRED economic series (DGS10, CPIAUCSL, FEDFUNDS, ...) | series | `ott keys set fred` (password = the API key) | 600 ms gap (FRED allows 120 a minute) | [docs](https://fred.stlouisfed.org/docs/api/fred/) |
| finnhub | Finnhub earnings calendar and company news | earnings, news | `ott keys set finnhub` (password = the API key) | 1.1 s gap (the free plan allows 60 a minute) | [docs](https://finnhub.io/docs/api/earnings-calendar) |
| yahoo_news | Yahoo Finance RSS headlines for a stock (the news watcher) | news | none | 1.5 s gap | [feed](https://feeds.finance.yahoo.com/rss/2.0/headline?s=AAPL&region=US&lang=en-US) |

The optional sources (PLAN.md 11.2; cpp/ott_data/providers_more.cpp), after the ones above in every order:

| Name | What it gives | Capabilities | Key | Limits OTT keeps | API |
|---|---|---|---|---|---|
| kraken | Kraken public candles, crypto pairs (`BTC-USD` asked as `XBTUSD`); OCA's keyless candle backup | bars_daily, bars_intraday (1m 5m 15m 1h 1d; the 720 latest; the open candle dropped) | none | 1.1 s gap (about 1 a second allowed) | [docs](https://docs.kraken.com/api/docs/rest-api/get-ohlc-data) |
| coingecko | CoinGecko coin markets: price, 24 h change, volume, market cap, rank, ATH, supply (`BTC-USD` rows) | crypto_markets (`--top N`, `--vs usd`) | optional `ott keys set coingecko` (a demo key, in a header) | 4 s gap (no key: 5 to 15 a minute) | [docs](https://docs.coingecko.com/v3.0.1/reference/coins-markets) |
| finra_short_interest | FINRA consolidated short interest: shares short, the previous figure, the change, average daily volume, days to cover | short_interest (a symbol's history, or one settlement date's every symbol) | none | 1 s gap; 5,000 rows a request; the query is a read-only POST | [docs](https://www.finra.org/finra-data/browse-catalog/equity-short-interest/data) |
| bls | BLS series: CPI (CUUR0000SA0), payrolls (CES0000000001), unemployment (LNS14000000), PPI, ... | bls_series | optional `ott keys set bls` (v2: 500 a day; v1 without: 25 a day) | 1 s gap | [docs](https://www.bls.gov/developers/) |
| fed_fomc | the FOMC meetings (decision day, projections meetings marked) and the minutes' release days | fomc_calendar | none | 2 s gap; a page that changes a few times a year | [page](https://www.federalreserve.gov/monetarypolicy/fomccalendars.htm) |
| bea | BEA's release schedule (GDP, personal income and outlays, trade: day, time ET, importance); NIPA tables | bea_calendar; bea_table | bea_table: `ott keys set bea` (the UserID) | 1 s gap (100 a minute allowed) | [docs](https://apps.bea.gov/api/) |
| census | the Census Bureau's economic indicator calendar (retail sales, housing starts, durable goods, ...); EITS time series | census_calendar; census_series | census_series: `ott keys set census` | 1 s gap | [docs](https://www.census.gov/data/developers/data-sets/economic-indicators.html) |
| rss | company and exchange feeds: Nasdaq trade halts (`halts`: symbol, reason, halt and resume times), SEC and Fed press releases, PR Newswire, or any RSS / Atom URL (a company's investor relations feed) | rss, halts | none | 2 s gap | [RSS](https://www.rssboard.org/rss-specification) |
| cboe | Cboe delayed option quotes (15 minutes) with IV and the greeks | option_chain | none | off by default: Cboe's CDN answers browsers only (12/2026); `{"enabled": true}` to try | [page](https://www.cboe.com/delayed_quotes/) |
| stooq | Stooq daily bars (US stocks as `aapl.us`, indexes) | bars_daily | none | off by default: the CSV link asks for a browser check (12/2026) | [page](https://stooq.com/db/h/) |
| tiingo | Tiingo end-of-day bars, IEX intraday bars, news | bars_daily, bars_intraday (1m 5m 15m 1h), news | `ott keys set tiingo` (an Authorization header) | 1.5 s gap (free: 50 an hour, 1,000 a day) | [docs](https://www.tiingo.com/documentation/general/overview) |
| twelvedata | Twelve Data stock and crypto bars (`BTC-USD` asked as `BTC/USD`) | bars_daily, bars_intraday | `ott keys set twelvedata` (an Authorization header) | 7.5 s gap (free: 8 a minute, 800 a day) | [docs](https://twelvedata.com/docs) |
| massive | Massive (formerly Polygon.io) aggregates, stocks and crypto (`X:BTCUSD`), news | bars_daily, bars_intraday, news | `ott keys set massive` (a Bearer header) | 12.5 s gap (free: 5 a minute, 2 years) | [docs](https://massive.com/docs/rest/stocks/aggregates/custom-bars) |
| fmp | Financial Modeling Prep daily bars, earnings calendar | bars_daily, earnings | `ott keys set fmp` (in the query) | 1.5 s gap (free: 250 a day) | [docs](https://site.financialmodelingprep.com/developer/docs) |
| alphavantage | Alpha Vantage daily bars (the latest 100 days), the earnings calendar (3 months), news | bars_daily, earnings, news | `ott keys set alphavantage` (in the query) | 12 s gap (free: 25 a day) | [docs](https://www.alphavantage.co/documentation/) |

yfinance also answers `option_chain` (one expiry: bid, ask, last, volume, open interest, IV; no greeks) and
sec_edgar `company_facts` (XBRL: each concept's latest value, or one concept's history with `--concept`).

Each source's free plan limits and terms of use, as the provider states them, are in its settings file
(data/sources/NAME.json: `limits`, `terms`) and in `ott sources show NAME`. The terms are personal use for nearly
every one: OTT reads for the person running it and redistributes nothing.

Keys: a keyed source reads its key from `ott keys` (EPDB) only when it sends a request, in memory, wiped after; the
key goes in a request header (FRED, BLS, BEA, Census, FMP, Alpha Vantage: in the query string, which no message
ever shows, wiped after the request). Without the key the source is
skipped with the reason and the next source in the order answers.

## Settings and order

The built-in settings are in cpp/ott_data/providers.cpp and written out in data/sources/NAME.json. To change one,
write `<data>/sources/NAME.json` with only the settings to change:

    {"enabled": false}
    {"min_interval_ms": 2000, "retries": 5}
    {"user_agent": "Your Name you@example.com"}          (sec_edgar)

The settings: `enabled`, `min_interval_ms`, `retries`, `backoff_ms`, `timeout_s`, `user_agent`, `base_url`, `key`
(the `ott keys` record), `caps`, `assets`, `title`, `docs`, `limits`, `terms`; keys starting with `_` are comments.

The order: `<data>/sources/order.json`, one list per capability; sources not named follow in the built-in order.

    $ ott sources order bars_daily --set yfinance,coinbase
    bars_daily: yfinance, coinbase, alpaca  (order.json)
    $ ott sources order bars_daily --reset
    bars_daily: coinbase, yfinance, alpaca

A source answers only the symbols of its assets (coinbase: `BASE-QUOTE` crypto pairs; yfinance and alpaca: stocks).

## The bar cache

`ott fetch bars` keeps every bar it is answered in `<data>/cache/bars/` (DataReel 7.5: gxDatabase `bars.gxd`, gxBtree
`bars.btx` keyed by symbol, interval and bar start; a bar fetched again replaces the cached one). A range the cache
already holds is answered with no request; a range that reaches the interval still open (today's bar during the
session) always asks again for its end; when every source fails the cached bars are shown and said so.
`--refresh` asks the sources anyway, `--no-cache` leaves the cache alone.

## The standalone data jobs

On a node without OSA / OCA / OOA, `OTT_STANDALONE=1` lets OTT fill its own data folder; on a shared node `ott jobs
run` and `ott jobs due` refuse (OSA / OCA / OOA's data is read instead, no feed paid for twice). The process manager
(phase 2, later) will run `due`; until then a cron line can: `*/5 * * * * OTT_STANDALONE=1 ott jobs due --key-file FILE`.

| Job | What it writes | When (Eastern time) |
|---|---|---|
| symbols | `<data>/ref/symbols.tsv`: every listed symbol | once a day, weekdays from 07:00 |
| short_volume | `<data>/ref/short_volume/DATE.tsv`: FINRA's latest file | once a day, weekdays from 18:30 |
| rates | `<data>/ref/rates/YEAR.tsv`: the Treasury yield curve, this year | once a day, weekdays from 18:00 |
| earnings | `<data>/ref/earnings.tsv`: the next 14 days (finnhub key) | once a day from 07:00 |
| bars_daily | the bar cache: the watch list's daily bars (400 days the first time, then the tail) | once a day from 16:30 |
| bars_intraday | the bar cache: the watch list's 5 minute bars (the last 2 days) | every 30 minutes |

The watch list is `<data>/watchlist.txt` (one symbol a line: `AAPL`, `BTC-USD`; `#` comments). `<data>/jobs.json`
changes a job's schedule: `{"bars_intraday": {"every_minutes": 15, "start_et": "09:30", "end_et": "16:00",
"weekdays": true}, "earnings": {"enabled": false}}`. Each job's last run, result and rows are in
`<data>/jobs/state.json` (`ott jobs list` shows them); one `ott jobs` runs at a time (`<data>/jobs/jobs.lock`), and
every file is written whole (a temporary name renamed over the old one).

    $ OTT_STANDALONE=1 ott jobs run all
    symbols  ok    13312 rows from nasdaq_trader -> ~/ott_data/ref/symbols.tsv
    short_volume  ok    12374 rows from finra -> ~/ott_data/ref/short_volume/2026-12-07.tsv
    rates  ok    233 rows from treasury -> ~/ott_data/ref/rates/2026.tsv
    earnings  FAIL  no source answered earnings; finnhub: no key finnhub in ott keys (ott keys set finnhub)
    bars_daily  ok    3 of 3 symbols, 953 bars fetched
    bars_intraday  ok    3 of 3 symbols, 846 bars fetched

## Real time feeds

`ott feed run` keeps each symbol's latest quote as it changes and writes the changed ones into the quote store every
few seconds (`ott quote`, the charts, the virtual fills and the watchers read them there). Read only: a feed sends
only its subscribe message (and Alpaca's auth message).

| Feed | What | Key | Notes |
|---|---|---|---|
| coinbase_ws | crypto pairs (`--pairs BTC-USD,ETH-USD`): bid, ask, the last trade and its side, the 24 h volume | none | Coinbase Exchange's public WebSocket ticker (`wss://ws-feed.exchange.coinbase.com`), one connection |
| alpaca_ws | stocks (`--stocks AAPL,SPY`): quotes and trades from IEX | `alpaca_paper` (the data key) | Alpaca's free plan allows ONE market data connection per account: when another program (an OSA trader on the same key) holds it, Alpaca refuses this one with `406 connection limit exceeded` and the stock feed stops; it never takes the connection away |
| option_poll | the option chains of `--options SPY,QQQ`: bid, ask, last, volume, open interest | the chain source's | the router's `option_chain` order (Cboe's free quotes are 15 minutes delayed); every `--option-every` seconds (60; never under 15) |

Without `--pairs`, `--stocks` or `--options` the feed follows the watch list (pairs to Coinbase, the rest to
Alpaca). A dropped connection is tried again after 5 s, doubling to 5 minutes; a refusal (a bad key, a symbol the
source does not have, Alpaca's connection limit) stops that feed and `ott feed status` says why. Each source's
state is in `<data>/feed/status.json`. The process manager's `feed` job (off until manager.json turns it on:
`{"jobs": {"feed": {"enabled": true}}}`) runs `ott feed run --seconds 290` every 5 minutes.

| Command | What it does |
|---|---|
| `ott feed run [--pairs P1,P2] [--stocks S1,S2] [--options U1,U2] [--option-every S] [--option-source NAME] [--every S] [--seconds N] [--print] [--no-store]` | follow the feeds (Ctrl-C or `--seconds` ends); `--every` the store write gap (5 s); `--print` each changed quote; `--no-store` only prints |
| `ott feed status [--json]` | each feed's state, quotes, the last one's time and the last error (`ott_feed_status/1`) |

## Commands

    $ ott sources test
    coinbase  ok    server time 2026-12-08T19:03:48.004Z
    nasdaq_trader  ok    13312 listed symbols
    sec_edgar  FAIL  SEC asks for a User-Agent with your name and e-mail: set "user_agent": ... in <data>/sources/sec_edgar.json
    finra  ok    SPY 2026-12-07 short 4021906.644677 of 11562023.472726
    treasury  ok    233 days, the latest 2026-12-07
    yfinance  ok    7 SPY daily bars (yfinance 1.7.0)

    $ ott fetch bars SPY --days 7
    ...
    2026-12-07                 724.86       725.64       718.92       721.14       39909100
    2026-12-08                 722.79       725.82       719.36       724.33       17939721
    SPY 1d: 6 bars from yfinance (6 fetched); tried: coinbase: not for SPY 1d

    $ ott fetch fomc | grep 2026-12
    2026-12-09	14:00	FOMC rate decision (with projections)	Federal Reserve	high	December 8-9*	fed_fomc

    $ ott fetch short-interest GME | tail -2
    2026-11-13	GME	GameStop Corp. Class A	NYSE	41054446	42393750	-3.16	5977827	6.87
    short_interest: 23 rows from finra_short_interest

    $ ott fetch short-volume --symbol AAPL
    date	symbol	short_volume	short_exempt_volume	total_volume	market
    2026-12-07	AAPL	4807371.226493	39236	9842168.942542	B,Q,N
    short_volume: 1 rows from finra

`ott fetch symbols`, `filings SYMBOL [--limit N]`, `short-volume [--date D] [--symbol S]`, `rates [--year Y]`,
`series ID [--limit N]`, `earnings [--from D --to D] [--symbol S]`, `chain SYMBOL [--expiry D]`, `short-interest
SYMBOL`, `facts SYMBOL [--concept C]`, `coins [--top N]`, `fomc`, `bea-calendar`, `census-calendar`, `bls ID`,
`bea TABLE`, `census DATASET`, `rss --feed NAME | --url URL`, `halts`: tab-separated rows with a heading line; the
source and the count go to standard error. `--source NAME` asks one source only. The keyed sources take the
`ott keys` unlock options (`--key-file`, `--password-file`, `--rsa-key`, else the password asked with no echo).
