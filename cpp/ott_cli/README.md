# ott_cli

The `ott` command line: one program with a subcommand per task (quote, chart, screen, chain, price, order, positions, account, journal, alert, borrow, data, util, keys, sources, fetch, jobs, technicals, cip, scan, plan, tax, watch, manager, alerts). Phase 1 trades virtual only (stocks long and short, options single and multi-leg, crypto spot and futures); `--mode paper` and `--mode live` are refused.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott` -> cpp/bin/ott |
| Runs from | by hand |
| Reads | `<data>/store/` or `--db DIR` |
| Writes | `<data>/store/` (data import), `<data>/virtual/`, `<data>/alerts.csv`, `<data>/borrow.csv`, `<data>/manager/` and `<data>/logs/` (the process manager), `<data>/watchlist.txt` and `<data>/watchlists/` (`ott watchlist`), `<data>/settings_history/` (`ott settings`) (`ott util` writes nothing) |

## Files

| File | What it is for |
|---|---|
| ott_cli.cpp | the command line: argument parsing, each subcommand, the order preview and confirmation, the watchers (`ott watch`) and the scans' `--events` |
| manager_cmd.h | `ott manager` and `ott alerts`: the interface |
| manager_cmd.cpp | `ott manager` (start, stop, status, ensure, run, run-now, pause, resume, reload, test, jobs, init, service) and `ott alerts` (list, follow, rules, mute, unmute, test) |
| settings_cmd.h | `ott settings`: the interface (the settings files, the history folder) |
| broker_cmd.h | `ott broker`: the interface (the data folder, the key reader, whether the keys are the shared drsecrets copy) |
| tax_more_cmd.h | the year-end tax commands' interface: `ott tax import-chase`, `pnl`, `harvest --rank eps`, `ott broker fills\|pnl` |
| tax_more_cmd.cpp | those commands: the Chase import (trades.csv, realized.csv, the IRA mark), P&L by ticker, the harvest by risk (EPS from a file, by hand or SEC EDGAR), a broker's fills as trades (opening lots from the positions) |
| broker_cmd.cpp | `ott broker` list, account, positions, orders, fills / pnl (tax_more_cmd.cpp), order (preview, the gate, --yes), cancel, replace, enable / disable, risk, log; --recorded |
| feed_cmd.h | `ott feed`: the interface (the data folder, the sources folder, the quote store, the key reader) |
| feed_cmd.cpp | `ott feed run` (one thread a feed, the changed quotes into the quote store every few seconds, `<data>/feed/status.json`, reconnects with back-off) and `ott feed status` |
| review_cmd.h | `ott review` and `ott replay`: the interface (the picks store, the journal callback) |
| review_cmd.cpp | `ott review` (record, picks, label, scoreboard, import-bars) and `ott replay` (the day again; --rerun: OSA's SIP on the saved inputs) |
| settings_cmd.cpp | `ott settings` (list, show, set, history, diff, restore): each file checked by its loader, the older versions kept in `<data>/settings_history/` |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ott
    automate/tests/run_ott_cli_tests.sh cpp/bin/ott

## Notes

Every command and option, with real output: [docs/cli.md](../../docs/cli.md).
