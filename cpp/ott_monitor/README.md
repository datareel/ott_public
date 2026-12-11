# ott_monitor

The process manager's window (C++ wxWidgets; docs/manager.md, docs/PLAN.md section 5.2): the manager (running or not,
the market session, the channels and why one is off; Start, Stop, Reload settings, Test alert), the jobs (state,
schedule, last good run, next run, runs, failures, events, the last error; Run now, Pause, Resume; a double click shows
the job's log), the alerts as they come (newest first; a double click shows one and puts its command on the
clipboard), and a tray icon (the OTT icon with a status dot: green running, red a problem open, gray stopped; cpp/ott_icon). It only reads the manager's files and
writes command files: closing it never stops the manager. About (and the tray's About / Legal notices) shows the
version and NOTICE (built into the program at configure time).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17, wxWidgets 3.3 (static on Linux: ~/3plibs/wxWidgets-3.3.4_epdb_rhel<N>, or OTT_WX_CONFIG; Windows: wxWidgets_ROOT_DIR) |
| Builds | `ott_monitor` -> cpp/bin/ott_monitor (skipped when no wxWidgets is found) |
| Runs from | by hand: `ott_monitor [--data-dir DIR]`; `--snapshot=FILE.png` writes the window to a PNG and exits; `--icons=DIR` writes the window and tray icons as PNGs and exits |
| Reads | `<data>/manager/status.json`, `events/DAY.jsonl`, `<data>/logs/job_<job>.log` |
| Writes | `<data>/manager/control/*.json` (commands); Start runs `ott manager start` |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_monitor.cpp | the window: the manager line, the jobs table, the alert feed, the job log and event dialogs, the tray icon, the snapshot |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ott_monitor
    # headless (never on the desktop's display):
    env -u DISPLAY -u WAYLAND_DISPLAY -u DBUS_SESSION_BUS_ADDRESS GDK_BACKEND=x11 dbus-run-session -- \
      mutter --headless --wayland --virtual-monitor 1400x900 --wayland-display=ott-test-1 -- \
      cpp/bin/ott_monitor --data-dir DIR --snapshot=/path/monitor.png
