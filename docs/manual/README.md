# manual

The OTT manual's source (PLAN.md phase 8): one Markdown page per topic. automate/docs/build_docs.py turns them into
docs/html/ (bundled with every package; `ott docs` opens it) and the website's /tools/docs/ pages. NN orders the
pages; the front matter's group names the side menu's section.

| | |
|---|---|
| Status | being built (phase 8) |
| Language | Markdown (with the extras listed in automate/docs/build_docs.py) |
| Runs from | automate/docs/build_docs.py |

## Files

| File | What it is for |
|---|---|
| 00-index.md | Open Trading Tools: a manual set of command line and desktop tools for stocks, crypto and options, with virtual trading, scans, plans, alerts, review and taxes. |
| 01-install.md | Install OTT from the RPM, the Linux tarball, the Windows installer or zip, or build it from source. |
| 02-quickstart.md | Ten minutes with OTT, offline and with no money at risk - test data, a quote, an option chain, a virtual buy and your positions. |
| 10-market-data.md | Where OTT's prices come from and how to read them - the quote store, quotes, charts, screens, option chains and pricing, the free data sources and ott fetch. |
| 11-keys.md | Keep the data source and broker keys in OTT's encrypted key database with ott keys, or read a drsecrets copy on a shared node - never in a file, the environment or an argument. |
| 12-feeds.md | Stream live crypto and stock quotes and poll option chains into the quote store with ott feed run, check them with ott feed status, and let the process manager keep them running. |
| 20-virtual-trading.md | Trade stocks, shorts, crypto spot and perpetual futures in OTT's virtual accounts - market and limit orders, option stops, margin, positions, the journal and your round trips - with no money at risk. |
| 21-options.md | Option symbols, chains and prices, single-leg orders with stops, spreads and other combos, covered calls and cash-secured puts, option margin, and the options plan - all in the virtual account. |
| 22-brokers.md | Connect OTT to Alpaca, Webull, Schwab and Coinbase - paper trading first at Alpaca, every order previewed and checked by the risk gate, and live trading off until you turn it on. |
| 30-scans-and-plans.md | Find day trades, swing trades, long holds and coins in play with OSA's and OCA's own methods, then check one symbol with its plan, forecast cone, patterns, indicators and news. |
| 31-review.md | Keep each scan's picks, label what they did on the bars, score every method beside your own trades, and replay a day - the learning loop. |
| 32-taxes.md | Every lot and its gain, wash sales, the year's tax estimate, which positions to sell for a loss, the wash sale guard before a buy, and Form 8949 rows - from your broker exports or the virtual trades. |
| 33-utilities.md | Seventeen trading calculators - average down, targets, position size, reward / risk, short P/L, fees, options, payoff, expected move, margin, futures, compound growth, dollar cost average and wash sale dates - from the command line, an interactive menu, or the standalone ott-utils program. |
| 40-manager-and-alerts.md | Run OTT's scans and watchers on a schedule with the process manager, and get price, news, halt, options flow and position alerts on the desktop, by e-mail, by text or on your phone. |
| 41-windows.md | The OTT launcher and every desktop window - the order ticket, positions, chain, chart, scanner, plan, journal, trades, review, taxes, alerts, brokers, monitor and settings - and the options they share. |
| 90-commands.md | Every ott command, its subcommands and every option, grouped by area, with the global options, the exit codes and the --json schemas. |
| 91-config.md | The data folder and every file in it, the environment variables, each settings file and its keys, the launcher's tiles, the broker switches and the manager's settings. |
| 92-troubleshooting.md | The common errors, what each one means and how to fix it, and how to collect the logs when you need help. |
| 93-faq.md | Short answers to the questions people ask first - money, data, accounts, keys, platforms and what OTT will and will not do. |
| 94-glossary.md | The trading, options, crypto, tax and OTT terms used on these pages, each in a few plain sentences. |
| 95-ai-agents.md | The files that let an AI agent help you build, install, set up and connect OTT - AGENTS.md, the task guides and llms.txt - and the rules every agent follows. |

## Notes

After a change: `python3 automate/docs/build_docs.py` (and `--site` for the website). A page that embeds an example
needs its output: `sh automate/docs/run_examples.sh cpp/bin/ott --write NAME`. No ownership claims on names (none are claimed), no person's
name, no AI vendor names.
