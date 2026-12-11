# ott_common/tests

The platform layer's unit tests (on ott_engine/tests/test_main.h). Files go to the system scratch folder, removed at
the end.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `test_platform` -> cpp/build/tests/test_platform |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_platform.cpp | names and paths, the environment, the wall clock, atomic replace, a private folder (mode 700 on Linux), the file lock's exclusion |
