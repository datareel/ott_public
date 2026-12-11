# ott_replay

A past day again (C++ wxWidgets; docs/windows.md, docs/review.md; OOA's replay, OSA / OCA's trader flow). The day's
picks with what they did (picked, filled, out at a target, at the stop or at the day's end), your fills, orders and
notes, one lane a symbol over the day's clock. The slider (or Play) moves the clock: what came later is dimmed and
the list below shows the day up to then. Rerun SIP runs OSA's SIP again on the day's saved inputs folders
(`ott scan sip --save`) and says whether it picks the same stocks as were kept.

| What | The command |
|---|---|
| the day | `ott replay DAY --json [--rerun]` (cpp/ott_cli/review_cmd.h) |

| | |
|---|---|
| Status | being built (phase 4) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_replay` -> cpp/bin/ott_replay |
| Runs from | the launcher (OTT Replay), the scoreboard, the journal, or `ott_replay [--data-dir=DIR] [--day=YYYY-MM-DD]` |
| Reads | through `ott`: the kept picks and labels, the journal, the saved scan runs |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_replay.cpp | the window: the cards, the timeline with its clock, the slider and Play, the events list |
