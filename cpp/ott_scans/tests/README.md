# ott_scans/tests

The scan methods' parity tests: each recomputes a fixture its source's own code made (automate/tests/fixtures) and
must give the same numbers (the same double; 1e-12 relative allowed for another compiler).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | `test_scans` -> cpp/build/tests/test_scans |
| Runs from | `ctest --test-dir cpp/build` (with the fixtures folder as its argument) |

## Files

| File | What it is for |
|---|---|
| test_scans.cpp | OCA's CIP indicators (every column on 1,500 hourly bars over a daylight saving change, both VWAP forms, the Eastern day bars) OCA's CIP signals (24 coin cases, every row character for character) the CIP day trades (the whole coin rows, block levels and day trade lists, line for line) and the CIP universe (snapshot, universe, gainers, UTC text) |
