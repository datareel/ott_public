---
title: Configuration
description: The data folder and every file in it, the environment variables, each settings file and its keys, the launcher's tiles, the broker switches and the manager's settings.
group: Reference
---
OTT keeps everything it writes in one **data folder**. Its settings are small files in that folder, and
`ott settings` reads, checks, changes and restores each of them. This page lists the folder's layout, the
environment variables, and every settings file with its keys.

## The data folder

The folder is the first of:

1. `--data-dir DIR` on the command (every command and window takes it),
2. the `OTT_DATA` environment variable,
3. `~/ott_data` on Linux, `%USERPROFILE%\ott_data` on Windows.

```linux
export OTT_DATA=~/ott_test          # this shell only
ott --data-dir ~/ott_test positions # this command only
```

```windows
$env:OTT_DATA = "$HOME\ott_test"            # this PowerShell only
ott --data-dir "$HOME\ott_test" positions   # this command only
```

> **Note:** OTT never writes inside a folder named `osa_data`, `oca_data` or `ooa_data`; a command pointed there
> stops with an error. OTT can read those folders when OSA, OCA or OOA run on the same computer.

Folders and files are made the first time a command needs them. You never need to make them by hand.

### The layout

| Path | What it holds | Written by |
|---|---|---|
| `store/` | the quote store (DataReel 7.5 database) | `ott data import`, `ott feed run` |
| `virtual/account.json` | the virtual accounts' settings | `ott account init`, `ott settings set account` |
| `virtual/orders.csv`, `virtual/cancels.csv` | every stock and option order and cancel, in time order | `ott order` |
| `virtual/journal.jsonl` | the books: a replay of the store with the orders (never edit it) | every command that reads the account |
| `virtual/crypto_orders.csv`, `crypto_cancels.csv`, `crypto_journal.jsonl` | the crypto account, the same way | `ott order` on a crypto symbol |
| `virtual/ott.lock` | held while a command writes the account (one writer at a time) | |
| `virtual/reset_<date>_<time>/` | the old accounts after `ott account init --reset` | |
| `borrow.csv` | the borrow table for virtual shorts | `ott borrow` |
| `alerts.csv` | the price alerts | `ott alert` |
| `watchlist.txt` | the default watch list (one symbol a line, `#` comments) | `ott watchlist` |
| `watchlists/NAME.txt` | the other watch lists | `ott watchlist --list NAME` |
| `sources/NAME.json`, `sources/order.json` | your changes to a data source's settings; the fallback order | `ott sources order`, by hand |
| `cache/bars/` | the bar cache: every bar a source answered | `ott fetch bars`, the scans |
| `cache/fam/fundamentals/` | company fundamentals for `ott scan long` (kept 72 hours) | `ott scan long` |
| `keys/ott_keys.ehd` | the encrypted keys database (folder mode 700) | `ott keys` |
| `keys/drsecrets.json` | the settings for reading a drsecrets copy (optional) | by hand |
| `ref/` | the standalone data jobs' tables: symbols, short volume, rates, earnings | `ott jobs` |
| `jobs/state.json`, `jobs/jobs.lock`, `jobs.json` | the data jobs' last runs, lock, and schedule changes | `ott jobs` |
| `feed/status.json` | each real time feed's state, quote count and last error | `ott feed run` |
| `manager/` | the manager's settings (`manager.json`, `alerts.json`, `watch.json`), `status.json`, `alert_state.json`, `events/DAY.jsonl`, `control/`, `jobs/`, `manager.lock` | `ott manager` |
| `logs/manager.log`, `logs/job_<job>.log` | the manager's and each job's output | `ott manager` |
| `scans/sip/`, `scans/cip/` | saved scan runs and their inputs | `ott scan ... --save` |
| `review/picks/`, `review/labels/`, `review/notes.jsonl` | kept picks, their outcome labels, your journal notes | `ott scan --record`, `ott review`, `ott journal note` |
| `tax/trades.csv`, `tax/profile.json`, `tax/marks.csv`, `tax/replacements.json` | the tax records and profile | `ott tax` |
| `trading/brokers.json`, `trading/risk.json`, `trading/broker_log.jsonl` | the broker switches, the risk limits, every broker write | `ott broker` |
| `settings_history/NAME/` | the version of each settings file before each change | `ott settings set`, `restore` |

To start a fresh account but keep everything else, use `ott account init --reset`. To start completely fresh, point
`OTT_DATA` at an empty folder.

## Environment variables

| Variable | What it does |
|---|---|
| `OTT_DATA` | the data folder (default `~/ott_data`) |
| `OTT_STANDALONE` | `1` lets OTT run its own data jobs (`ott jobs run`, `ott jobs due`) and turns on the manager's `data_jobs` job. Leave it unset on a computer where OSA, OCA or OOA already fetch the data |
| `OTT_KEYS_DB` | another keys database file (in place of `<data>/keys/ott_keys.ehd`; `--keys-db` wins) |
| `OTT_DRSECRETS` | another drsecrets settings file (in place of `<data>/keys/drsecrets.json`) |
| `OTT_EPDB_AUTH_TOOL` | where `epdb_auth_tool` is (`--epdb-auth-tool` wins; else the `PATH`, then `/usr/bin/epdb_auth_tool`) |
| `OTT_PYTHON_DIR` | the folder of OTT's Python bridge (the yfinance source); found next to the program when unset |
| `OTT_CALENDAR` | a `config.json` with an `early_closes` object, in place of the built-in early close days |
| `OTT_LAUNCHER_CONFIG` | the launcher's tiles file (default `~/.config/ott/ott_launcher.cfg`) |
| `OTT_LAUNCHER_EXAMPLE` | the example tiles file the launcher copies on its first run |
| `OTT_LAUNCHER_EDITOR` | the editor the launcher's "edit" opens the tiles file in (`VISUAL` is tried first) |

## The settings files

`ott settings list` shows each settings file, where it is, and how many older versions are kept:

```console
$ ott settings list
account      (none) 0 older  ~/ott_data/virtual/account.json
manager      (none) 0 older  ~/ott_data/manager/manager.json
alerts       (none) 0 older  ~/ott_data/manager/alerts.json
watch        (none) 0 older  ~/ott_data/manager/watch.json
tax_profile  (none) 0 older  ~/ott_data/tax/profile.json
sources      (none) 0 older  ~/ott_data/sources/order.json
watchlist    (none) 0 older  ~/ott_data/watchlist.txt
borrow       (none) 0 older  ~/ott_data/borrow.csv
launcher     (none) 0 older  ~/.config/ott/ott_launcher.cfg
```

`(none)` means the file does not exist yet and the built-in values apply.

| Name | File | What it sets |
|---|---|---|
| account | `virtual/account.json` | the virtual accounts: starting cash, cash, margin or portfolio margin, commissions, the borrow rate |
| manager | `manager/manager.json` | the process manager: its jobs, their times and switches |
| alerts | `manager/alerts.json` | the alert rules: channels, priorities, quiet hours, the muted symbols |
| watch | `manager/watch.json` | the watchers: move and volume thresholds, the gainers, news and earnings settings |
| tax_profile | `tax/profile.json` | the tax profile: filing status, the year, other income, the lot method |
| sources | `sources/order.json` | the data sources' order (which source is asked first for what) |
| watchlist | `watchlist.txt` | the default watch list |
| borrow | `borrow.csv` | the hard to borrow table for virtual shorts |
| launcher | `~/.config/ott/ott_launcher.cfg` | the launcher's tiles |

### Changing a setting safely

Edit a copy, then save it with `ott settings set`. OTT checks the new file with the same loader the program uses,
and refuses it when it is wrong. The old version goes to `<data>/settings_history/NAME/` under an Eastern time stamp.

```
ott settings show alerts > alerts.json       # a copy to edit
ott settings set alerts --file alerts.json   # checked, then saved
ott settings history alerts                  # the stamps of the older versions
ott settings diff alerts 20261209-140624     # what changed since that version
ott settings restore alerts 20261209-140624  # put it back
```

A wrong file is refused and nothing changes:

```console
$ ott settings set account --file bad.json
ott: account: not saved: ~/ott_data/virtual/.settings_check/virtual/account.json: type must be cash, margin or portfolio
```

The Settings window (`ott_settings`) does the same with a form, a line diff and a Restore button.

{{example 91-config}}

### account

`ott account init` writes it; every option sets one key.

| Key | Default | Meaning |
|---|---|---|
| `mode` | `virtual` | always virtual |
| `starting_cash` | `100000` | the stock and options account's cash (`--cash`) |
| `type` | `cash` | `cash`, `margin` (Reg T) or `portfolio` (portfolio margin) (`--type`); shorts need margin |
| `per_contract` | `0.65` | the commission an option contract (`--per-contract`) |
| `per_share` | `0` | the commission a share (`--per-share`) |
| `borrow_rate` | `0.03` | the general annual borrow rate for short stock (`--borrow-rate`) |
| `crypto_cash` | `100000` | the crypto account's starting cash (`--crypto-cash`) |

Changing the account replays the books from the start with the new settings.

### borrow

`symbol,status,annual_rate`, one line a symbol. Status `etb` (easy to borrow), `htb` (hard to borrow: the short
needs `--locate`), `none` (no shares). A symbol not listed is easy to borrow at the general rate. Use `ott borrow set`
and `ott borrow rm`.

### watchlist

One symbol a line (`AAPL`, `BTC-USD`); `#` starts a comment. The manager's watchers, the feeds, the data jobs and
`ott news` read the default list.

### sources

`sources/order.json` holds one list per capability; sources not named follow in the built-in order. Change it with
`ott sources order CAP --set A,B` and `--reset`. To change one source's own settings, write `sources/NAME.json` with
only the keys to change:

```
{"enabled": false}
{"min_interval_ms": 2000, "retries": 5}
{"user_agent": "Your Name your-address@example.com"}
```

The keys: `enabled`, `min_interval_ms`, `retries`, `backoff_ms`, `timeout_s`, `user_agent`, `base_url`, `key` (the
`ott keys` record name), `caps`, `assets`, `title`, `docs`, `limits`, `terms`; keys starting with `_` are comments.
SEC EDGAR sends no request until `user_agent` is set. See [Market data](market-data.html).

### manager

Only your changes to the built-in jobs. `ott manager init` writes a starting file:

```
{"max_parallel": 2, "max_load": 0,
 "jobs": {"news": {"every_minutes": 10, "start": "05:00", "end": "23:00"},
          "scan_sip": {"times": ["08:45", "09:45", "10:30", "12:00", "14:00", "15:30"]},
          "crypto_movers": {"enabled": true}}}
```

| Key | Meaning |
|---|---|
| `max_parallel` | how many jobs run at once (2) |
| `max_load` | no job starts while the load average is over it (0: no limit) |
| `jobs.NAME.enabled` | the job on or off |
| `jobs.NAME.every_minutes` or `times` | every N minutes, or at these Eastern times |
| `jobs.NAME.start`, `end` | the window it runs in |
| `jobs.NAME.sessions` | `pre`, `regular`, `after` |
| `jobs.NAME.market` | `stocks` (trading days) or `crypto` / `any` (every day) |
| `jobs.NAME.timeout_seconds`, `stale_minutes` | the time limit; when a missing good run raises a health alert |
| `jobs.NAME.args`, `what` | a new job's `ott` command line and its description |

The built-in jobs: gainers, crypto_movers, prices, news, positions, earnings, wash, halts, options_watch, scan_sip,
scan_swing, scan_cip, data_jobs, feed (off until you turn it on). See [Manager and alerts](manager-and-alerts.html).

### watch

The watchers' thresholds (`ott manager init` writes them all):

| Key | Default | Key | Default |
|---|---|---|---|
| `gainer_pct` | 10.0 | `crypto_pct` | 8.0 |
| `gainer_min_price` | 1.0 | `crypto_min_volume_usd` | 5000000 |
| `gainer_min_volume` | 500000 | `crypto_top` | 10 |
| `gainer_top` | 10 | `move_pct` | 3.0 |
| `move_minutes` | 15 | `volume_x` | 3.0 |
| `news_max_age_minutes` | 180 | `news_per_symbol` | 3 |
| `position_loss_pct` | 5.0 | `position_gain_pct` | 10.0 |
| `expiry_days` | 2 | `liquidation_pct` | 10.0 |
| `earnings_days` | 3 | `iv_jump_points` | 5.0 |
| `iv_jump_pct` | 20.0 | `iv_min_days` | 7 |
| `flow_volume_oi_x` | 2.0 | `flow_min_volume` | 500 |
| `flow_min_premium` | 100000 | `flow_top` | 3 |

### alerts

```
{"cooldown_minutes": 60, "quiet": {"start": "22:00", "end": "07:00"}, "daily_cap": 60, "muted": [],
 "ntfy_server": "https://ntfy.sh", "ntfy_topic": "",
 "smtp": {"host": "", "port": 587, "security": "starttls", "from": "", "email_to": [], "text_to": []},
 "rules": [{"name": "desktop", "min_priority": "normal", "channels": ["desktop"]},
           {"name": "phone", "min_priority": "high", "channels": ["pushover", "ntfy", "email", "text"]}]}
```

| Key | Meaning |
|---|---|
| `cooldown_minutes` | how long before the same event is sent again |
| `quiet.start`, `quiet.end` | quiet hours: the desktop and phone wait; urgent passes |
| `daily_cap` | sends a channel a day |
| `muted` | symbols or keys that are only logged (`ott alerts mute`) |
| `ntfy_server`, `ntfy_topic` | the ntfy channel (use a long random topic) |
| `smtp` | e-mail and text: `host`, `port`, `security` (`starttls` or `tls`), `from`, `email_to`, `text_to` |
| `rules` | each rule: `name`, `min_priority`, `channels`, and optionally `kinds`, `symbols`, `cooldown_minutes` |

The Pushover and SMTP logins live in the keys database (`pushover`, `smtp` records), never in this file.
`ott alerts rule set|enable|disable|rm` changes the rules from the command line.

### tax_profile

`ott tax profile` writes it: filing status, year, other income, qualified dividends, gains and carryforwards from
outside OTT, investment income, itemized deductions, state rate, lot method, IRA accounts and the crypto wash sale
switch. The options are listed under [`ott tax`](commands.html#ott-tax); see [Taxes](taxes.html).

## The launcher's tiles

The launcher (`ott_launcher`) shows one tile per section of `~/.config/ott/ott_launcher.cfg`
(`%USERPROFILE%\.config\ott\ott_launcher.cfg` on Windows; `OTT_LAUNCHER_CONFIG` names another). On its first run it
copies the example file installed with OTT (`share/ott_launcher.example.cfg`). Lines starting with `#` or `;` are
comments.

```
[launcher]
title = OTT apps

[OTT Monitor]
command = {bin}/ott_monitor
description = The process manager: jobs, alerts and the tray icon
group = Monitor
label = MON
added = 2026-12-08
```

| Key | Meaning |
|---|---|
| `command` | what to run, split like a shell line; `{bin}` the launcher's folder, `{home}` the home folder, `{data}` the data folder; a leading `~/` is the home folder |
| `description` | the line shown when the mouse is over the tile |
| `group` | the tile's group (Trade, Analyze, Review, Monitor; default Apps) |
| `label` | the big letters on the tile |
| `added` | the day an app joined the example: a new app is offered to an existing file once |

To pass options, add them to the command, for example `command = {bin}/ott_chart --data-dir={home}/ott_test`.
`ott_launcher --list` prints the tiles and `ott_launcher --check` checks that every one can start.

## Broker switches and the risk gate

Two files in `<data>/trading/` decide whether an order can reach a broker:

| File | What it holds |
|---|---|
| `brokers.json` | one switch per broker, mode (paper or live) and asset (stock, short, option, crypto_spot, crypto_future); every switch starts off |
| `risk.json` | the risk limits per mode: `require_stop`, `max_order_value`, `max_loss_trade`, `max_loss_day`, `max_open_positions`, `max_position_pct`, `max_contracts`, `max_orders_minute`, `max_orders_day` (0 turns one off) |

Change them only through `ott broker enable|disable` and `ott broker risk set KEY=VALUE --mode paper|live`, or the
Brokers window. A live switch needs a typed confirmation. Paper trading uses an Alpaca paper account.

> **Warning:** Live trading is off by default and sends real orders with real money when you turn it on. Read
> [Brokers](brokers.html) in full first, keep the live limits small, and use paper trading to test. OTT never
> turns live trading on by itself: it is a manual trading platform, and every trade is yours. Not financial advice.
