# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 11-chains-pricing: option chains by expiry and at an earlier moment, and one contract priced with Black-Scholes and the binomial tree.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott chain SPY --exp 2026-12-18
ott chain SPY --exp 2026-12-11 --at 2026-12-08T12:00
ott price SPY261218C00600000
ott price SPY261218C00600000 --spot 595 --vol 0.25
ott price SPY261218P00590000 --rate 0.05 --yield 0.013
Pop-Location; Remove-OttScratch
