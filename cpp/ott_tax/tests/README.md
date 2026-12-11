# ott_tax/tests

The tax tools' tests: made-up trades, the repo's data/tax tables, files only in the system's scratch folder.

| | |
|---|---|
| Status | being built (phase 4) |
| Language | C++17 |
| Builds | `test_tax` -> cpp/build/tests/test_tax |
| Runs from | `ctest --test-dir cpp/build` (argument 1: the repo's data folder) |

## Files

| File | What it is for |
|---|---|
| test_tax.cpp | holding periods, IRS Publication 550's two wash sale examples, wash sales from earlier buys, the holding period carried, partial replacements, the lot methods, IRA and crypto rules, options and shorts, Section 1256, the 2026 tables against the amounts Rev. Proc. 2025-32 prints, the estimate, harvest, the guard, Form 8949, the CSV, journal, profile and replacements files |
