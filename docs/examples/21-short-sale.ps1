# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 21-short-sale: a short sale in a margin account: the borrow table, a hard-to-borrow stock with --locate, the borrow fee, the cover.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out xyz.csv --underlying XYZ --spot 25 --days 3 --seed 3 --vol 0.6 --strikes 25
ott data import --csv xyz.csv
ott account init --type margin
ott borrow set XYZ htb --rate 0.35
ott borrow
ott order short XYZ 200 --limit 24.50 --at 2026-12-07T09:35 --locate --yes
ott order cover XYZ 200 --limit 23.60 --tif GTC --at 2026-12-07T12:00 --yes
ott journal 2026-12-07
ott positions
ott trades all
Pop-Location; Remove-OttScratch
