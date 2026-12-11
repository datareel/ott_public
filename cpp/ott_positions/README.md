# ott_positions

The positions and the P&L (C++ wxWidgets; docs/windows.md): every open position of the virtual accounts (average
price, mark, value, unrealized P&L in dollars and percent), the equity of each account over time (the journal's
snapshots and day ends), and every closing fill with its realized P&L; cards with the equity, unrealized, realized
and the win rate of the closing fills.

| What | The command |
|---|---|
| the accounts and positions | `ott positions --json` |
| equity over time, closing fills | `ott journal all --events all --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_positions` -> cpp/bin/ott_positions |
| Runs from | the launcher (OTT Positions), the cockpit, or `ott_positions [--data-dir=DIR]` |
| Reads | through `ott`: `<data>/virtual/`, the quote store |
| Writes | nothing itself |
| Databases | the quote store (through `ott`) |

## Files

| File | What it is for |
|---|---|
| ott_positions.cpp | the window: the cards, the positions list, the equity lines, the closing fills |
