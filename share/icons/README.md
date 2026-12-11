# icons

The OTT icon, concept A "Open Core" (the owner's ocacore ott_icon folder, 12/08/2026): an open hexagonal core (the gap:
open source, open research) with a green equity trace breaking out through the opening, in ocacore.com's colors
(navy tile #070b16 to #111a2e; cyan #22d3ee, indigo #818cf8, pink #e879a6; profit green #34d399).

| | |
|---|---|
| Status | being built (phase 2) |
| Builds | nothing; cpp/ott_icon embeds png/ in the wx windows, ott.ico is the Windows .exe resource |
| Runs from | `make_icons.sh SOURCE_DIR` by hand when the art changes |

## Files

| File | What it is for |
|---|---|
| ott-icon.svg | the master app icon (the tile), for 40 px and up; installed as the GNOME scalable icon |
| ott-icon-small.svg | the simplified icon for 16-32 px (no glow or inner hexagon, heavier strokes) |
| ott-mark.svg | the mark only, transparent, for dark backgrounds |
| ott.ico | the Windows icon: 16, 20, 24, 32, 40, 48, 64, 96, 128, 256 (each its own PNG): the .exe resource and the installer |
| make_icons.sh | copies the source folder's files here and makes the missing sizes (PNG 20, 22, 40, 96) and ott.ico |

## Directories

| Directory | What it is for |
|---|---|
| png/ | the icon as PNG at every size (it has its own README.md) |
