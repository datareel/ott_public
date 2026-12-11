# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 10-quotes-charts: two synthetic stocks in the quote store; quotes now and at an earlier moment, charts, a JSON chart, the screens.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data synth --out qqq.csv --underlying QQQ --spot 520 --days 3 --seed 2 --strikes 510,520,530 --expiries 2026-12-18
ott data import --csv spy.csv
ott data import --csv qqq.csv
ott data span
ott quote SPY QQQ SPY261211C00600000
ott quote SPY --at 2026-12-08T12:00
ott chart SPY --1h --height 6
ott chart QQQ --1d --json
ott screen gainers
ott screen losers --limit 5 --min-price 550
Pop-Location; Remove-OttScratch
