# ott_journal

The journal (C++ wxWidgets; docs/windows.md). Every order, fill, refusal, cancel and expiry (stocks, options and
crypto) of a day or of every day, in time order; the day list is the days in the journal, the newest first. Show
picks the fills and refusals, the orders too, or everything (the account's starts and snapshots as well). The cards
total the fills' realized P&L and fees; the selected entry's every field is below. The notes (lessons, loss reviews,
missed trades) show on every view; Add note keeps one, Replay opens the day in the replay window.

| What | The command |
|---|---|
| the journal | `ott journal all --json [--events all]` |
| a note | `ott journal note --text TEXT --kind note\|lesson\|loss_review\|missed [--symbol SYM]` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_journal` -> cpp/bin/ott_journal |
| Runs from | the launcher (OTT Journal), the trades window, or `ott_journal [--data-dir=DIR] [--day=YYYY-MM-DD]` |
| Reads | through `ott`: the journal (rebuilt from the order log) |
| Writes | through `ott`: the notes (`<data>/review/notes.jsonl`) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_journal.cpp | the window: the day and Show pickers, the entries, the cards, the detail |
