# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 23-journal-trades: two tagged round trips, a loss review note, the day's journal, the round trips and their stats, both CSV exports.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott order buy SPY 20 --limit 575 --tif GTC --tag dip --at 2026-12-07T16:30 --yes
ott order sell SPY 20 --limit 600 --tif GTC --tag dip --at 2026-12-08T16:30 --yes
ott order buy SPY 10 --tag breakout --at 2026-12-09T11:45 --yes
ott order sell SPY 10 --tag breakout --at 2026-12-09T15:55 --yes
ott journal note "bought the breakout late, after the move" --kind loss_review --symbol SPY --at 2026-12-09T16:05
ott journal 2026-12-09
ott trades all
ott trades export all --csv trips.csv
ott journal export all --csv journal.csv
Pop-Location; Remove-OttScratch
