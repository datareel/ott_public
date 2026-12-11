#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 40-price-alerts: price alerts and watch lists on synthetic SPY quotes, then the positions watcher by hand (offline).
# compare-ignore: set [0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9:]{8}
. "$(dirname "$0")/_setup.sh"
# ----
ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
ott data import --csv syn.csv
ott alert add SPY --above 605
ott alert add SPY --below 590
ott alert check --at 2026-12-09T16:00
ott alert list
ott alert rm 1
ott watchlist add SPY NVDA BTC-USD
ott watchlist add AMD MU --list chips
ott watchlist lists
ott watchlist --list chips
ott order buy SPY261211C00600000 2 --yes
ott watch positions
