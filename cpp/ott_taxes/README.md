# ott_taxes

The taxes window (C++ wxWidgets; docs/windows.md, docs/tax.md). From the tax records (<data>/tax: your real trades,
imported from the broker's CSV): the year's realized gains (short, long, Section 1256, by account, the flags) and the
estimate (the trades' tax, the next dollar's rate, the 0% room, the 475(f) what-if), the open lots with their gains
and the day each turns long term, the closed lots, the wash sales, the harvest list (what to sell to offset the
gains, what waits for a wash window) and the wash sale check before a buy. Prices for the open lots are typed in
(NVDA=150 TSLA=240) or read with Fetch (read only). Import adds a broker CSV. Planning estimates, not tax advice.

| What | The command |
|---|---|
| realized, wash sales, flags | `ott tax report --json` |
| the estimate | `ott tax estimate --json` |
| open and closed lots | `ott tax lots [--price S=P] [--fetch] --json` |
| the harvest list | `ott tax harvest --mode st\|all [--price S=P] [--fetch] --json` |
| the wash check | `ott tax wash SYM --json` |
| import | `ott tax import FILE.csv` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_taxes` -> cpp/bin/ott_taxes |
| Runs from | the launcher (OTT Taxes), or `ott_taxes [--symbol=T]` |
| Reads | through `ott`: the tax records and tables, prices (Fetch) |
| Writes | through `ott`: the tax records (Import) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_taxes.cpp | the window: the cards, the realized, lots, wash sale, harvest and wash check pages |
