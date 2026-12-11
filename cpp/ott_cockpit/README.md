# ott_cockpit

The trading day at a glance (C++ wxWidgets; docs/windows.md): every account (the virtual stock and option account and
the virtual crypto account: equity, cash, buying power, realized and unrealized P&L, fees), the open positions, the
orders (newest first), today's fills and cancels, and the process manager's health (running, jobs failing, open
problems, events today). Read every 30 seconds. It places nothing: Ticket opens the order ticket, Chart the chart on
the selected position, Positions the P&L window, Monitor the manager's window.

| What | The command |
|---|---|
| the accounts and positions | `ott positions --json` |
| the orders | `ott order list --json` |
| today | `ott journal today --json` |
| the manager | `ott manager status --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_cockpit` -> cpp/bin/ott_cockpit |
| Runs from | the launcher (OTT Cockpit), or `ott_cockpit [--data-dir=DIR]` |
| Reads | through `ott`: `<data>/virtual/`, the quote store, `<data>/manager/status.json` |
| Writes | nothing itself (`ott positions` rebuilds the journal from the orders, as every account command does) |
| Databases | the quote store (through `ott`) |

## Files

| File | What it is for |
|---|---|
| ott_cockpit.cpp | the window: the account, today and manager cards; the positions, orders and today pages; the 30 second timer |
