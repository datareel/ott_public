# ott_manager

The process manager (`ott manager`, `ott alerts`, the Monitor window; docs/manager.md, docs/PLAN.md section 5). One
process per data folder runs the automated jobs on the market clock (screener movers, crypto movers, price alerts and
watch list moves, news and SEC filings, the virtual positions, earnings dates, wash sale windows, the SIP / TAM / CIP
scans), each job as its own `ott` child with a time limit. It reads the events each job reports, sends them through the
alert router (rules, de-duplication, cooldowns, quiet hours, a daily cap, mutes) to the event log, the desktop,
Pushover, ntfy, e-mail and text (SMTP over TLS), and watches its own jobs (failing, stale). It never places an order.

| | |
|---|---|
| Status | being built (phase 2, started on request 12/08/2026) |
| Language | C++17 |
| Builds | `ott_manager` (static library: ott_data for HTTP, nlohmann/json, ott_common's platform layer) |
| Runs from | `ott manager run` (in a terminal, or started in the background by `ott manager start` / `ensure`, a systemd user unit, cron or Task Scheduler); the window `ott_monitor` reads its files |
| Reads | `<data>/manager/manager.json`, `alerts.json`, `watch.json` (missing: the built-in settings), `control/*.json` (commands); the Pushover key from the key database (never a file, an argument or a log) |
| Writes | `<data>/manager/status.json`, `alert_state.json`, `events/DAY.jsonl`, `jobs/<job>.events`, `manager.lock`, `names.tsv`; `<data>/logs/manager.log`, `job_<job>.log`; never inside osa_data, oca_data or ooa_data |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| market_clock.h | the market clock: Eastern time, NYSE holidays (rule based, Good Friday from Easter), early closes, the sessions (pre 04:00, regular 09:30 to the close, after to 4 hours past it) |
| market_clock.cpp | the code: DST, the holiday rules, the early closes |
| alert_router.h | events (kind, key, priority, state event / open / clear, a cooldown of its own), rules, the alert settings, the channel interface, the router |
| alert_router.cpp | the code: the events file, the settings file, the de-duplication and its state file, quiet hours, the daily cap, mutes |
| channels.h | the channels: desktop (notify-send / a Windows toast), Pushover (the key from the key database), ntfy (a topic), e-mail and text (SMTP over TLS with DataReel gxsSMTPClient; the login from the key database) |
| channels.cpp | the code: the requests (form POST, headers), the key wiped after each send |
| watchers.h | the watchers: market data already fetched in, events out (movers, crypto movers, moves and volume spikes, SEC filings, headlines, earnings, positions), and watch.json |
| watchers.cpp | the code: the thresholds and their steps, the headline match (the ticker or the company's short name), the filing priorities |
| manager.h | the jobs and their schedules, manager.json, the paths, the manager (commands, jobs in threads, health, the status file), the CLI and window helpers |
| manager.cpp | the code: the built-in jobs, the schedules, the job runs and their logs, the health alerts, the status file, the control files |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_manager.cpp (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_manager && cpp/build/tests/test_manager

## Notes

The jobs are `ott` commands (`ott watch ...`, `ott scan ... --events FILE`, `ott tax wash --all`): each can be run by
hand to see what it would report. E-mail and text (SMTP) channels come later.
