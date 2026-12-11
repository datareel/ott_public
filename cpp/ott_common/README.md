# ott_common

Code every OTT program shares. Phase 1 holds the platform layer: the one place with POSIX-only or Win32-only calls,
so the rest of OTT builds unchanged on Linux (GCC 11+) and Windows (Visual Studio 2022+, x64).

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott_common` (static library) |

## Directories

| Directory | What it is for |
|---|---|
| platform/ | paths, the data folder default, environment, process, console, time, atomic replace, private folders, file locks (it has its own README.md) |
| tests/ | test_platform.cpp (it has its own README.md) |
