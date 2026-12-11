# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 90-reference: the version, the store's span, and the --json answers the windows read (bars and positions).
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott version
ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv syn.csv
ott data span
ott chart SPY --1h --bars 3 --json
ott order buy SPY 10 --yes
ott positions --json
Pop-Location; Remove-OttScratch
