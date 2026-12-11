# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 30-cone-patterns: five days of synthetic SPY quotes turned into cached bars, then OSA's forecast cone and pattern detectors on them, offline.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out syn.csv --underlying SPY --spot 600 --days 5 --start 2026-12-03 --seed 1 --strikes 600
ott data import --csv syn.csv
ott screen gainers
ott chart SPY --5m --bars 0 --json | Set-Content -Path spy5m.json
ott chart SPY --1m --bars 0 --json | Set-Content -Path spy1m.json
ott review import-bars spy5m.json
ott review import-bars spy1m.json
ott cone SPY --day 2026-12-09 --at 15:00 --buy 607 --t1 612 --stop 603 --source cache
ott patterns SPY --day 2026-12-09 --at 15:00 --no-daily --all --source cache
ott watchlist add SPY NVDA AMD --list day
ott watchlist --list day
Pop-Location; Remove-OttScratch
