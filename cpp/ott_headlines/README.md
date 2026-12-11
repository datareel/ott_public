# ott_headlines

The news window (C++ wxWidgets; docs/windows.md; `ott_news` is the news library's name). OSA's news ratings (explode,
up a lot, up a little ... dumped, the rule, the confidence) and the hot list test for one stock, or for the watch
list and the holdings when the symbol box is empty. The selected story's summary, link and why it is or is not hot
are below; Open link opens it in the browser. Every 5 minutes it reads again.

| What | The command |
|---|---|
| the stories, rated | `ott news [SYM] --hours N [--all] --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_headlines` -> cpp/bin/ott_headlines |
| Runs from | the launcher (OTT News), the plan, or `ott_headlines [--symbol=T]` |
| Reads | through `ott`: the news sources |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_headlines.cpp | the window: the rated stories, the cards, the detail, Open link |
