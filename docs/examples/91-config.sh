#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# 91-config: the virtual account's settings and the borrow table, read back through ott settings.
. "$(dirname "$0")/_setup.sh"
# ----
ott account init --type margin --cash 50000 --per-contract 0.50 --borrow-rate 0.04
ott settings show account
ott borrow set GME htb --rate 0.25
ott borrow
ott settings show borrow
