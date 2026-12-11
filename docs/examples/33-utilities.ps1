# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 33-utilities: the stock calculators: average down, targets, position size, reward / risk, percent change, short P/L, fees, compound growth, dollar cost average, wash sale dates.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott util --list
ott util average_down --held 100 --avg 20 --add 100 --price 14 --target 22
ott util price_targets --price 50 --shares 100 --tp "5 10" --sl "3 7"
ott util position_size --account 25000 --risk 1 --entry 50 --stop 48
ott util reward_risk --entry 50 --stop 48 --targets "54 58"
ott util percent_change --start 40 --end 50 --tsv
ott util short_pl --short 40 --cover 35 --shares 100 --rate 3 --days 10
ott util fees --price 50 --shares 100 --commission 0.65 --sec-rate 27.8 --taf 0.000166
ott util compound --start 10000 --rate 1 --periods 12 --add 500
ott util dca --buys "50:1000 45:1000 40:1000" --price 47
ott util wash_sale --date 2026-12-07
Pop-Location; Remove-OttScratch
