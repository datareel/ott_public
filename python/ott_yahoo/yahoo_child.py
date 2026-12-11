# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
"""
ott_yahoo.yahoo_child: OTT's Yahoo reads through yfinance, one call per child process (cpp/ott_data's yfinance
source). Yahoo answers plain HTTP clients with 429 (it wants yfinance's browser TLS and cookie / crumb), so this one
source stays on yfinance, as osa_prod's python/osa_yahoo/yahoo_child.py (its YahooProvider.history: retries 3,
back-off 2 s doubling, the bars cleaned). Needs yfinance and pandas only. The answer is one JSON line on stdout:

  python3 -I yahoo_child.py bars SYMBOL INTERVAL FROM TO
        bars with FROM <= start < TO (UTC epoch seconds), INTERVAL 1m 5m 15m 1h 1d, regular hours:
        {"bars": [[UTC epoch seconds, o, h, l, c, v], ...], "yfinance": "<version>"}

  python3 -I yahoo_child.py options SYMBOL [EXPIRY]
        one expiry's option chain (EXPIRY YYYY-MM-DD; default the nearest):
        {"options": [[contract, expiry, "call"|"put", strike, bid, ask, last, volume, open_interest, iv], ...],
         "spot": <the last price or null>, "expiries": ["YYYY-MM-DD", ...], "yfinance": "<version>"}

A failure answers {"error": "<Type>: <message>"} (exit 1). Read only: nothing is written.
"""

from __future__ import annotations

import json
import logging
import math
import sys
import time

RETRIES, RETRY_WAIT, TIMEOUT = 3, 2.0, 30
INTERVALS = {"1m": "1m", "5m": "5m", "15m": "15m", "1h": "60m", "1d": "1d"}


def with_retries(action, retries: int = RETRIES, wait: float = RETRY_WAIT):
    """Runs action(), retrying with exponential back-off. Re-raises the last error."""
    attempt = 0
    while True:
        try:
            return action()
        except Exception:                   # noqa: BLE001 - network libraries raise many different types
            attempt += 1
            if attempt > retries:
                raise
            time.sleep(wait * 2 ** (attempt - 1))


def bars(symbol: str, interval: str, start: int, end: int) -> dict:
    import pandas as pd
    import yfinance as yf
    if interval not in INTERVALS:
        raise ValueError(f"interval {interval}: one of {' '.join(INTERVALS)}")
    s = pd.Timestamp(start, unit="s", tz="UTC")
    e = pd.Timestamp(end, unit="s", tz="UTC")
    if interval == "1d":     # yfinance's daily end is exclusive by date
        s, e = s.normalize(), e.normalize() + pd.Timedelta(days=1)

    def get():
        raw = yf.download(symbol, start=s, end=e, interval=INTERVALS[interval], auto_adjust=False, prepost=False,
                          progress=False, threads=False, timeout=TIMEOUT, multi_level_index=False)
        if raw is None or raw.empty:
            raise LookupError(f"no {interval} bars for {symbol}")
        return raw
    raw = with_retries(get)
    if isinstance(raw.columns, pd.MultiIndex):
        raw.columns = raw.columns.get_level_values(0)
    raw = raw.dropna(subset=["High", "Low", "Close"])
    out = []
    for ts, row in raw.iterrows():
        t = pd.Timestamp(ts)
        if t.tzinfo is None:
            t = t.tz_localize("UTC")
        if interval == "1d":     # a day's bar starts at UTC midnight of its date (the cache's day key)
            t = pd.Timestamp(t.date(), tz="UTC")
        sec = int(t.timestamp())
        if not (start <= sec < end) and interval != "1d":
            continue
        v = row.get("Volume", 0)
        out.append([sec, float(row["Open"]), float(row["High"]), float(row["Low"]), float(row["Close"]),
                    0.0 if v is None or (isinstance(v, float) and math.isnan(v)) else float(v)])
    return {"bars": out, "yfinance": getattr(yf, "__version__", "?")}


def _num(v):
    try:
        f = float(v)
    except (TypeError, ValueError):
        return None
    return None if math.isnan(f) or math.isinf(f) else f


def options(symbol: str, expiry: str | None) -> dict:
    import yfinance as yf
    t = yf.Ticker(symbol)
    expiries = list(with_retries(lambda: t.options))
    if not expiries:
        raise LookupError(f"no option expiries for {symbol}")
    if expiry is None:
        expiry = expiries[0]
    elif expiry not in expiries:
        raise LookupError(f"{symbol} has no {expiry} expiry (the next: {', '.join(expiries[:5])})")
    chain = with_retries(lambda: t.option_chain(expiry))
    out = []
    for kind, frame in (("call", chain.calls), ("put", chain.puts)):
        for _, r in frame.iterrows():
            vol, oi = _num(r.get("volume")), _num(r.get("openInterest"))
            out.append([str(r.get("contractSymbol", "")), expiry, kind, _num(r.get("strike")), _num(r.get("bid")),
                        _num(r.get("ask")), _num(r.get("lastPrice")), None if vol is None else int(vol),
                        None if oi is None else int(oi), _num(r.get("impliedVolatility"))])
    spot = None
    try:
        spot = _num(t.fast_info.get("lastPrice"))
    except Exception:                       # noqa: BLE001 - the chain is still useful without the spot
        spot = None
    return {"options": out, "spot": spot, "expiries": expiries, "yfinance": getattr(yf, "__version__", "?")}


def main(argv: list[str]) -> int:
    logging.disable(logging.CRITICAL)        # yfinance logs to stderr; the answer is the JSON line
    try:
        if len(argv) == 5 and argv[0] == "bars":
            ans = bars(argv[1], argv[2], int(argv[3]), int(argv[4]))
        elif len(argv) in (2, 3) and argv[0] == "options":
            ans = options(argv[1], argv[2] if len(argv) == 3 else None)
        else:
            raise ValueError("usage: yahoo_child.py bars SYMBOL INTERVAL FROM TO | options SYMBOL [EXPIRY]")
    except Exception as e:                  # noqa: BLE001 - the error goes back as JSON
        print(json.dumps({"error": f"{type(e).__name__}: {e}"}))
        return 1
    print(json.dumps(ans))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
