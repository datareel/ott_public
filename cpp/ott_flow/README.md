# ott_flow

The trader flow (C++ wxWidgets; docs/windows.md; OSA's and OCA's trader_flow). One lane per symbol over a day: each
order (a ring), fill (a triangle: up for a buy, down for a sell), refusal (a red cross) and cancel or expiry (a grey
cross) at its time, and a band while a position is held, with its size. The replay slider, or Play, walks the day:
the lanes and the event log below show only what had happened by then.

| What | The command |
|---|---|
| the day's events | `ott journal all --json` (the day picked in the window) |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_flow` -> cpp/bin/ott_flow |
| Runs from | the launcher (OTT Trader Flow), the journal, or `ott_flow [--data-dir=DIR]` |
| Reads | through `ott`: the journal |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_flow.cpp | the window: the lanes, the held bands, the replay slider and Play, the event log |
