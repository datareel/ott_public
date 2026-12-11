# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 34-option-calculators: the option, payoff, expected move, margin and futures calculators.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott util option --spot 600 --strike 610 --days 30 --vol 20
ott util option --spot 600 --strike 610 --days 30 --price 6.50
ott util option --spot 600 --strike 590 --days 30 --vol 20 --right put
ott util payoff --legs "buy call 600 12.40, sell call 620 4.90"
ott util expected_move --price 600 --iv 20 --days 30
ott util margin --price 50 --shares 200 --side short
ott util futures --entry 90000 --leverage 5 --qty 0.5 --side short --funding 0.01 --hours 24
Pop-Location; Remove-OttScratch
