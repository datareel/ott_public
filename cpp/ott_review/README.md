# ott_review

The review tools (PLAN section 6; docs/review.md): the round trips and what works (`ott trades`, the trades window),
from the journal's fills; the scan picks and their outcome labels (OSA's osa_outcome_labels) and each method's
scoreboard (`ott review`, the scoreboard and replay windows). A round trip is a symbol's position from flat back to
flat (a flip closes one and opens the next); its net is the realized P&L less every fee paid on it. The buckets: net
by day, symbol, instrument (stock, option, crypto spot, crypto future), direction, the hour it opened (Eastern), tag.

| | |
|---|---|
| Status | being built (phase 4) |
| Language | C++17, nlohmann/json |
| Builds | the static library `ott_review` (linked into `ott`) |
| Runs from | `ott trades`, `ott review`, `ott replay`, `ott compare`; the trades, scoreboard and replay windows (through `ott`) |
| Reads | the journal entries, scans, picks, labels and bars it is given; picks.h reads and appends the store's .jsonl files; compare.h reads OSA's, OCA's and OOA's trade logs (read only) |
| Writes | picks.h's append_jsonl: <data>/review/picks/ and labels/ (called by `ott review`) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| trades.h | the fills, round trips, buckets and summary; fills_from_journal, build_trades, trades_json |
| trades.cpp | the round trips (flat to flat, flips split), the buckets, the drawdown, the ott_trades/1 JSON |
| picks.h | a scan's picks (sip, cip, swing, long) with their windows; the outcome label of a pick on its bars; the .jsonl store |
| picks.cpp | the picks of each scan schema, the fill / stop / target walk (stop first, break-even after target 1), R, MFE, MAE |
| scoreboard.h | each method's score by side and asset, the missed wins, your trades by tag |
| scoreboard.cpp | the scoreboard and its ott_scoreboard/1 JSON |
| compare.h | `ott compare`: the person's trades next to OSA's, OCA's and OOA's virtual and paper trade logs (read only), by platform, core, mode, strategy and period |
| compare.cpp | the log readers (order logs by cumulative fill, OCA futures and winter trades, OOA fills and expiries), average cost P/L, the scores and the ott_compare/1 JSON |

## Directories

| Directory | What it holds |
|---|---|
| tests/ | test_review.cpp: the round trips on made-up journal entries; the picks, labels and scoreboard on made-up scans and bars; the compare on made-up OSA, OCA and OOA logs |
