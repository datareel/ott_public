# share

Files the programs install next to themselves, not code: the OTT icon, the GNOME menu entries and the launcher's example configuration. `cmake --install`
puts them in `<prefix>/share` (cpp/CMakeLists.txt, the install rules at the end); the Windows installer (after phase 3)
uses icons/ott.ico.

| | |
|---|---|
| Status | being built (phase 3) |

## Directories

| Directory | What it is for |
|---|---|
| icons/ | the OTT icon: the SVG masters, PNG 16-1024, ott.ico, and the script that makes the missing sizes (it has its own README.md) |
| applications/ | the GNOME .desktop menu entries (it has its own README.md) |

## Files

| File | What it is for |
|---|---|
| ott_add_path.sh | Linux: installed as `<prefix>/bin/ott_add_path`; each user runs it once to add that bin folder to the PATH in ~/.bashrc (and ~/.zshrc, ~/.cshrc, ~/.tcshrc when present); `--remove` undoes it |
| ott_launcher.example.cfg | the launcher's apps: copied to ~/.config/ott/ott_launcher.cfg on its first run (installed as `<prefix>/share/ott/ott_launcher.example.cfg`) |
