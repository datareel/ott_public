# ott_watch

The watch lists (C++ wxWidgets; docs/windows.md). Each list's symbols (stocks and coins) with the last daily close, the
day's change, the volume and the last ten closes as a spark line. Add and Remove edit the list; New list starts
another. `default` is the list the manager's watchers and `ott news` read. A double click opens the plan; Chart and
Chain open those windows. Every 2 minutes it reads again.

| What | The command |
|---|---|
| the lists | `ott watchlist lists --json` |
| a list with its quotes | `ott watchlist --list NAME --json` |
| add, remove | `ott watchlist add\|rm SYM... --list NAME` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_watch` -> cpp/bin/ott_watch |
| Runs from | the launcher (OTT Watch Lists), or `ott_watch [--data-dir=DIR]` |
| Reads | through `ott`: the watch lists, daily bars |
| Writes | through `ott`: the watch list files (Add, Remove) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_watch.cpp | the window: the list picker, the quotes, the spark lines, Add / Remove / New list |
