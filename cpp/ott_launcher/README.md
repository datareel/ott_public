# ott_launcher

The OTT app launcher (docs/PLAN.md section 10): one window of square tiles, one per OTT window, from a plain text
configuration. A copy of ooa_prod's launcher (itself osa_prod's), with the paths and the starting of apps moved onto
ott::platform so it builds on Linux and Windows (the changes are listed at the top of launcher_config.h).

Click a tile to start its window; right-click for its log and command; hover for its description. The dot is green
while an app the launcher started runs, grey when it can start, red when it cannot (hover says why). Apps start
detached (closing the launcher leaves them running), their output in ~/.cache/ott_launcher/<name>.log. Add an app
with Add... or by editing the file (Edit config, then Reload).

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 |
| Builds | `ott_launcher` -> cpp/bin/ott_launcher (skipped when no wxWidgets is found) |
| Runs from | the GNOME menu (OTT Apps, share/applications/ott_launcher.desktop) or by hand: `ott_launcher [--config=FILE]`; `--list` and `--check` print the apps with no window; `--snapshot=FILE.png` |
| Reads | `$OTT_LAUNCHER_CONFIG`, else ~/.config/ott/ott_launcher.cfg (written from share/ott_launcher.example.cfg on the first run) |
| Writes | that file (Add...), `<config>.offered`, `<config>.window`, ~/.cache/ott_launcher/<name>.log and <name>.pid |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| launcher_config.h | the configuration (no GUI): read, add an app, merge the example's new apps, the command line, start an app |
| ott_launcher.cpp | the window: the tiles, the Add dialog, the buttons, the state timer; `--list`, `--check`, `--snapshot` |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | the configuration's test, no window (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ott_launcher
    OTT_LAUNCHER_CONFIG=/scratch/launcher.cfg cpp/bin/ott_launcher --check
    # the window, headless (never on the desktop's display):
    env -u DISPLAY -u WAYLAND_DISPLAY -u DBUS_SESSION_BUS_ADDRESS GDK_BACKEND=x11 dbus-run-session -- \
      mutter --headless --wayland --virtual-monitor 1400x900 --wayland-display=ott-test-1 -- \
      cpp/bin/ott_launcher --config=/scratch/launcher.cfg --snapshot=/scratch/launcher.png
