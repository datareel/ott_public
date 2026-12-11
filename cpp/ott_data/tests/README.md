# ott_data/tests

The data sources' tests, offline: a fake transport answers with canned bodies in each source's real format, the
waits are recorded instead of slept, keys are made up, and the bar cache and settings live in the system's scratch
folder. No request reaches the network (`ott sources test` is the live check).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | `test_data` -> cpp/build/tests/test_data |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_data.cpp | retries and back-off, the rate limit gap, the bar cache (put, get, replace, reopen), settings and order files, Coinbase paging, the router's fallback and cache, the FINRA / Nasdaq Trader / Treasury / SEC formats, the keyed sources with made-up keys (no key in a URL or a message), the optional sources (Kraken, CoinGecko, Cboe, Stooq, FINRA short interest, BLS, the FOMC / BEA / Census calendars, Nasdaq halts, Atom feeds, SEC XBRL facts, Tiingo, Twelve Data, Massive, FMP, Alpha Vantage; every source has its limits and terms), the jobs (the Eastern schedule, weekdays, once a day, the files and the state they write) |
