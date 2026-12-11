# ott_gui

What the phase 3 windows share (docs/PLAN.md section 10): the look is osamon's (view_common, copied unchanged from
ooa_prod, which has it from osa_prod), so the OTT windows look like the OSA, OCA and OOA ones. Every window gets
its numbers by running the `ott` command line next to it with `--json` in a worker thread (OttCommand): what a window
shows is what `ott` prints, nothing is computed twice. Each window takes `--data-dir=DIR`, `--symbol=T` and
`--snapshot=FILE.png` (write the window once it has its data, then exit: the headless tests).

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (GTK 3 on Linux for the snapshot) |
| Builds | the `ott_gui` library, linked by every phase 3 window (`ott_window()` in cpp/CMakeLists.txt) |
| Runs from | inside the windows |
| Reads | nothing itself: the windows read through `ott ... --json` |
| Writes | the snapshot PNG when asked |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| gui_common.h | WindowOptions, SetOttIcons, ArmSnapshot, OttCommand / RunOtt, PayoffPanel, the list and number helpers |
| gui_common.cpp | the same; PayoffPanel, the list and number helpers are ooa_prod's (cpp/src/gui/gui_common.cpp) unchanged |
| view_common.h | osamon's palette (light and dark), fonts, cards, pills and message boxes: a copy of ooa_prod's cpp/src/gui/view_common.h |
| view_common.cpp | the same, copied unchanged |
