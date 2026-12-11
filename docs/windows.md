# The windows

OTT's windows (phase 3; PLAN section 10). Every window is C++ on wxWidgets 3.3 (static), on Linux (GTK) and Windows
(Win32), in osamon's look (the OSA monitor's palette, cards and lists, through ooa_prod's view_common). A window
computes nothing of its own: it runs the `ott` command line next to it with `--json` in a worker thread and draws
the answer, so the windows and the command line always agree (docs/cli.md, "--json (the windows)"). The windows only
place orders from the order ticket, after asking: virtual orders, and broker paper or live orders behind the broker's
switch and the risk gate (docs/brokers.md).

Not financial advice: OTT is for data analysis, and you decide and place every trade.

## Starting them

The launcher (`ott_launcher`, the OTT menu entry) shows a tile for each window, grouped Trade, Analyze, Review and
Monitor; its tiles come from `~/.config/ott/ott_launcher.cfg` (written from share/ott_launcher.example.cfg the
first time; the Settings window edits it). Each window also runs on its own, and windows open each other (the
scanner's plan, the plan's chart and ticket, the chain's ticket) on the selected symbol.

Every window takes the same options:

| Option | What it does |
|---|---|
| `--symbol=T` | the symbol to show first (the utilities and settings windows: the calculator or setting to open) |
| `--data-dir=DIR` | the OTT data folder (default `$OTT_DATA`, else `~/ott_data`), passed on to `ott` |
| `--source=store` | the chart: read the quote store (offline) instead of the data sources |
| `--legs=BTO:OCC*1\|STO:OCC*1` | the ticket and the chain: an option combo to start with |
| `--account=BROKER:paper\|live` | the ticket: the account to start on (virtual by default) |
| `--answers=DIR` | read each command's answer from `DIR/<command>.json` instead of running `ott` (the tests) |
| `--snapshot=FILE.png` | draw the window once it has its data, write it to the PNG, and exit (the tests) |
| `--day=YYYY-MM-DD` | the day to show first (the replay, the journal) |
| `--page=NAME` | the page to show first (the alerts: feed, prices, rules; the scoreboard: compare) |
| `--help` | the options |

## The windows

| Window | Program | What it shows | From |
|---|---|---|---|
| Launcher | ott_launcher | a tile per window, grouped; starts each one detached | OOA's launcher |
| Cockpit | ott_cockpit | every account (stock, crypto), today's P&L, the manager's health; the positions, orders and today's fills; every 30 s | `positions`, `order list`, `journal today`, `manager status` |
| Positions | ott_positions | the open positions with the average price and P&L, the equity over time, the closing fills | `positions --json`, `journal all` |
| Order ticket | ott_ticket | one virtual order (stock, option, coin, crypto future) or a 2 to 4 leg option combo; Preview shows the price, fees, cash and buying power, the Greeks before and after and the payoff; Place asks first. The Account choice sends to a broker's paper or live account instead: the preview shows the request and the risk gate, Place opens when the gate passes (bracket, oco, trailing stop) | `order ... --preview --json`, `order ... --yes`, `broker order ... --preview --json`, `broker list --json` |
| Chart | ott_chart | candles, volume, EMA 9 / 20, the plan's levels (SIP entry, stop, targets; CIP for a coin), OSA's forecast cone, a crosshair | `fetch bars` or `chart --json`, `plan`, `cip`, `cone` |
| Scanner | ott_scanner | OSA's SIP day trades and shorts, TAM swing plans, FAM long holds, OCA's coins in play; the detail of the selected row | `scan sip\|swing\|long\|cip --json` |
| Plan | ott_plan | one symbol: the day trade view, the swing plan, the options plan (ideas and payoff), the news; a coin's CIP row | `plan`, `options`, `news`, `cip` |
| Option chain | ott_chain | calls and puts by strike for an expiry: bid, ask, IV, delta, volume, open interest; the flow read and lean; a position builder (double click a call or put) with its net, delta and payoff; Ticket hands the legs over | `options SYM --chain --json` |
| Vol surface | ott_vol | IV by strike and expiry as a heat map, the smiles, the term structure; the ATM IV and its implied move, the skew | `options SYM --chain --json` |
| Watch lists | ott_watch | each list's symbols with the last close, the change, the volume and a ten day spark line; add, remove, new lists | `watchlist --json`, `watchlist add\|rm` |
| News | ott_headlines | OSA's news ratings (explode ... dumped, the rule, the confidence) and the hot list test, for a stock or the watch list and holdings; the story's link | `news [SYM] --json` |
| Alerts | ott_alerts | the manager's feed (what each watcher raised, where it went, why a low one was not sent; mute), the price alerts (add, remove) and the alert rules editor (new, edit, enable / disable, remove: which events go to which channels) | `alerts list --json`, `alert list --json`, `alerts rules --json`, `alerts rule set\|enable\|disable\|rm NAME` |
| Journal | ott_journal | a day's orders, fills, refusals, cancels, expiries and notes; the realized P&L and fees; every field of the selected entry; Add note | `journal all --json`, `journal note` |
| Trades | ott_trades | the round trips (flat to flat), the win rate, average win and loss, profit factor, drawdown, the equity curve, the net by day, symbol, instrument, direction, hour or tag | `trades DAY\|all --json` |
| Trader flow | ott_flow | one lane per symbol over a day: orders, fills, refusals, cancels, the held positions; a replay slider and Play; the event log | `journal all --json` |
| Scoreboard | ott_scoreboard | each method's picks scored: hit rate, average R, MFE / MAE by method, side and asset; how they ended; the missed wins; your trades by tag; Label now; Compare (you next to OSA, OCA and OOA by strategy and period) | `review scoreboard --json`, `review label`, `compare --json` (docs/review.md) |
| Replay | ott_replay | a past day on a clock: the picks (picked, filled, out), your fills, orders and notes, one lane a symbol; the slider and Play; Rerun SIP | `replay DAY --json [--rerun]` |
| Brokers | ott_brokers | the broker accounts: every switch by broker, mode and asset (all off at first), the risk limits, the account, positions and open orders (Read account), the writes log; Enable / Disable (live: the typed confirmation), Cancel order, HALT (the kill switch) | `broker list --json`, `broker log --json`, `broker account\|positions\|orders B --json`, `broker halt` (docs/brokers.md) |
| Taxes | ott_taxes | the realized gains (8949 parts, 1256), the estimate, the open and closed lots, wash sales, the harvest list, the wash check before a buy; Import | `tax report\|estimate\|lots\|harvest\|wash --json` |
| Utilities | ott_utilities | every calculator (`ott util`): its inputs, answers, table and formula | `util --list --json`, `util NAME ... --json` |
| Monitor | ott_monitor | the process manager: its jobs, the alert feed, Start / Stop, Run now / Pause / Resume, a tray icon | `manager status --json` (docs/manager.md) |
| Settings | ott_settings | every settings file, checked by its loader before it is saved; the history of each with a line diff; Restore | `settings list\|show\|set\|history\|diff\|restore` |

The news window's program is `ott_headlines` because `ott_news` is the news library's name.

## Building

The windows build with the rest (`cmake --build cpp/build -j4`) when wxWidgets 3.3 is found (Linux: the static build
in `~/3plibs/wxWidgets-3.3.4_epdb_rhel<N>`, or `-DOTT_WX_CONFIG=`; Windows: `-DwxWidgets_ROOT_DIR=`). Without it the
command line and the manager build alone. The shared layer is cpp/ott_gui (gui_common: the frame, the `ott` runner,
the cards, the payoff curve, the list helpers; view_common: osamon's look, copied from ooa_prod).

## Tests

`automate/tests/run_window_snapshots.sh BIN_DIR [KEEP_DIR]` (ctest test_windows, Linux) makes a scratch data folder
(synthetic SPY stock and options, a coin, a few orders, tax records, the manager's settings with one change), then
starts each window under a headless mutter (Xwayland, never the desktop) with `--snapshot` and checks that it drew.
The network windows read made-up answers from automate/tests/fixtures/windows (`--answers`); the others run the real
`ott` on the scratch folder. KEEP_DIR keeps the PNGs to look at.
