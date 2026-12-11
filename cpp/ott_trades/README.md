# ott_trades

The round trips and what works (C++ wxWidgets; docs/windows.md; OSA's osa_trades, OCA's oca_trades). Each round trip
(a symbol's position from flat back to flat) with its entry, exit, size, fees, net and minutes held; the cards (net,
win rate, average win and loss, best and worst, profit factor, the worst drawdown); the equity curve over the closed
trips; and the net by day, symbol, instrument, direction, the hour it opened or the tag, as bars.

| What | The command |
|---|---|
| the round trips and buckets | `ott trades DAY\|all --json` (cpp/ott_review/trades.h) |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_trades` -> cpp/bin/ott_trades |
| Runs from | the launcher (OTT Trades), the journal, or `ott_trades [--data-dir=DIR]` |
| Reads | through `ott`: the journal |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_trades.cpp | the window: the round trips, the cards, the equity curve, the buckets as bars |
