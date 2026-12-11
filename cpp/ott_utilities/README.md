# ott_utilities

The calculators window (C++ wxWidgets; docs/windows.md; cpp/ott_utils: the OSA site's calculators and OTT's own).
Pick one on the left, fill in its boxes (the defaults are filled in), and Calculate (or Enter) shows its answer rows,
its table (price targets, the payoff), its note and its formula.

| What | The command |
|---|---|
| the calculators and their inputs | `ott util --list --json` |
| an answer | `ott util NAME --input VALUE ... --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_utilities` -> cpp/bin/ott_utilities |
| Runs from | the launcher (OTT Utilities), or `ott_utilities [--symbol=NAME]` (opens that calculator) |
| Reads | through `ott`: nothing else (no data, no network) |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_utilities.cpp | the window: the calculator list, the input boxes, the answer rows, table and note |
