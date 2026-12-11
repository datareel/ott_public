# applications

The GNOME menu entries (freedesktop .desktop files). `cmake --install` puts them in `<prefix>/share/applications`
with the icon theme sizes in `<prefix>/share/icons/hicolor` (Icon=ott). The file name is the program's name, so GNOME
on Wayland matches the window (its app id) to the entry.

| | |
|---|---|
| Status | being built (phase 3) |

## Files

| File | What it is for |
|---|---|
| ott_monitor.desktop | OTT Monitor: the process manager's window (`ott_monitor`) |
| ott_launcher.desktop | OTT Apps: the launcher's tiles (`ott_launcher`) |
| ott_docs.desktop | OTT Documentation: the bundled manual in the browser (`ott docs`, docs/html) |
