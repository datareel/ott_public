# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 41-manager-setup: the process manager's settings, jobs and alert rules, set up without starting it (nothing is sent).
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott manager init
ott manager jobs
ott jobs list
ott alerts rule set "my names" --symbols NVDA,AMD --kinds news,filing,halt --channels desktop --min-priority high --cooldown 30
ott alerts rule disable "my names"
ott alerts mute GME
ott alerts rules
ott alerts list --day 2026-12-09
Pop-Location; Remove-OttScratch
