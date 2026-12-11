# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 12-sources-offline: the data sources, one source's settings with its limits and terms, and the fallback order changed and put back (no request is sent).
. "$PSScriptRoot\_setup.ps1"
Push-Location $env:OTT_DATA
# ----
ott sources list
ott sources show finra
ott sources order bars_daily
ott sources order bars_daily --set yfinance,coinbase
ott sources order bars_daily --reset
Pop-Location; Remove-OttScratch
