# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 01-quickstart: three days of synthetic SPY quotes and options, a quote, a chain, one virtual buy, the positions.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv syn.csv
ott quote SPY
ott chain SPY --exp 2026-12-11 --at 2026-12-09T16:00
ott order buy SPY 10 --yes
ott positions
Pop-Location; Remove-OttScratch
