# data/sources

Each data source's built-in settings as JSON, with its free plan's `limits` and its `terms` of use in short (`ott sources show NAME` writes the same text; the CLI test checks they
match). To change a setting, copy the file to `<data>/sources/NAME.json` and keep only the settings to change; the
fallback order per capability is `<data>/sources/order.json` (`ott sources order CAPABILITY --set a,b,c`). The
sources themselves are described in docs/data_sources.md.

| | |
|---|---|
| Status | being built (phase 2) |
| Runs from | read by nobody at run time: the settings are built into cpp/ott_data/providers.cpp |

## Files

| File | What it is for |
|---|---|
| coinbase.json | Coinbase Exchange public market data: crypto candles (free) |
| coinbase_market.json | Coinbase Advanced Trade's public market endpoints: the product list and the order book, as OCA's CIP reads them (free, no key) |
| alternative_me.json | alternative.me's crypto Fear and Greed index (free, no key) |
| nasdaq_trader.json | Nasdaq Trader symbol directory: every listed symbol (free) |
| nasdaq_screener.json | the Nasdaq stock screener: every listed stock's last sale, change, volume, market cap, sector (free; OSA's free screen) |
| sec_edgar.json | SEC EDGAR: the ticker / CIK list and filings (free; set `user_agent` to your name and e-mail first) |
| finra.json | FINRA Reg SHO daily short sale volume (free) |
| treasury.json | US Treasury daily par yield curve (free) |
| yfinance.json | Yahoo through yfinance, the Python bridge python/ott_yahoo (free) |
| alpaca.json | Alpaca market data, the free plan's IEX feed (key: `ott keys set alpaca_paper`) |
| fred.json | FRED economic series (key: `ott keys set fred`) |
| finnhub.json | Finnhub earnings calendar and company news (key: `ott keys set finnhub`) |
| yahoo_news.json | Yahoo Finance RSS headlines for a symbol: the news watcher's free headline source (no key) |
| kraken.json | Kraken public market data: crypto candles, the 720 latest (free, no key) |
| coingecko.json | CoinGecko coin markets: price, 24 h change, volume, market cap (free; an optional demo key `ott keys set coingecko`) |
| finra_short_interest.json | FINRA consolidated short interest, twice a month, through FINRA's query API (free, no key) |
| bls.json | BLS series: CPI, payrolls, unemployment (free; an optional v2 key `ott keys set bls`) |
| fed_fomc.json | the Federal Reserve's FOMC meeting calendar and minutes dates (free) |
| bea.json | BEA's release schedule (free) and NIPA tables (key: `ott keys set bea`, the UserID) |
| census.json | the Census Bureau's economic indicator calendar (free) and time series (key: `ott keys set census`) |
| rss.json | company and exchange RSS / Atom feeds: Nasdaq trade halts, SEC and Fed press releases, PR Newswire, any feed URL (free) |
| cboe.json | Cboe delayed option quotes with the greeks (free; off: its CDN answers browsers only) |
| stooq.json | Stooq daily bars (free; off: its CSV link asks for a browser check) |
| tiingo.json | Tiingo daily and IEX intraday bars, news (key: `ott keys set tiingo`) |
| twelvedata.json | Twelve Data stock and crypto bars (key: `ott keys set twelvedata`) |
| massive.json | Massive (formerly Polygon.io) aggregates and news (key: `ott keys set massive`) |
| fmp.json | Financial Modeling Prep daily bars and earnings calendar (key: `ott keys set fmp`) |
| alphavantage.json | Alpha Vantage daily bars (the latest 100), earnings calendar, news (key: `ott keys set alphavantage`) |
