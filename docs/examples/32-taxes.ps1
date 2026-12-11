# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 32-taxes: virtual stock and crypto trades with a wash sale, then the tax report, lots, wash guard, lot methods, estimate, harvest and Form 8949 rows.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 600
ott data synth --out eth.csv --underlying ETH-USD --spot 3000 --days 3 --seed 2 --expiries 2026-12-01
ott data import --csv spy.csv
ott data import --csv eth.csv
ott order buy SPY 100 --at 2026-12-07T10:00 --yes
ott order sell SPY 100 --at 2026-12-07T15:30 --yes
ott order buy SPY 60 --at 2026-12-08T10:00 --yes
ott order buy SPY 20 --at 2026-12-09T11:00 --yes
ott order buy ETH-USD 2 --at 2026-12-07T10:00 --yes
ott order sell ETH-USD 2 --at 2026-12-08T15:00 --yes
ott order buy ETH-USD 1 --at 2026-12-09T10:00 --yes
ott tax profile --status single --other-income 90000 --state-rate 0.05
ott tax report --virtual --year 2026
ott tax lots --virtual --date 2026-12-09 --price SPY=586.48,ETH-USD=2921.60
ott tax wash ETH-USD --virtual --date 2026-12-09
ott tax wash SPY --virtual --date 2027-01-10
ott tax methods SPY 30 --price 590 --virtual --date 2026-12-09
ott tax estimate --virtual --year 2026 --date 2026-12-09
ott tax harvest --virtual --date 2026-12-09 --price SPY=586.48,ETH-USD=2921.60
ott tax 8949 --virtual --year 2026
Pop-Location; Remove-OttScratch
