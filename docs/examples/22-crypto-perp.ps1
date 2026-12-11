# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 22-crypto-perp: the virtual crypto account: spot BTC bought and partly sold, a 5x perpetual short, a resting limit cancelled, a partial cover, funding.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# btc.csv (the first line below): six hand-made BTC-USD quotes, 2026-12-08 09:00 to 2026-12-09 16:00 ET (test data, not market data)
# ----
Set-Content -Path btc.csv -Value 'time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest','2026-12-08T09:00:00,U,BTC-USD,89990,90010,90000,,,,','2026-12-08T15:00:00,U,BTC-USD,90990,91010,91000,,,,','2026-12-08T21:00:00,U,BTC-USD,92490,92510,92500,,,,','2026-12-09T06:00:00,U,BTC-USD,91790,91810,91800,,,,','2026-12-09T12:00:00,U,BTC-USD,90490,90510,90500,,,,','2026-12-09T16:00:00,U,BTC-USD,89890,89910,89900,,,,'
ott data import --csv btc.csv
ott quote BTC-USD
ott order buy BTC-USD 0.25 --at 2026-12-08T09:05 --yes
ott order short BTC-PERP 0.5 --leverage 5 --at 2026-12-08T21:05 --yes
ott order buy BTC-PERP 0.1 --limit 85000 --at 2026-12-08T21:06 --yes
ott order sell BTC-USD 0.1 --at 2026-12-09T12:05 --yes
ott order cancel C3 --yes
ott order cover BTC-PERP 0.2 --yes
ott order list
ott positions
ott journal 2026-12-09
Pop-Location; Remove-OttScratch
