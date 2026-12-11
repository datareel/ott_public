# automate/tests/fixtures/windows

Made-up answers of the command line (`ott ... --json`) for the windows whose commands read the network: the window
snapshot test (automate/tests/run_window_snapshots.sh) starts those windows with `--answers=<this folder>`, and they
read `<command>.json` here instead of running `ott` (cpp/ott_gui: AnswerKey). The tickers (ALFA, BRVO, CHRL, ...) and
every number are invented: no market data. The shapes are the CLI's own (docs/cli.md, "--json"); the CLI tests check
the real commands' answers.

| | |
|---|---|
| Status | being built (phase 3) |
| Language | JSON (data for the tests) |
| Runs from | read by the windows under automate/tests/run_window_snapshots.sh |

## Files

| File | What it is for |
|---|---|
| broker_list.json | `ott broker list --json`: the brokers, alpaca's paper stock switch on (the ticket's account choice) |
| broker_order.json | `ott broker order alpaca ... --class bracket --preview --json`: a bracket preview, the gate passing (the ticket in broker mode) |
| scan_sip.json | `ott scan sip --json`: a day list, a short, four scored stocks |
| scan_swing.json | `ott scan swing --json`: one open swing plan, one stock without a plan |
| scan_long.json | `ott scan long --json`: one waiting long hold plan |
| scan_cip.json | `ott scan cip --json`: two coins, one on the day trade list |
| plan.json | `ott plan ALFA --json`: the SIP run's answer and a swing plan with its class cone |
| options.json | `ott options ALFA --json`: the flow read, the lean, two defined risk ideas, a four expiry chain with IV and delta |
| news.json | `ott news --json`: ALFA and BRVO, four rated headlines, two hot |
| watchlist.json | `ott watchlist --json`: two stocks, a coin and a symbol without bars |
| watchlist_lists.json | `ott watchlist lists --json`: the default list and a second one |
| alert_list.json | `ott alert list --json`: an active and a fired price alert |
| alerts_list.json | `ott alerts list --json`: four manager events, sent and not sent |
| alerts_rules.json | `ott alerts rules --json`: the built-in rules (phone turned off) and two added ones, "my names" and "halts" |
