# ott_keys/tests

The key database's tests, on a scratch EPDB database in the system's scratch folder with made-up values (never a
real key or the person's own databases). Skipped (exit 77, ctest SKIP) when epdb_auth_tool is not installed.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `test_keys` -> cpp/build/tests/test_keys |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_keys.cpp | password and key file unlock, create, list, set (add, update one field), get, remove, info, a wrong password, bad names and fields |
