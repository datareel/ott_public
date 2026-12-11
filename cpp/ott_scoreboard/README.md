# ott_scoreboard

Every method scored on what its picks did (C++ wxWidgets; docs/windows.md, docs/review.md; OSA's osa_core_scoreboard,
OOA's scoreboard). The cards (picks, hit rate, average R, missed wins, your trades over the same days); the table by
method, side and asset (picks, filled, waiting, target 1, target 2, stop, open, no fill, hit rate, average and summed
R, MFE and MAE in R); each method's average R and how its picks ended, as bars; and a list of the labelled picks, the
missed wins (a target reached, no trade in that symbol that day), your closed trades by tag, or the picks still
waiting. Label now runs `ott review label` (each finished pick's bars: the bar cache, then the sources in order).

| What | The command |
|---|---|
| the scoreboard | `ott review scoreboard [--days N] --json` (cpp/ott_review/scoreboard.h) |
| the labels | `ott review label --json` |

| | |
|---|---|
| Status | being built (phase 4) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_scoreboard` -> cpp/bin/ott_scoreboard |
| Runs from | the launcher (OTT Scoreboard), the replay window, or `ott_scoreboard [--data-dir=DIR]` |
| Reads | through `ott`: the kept picks and their labels, the journal |
| Writes | through `ott` (Label now): the labels and the bar cache |
| Databases | the bar cache (through `ott`) |

## Files

| File | What it is for |
|---|---|
| ott_scoreboard.cpp | the window: the cards, the method table, the average R and outcome bars, the picks / missed / tags list |
