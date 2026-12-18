# docs

How to build, run and maintain OTT: the command line, virtual trading, the scans and plans, the process manager and
the windows (phases 1 to 3), review and learning (phase 4); paper and live trading come in later phases: the full plan is [PLAN.md](PLAN.md).

| | |
|---|---|
| Status | being built (phase 8: the manual) |
| Start with | the manual: [manual/00-index.md](manual/00-index.md) (built: html/index.html, `ott docs`); for maintainers [PLAN.md](PLAN.md), then [cli.md](cli.md) and [windows.md](windows.md) |

## Files

| File | What it is for |
|---|---|
| PLAN.md | the full feature plan: assets and trade types, scans, plans, trading, the process manager and alerts, review, taxes, utilities, windows, platforms, phases |
| cli.md | every `ott` command and option, the data folder, the order rules, with real output |
| data_sources.md | the data sources: each source's API, limits, terms and key; the settings and order files; the bar cache; `ott sources` and `ott fetch` |
| scans.md | the scan methods' port log: each method, its source commit, its parity test, its status |
| windows.md | the windows: how they work (`ott ... --json`), their options, each window and what it shows, building, the snapshot tests |
| manager.md | the process manager: the jobs and their schedules, the watchers, the alert rules and channels (desktop, Pushover, ntfy, e-mail, text), the commands, the Monitor window, running it at log on |
| brokers.md | the broker accounts: `ott broker`, paper and live trading, the switches, the risk gate, the keys |
| review.md | review and learning: picks, outcome labels, the scoreboard, replay, notes, the CSV exports |
| tax.md | the tax tools: the trades file, lots and methods, wash sales, the estimate, harvesting, the guard, Form 8949, what is and is not covered |
| wash_sales.md | the wash sale rules (accounts, IRAs, spouse, options, shorts, partial lots, year end, crypto) and how OTT warns before an order |
| engine.md | OOA's engine in OTT: the ooa_prod source commit, what was copied, OTT's changes, how to carry OOA fixes over |
| README_FORMAT.md | the README.md format every directory follows (checked by automate/readme_check.sh) |

## Directories

| Directory | What it is for |
|---|---|
| ai/ | the task guides for AI agents: building, setup, data connections, brokers, tests, troubleshooting (it has its own README.md) |
| manual/ | the manual's source pages, one per topic (it has its own README.md) |
| examples/ | the manual's runnable examples, sh and PowerShell, and their output (it has its own README.md) |
| images/ | the windows' screenshots the manual shows (it has its own README.md) |
| html/ | the built manual (automate/docs/build_docs.py; bundled with every package, opened by `ott docs`; not edited by hand) |
