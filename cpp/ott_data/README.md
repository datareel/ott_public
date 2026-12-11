# ott_data

The data sources (`ott sources`, `ott fetch`): each source's API behind one interface, read politely over HTTPS on
DataReel 7.5's TLS, in a fallback order per capability, with the bars kept in a DataReel bar cache
(docs/data_sources.md has every source, its limits and its terms).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | `ott_data` (static library) |
| Runs from | `ott sources ...`, `ott fetch ...`, `ott jobs ...` (OTT_STANDALONE=1) |
| Reads | the sources over HTTPS (GET; FINRA's query API is a read-only POST); `<data>/sources/<name>.json` and `order.json`; keys through `ott keys` |
| Writes | `<data>/cache/bars/` (the bar cache); `<data>/sources/order.json` (`ott sources order --set`); the jobs: `<data>/ref/`, `<data>/jobs/state.json` |
| Databases | the bar cache: gxDatabase `bars.gxd` + gxBtree `bars.btx` (bar_cache.h) |

## Files

| File | What it is for |
|---|---|
| http.h | the HTTPS layer: Transport (TlsTransport = gxsHTTPClient; a fake in the tests), Http (a gap between two requests to a source, retries with a doubling back-off, Retry-After) |
| http.cpp | the HTTPS layer's code |
| sources.h | Bar, Table, SourceConfig, Provider (the interface every source has), Sources (settings files, the order), Router (cache first, then each source in order) |
| sources.cpp | the settings, the order and the router |
| providers.cpp | the first sources: coinbase, coinbase_market (snapshot, order book: raw JSON for OCA's client), alternative_me (Fear & Greed), nasdaq_trader, nasdaq_screener, sec_edgar (with XBRL company facts), finra, treasury, yfinance (the Python bridge: bars, option chains), alpaca, fred, finnhub, yahoo_news; the RSS parser |
| providers_more.cpp | the optional sources (docs/PLAN.md 11.2): kraken, coingecko, finra_short_interest, bls, fed_fomc, bea, census, rss (feeds, Nasdaq halts), cboe and stooq (off: they answer browsers only), and the keyed free plans tiingo, twelvedata, massive, fmp, alphavantage; every source's limits and terms |
| provider_util.h | what the two provider files share: the date and text helpers, the settings maker, Keyed (the key read and wiped) |
| jobs.h | the standalone data jobs (OTT_STANDALONE=1): symbols, short volume, rates, earnings, the watch list's daily and 5 minute bars; schedule in Eastern time, state, jobs.json |
| jobs.cpp | the jobs' code |
| websocket.h | the WebSocket client (RFC 6455, wss only, on gxsTLSConnection): the handshake with Sec-WebSocket-Accept checked, masked frames, fragments, pings, close; ByteStream (a fake in the tests) |
| websocket.cpp | the client, the frame parser and SHA-1 (the handshake only) |
| feeds.h | the real time feeds' messages: Coinbase's ticker, Alpaca's IEX stream (auth, subscribe, quotes and trades), an option chain as quotes, the merge of a symbol's latest quote |
| feeds.cpp | the parsers (pure; the tests feed them recorded messages) |
| bar_cache.h | the bar cache: (symbol, interval, bar start) -> the bar, the source, when it was fetched |
| bar_cache.cpp | the bar cache on DataReel (as ott_engine/chain_store.cpp) |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_data.cpp: the whole stack offline with a fake transport (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_data && cpp/build/tests/test_data
    cpp/bin/ott sources test          # one small read-only request to each source (network)

## Notes

Every request reads only: a GET, except FINRA's short interest query (a POST whose body holds the filters). A keyed source reads its key from `ott keys` only when it sends a request, keeps it in
memory and wipes it; messages never show a URL's query string (FRED takes its key there). Without the key the
source is skipped and the router goes on to the next one. SEC EDGAR is not asked at all until `user_agent` in
`<data>/sources/sec_edgar.json` names the person (SEC refuses anonymous clients).
