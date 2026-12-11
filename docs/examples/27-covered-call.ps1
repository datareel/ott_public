# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 27-covered-call: a cash account: 100 shares with a covered call, and a cash-secured put; a naked call previewed and refused is shown on the page.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out spy.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv spy.csv
ott account init --cash 150000
ott order buy SPY 100 --yes
ott order short SPY261218C00610000 1 --yes
ott order short SPY261218P00590000 1 --yes
ott positions
Pop-Location; Remove-OttScratch
