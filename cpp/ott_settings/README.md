# ott_settings

The settings window (C++ wxWidgets; docs/windows.md). Every settings file OTT reads: the virtual accounts, the
manager, the alert rules, the watchers, the tax profile, the data sources' order, the watch list, the borrow table
and the launcher. Edit one and Save: `ott settings set` checks it with the loader that reads it and keeps the version
before in the history (a bad file is not saved, and says why). The history shows each older version against the
current one, line by line; Restore puts one back (the current one joins the history, so a restore can be undone).

| What | The command |
|---|---|
| the settings | `ott settings list --json` |
| a file | `ott settings show NAME --json` |
| save | `ott settings set NAME --file FILE` |
| the history | `ott settings history NAME --json`, `ott settings diff NAME STAMP --json` |
| restore | `ott settings restore NAME STAMP` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_settings` -> cpp/bin/ott_settings |
| Runs from | the launcher (OTT Settings), or `ott_settings [--symbol=NAME]` (opens that setting) |
| Reads | through `ott`: the settings files and their history |
| Writes | through `ott`: a settings file (Save, Restore) and its history |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_settings.cpp | the window: the settings list, the editor, the history and its line diff, Save / Reload / Restore |
