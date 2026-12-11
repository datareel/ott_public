# ott_launcher/tests

The launcher's configuration test (launcher_config.h, no window): ctest points HOME (USERPROFILE on Windows) at
cpp/build/tests/launcher_home, so the configuration, the logs and the pid files are scratch files.

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17 |
| Builds | `test_launcher` -> cpp/build/tests/test_launcher |
| Runs from | `ctest --test-dir cpp/build` (argument 1: the ott program, started with --version) |

## Files

| File | What it is for |
|---|---|
| test_launcher.cpp | reading the file and its bad lines, adding an app, the example's new apps offered once, the command line split and {bin}/{home}/{data}, why an app cannot start, the tile letters and order, starting an app with its log and pid file |
