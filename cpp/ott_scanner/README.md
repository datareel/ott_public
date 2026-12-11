# ott_scanner

The scans in one window (C++ wxWidgets; docs/windows.md): OSA's day trades and short day trades (the SIP run), OSA's
swing plans (TAM) and long holds (FAM), OCA's coins in play (CIP). A scan is the command line's
`ott scan sip|swing|long|cip [SYMBOLS] --json` (blank symbols: the whole screen, as OSA and OCA run it); the window
lists the answer best first and shows the selected row's plan, reasons and every field. Plan and Chart (or a double
click: the plan) open those windows on the selected symbol.

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_scanner` -> cpp/bin/ott_scanner |
| Runs from | the launcher (OTT Scanner), or `ott_scanner [--symbol="NVDA AMD"] [--source=NAME] [--data-dir=DIR]` |
| Reads | through `ott`: the screen, the bars, the fundamentals |
| Writes | nothing itself (`ott scan sip` keeps its run inputs folder under `<data>/scans/sip/inputs/`) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_scanner.cpp | the window: the scan picker, the symbols, the result list per scan, the detail of the selected row |
