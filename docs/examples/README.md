# examples

The manual's runnable examples: each NN-name.sh (Linux) and NN-name.ps1 (Windows) makes a scratch data folder, makes
its own test data (synthetic quotes, not market data), runs the commands the page shows, and removes the folder. No
example uses the network, a key or a broker; every order is virtual. The page shows the lines after "# ----" and the
real output in output/NAME.txt.

| | |
|---|---|
| Status | being built (phase 8) |
| Language | sh, PowerShell |
| Runs from | automate/docs/run_examples.sh (Linux), run_examples.ps1 (Windows), or by hand: `OTT=cpp/bin/ott sh docs/examples/01-quickstart.sh` |
| Writes | a scratch folder under $TMPDIR (removed at the end) |

## Files

| File | What it is for |
|---|---|
| _setup.sh | sourced by each .sh: the scratch data folder (OTT_DATA), its removal at exit, and `ott` as $OTT (else the one on the PATH) |
| _setup.ps1 | dot-sourced by each .ps1: the scratch data folder, `ott` that stops on an error, Remove-OttScratch |
| 01-quickstart.sh | three days of synthetic SPY quotes and options, a quote, a chain, one virtual buy, the positions. |
| 01-quickstart.ps1 | the same, in PowerShell |
| 10-quotes-charts.sh | two synthetic stocks in the quote store; quotes now and at an earlier moment, charts, a JSON chart, the screens. |
| 10-quotes-charts.ps1 | the same, in PowerShell |
| 11-chains-pricing.sh | option chains by expiry and at an earlier moment, and one contract priced with Black-Scholes and the binomial tree. |
| 11-chains-pricing.ps1 | the same, in PowerShell |
| 12-sources-offline.sh | the data sources, one source's settings with its limits and terms, and the fallback order changed and put back (no request is sent). |
| 12-sources-offline.ps1 | the same, in PowerShell |
| 20-stock-round-trip.sh | a stock round trip: a preview, a limit buy that waits for its price, a limit sell, the order list, the account and the trade. |
| 20-stock-round-trip.ps1 | the same, in PowerShell |
| 21-short-sale.sh | a short sale in a margin account: the borrow table, a hard-to-borrow stock with --locate, the borrow fee, the cover. |
| 21-short-sale.ps1 | the same, in PowerShell |
| 22-crypto-perp.sh | the virtual crypto account: spot BTC bought and partly sold, a 5x perpetual short, a resting limit cancelled, a partial cover, funding. |
| 22-crypto-perp.ps1 | the same, in PowerShell |
| 23-journal-trades.sh | two tagged round trips, a loss review note, the day's journal, the round trips and their stats, both CSV exports. |
| 23-journal-trades.ps1 | the same, in PowerShell |
| 24-portfolio-margin.sh | a portfolio margin account: 100 shares, then a protective put that raises the buying power; the account after. |
| 24-portfolio-margin.ps1 | the same, in PowerShell |
| 25-option-stop.sh | a long call with its stop: the chain and the contract's price, a limit buy, a sell stop that fills as the stock falls, the trade. |
| 25-option-stop.ps1 | the same, in PowerShell |
| 26-vertical-spread.sh | two vertical spreads as combos in a margin account: a call debit spread and a put credit spread, then the positions. |
| 26-vertical-spread.ps1 | the same, in PowerShell |
| 27-covered-call.sh | a cash account: 100 shares with a covered call, and a cash-secured put; a naked call previewed and refused is shown on the page. |
| 27-covered-call.ps1 | the same, in PowerShell |
| 30-cone-patterns.sh | five days of synthetic SPY quotes turned into cached bars, then OSA's forecast cone and pattern detectors on them, offline. |
| 30-cone-patterns.ps1 | the same, in PowerShell |
| 31-review.sh | two days of kept SIP picks labelled on cached bars, a few virtual trades, then the scoreboard and the replay. |
| 31-review.ps1 | the same, in PowerShell |
| 32-taxes.sh | virtual stock and crypto trades with a wash sale, then the tax report, lots, wash guard, lot methods, estimate, harvest and Form 8949 rows. |
| 32-taxes.ps1 | the same, in PowerShell |
| 33-utilities.sh | the stock calculators: average down, targets, position size, reward / risk, percent change, short P/L, fees, compound growth, dollar cost average, wash sale dates. |
| 33-utilities.ps1 | the same, in PowerShell |
| 34-option-calculators.sh | the option, payoff, expected move, margin and futures calculators. |
| 34-option-calculators.ps1 | the same, in PowerShell |
| 40-price-alerts.sh | price alerts and watch lists on synthetic SPY quotes, then the positions watcher by hand (offline). |
| 40-price-alerts.ps1 | the same, in PowerShell |
| 41-manager-setup.sh | the process manager's settings, jobs and alert rules, set up without starting it (nothing is sent). |
| 41-manager-setup.ps1 | the same, in PowerShell |
| 90-reference.sh | the version, the store's span, and the --json answers the windows read (bars and positions). |
| 90-reference.ps1 | the same, in PowerShell |
| 91-config.sh | the virtual account's settings and the borrow table, read back through ott settings. |
| 91-config.ps1 | the same, in PowerShell |

## Directories

| Directory | What it is for |
|---|---|
| output/ | each example's output as the pages show it (written by run_examples.sh --write; checked by --compare) |
