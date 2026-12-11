# ott_chart

One symbol's chart (C++ wxWidgets; docs/windows.md): candles, volume, EMA 9 / 20, the plan's levels (OSA's SIP day
trade entry, stop and targets; the TAM swing plan's buy range, adds, stop and sell points; a coin: OCA's CIP entry,
stop and targets) and OSA's SIP forecast cone after the last 5 minute bar. The mouse shows the bar under it and the
price at the cross. Every number comes from the command line, run in the background:

| What | The command |
|---|---|
| bars (1m, 5m, 15m, 1h, 1d) | `ott fetch bars SYM --interval I --days N --json` (`--source=store`: `ott chart SYM --json`, the quote store) |
| the plan's levels | `ott plan SYM --json`; a coin (BTC-USD): `ott cip PAIR --json` |
| the cone (5 minute bars, 4:00-20:00 ET) | `ott cone SYM --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_chart` -> cpp/bin/ott_chart |
| Runs from | the launcher (OTT Chart), or `ott_chart [--symbol=T] [--source=NAME] [--data-dir=DIR] [--snapshot=FILE.png]` |
| Reads | through `ott`: the bar sources and the bar cache, the quote store |
| Writes | nothing itself (`ott fetch bars` fills the bar cache) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_chart.cpp | the chart panel (candles, volume, EMAs, levels, cone, cross) and the window (symbol, bar size, the switches) |
