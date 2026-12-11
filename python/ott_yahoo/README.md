# ott_yahoo

The yfinance source's Python child (cpp/ott_data's `yfinance` source): stock and ETF bars and option chains from Yahoo. Yahoo refuses
plain HTTP clients (429 without yfinance's browser TLS and cookie / crumb), so this one source goes through yfinance,
as osa_prod's python/osa_yahoo/yahoo_child.py. One call per child process, one JSON line out; read only.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | Python: yfinance and pandas only |
| Runs from | cpp/bin/ott (`ott fetch bars SYMBOL`, `ott fetch chain SYMBOL --source yfinance`, `ott sources test yfinance`) as `python3 python/ott_yahoo/yahoo_child.py ...`; `ott scan long` as `python3 python/ott_yahoo/ticker_serve.py` |
| Reads | Yahoo through yfinance |
| Writes | nothing (the answer on stdout) |
| Development version | osa_prod python/osa_yahoo/yahoo_child.py (YahooProvider.history: the retries and the cleaning) |

## Files

| File | What it is for |
|---|---|
| ticker_serve.py | osa_prod python/osa_yahoo/ticker_serve.py, copied unchanged: one Yahoo reader a run, JSON lines on stdin / stdout; `ott scan long` asks it for a company's profile, split history and balance / income statements (FAM's fundamentals) |
| yahoo_child.py | `bars SYMBOL INTERVAL FROM TO` -> `{"bars": [[UTC seconds, o, h, l, c, v], ...]}`; `options SYMBOL [EXPIRY]` -> one expiry's chain (`{"options": [[contract, expiry, type, strike, bid, ask, last, volume, open_interest, iv], ...], "spot", "expiries"}`); retries 3, back-off 2 s doubling; a failure answers `{"error": ...}` |

## Notes

`ott` finds this folder from its own path (cpp/bin/ott -> python/), or `$OTT_PYTHON_DIR`. Optional: without Python or
yfinance the source fails its requests and the router goes on to the next one.
