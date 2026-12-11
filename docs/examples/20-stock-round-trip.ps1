# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 20-stock-round-trip: a stock round trip: a preview, a limit buy that waits for its price, a limit sell, the order list, the account and the trade.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott order buy SPY 20 --limit 575 --preview --at 2026-12-07T16:30
ott order buy SPY 20 --limit 575 --tif GTC --tag dip --at 2026-12-07T16:30 --yes
ott order sell SPY 20 --limit 600 --tif GTC --tag dip --at 2026-12-08T16:30 --yes
ott order list
ott positions
ott trades all
Pop-Location; Remove-OttScratch
