# ott_alerts

The alerts (C++ wxWidgets; docs/windows.md). The manager's feed: what its watchers raised on a day (scans, gainers,
moves, news, wash sale windows, price alerts), where each went (desktop, phone) and why a low one was not sent; Mute
and Unmute stop or restart a symbol's alerts. Price alerts: the levels set above or below a price, active or fired;
Add and Remove edit them. Rules: which events (priority, kinds, symbols) go to which channels; New rule, Edit (or a
double-click), Enable / Disable and Remove change alerts.json, and the running manager reads it again. The feed reads
again every 30 seconds. `--page=prices` or `--page=rules` opens on that page.

| What | The command |
|---|---|
| the feed | `ott alerts list --day D --all --json` |
| price alerts | `ott alert list --json`, `ott alert add SYM --above\|--below P`, `ott alert rm ID` |
| mute | `ott alerts mute\|unmute SYM` |
| the rules | `ott alerts rules --json`, `ott alerts rule set\|enable\|disable\|rm NAME` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_alerts` -> cpp/bin/ott_alerts |
| Runs from | the launcher (OTT Alerts), or `ott_alerts [--data-dir=DIR]` |
| Reads | through `ott`: the event log, the price alerts |
| Writes | through `ott`: the price alerts, the mute list, the alert rules |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_alerts.cpp | the window: the feed, the price alerts, the rules (and the rule dialog), Add / Remove / Mute |
