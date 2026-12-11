# ott_manager/tests

The process manager's tests: the market clock, the router, the channels with a fake transport and notifier (nothing is
sent anywhere), the settings files, the schedules, the manager with fake jobs on a fake clock, and the watchers on fixed
data. Files only in the system's scratch folder.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | `test_manager` -> cpp/build/tests/test_manager |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_manager.cpp | NYSE holidays and early closes, sessions, the router's de-duplication, rules, cooldowns (the event's own too), quiet hours, the daily cap, mutes, Pushover and ntfy requests on a fake transport, the settings files, the schedules, jobs, events, failures, stale jobs, commands, the status file, and the watchers (movers, crypto movers, moves, volume, filings, headlines, the RSS reader, earnings, positions, watch.json) |
