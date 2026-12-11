---
title: The windows
description: The OTT launcher and every desktop window - the order ticket, positions, chain, chart, scanner, plan, journal, trades, review, taxes, alerts, brokers, monitor and settings - and the options they share.
group: Automation
---
OTT's windows are the same tools as the `ott` command line, drawn on the desktop. Each window runs the `ott` program
next to it with `--json`, in the background, and draws the answer. A window computes nothing of its own, so a window
and the command line always agree: what the chain window shows is what `ott options SPY --chain --json` prints.

The windows run on Linux and on Windows (the same programs, built with wxWidgets). They place orders in one place
only, the order ticket, and only after asking you.

> **Note:** OTT is for data analysis, not financial advice. You decide and place every trade.

The pictures on this page were drawn from test data (synthetic quotes and made-up names such as ALFA and BRVO), not
market data.

## The launcher

The launcher shows a tile for each window, grouped by color: **Trade** (blue), **Analyze** (orange), **Review**
(green) and **Monitor** (purple). Click a tile to start its window. Right-click a tile for its log and command; hover
for its description.

{{shot window_launcher|The launcher: one tile a window}}

- The dot on a tile is green while a window the launcher started is running, grey when it can start, and red when it
  cannot (hover says why).
- Windows start detached: closing the launcher leaves them open. Their output goes to
  `~/.cache/ott_launcher/<name>.log` (**Logs** opens the folder).
- **Add...** adds a tile for any program; **Edit config** opens the tile file, **Reload** reads it again.

Start it from the desktop menu (Linux: **OTT Apps** in the OTT menu; Windows: **OTT Apps** in the Start menu's OTT
folder) or from a terminal:

```linux
ott_launcher
ott_launcher --list        # the tiles, with no window
ott_launcher --check       # check that every tile's program is there
```
```windows
ott_launcher.exe
ott_launcher.exe --list
ott_launcher.exe --check
```

The tiles come from `~/.config/ott/ott_launcher.cfg` (`%USERPROFILE%\.config\ott\ott_launcher.cfg` on Windows),
copied from the example file on the first run. Each tile is a short block:

```
[OTT Cockpit]
command = {bin}/ott_cockpit
description = The day at a glance: every account, the positions, orders, today's fills, the manager's health
group = Trade
label = COCK
```

`{bin}` is the launcher's own folder, `{home}` your home folder, `{data}` the data folder. `--config=FILE` (or the
`OTT_LAUNCHER_CONFIG` variable) uses another file. The Settings window edits this file too (the `launcher`
setting).

## Options every window takes

Every window (except the Monitor, below) takes the same options, written `--name=value` or `--name value`:

| Option | What it does |
|---|---|
| `--data-dir=DIR` | the OTT data folder (default `$OTT_DATA`, else `~/ott_data`); passed on to `ott` |
| `--symbol=T` | the symbol to show first (Utilities: the calculator to open; Settings: the setting to open) |
| `--source=NAME` | the data source to ask first; `--source=store` makes the chart read the quote store (offline) |
| `--legs=BTO:OCC*1|STO:OCC*1` | the ticket and the chain: an option combo to start with |
| `--account=BROKER:paper` / `BROKER:live` | the ticket: the account to start on (virtual by default) |
| `--day=YYYY-MM-DD` | the day to show first (the replay, the journal) |
| `--page=NAME` | the page to show first (the Alerts window: `feed`, `prices`, `rules`; the Scoreboard: `compare`) |
| `--snapshot=FILE.png` | draw the window once it has its data, save it as a PNG and exit (the tests; these pictures) |
| `--answers=DIR` | read each command's answer from `DIR/<command>.json` instead of running `ott` (the tests) |
| `--help` | the options |

<kbd>F1</kbd> or **About** shows a window's About box. Windows open each other on the selected symbol: the scanner's
**Plan** and **Chart**, the plan's **Chart**, **Ticket** and **Options**, the chain's **Ticket**.

```linux
ott_ticket --symbol=SPY
ott_chart --symbol=SPY --source=store
ott_chain --symbol=SPY --legs='BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1'
ott_alerts --page=rules
ott_journal --day=2026-12-09 --data-dir=$HOME/ott_paper
```
```windows
ott_ticket.exe --symbol=SPY
ott_chart.exe --symbol=SPY --source=store
ott_chain.exe --symbol=SPY "--legs=BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1"
ott_alerts.exe --page=rules
ott_journal.exe --day=2026-12-09 --data-dir=$HOME\ott_paper
```

## How a window gets its data

When a window refreshes, it runs a command such as:

```
ott --data-dir DIR positions --json
ott --data-dir DIR order buy SPY 10 --preview --json
ott --data-dir DIR scan sip --json
```

and draws the JSON answer (each answer names its format, for example `ott_preview/1`). The `ott` program is looked for
next to the window first, then on the `PATH`. Errors from `ott` show in the window's status line at the bottom.

Two things follow from this:

- Anything a window shows, you can get as text or JSON from the command line, for a script or a spreadsheet. The
  table of windows below lists the commands each one runs.
- A window that reads market data (the scanner, the plan, the chain, the vol surface, news) needs the network and
  your data source keys, exactly as the command does. The windows over your own data (positions, journal, trades,
  taxes, settings) work offline.

Some windows refresh on their own: the Cockpit and the Alerts window every 30 seconds, the Watch lists every
2 minutes, the News window every 5 minutes, the Monitor every 2 seconds. The others refresh with **Refresh**.

## Trade

### Cockpit

`ott_cockpit`: the day at a glance. Cards for the stock and option account, the crypto account, today's fills and
the process manager's health; below, the positions, the working orders and today's fills. Buttons open the Ticket,
Chart, Positions and Monitor windows. It runs `positions`, `order list`, `journal today` and `manager status`.

{{shot window_cockpit|The cockpit: both virtual accounts, today and the manager}}

### Positions

`ott_positions`: the open positions with the average price, the mark, the value and the unrealized P&L; the equity
over time from the journal; and the closing fills with their realized P&L and fees. It runs `positions --json` and
`journal all`.

{{shot window_positions|Positions, equity over time and the closing fills}}

### Order ticket

`ott_ticket`: one order. A stock, an option, a coin or a crypto future, or a 2 to 4 leg option combo (tick
**Multi-leg option combo**, then fill the legs).

1. Fill in the symbol, the action, the quantity and the type (market, limit, stop), and optionally a time in force,
   leverage (crypto futures), a tag (your note, used later by the review).
2. **Preview** runs `ott order ... --preview --json`: the estimated price, fees, the cash change, the buying power
   before and after, the Greeks before and after, and the payoff at expiry for options. Nothing is placed.
3. **Place...** asks first, then runs the same order with `--yes` in the virtual account.

{{shot window_ticket|The order ticket: an option preview with its payoff}}

A combo shows its net price and payoff. When the engine would reject the order, the preview says why in red and
**Place...** stays off; here a debit spread needs a margin account (`ott account init --type margin`):

{{shot window_ticket_combo|A two-leg combo the engine would reject in a cash account}}

The **Account** choice sends the order to a broker instead of the virtual account. The preview then runs
`ott broker order ... --preview --json`: it shows the exact request that would be sent and the **risk gate's** answer,
and sends nothing. The extra fields are for broker orders: **Risk stop** (the planned stop the gate needs),
**Order class** (simple, bracket, oco), **Take profit**, **Stop loss** and **Trail**. **Place...** opens only when the
gate passes, and asks before it sends.

{{shot window_ticket_broker|A bracket order previewed on a broker's paper account}}

> **Warning:** With a **live** account chosen, **Place LIVE...** sends a real order with real money, after two
> questions. Live trading is off for every broker and asset until you turn it on in the Brokers window (or with
> `ott broker enable`), and every live order still has to pass the risk gate. Practise in the virtual account and on
> Alpaca's paper account first. See [Brokers](brokers.html).

### Brokers

`ott_brokers`: every broker switch by broker, mode (paper, live) and asset (stock, option, short, crypto...), all off at
first; the risk limits; and, after **Read account**, the broker account's positions and open orders, and the log of
every write sent or refused. **Enable** and **Disable** turn the selected switch on or off. Turning a **live** switch
on asks you to type a confirmation phrase (such as `LIVE alpaca stock`). **Cancel order** cancels the selected open
order after a question. **HALT** is the kill switch: every switch of every broker off at once, with no question
(`broker halt`). It runs `broker list --json`, `broker log --json`, `broker account|positions|orders BROKER --json`
and `broker halt`.

{{shot window_brokers|The broker switches: Alpaca paper stock on, every live switch off}}

### Alerts

`ott_alerts`: three pages.

- **The manager's feed**: every event the watchers raised that day, its priority, where it was sent, and why a low one
  was not (quiet hours, low priority, a mute). **Mute** and **Unmute** take the symbol box.
- **Price alerts**: add (symbol, above or below, price) and remove.
- **Rules**: the alert rules editor. **New rule**, **Edit** (or double-click), **Enable / Disable**, **Remove**: which
  events go to which channels, with what minimum priority and cooldown.

It runs `alerts list --json`, `alert list --json`, `alerts rules --json` and `alerts rule set|enable|disable|rm`.
The rules are described in [Manager and alerts](manager-and-alerts.html).

{{shot window_alerts|The alerts feed: where each event went, and why not}}

{{shot window_alerts_rules|The rules editor}}

## Analyze

### Option chain

`ott_chain`: calls and puts by strike for one expiry: bid, ask, IV, delta, volume and open interest, with the price,
OOA's flow read and its lean on top. Double-click a call or a put to add it to the **position builder** on the right,
which shows the legs, the net debit or credit, the position delta and the payoff at expiry. **Ticket** hands the
legs to the order ticket. It runs `options SYMBOL --chain --json`.

{{shot window_chain|The chain with a call spread in the position builder}}

### Vol surface

`ott_vol`: implied volatility by strike and expiry as a heat map (the line marks the price), each expiry's smile, and
the term structure. The cards give the at-the-money IV with the 1 standard deviation move it implies, whether the
term structure is normal or inverted, and the skew. It runs the same `options SYMBOL --chain --json`.

{{shot window_vol|The vol surface: heat map, smiles and term structure}}

### Watch lists

`ott_watch`: each watch list's symbols with the last close, the change, the volume and a 10-day spark line. **New
list**, **Add**, **Remove**; **Plan**, **Chart** and **Chain** open those windows on the selected symbol. The default
list is the one the manager's watchers read. It runs `watchlist --json` and `watchlist add|rm`.

{{shot window_watch|Watch lists with their 10-day spark lines}}

### News

`ott_headlines`: the latest headlines for a stock (or, with the symbol box empty, the watch list and your holdings),
each rated by OSA's news rules (explode, up_lot, up_little, neutral, down_little, down_lot, dumped), with the rule
that matched, its confidence and whether it passes the hot list test. **Hot only** keeps those; **Open link** opens
the story; **Plan** opens the plan window. It runs `news [SYMBOL] --json`. (The program is `ott_headlines` because
`ott_news` is a library's name.)

{{shot window_headlines|Headlines rated by OSA's news rules}}

### Utilities

`ott_utilities`: every calculator of `ott util` (average down, take profit and stop loss, position size, reward to
risk, option payoff, expected move, margin, futures liquidation, wash sale dates...): fill in the boxes and
**Calculate** for the answers, the table and the formula. It runs `util --list --json` and `util NAME ... --json`, and
needs no data folder. See [Utilities](utilities.html).

{{shot window_utilities|The calculators}}

### Chart

`ott_chart`: candles at 1, 5, 15 or 30 minutes, 1 or 4 hours, or daily; volume; EMA 9 and 20; the plan's levels
(SIP entry, stop and targets, or CIP's for a coin); OSA's forecast cone; and a crosshair with the bar's values. Each
part has a check box. It runs `fetch bars` (or `chart --json` with `--source=store`), `plan`, `cip` and `cone`.

{{shot window_chart|A 5 minute chart from the quote store with EMA 9 and 20}}

### Scanner

`ott_scanner`: OSA's SIP day trades and shorts, TAM swing plans, FAM long holds and OCA's coins in play, picked in
the **Scan** box; the symbols box limits the run to the names you type. The table has the action, direction, score,
entry, stop and targets, and the reasons; below it, every field of the selected row. **Plan** and **Chart** open on
the selected symbol. It runs `scan sip|swing|long|cip --json`. See [Scans and plans](scans-and-plans.html).

{{shot window_scanner|The SIP day trade scan}}

### Plan

`ott_plan`: one symbol from every angle, with cards on top and a page each: the day trade (OSA SIP), the swing plan
(OSA TAM), the options plan (OOA: the lean, the flow and defined risk ideas) and the news. A coin shows its CIP row.
It runs `plan`, `options`, `news` and `cip`.

{{shot window_plan|One stock's day trade, swing, options and news view}}

## Review

### Journal

`ott_journal`: one day's orders, fills, refusals, cancels, expiries and notes, the realized P&L and the fees; every
field of the selected entry below. **Show** filters the rows, the symbol box filters by symbol. **Add note** keeps a
note, lesson, loss review or missed trade with the journal (`ott journal note`); **Replay**, **Trades** and **Flow**
open those windows. It runs `journal all --json`.

{{shot window_journal|A day's journal: orders, fills and a cancel}}

### Trades

`ott_trades`: the round trips (flat to flat, net after every fee), the win rate, average win and loss, profit factor
and worst drawdown, the equity curve over the closed trips, and the net by day, symbol, instrument, direction, hour or
tag (**Net by**). It runs `trades DAY|all --json`. See [Review](review.html).

{{shot window_trades|Round trips and what works}}

### Trader flow

`ott_flow`: one lane per symbol over a day, with your orders (rings), fills (triangles), refusals and cancels
(crosses); drag the **Replay** slider or press **Play** to watch the day build up; the event log below. It runs
`journal all --json`.

{{shot window_flow|One lane a symbol: orders, fills and cancels over the day}}

### Scoreboard

`ott_scoreboard`: each method's picks scored once they are labelled: the hit rate (a target before the stop), the
average R, MFE and MAE by method, side and asset; how the picks ended; the missed wins; your own trades by tag.
**Label now** labels the finished picks on their bars. **Show: Compare** puts your closed trades next to OSA's,
OCA's and OOA's virtual and paper trades by strategy and **Period** (day, week, month, all). It runs
`review scoreboard --json`, `review label` and `compare --json`.

{{shot window_scoreboard|The scoreboard before the picks are labelled}}

### Replay

`ott_replay`: a past day on a clock. One lane a symbol with the picks (picked, filled, out), your orders and fills
and your notes; the slider and **Play**; the events below. **Rerun SIP** runs OSA's SIP again on the day's saved
inputs to compare. It runs `replay DAY --json [--rerun]`.

{{shot window_replay|A day replayed: the picks, a missed-trade note and your fills}}

### Taxes

`ott_taxes`: the realized gains by Form 8949 part (and Section 1256), the year's tax estimate, the open and closed
lots, the wash sales, the harvest list and the **Wash check** (would buying this now wash a recent loss?).
**Import...** reads a broker's trades CSV. It runs `tax report|estimate|lots|harvest|wash --json`. Planning
estimates only, not tax advice. See [Taxes](taxes.html).

{{shot window_taxes|The realized gains and the estimate}}

## Monitor

### Settings

`ott_settings`: every settings file (account, manager, alerts, watch, tax profile, sources, watch list, borrow table,
launcher) in an editor. **Save** checks the file with the loader that reads it before it saves, and keeps the
version before; the history below lists the older versions with a line diff against the current one, and
**Restore** puts the selected one back. It runs `settings list|show|set|history|diff|restore`.

{{shot window_settings|An alert setting changed, with the older version's diff}}

### Monitor (the process manager)

`ott_monitor`: the process manager's window. The top line shows whether the manager runs, the market session and
the channels, with **Start**, **Stop**, **Reload settings** and **Test alert**. The jobs list has **Run now**,
**Pause** and **Resume** (double-click a job for its log). The alert feed shows the newest first ("show low" adds
the logged-only ones); double-click an event to see it and put its follow-up command, such as `ott plan NVDA`, on the
clipboard.

A tray icon shows the state: green running, red a problem open, grey stopped. Closing the window keeps it in the
tray; **Quit** ends the window, never the manager. It runs `manager status --json`. The Monitor takes only
`--data-dir DIR`. See [Manager and alerts](manager-and-alerts.html).

## All the windows

| Window | Program | Group | Runs |
|---|---|---|---|
| Launcher | `ott_launcher` | | the tiles |
| Cockpit | `ott_cockpit` | Trade | `positions`, `order list`, `journal today`, `manager status` |
| Positions | `ott_positions` | Trade | `positions --json`, `journal all` |
| Brokers | `ott_brokers` | Trade | `broker list|log|account|positions|orders --json`, `broker enable|disable|cancel` |
| Order ticket | `ott_ticket` | Trade | `order ... --preview --json`, `order ... --yes`, `broker order ... --preview --json` |
| Alerts | `ott_alerts` | Trade | `alerts list --json`, `alert list --json`, `alerts rules --json`, `alerts rule ...` |
| Option chain | `ott_chain` | Analyze | `options SYM --chain --json` |
| Vol surface | `ott_vol` | Analyze | `options SYM --chain --json` |
| Watch lists | `ott_watch` | Analyze | `watchlist --json`, `watchlist add|rm` |
| News | `ott_headlines` | Analyze | `news [SYM] --json` |
| Utilities | `ott_utilities` | Analyze | `util --list --json`, `util NAME ... --json` |
| Chart | `ott_chart` | Analyze | `fetch bars` or `chart --json`, `plan`, `cip`, `cone` |
| Scanner | `ott_scanner` | Analyze | `scan sip|swing|long|cip --json` |
| Plan | `ott_plan` | Analyze | `plan`, `options`, `news`, `cip` |
| Journal | `ott_journal` | Review | `journal all --json`, `journal note` |
| Trades | `ott_trades` | Review | `trades DAY|all --json` |
| Trader flow | `ott_flow` | Review | `journal all --json` |
| Scoreboard | `ott_scoreboard` | Review | `review scoreboard --json`, `review label`, `compare --json` |
| Replay | `ott_replay` | Review | `replay DAY --json [--rerun]` |
| Taxes | `ott_taxes` | Review | `tax report|estimate|lots|harvest|wash --json` |
| Settings | `ott_settings` | Monitor | `settings list|show|set|history|diff|restore` |
| Monitor | `ott_monitor` | Monitor | `manager status --json`, `manager start|stop|...` |

## Pitfalls

- **"the ott program is not next to this window".** The windows look for `ott` in their own folder, then on the
  `PATH`. Keep the programs together (as every package installs them).
- **A window is empty or shows an error in its status line.** Run the command it names in a terminal with the same
  `--data-dir`; the command line gives the full message (a missing key, no network, an empty quote store).
- **Two data folders.** A window started with `--data-dir` reads that folder; one started from the launcher reads
  `$OTT_DATA` or `~/ott_data`. Check the folder before you trust the numbers.
- **The windows do not appear on Linux.** They need a desktop session (Wayland or X11). Over SSH, use the command line.

## Next

- The manager behind the Monitor and Alerts windows: [Manager and alerts](manager-and-alerts.html).
- Every command the windows run: [Command reference](commands.html).
