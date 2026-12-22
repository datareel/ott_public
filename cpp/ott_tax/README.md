# ott_tax

The tax tools (`ott tax`; docs/tax.md, docs/PLAN.md section 7): lots and realized / unrealized gains, the lot
methods, wash sales, Section 1256, the federal and state estimate from the year's tables, tax-loss harvesting, the
wash sale guard and Form 8949 rows. Planning estimates, not tax advice; every sale it recommends is placed by hand.

| | |
|---|---|
| Status | being built (phase 4, started early on request) |
| Language | C++17 |
| Builds | `ott_tax` (static library; no DataReel: the standard library and nlohmann/json only) |
| Runs from | `ott tax ...` |
| Reads | `<data>/tax/trades.csv`, `realized.csv`, `profile.json`, `marks.csv`, `replacements.json` (else the repo's data/tax/replacements.json); the year's tables data/tax/<year>/federal.json; with `--virtual` `<data>/virtual/journal.jsonl` and `crypto_journal.jsonl` |
| Writes | `<data>/tax/trades.csv` (`ott tax import`, `import-chase`), `realized.csv` (`import-chase`) and `<data>/tax/profile.json` (`ott tax profile`) only; never inside osa_data, oca_data or ooa_data |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| tax.h | the interface: days and holding periods, trades in (CSV and the virtual journals), the books (lots, sales, wash sales, flags), the tables and profile, the estimate, harvest, the guard, the lot method comparison, Form 8949 |
| broker_exports.cpp | realized.csv (a broker's realized gain / loss rows, applied in place of that account's sales), the J.P. Morgan Self-Directed Investing (Chase) activity and realized gain / loss CSVs (columns found by name), OCC symbols from option descriptions |
| harvest_risk.cpp | P&L by ticker (realized this year, unrealized now; options under their stock) and the harvest by risk: weakest EPS first, sell or trim to a net realized target, wash sale holds (IRA buys permanent), the cash raised, the year's last weekday |
| tax.cpp | the code: the BUY / SELL split into opens and closes, lot matching, the wash sale rule (30 days either side, every account, IRA buys permanent, the holding period carried), the Section 1256 year-end mark, netting and the loss limit, the 0 / 15 / 20% stacking, the NIIT, the greedy harvest |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_tax.cpp (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_tax && cpp/build/tests/test_tax data

## Notes

A law change is a data change: the brackets, the 0% / 15% amounts, the standard deduction, the NIIT and the loss
limit come from data/tax/<year>/federal.json (2026 read from IRS Rev. Proc. 2025-32). Spot crypto has no wash sale
rule under 2026 law; `ott tax profile --crypto-wash on` turns it on if that changes.
