# data/tax/2026

Tax year 2026's federal tables, read from IRS Rev. Proc. 2025-32 (the inflation adjustments for 2026, with the
2025 law's changes) on 2026-12-08.

| | |
|---|---|
| Status | being built (phase 4) |
| Reads | read by `ott tax estimate`, `report`, `harvest`, `methods` |
| Writes | nothing writes here |

## Files

| File | What it is for |
|---|---|
| federal.json | the brackets for single, mfj, mfs and hoh (Rev. Proc. 2025-32 section 3.01 tables 1-4), the 0% and 15% long-term amounts (section 3.03), the standard deduction (section 3.14), the 3.8% NIIT thresholds and the $3,000 ($1,500 mfs) capital loss limit (statute, not indexed), the Section 1256 60% long-term share |

## Notes

test_tax checks the brackets against the tax amounts the revenue procedure prints at each bracket's top (for
example single $640,600 -> $192,979.25). A new year: copy this folder to <year>/, put in that year's revenue
procedure's numbers, and add its checks to test_tax.
