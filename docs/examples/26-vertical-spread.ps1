# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 26-vertical-spread: two vertical spreads as combos in a margin account: a call debit spread and a put credit spread, then the positions.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott account init --type margin
ott chain SPY --exp 2026-12-18
ott order combo 'BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1' 2 --limit 3.00 --tag bull-call --yes
ott order combo 'STO:SPY261218P00600000*1|BTO:SPY261218P00590000*1' 1 --limit -5.50 --tag put-credit --yes
ott order list
ott positions
Pop-Location; Remove-OttScratch
