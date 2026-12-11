# ott_plan

One symbol's full plan (C++ wxWidgets; docs/windows.md). A stock: OSA's day trade view (the SIP run on it), its TAM
swing plan (buy range, adds, stop, sell points with dates, the class cone), OOA's options plan (the flow read, the
lean, defined risk ideas with each one's payoff at expiry) and OSA's news ratings, with a card for each on top. A coin
(BTC-USD): OCA's coins in play row. Chart, Ticket and Options open those windows on the symbol.

| What | The command |
|---|---|
| day trade view and swing plan | `ott plan SYM --json` |
| options plan | `ott options SYM --json` |
| news | `ott news SYM --hours 48 --json` |
| a coin | `ott cip PAIR --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_plan` -> cpp/bin/ott_plan |
| Runs from | the launcher (OTT Plan), the scanner, or `ott_plan --symbol=T [--data-dir=DIR]` |
| Reads | through `ott`: bars, the option chain, the news |
| Writes | nothing itself |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_plan.cpp | the window: the cards, the day trade, swing, options (ideas and payoff) and news pages |
