# ott_icon

The OTT icon in the C++ windows: the owner's "Open Core" hexagon (share/icons, from the ocacore ott_icon folder). The
PNGs are built into each program (no icon file to find at run time, the same on Linux and Windows): the window icons
at every size, and the tray icon with a status dot. On Windows the .ico is also each .exe's icon resource (Explorer,
the Start menu, shortcuts, the installer).

| | |
|---|---|
| Status | being built (phase 2; the launcher in phase 3 uses the same calls) |
| Language | C++17 header, wxWidgets 3.3; CMake |
| Builds | `ott_icon` (an interface library: this folder and the generated ott_icon_png.h); on Windows ott.rc into ott.exe and ott_monitor.rc (the icon and wx's manifest) into ott_monitor.exe |
| Runs from | inside the wx programs (ott_monitor) |
| Reads | share/icons/png/ott-icon-*.png and share/icons/ott.ico at build time |
| Writes | cpp/build/generated/ott_icon_png.h and ott.rc at configure time (never committed) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_icon.h | `bundle()` the window icons, `image(n)` one size, `badged(n, colour)` the icon with a status dot, `tray(colour)` the tray icon at every tray size |
| ott_icon_embed.cmake | writes ott_icon_png.h: the PNGs (16, 20, 22, 24, 32, 40, 48, 64, 96, 128, 256) as byte arrays |
| ott.rc.in | the Windows resource script of ott.exe: the icon (CMake fills in the .ico's full path) |
| ott_monitor.rc.in | the Windows resource script of the wx windows: the icon and wxWidgets' resources with its Common Controls 6, DPI aware manifest (wx/msw/wx.rc) |

## Test

    cpp/bin/ott_monitor --icons=SCRATCH_DIR    # window-<n>.png and tray-<state>-<n>.png
