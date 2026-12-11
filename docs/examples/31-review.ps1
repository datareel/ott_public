# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 31-review: two days of kept SIP picks labelled on cached bars, a few virtual trades, then the scoreboard and the replay.
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 600
ott data import --csv syn.csv
Set-Content -Path dec08.json -Value '{"schema":"ott_scan_sip/1","session_day":"2026-12-08","phase":"regular","daytrade":[{"Ticker":"SPY","Side":"long","Entry":576,"Stop":571,"Target_1":583,"Target_2":592}],"session":[],"shorts":[]}'
Set-Content -Path dec09.json -Value '{"schema":"ott_scan_sip/1","session_day":"2026-12-09","phase":"regular","daytrade":[{"Ticker":"SPY","Side":"long","Entry":580,"Stop":575,"Target_1":590,"Target_2":600}],"session":[],"shorts":[{"Ticker":"SPY","Short_Entry":603,"Stop_Cover":606,"Cover_Target_1":596,"Cover_Target_2":590}]}'
ott review record dec08.json --at 2026-12-08T09:00
ott review record dec09.json --at 2026-12-09T09:00
ott chart SPY --5m --bars 0 --json | Set-Content -Path spy5m.json
ott review import-bars spy5m.json
ott review label all --cache-only --now 2026-12-10T12:00
ott review picks all
ott account init --type margin
ott order buy SPY 20 --at 2026-12-09T10:00 --tag gap --yes
ott order sell SPY 20 --at 2026-12-09T11:30 --tag gap --yes
ott order short SPY 30 --at 2026-12-09T11:30 --tag sip --yes
ott order cover SPY 30 --at 2026-12-09T15:30 --tag sip --yes
ott journal note "chased the gap; waited for the short entry" --kind lesson --symbol SPY --at 2026-12-09T16:05
ott trades all
ott review scoreboard --from 2026-12-07 --to 2026-12-09
ott replay 2026-12-09
Pop-Location; Remove-OttScratch
