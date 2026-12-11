# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 25-option-stop: a long call with its stop: the chain and the contract's price, a limit buy, a sell stop that fills as the stock falls, the trade.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott chain SPY --exp 2026-12-11 --at 2026-12-07T10:00
ott price SPY261211C00600000 --at 2026-12-07T10:00
ott order buy SPY261211C00600000 2 --limit 8.10 --at 2026-12-07T10:00 --yes
ott order sell SPY261211C00600000 2 --stop 5.00 --tif GTC --at 2026-12-07T10:01 --yes
ott order list
ott trades all
Pop-Location; Remove-OttScratch
