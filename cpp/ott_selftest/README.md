# ott_selftest

Checks that the vendored DataReel 7.5 and ott_common work on this node, before any OTT program runs on it (as
osa_prod's osa_selftest and oca_prod's oca_selftest; the DataReel checks are osa_selftest's): the 64-bit database
engine, a database record written and read back, 1,000 B-tree keys inserted, found and walked in order, 500 vectors
in a vector index where `Exact()` finds each stored vector first and `Search()` agrees with it, the platform layer
(private folder, atomic replace, file lock), and OOA's quote store (write, find, chain, reopen).

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott_selftest` -> cpp/bin/ott_selftest |
| Runs from | by hand, after every build on a node; `ctest` (test_selftest) |
| Writes | a new folder in the system scratch folder (removed), or the folder given as its argument |

## Files

| File | What it is for |
|---|---|
| ott_selftest.cpp | the checks; one line per check, exit 0 when all pass |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ott_selftest && cpp/bin/ott_selftest
