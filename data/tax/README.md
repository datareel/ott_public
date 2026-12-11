# data/tax

The tax tools' reviewed tables (`ott tax`; docs/tax.md). A law change is a change here, not in the code. A file of
the same name in `<data>/tax/` (the person's data folder) is used instead of this one.

| | |
|---|---|
| Status | being built (phase 4) |
| Reads | read by `ott tax` only |
| Writes | nothing writes here |

## Files

| File | What it is for |
|---|---|
| replacements.json | the wash sale groups: "identical" (adjusted as one security: share classes), "similar" (flagged only: funds on the same index), and harvest replacement ideas that keep the exposure |

## Directories

| Directory | What it is for |
|---|---|
| 2026/ | tax year 2026's federal tables (it has its own README.md) |
