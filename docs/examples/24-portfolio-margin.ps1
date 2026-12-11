# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 24-portfolio-margin: a portfolio margin account: 100 shares, then a protective put that raises the buying power; the account after.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott account init --type portfolio
ott order buy SPY 100 --yes
ott order buy SPY261218P00590000 1 --preview
ott order buy SPY261218P00590000 1 --yes
ott positions
Pop-Location; Remove-OttScratch
