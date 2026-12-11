#!/bin/bash
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# ----------------------------------------------------------- //
# Shell Script File
# Produced By: DataReel Software Development Team
# File Creation Date: 12/08/2026
# Date Last Modified: 12/08/2026
# Copyright (c) 2001-2026 DataReel Software Development
# ----------------------------------------------------------- //
# Copies the OTT icon (the owner's ocacore ott_icon folder: the SVG masters and the PNG exports) into share/icons and
# makes what it does not have: the PNG sizes 20, 22 (from ott-icon-small.svg, the one drawn for 16-32 px), 40 and 96
# (from ott-icon.svg), and ott.ico with every Windows size (16, 20, 24, 32, 40, 48, 64, 96, 128, 256; each the PNG of
# that size, not a downscale). Run by hand when the art changes; the build only reads the results.
#
# Usage: share/icons/make_icons.sh SOURCE_DIR   (needs rsvg-convert and python3 with Pillow)
# ----------------------------------------------------------- //
set -euo pipefail
SRC=${1:?usage: make_icons.sh SOURCE_DIR (the ott_icon folder)}
HERE=$(cd "$(dirname "$0")" && pwd)
for t in rsvg-convert python3; do command -v $t >/dev/null || { echo "make_icons: $t is not installed" >&2; exit 1; }; done
for f in ott-icon.svg ott-icon-small.svg ott-mark.svg; do cp "$SRC/$f" "$HERE/$f"; done
for n in 16 24 32 48 64 128 256 512 1024; do cp "$SRC/png/ott-icon-$n.png" "$HERE/png/"; done
for n in 256 512; do cp "$SRC/png/ott-mark-$n.png" "$HERE/png/"; done
for n in 20 22; do rsvg-convert -w $n -h $n "$HERE/ott-icon-small.svg" -o "$HERE/png/ott-icon-$n.png"; done
for n in 40 96; do rsvg-convert -w $n -h $n "$HERE/ott-icon.svg" -o "$HERE/png/ott-icon-$n.png"; done
python3 -I - "$HERE" <<'PY'
import sys
from PIL import Image
here = sys.argv[1]
sizes = [16, 20, 24, 32, 40, 48, 64, 96, 128, 256]
imgs = [Image.open(f"{here}/png/ott-icon-{n}.png").convert("RGBA") for n in sizes]
imgs[-1].save(f"{here}/ott.ico", format="ICO", sizes=[(n, n) for n in sizes], append_images=imgs[:-1])
got = sorted(Image.open(f"{here}/ott.ico").info["sizes"])
assert got == [(n, n) for n in sizes], got
print("ott.ico:", ", ".join(str(s[0]) for s in got))
PY
