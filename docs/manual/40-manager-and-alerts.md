---
title: Manager and alerts
description: Run OTT's scans and watchers on a schedule with the process manager, and get price, news, halt, options flow and position alerts on the desktop, by e-mail, by text or on your phone.
group: Automation
---
The **process manager** (`ott manager`) is OTT's clock. It runs each automated job on its schedule (the screeners,
the price alerts, the news, your positions, the scans), reads what each job found, and sends the alerts through the
channels you set up: the desktop, Pushover, ntfy, e-mail and text messages. Every event is also written to the event
log, whether it was sent or not.

The manager only watches and alerts. **It never places an order.**

> **Note:** The examples on this page set the manager up but never start it, and nothing is sent. Starting the
> manager, `ott manager test` and `ott alerts test` send real notifications once a channel is set up.

## The parts

| Part | What it is | Where |
|---|---|---|
| Price alerts | "tell me when NVDA is above 200": `ott alert add` | `<data>/alerts.csv` |
| Watch lists | the symbols the watchers follow: `ott watchlist` | `<data>/watchlist.txt`, `<data>/watchlists/NAME.txt` |
| Watchers | one check each (movers, prices, news, positions, halts, options...): `ott watch NAME` | run by the manager, or by hand |
| Jobs | a watcher or a scan on a schedule | `<data>/manager/manager.json` |
| Alert rules | which events go to which channels | `<data>/manager/alerts.json` |
| Thresholds | how big a move or a flow print must be | `<data>/manager/watch.json` |
| Event log | every event, with where it went or why not | `<data>/manager/events/DAY.jsonl` |

`<data>` is your data folder: `$OTT_DATA`, else `~/ott_data` (`%USERPROFILE%\ott_data` on Windows).

## Price alerts and watch lists

A **price alert** fires once, the first time the price crosses its level. The manager's `prices` job checks them every
2 minutes (high priority, so they reach your phone with the built-in rules). `ott alert check` checks them by hand
against the quote store; `--at` checks them as of a past moment.

| Command | What it does |
|---|---|
| `ott alert add SYMBOL --above P` / `--below P` | a new alert (a stock, a pair such as `BTC-USD`, or an OCC option) |
| `ott alert list [--json]` | every alert: active or fired, when it was set, when and at what price it fired |
| `ott alert rm ID` | remove one (a fired alert stays in the list until you remove it) |
| `ott alert check [--at TIME]` | check the active alerts against the store now |

A **watch list** is a plain text file, one symbol a line, `#` for comments. The `default` list
(`<data>/watchlist.txt`) is the one the manager's watchers, `ott news` and the standalone data jobs read. Other lists
(`--list NAME`) are for you and the Watch lists window.

| Command | What it does |
|---|---|
| `ott watchlist [--list NAME]` | the list's symbols |
| `ott watchlist --quotes [--json]` | each symbol's last daily close, change and volume (asks the data sources: network) |
| `ott watchlist add SYMBOL... [--list NAME]` | add symbols (upper case, no repeats; a new list is made on the first add) |
| `ott watchlist rm SYMBOL... [--list NAME]` | remove symbols |
| `ott watchlist lists` | every list with its count and file |
| `ott watchlist delete --list NAME` | delete a list (the default list stays) |

The example below sets two alerts on synthetic SPY quotes, checks them at the close of 2026-12-09 (SPY closed at
586.48, so the "below 590" alert fires and "above 605" stays active), builds two watch lists, buys an option that
expires in two days, and runs the positions watcher by hand. The watcher prints what the manager would have sent: a
normal priority reminder that the option expires on 2026-12-11.

{{example 40-price-alerts}}

## The watchers

Each watcher is one `ott watch` command. The manager runs them as jobs; you can run any of them by hand to see what
it would report. Without `--events FILE` a watcher prints its findings; the manager passes `--events` and routes what
the watcher wrote.

| Watcher | What it reports | Needs |
|---|---|---|
| `ott watch gainers` | the Nasdaq screen's biggest movers up and down (10% and more, $1 and up, 500K shares and up, the top 10 each way); once a symbol a day for each 10% step | network |
| `ott watch gainers --crypto` | Coinbase USD pairs moving 8% or more in 24 hours with $5M or more volume | network |
| `ott watch prices` | the price alerts, and each watch list symbol's 3% move in 15 minutes and 5-minute volume spike (3x the last 20 bars); stocks only in the sessions | network |
| `ott watch news` | the watch list's and held stocks' SEC filings (offerings and 8-Ks are high), and headlines naming the stock (high with a halt, offering, FDA, buyout, bankruptcy, guidance or rating word); the rest are logged only | network; for filings, the SEC user agent (`user_agent` in `<data>/sources/sec_edgar.json`); Finnhub's key is optional |
| `ott watch positions` | your virtual positions: a 5% loss or 10% gain step, an option expiring within 2 days (a short one in the money is high: assignment risk), a leveraged crypto position within 10% of its liquidation price (urgent) | the data folder only |
| `ott watch earnings` | watched and held stocks reporting in the next 3 days (held ones today or tomorrow are high) | the data jobs' earnings file, else Finnhub |
| `ott watch wash` | each recent loss's wash sale window: a buy before the safe day washes it (the same as `ott tax wash --all`) | the tax records only |
| `ott watch halts` | today's trade halts and resumptions on every US listing, with the reason (news pending, volatility pause, SEC suspension...); watched and held symbols are high | network |
| `ott watch options [--symbol S]` | the watch list's and holdings' option chains: the at-the-money IV against the day's first reading (a 5 point or 20% jump or drop), and unusual flow (a contract trading 2x its open interest, 500+ contracts, $100K+ premium; the top 3 a symbol); `--symbol S` checks one stock at any time | network (Cboe's delayed quotes, else Yahoo) |

```console
$ ott watch halts
$ ott watch options --symbol NVDA
$ ott watch gainers --crypto
```

(These three ask the network, so no output is shown here.)

The thresholds live in `<data>/manager/watch.json`, written in full by `ott manager init`: `gainer_pct`,
`gainer_min_price`, `gainer_min_volume`, `gainer_top`, `crypto_pct`, `crypto_min_volume_usd`, `crypto_top`,
`move_pct`, `move_minutes`, `volume_x`, `news_max_age_minutes`, `news_per_symbol`, `position_loss_pct`,
`position_gain_pct`, `expiry_days`, `liquidation_pct`, `earnings_days`, `iv_jump_points`, `iv_jump_pct`,
`iv_min_days`, `flow_volume_oi_x`, `flow_min_volume`, `flow_min_premium`, `flow_top`.

## The process manager

### Set it up

`ott manager init` writes the three settings files with the built-in values (a file that already exists is left
alone). `ott manager jobs` then shows every job, whether it is on, its market and its schedule. Nothing runs until you
start the manager.

{{example 41-manager-setup}}

### The jobs and their schedule

All times are US Eastern. "Stocks" jobs run on trading days only; crypto and "any" jobs run every day.

| Job | Command | When | Reports |
|---|---|---|---|
| gainers | `ott watch gainers` | every 5 min, 04:00-20:00 (pre, regular, after) | stock movers |
| crypto_movers | `ott watch gainers --crypto` | every 15 min | coin movers |
| prices | `ott watch prices` | every 2 min | price alerts, moves, volume spikes |
| news | `ott watch news` | every 10 min, 05:00-23:00 | headlines and filings |
| positions | `ott watch positions` | every 5 min | P&L steps, expiries, liquidation distance |
| earnings | `ott watch earnings` | 07:30 | upcoming earnings |
| wash | `ott watch wash` | 07:00 | wash sale windows |
| halts | `ott watch halts` | every 2 min, 04:00-20:00 | trade halts and resumptions |
| options_watch | `ott watch options` | every 15 min, regular session | IV jumps, unusual flow |
| scan_sip | `ott scan sip --top 10` | 08:45, 09:45, 10:30, 12:00, 14:00, 15:30 | SIP day trades and shorts (once a symbol a day) |
| scan_swing | `ott scan swing --top 10` | 16:30 | TAM swing plans in or near the buy zone |
| scan_cip | `ott scan cip --top 10` | every 60 min | CIP crypto day trades |
| data_jobs | `ott jobs due` | every 10 min | the standalone data jobs (off unless `OTT_STANDALONE=1`) |
| feed | `ott feed run --seconds 290` | every 5 min | the real time feeds into the quote store (off until you turn it on) |

The market clock knows the NYSE holidays, the 13:00 early closes, and the sessions (pre-market 04:00-09:30, regular
to the close, after-hours to 4 hours past it). Each job runs as its own `ott` process with a time limit. Two jobs run
at once (`max_parallel`); with `max_load` set, no job starts while the load average is above it.

A job that fails three times in a row, or has no good run for three times its interval inside its window, raises a
high priority **health** alert, and a "recovered" alert when it is fine again.

### Change a job

`manager.json` holds only your changes. A new job needs `args` (the `ott` command line, without `ott`):

```
{"max_parallel": 2, "max_load": 0,
 "jobs": {"news": {"every_minutes": 15, "start": "06:00", "end": "20:00"},
          "scan_sip": {"times": ["09:45", "12:00"]},
          "gainers": {"sessions": ["regular"]},
          "crypto_movers": {"enabled": false},
          "feed": {"enabled": true},
          "my_scan": {"args": ["scan", "sip", "AMD", "NVDA"], "times": ["09:40"], "market": "stocks",
                      "timeout_seconds": 600, "what": "my two names"}}}
```

A job takes `enabled`, `every_minutes` or `times`, `start` and `end`, `sessions` (`pre`, `regular`, `after`),
`market` (`stocks`: trading days; `crypto` or `any`: every day), `timeout_seconds`, `stale_minutes`, `args` and
`what`. After you edit the file, `ott manager reload` tells a running manager to read it again.

> **Note:** The `feed` job is off by default because a stock stream takes Alpaca's single market data connection.
> If another program already uses that key's stream, leave it off. See [Real time feeds](feeds.html).

### OTT_STANDALONE and the data jobs

On a computer that also runs the OSA, OCA or OOA projects, OTT reads their data and runs no data jobs of its own.
`ott jobs list` says so ("shared node"), and `ott jobs run` and `ott jobs due` refuse. On a computer without them, set
`OTT_STANDALONE=1` so OTT fills its own reference files and bar cache: the symbols list, FINRA short volume, the
Treasury yields, the earnings dates and the watch list's daily and 5 minute bars.

```linux
export OTT_STANDALONE=1
ott jobs list
ott jobs run all
```
```windows
$env:OTT_STANDALONE = "1"
ott jobs list
ott jobs run all
```

With `OTT_STANDALONE=1` set when the manager starts, its `data_jobs` job runs `ott jobs due` every 10 minutes. Set
it for good (your shell profile, the systemd unit, or the Windows user environment) so the manager sees it at every
start. The data jobs are described in [Market data](market-data.html).

### Start, stop and check it

| Command | What it does |
|---|---|
| `ott manager start` | start it in the background; its output goes to `<data>/logs/manager.log` |
| `ott manager ensure` | start it only when it is not running (for cron and Task Scheduler) |
| `ott manager run` | run it in this terminal (Ctrl-C stops it) |
| `ott manager stop [--force]` | ask it to stop; `--force` ends the process when it has not stopped in 15 seconds |
| `ott manager status [--json]` | running or not, the market session, each job, the channels, the open problems (exit code 3 when it is not running) |
| `ott manager run-now JOB` / `pause JOB` / `resume JOB` | one job, through the running manager |
| `ott manager reload` | read the settings files again |
| `ott manager test [low|normal|high|urgent]` | send one test alert through every channel that is set up |
| `ott manager jobs` | the jobs and their schedules |
| `ott manager init` | write the settings files with the built-in values |
| `ott manager service systemd|cron|windows` | print a systemd user unit, a crontab line, or the Task Scheduler commands (nothing is installed) |

One manager runs per data folder (`<data>/manager/manager.lock`). Each job's own log is
`<data>/logs/job_<job>.log`. The Monitor window shows the same and has Start, Stop, Run now, Pause and Resume
buttons ([The windows](windows.html)).

```console
$ ott manager status
the manager is not running and has never run on ~/ott_data (ott manager start)
```

### Run it at log on

`ott manager service` prints the lines for your system with your own `ott` path and data folder. It installs
nothing; you copy the lines in.

```linux
mkdir -p ~/.config/systemd/user
ott manager service systemd > ~/.config/systemd/user/ott-manager.service
systemctl --user daemon-reload && systemctl --user enable --now ott-manager
```
```windows
ott manager service windows
# then paste the two schtasks lines it prints into a Command Prompt (as yourself, not as administrator):
# one starts the manager at log on, the other runs "manager ensure" every 5 minutes
```

The systemd unit is a user service, so desktop notifications reach your session. To keep it running when you are
logged out, `loginctl enable-linger $USER`. `ott manager service cron` prints a crontab line instead (with the
`DBUS_SESSION_BUS_ADDRESS` line that lets cron's notifications reach your desktop).

## Alert rules and channels

### How an event becomes an alert

Every event has a **kind**, a **symbol**, a **priority** and a **key**. The rules decide which channels it goes to.

| Priority | With the built-in rules |
|---|---|
| low | logged only |
| normal | the desktop |
| high | the desktop and the phone channels (Pushover, ntfy, e-mail, text) |
| urgent | the same, and it passes the quiet hours, the mutes and the daily cap |

| Setting | What it does |
|---|---|
| `cooldown_minutes` (60) | the same event key is sent again only after this long (a scan hit or a mover: once a day); an "open" problem is sent once until it clears, then as "recovered" |
| `quiet` (22:00-07:00) | the desktop and phone wait during these hours (the log still has the event); urgent passes |
| `daily_cap` (60) | at most this many sends a channel a day (the log is never capped) |
| `muted` | symbols or keys that are logged only: `ott alerts mute GME`, `ott alerts unmute GME` |

Event kinds a rule can name: `gainer`, `loser`, `crypto_mover`, `price`, `move`, `volume`, `news`, `filing`,
`halt`, `iv`, `flow`, `position`, `expiry`, `liquidation`, `earnings`, `wash`, `scan_hit`, `health`, `test`.

### The rules

A rule matches on a minimum priority, and optionally on kinds and symbols, and names its channels. An event goes to
the channels of every rule it matches. The two built-in rules are `desktop` (normal and up to the desktop) and `phone`
(high and up to Pushover, ntfy, e-mail and text).

| Command | What it does |
|---|---|
| `ott alerts rule set NAME --channels C1,C2 [--min-priority P] [--kinds K1,K2] [--symbols S1,S2] [--cooldown M|default] [--enabled yes|no]` | add a rule (a new one needs `--channels`) or change one (only the options you give change) |
| `ott alerts rule enable NAME` / `disable NAME` / `rm NAME` | turn a rule on or off, or remove it |
| `ott alerts rules [--json]` | the settings in effect, and each channel's state when the manager runs |
| `ott alerts mute WHAT` / `unmute WHAT` | mute or unmute a symbol or an event key |

The channels are `desktop`, `pushover`, `ntfy`, `email` and `text`. An empty `--kinds=` or `--symbols=` means every
kind or symbol; `--cooldown default` goes back to the settings' cooldown. The first change writes the built-in rules
out to `alerts.json`, so you can change those too.

Each change is checked by the manager's own reader before it is saved, and a running manager reads the file again
at once. The Alerts window's **Rules** page does the same with New rule, Edit, Enable / Disable and Remove buttons
(`ott_alerts --page=rules`).

```
ott alerts rule set phone --enabled no
ott alerts rule set "big flow" --kinds flow,iv --min-priority normal --channels pushover --cooldown 120
ott alerts rule set "my names" --symbols=
ott alerts rule rm "big flow"
```

### Set up the channels

| Channel | What you set up |
|---|---|
| desktop | nothing on Windows (a toast). On Linux, `notify-send` (libnotify); a systemd user service or cron needs your desktop's D-Bus, which `ott manager service` sets up |
| pushover | the key database's `pushover` record: the app token as the password, your user key as the username |
| ntfy | `ntfy_topic` in `alerts.json` (and `ntfy_server` for your own server). Anyone who knows a topic can read it: use a long random one |
| email | `alerts.json`'s `smtp` block (host, port, security, from, `email_to`) and the `smtp` login in the key database |
| text | the same SMTP account, sent to `smtp.text_to`: your carrier's e-mail to SMS gateway address for your number. A short message (at most 150 characters) with no subject |

Keys go into OTT's key database, never into a settings file:

```
ott keys set pushover --fields password,username
ott keys set smtp --fields username,password
```

Each command asks for the values (paste the app token, the user key, the mail login). For most mail providers use an
**app password**, not your account password. See [API keys](keys.html).

The `smtp` block of `alerts.json` (`ott settings show alerts` shows the file; replace the placeholders):

```
"smtp": {"host": "<your mail server>", "port": 587, "security": "starttls",
         "from": "<the sending address>",
         "email_to": ["<where e-mail alerts go>"],
         "text_to": ["<your number at your carrier's SMS gateway>"]}
```

`security` is `starttls` (port 587) or `tls` (port 465); plain text is refused. The server's certificate and host
name are checked. The login is read once when the manager starts and kept in memory; it is never written to a file,
an argument or a log, and a failed send shows the server's answer, never the password.

> **Note:** A manager started in the background (`start`, systemd, Task Scheduler) has no terminal to ask for the key
> database's password. Start it with `--key-file` or `--password-file` (see [API keys](keys.html)), or the Pushover
> and e-mail channels stay off. `ott alerts rules` shows each channel's state, with the reason when it is off.

Once a channel is set up and the manager runs, `ott manager test high` sends one test alert through every channel,
and `ott alerts list` shows where it went.

### Read the alerts

| Command | What it does |
|---|---|
| `ott alerts list [--day YYYY-MM-DD] [--all] [--limit N] [--json]` | the day's events (`--all` adds the low ones that were not sent) |
| `ott alerts follow` | the events as they come (Ctrl-C ends) |
| `ott alerts test [PRIORITY]` | a test alert through the running manager |

The Alerts window shows the same feed with where each event went and why a low one was not sent; the Monitor window
shows the live feed with a tray icon. A double click on an event in the Monitor copies its follow-up command (such
as `ott plan NVDA`) to the clipboard.

## Settings files and their history

`ott settings` covers every settings file OTT has: `account`, `manager`, `alerts`, `watch`, `tax_profile`, `sources`,
`watchlist`, `borrow` and `launcher`. A file saved through `ott settings set` (or the Settings window) is checked by
the same loader that reads it, and the version before is kept in `<data>/settings_history/NAME/` with an Eastern
time stamp, so you can compare and restore.

| Command | What it does |
|---|---|
| `ott settings list [--json]` | each settings file, its size (or `(none)`: the defaults apply), how many older versions |
| `ott settings show NAME [--at STAMP]` | the file now, or an older version |
| `ott settings set NAME --file FILE` | check FILE and save it as the setting (the old one goes to the history) |
| `ott settings history NAME` | the older versions' stamps, newest first |
| `ott settings diff NAME STAMP` | a line diff of an older version against the file now |
| `ott settings restore NAME STAMP` | put an older version back (the current one goes to the history first) |

A run on a scratch data folder after `ott manager init` (paths shortened, stamps from the moment it ran):

```console
$ ott settings list
account      (none) 0 older  ~/ott_data/virtual/account.json
manager             0 older  ~/ott_data/manager/manager.json
alerts              0 older  ~/ott_data/manager/alerts.json
watch               0 older  ~/ott_data/manager/watch.json
tax_profile  (none) 0 older  ~/ott_data/tax/profile.json
sources      (none) 0 older  ~/ott_data/sources/order.json
watchlist           0 older  ~/ott_data/watchlist.txt
borrow       (none) 0 older  ~/ott_data/borrow.csv
launcher     (none) 0 older  ~/.config/ott/ott_launcher.cfg
$ ott settings set alerts --file a2.json
alerts: saved (~/ott_data/manager/alerts.json); the version before is 20261209-140543
$ ott settings history alerts
20261209-140543
$ ott settings diff alerts 20261209-140543
--- alerts 20261209-140543
+++ alerts now
 {
   "cooldown_minutes": 60,
-  "daily_cap": 60,
+  "daily_cap": 30,
   "muted": [
...
$ ott settings restore alerts 20261209-140543
alerts: restored 20261209-140543 (~/ott_data/manager/alerts.json); the version before is 20261209-140543-2
```

> **Note:** `ott alerts rule ...` and `ott alerts mute` write `alerts.json` directly; they are checked but do not add a
> history entry. Use `ott settings set alerts --file FILE` (or the Settings window) when you want the old version kept.

## Pitfalls

- **Nothing arrives.** Check `ott manager status` (is it running? which channels are ready?) and
  `ott alerts list --all` (the event may be low priority, muted, in the quiet hours, over the daily cap, or inside
  its cooldown; the log says which).
- **No desktop notifications from cron or systemd.** The job needs your desktop's D-Bus; use the lines
  `ott manager service` prints.
- **Pushover or e-mail stays off in the background.** The manager could not open the key database without a
  terminal: start it with `--key-file` or `--password-file`.
- **The data jobs never run.** `OTT_STANDALONE=1` was not set in the manager's environment, or this computer also
  runs OSA, OCA or OOA, where OTT reads their data instead.
- **A price alert fired once and went quiet.** That is by design: a price alert fires once. Remove it and add a new one.
- **News or filings are missing.** SEC filings need `user_agent` set in `<data>/sources/sec_edgar.json`; Finnhub news
  needs its key. See
  [Market data](market-data.html) and [API keys](keys.html).

## Next

- The Monitor, Alerts and Watch lists windows: [The windows](windows.html).
- The scans the manager runs: [Scans and plans](scans-and-plans.html).
- Every option of every command: [Command reference](commands.html).
