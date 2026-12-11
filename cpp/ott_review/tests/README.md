# ott_review/tests

The review tools' tests (ctest test_review).

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17 |
| Builds | `test_review` -> cpp/build/tests/test_review |
| Runs from | ctest |
| Reads | the made-up logs it writes (the compare test) |
| Writes | a scratch folder in the system temp folder (made-up OSA, OCA and OOA logs), removed at the end |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| test_review.cpp | fills from stock, option and crypto entries, tags, round trips with a flip, the summary, buckets, a day; the compare: periods, average cost P/L, each platform's logs, the filters |
