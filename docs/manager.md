# The process manager

`ott manager` runs every automated job on its schedule, watches the real time events, and sends the alerts: to the
event log always, to the desktop, and to a phone (Pushover, ntfy, text) and by e-mail. The Monitor window (`ott_monitor`) shows it all and
runs it. It only watches and alerts: it never places an order. (docs/PLAN.md section 5.)

| | |
|---|---|
| Programs | `ott manager ...`, `ott alerts ...`, `ott watch ...` (cpp/bin/ott); `ott_monitor` (cpp/bin/ott_monitor, C++ wxWidgets) |
| Code | cpp/ott_manager (the clock, the router, the channels, the watchers, the manager), cpp/ott_cli/manager_cmd.cpp, cpp/ott_monitor |
| Files | `<data>/manager/`: manager.json, alerts.json, watch.json (the settings), status.json, alert_state.json, events/DAY.jsonl, control/, jobs/, manager.lock, names.tsv; `<data>/logs/manager.log`, `job_<job>.log`; `<data>/watchlist.txt` |
| Platforms | Linux and Windows (the same code; the desktop channel is notify-send on Linux, a toast on Windows) |

## Quick start

    ott manager init                 # writes manager.json, alerts.json and watch.json with the built-in values
    echo NVDA >> ~/ott_data/watchlist.txt; echo BTC-USD >> ~/ott_data/watchlist.txt
    ott keys set pushover --fields password,username   # optional: the Pushover app token (password) and user key (username)
    ott manager start                # in the background; ott manager status, ott alerts follow, ott_monitor
    ott manager test high            # a test alert through every channel that is set up
    ott manager stop

`ott manager run` runs it in the terminal instead (Ctrl-C stops it). One manager per data folder (manager.lock).

## The jobs

Each job is an `ott` command run as its own process with a time limit; the manager adds `--data-dir` and
`--events FILE`, reads the events the job wrote, and routes them. Each one can be run by hand to see what it reports
(without `--events` it prints them).

| Job | Command | When (Eastern) | What it reports |
|---|---|---|---|
| gainers | `ott watch gainers` | every 5 min, trading days 04:00-20:00 | the Nasdaq screen's biggest movers up and down (10% and more, $1+, 500K shares+, the top 10 each way); once a symbol a day per 10% step |
| crypto_movers | `ott watch gainers --crypto` | every 15 min | Coinbase's USD pairs moving 8%+ in 24 hours with $5M+ volume |
| prices | `ott watch prices` | every 2 min | the price alerts (`ott alert add NVDA --above 200`: fired once, high), and each watch list symbol's 3% move in 15 minutes and a 5-minute volume spike (3x the last 20 bars); stocks in the sessions only |
| news | `ott watch news` | every 10 min, 05:00-23:00 | the watch list's and the held stocks' SEC filings (offerings and 8-Ks high; needs the SEC User-Agent), Yahoo Finance headlines (free) and Finnhub company news (keyed): a headline naming the stock is sent (high with a halt, offering, FDA, buyout, bankruptcy, guidance or rating word), the rest are logged |
| positions | `ott watch positions` | every 5 min | the virtual positions: a 5% loss or 10% gain step, an option expiring in 2 days (a short one in the money: assignment risk, high), a leveraged crypto position within 10% of its liquidation price (urgent, open until it is not) |
| earnings | `ott watch earnings` | 07:30 | watched and held stocks reporting in the next 3 days (held ones today or tomorrow: high); dates from the data jobs' ref/earnings.tsv, else Finnhub |
| wash | `ott tax wash --all` (`ott watch wash`) | 07:00 | each recent loss's wash sale window: a buy before the safe day washes it, and the day it closes |
| halts | `ott watch halts` | every 2 min, trading days 04:00-20:00 | Nasdaq Trader's trade halts today (all US listings) and their resumptions, with the reason named (news pending, volatility pause, SEC suspension, ...); watched and held symbols high |
| options_watch | `ott watch options` | every 15 min, regular session | the watch list's and holdings' option chains: the at-the-money IV against the day's first reading (5 points or 20%: a jump or a drop) and unusual flow (a contract trading 2x its open interest, 500+ contracts, $100K+ premium; the top 3 a symbol); held symbols high. One chain request a symbol a run (Cboe's delayed quotes, else Yahoo) |
| scan_sip | `ott scan sip --top 10` | 08:45, 09:45, 10:30, 12:00, 14:00, 15:30 trading days | OSA's SIP day trades (long) and short day trades: entry, add, stop, targets (once a symbol a day) |
| scan_swing | `ott scan swing --top 10` | 16:30 trading days | OSA's TAM swing plans in the buy zone (normal) or waiting for it (low) |
| scan_cip | `ott scan cip --top 10` | every 60 min | OCA's CIP crypto day trades |
| data_jobs | `ott jobs due` | every 10 min | the standalone data jobs (on only with OTT_STANDALONE=1) |
| feed | `ott feed run --seconds 290` | every 5 min | the real time feeds into the quote store (off until manager.json turns it on: a stock stream takes Alpaca's one market data connection; docs/data_sources.md) |

The market clock knows the NYSE holidays (Good Friday from Easter), the 13:00 early closes, and the sessions (pre
04:00-09:30, regular to the close, after to 4 hours past it); crypto jobs run every day. A job that fails three
times in a row, or has no good run for 3 x its interval inside its window, raises a health alert (high), cleared when
it recovers. `max_parallel` (2) jobs run at once; with `max_load` set, no job starts while the load average is over it.

### manager.json

Only the changes; a new job needs `args` (the `ott` command line):

    {"max_parallel": 2, "max_load": 0,
     "jobs": {"news": {"every_minutes": 15, "start": "06:00", "end": "20:00"},
              "scan_sip": {"times": ["09:45", "12:00"]},
              "gainers": {"sessions": ["regular"]},
              "crypto_movers": {"enabled": false},
              "my_scan": {"args": ["scan", "sip", "AMD", "NVDA"], "times": ["09:40"], "market": "stocks",
                          "timeout_seconds": 600, "what": "my two names"}}}

Keys a job takes: `enabled`, `every_minutes` or `times`, `start` / `end`, `sessions` (pre, regular, after), `market`
(stocks: trading days; crypto or any: every day), `timeout_seconds`, `stale_minutes`, `args`, `what`.

### watch.json

The watchers' thresholds (`ott manager init` writes them all): gainer_pct, gainer_min_price, gainer_min_volume,
gainer_top, crypto_pct, crypto_min_volume_usd, crypto_top, move_pct, move_minutes, volume_x, news_max_age_minutes,
news_per_symbol, position_loss_pct, position_gain_pct, expiry_days, liquidation_pct, earnings_days, iv_jump_points, iv_jump_pct, iv_min_days, flow_volume_oi_x, flow_min_volume,
flow_min_premium, flow_top.

## The alerts

Every event goes to the event log (`<data>/manager/events/DAY.jsonl`, with where it went or why not). The rules decide
the channels:

    {"cooldown_minutes": 60, "quiet": {"start": "22:00", "end": "07:00"}, "daily_cap": 60, "muted": ["GME"],
     "ntfy_server": "https://ntfy.sh", "ntfy_topic": "",
     "smtp": {"host": "smtp.example.com", "port": 587, "security": "starttls", "from": "you@example.com",
              "email_to": ["you@example.com"], "text_to": ["5550100@your-carriers-sms-gateway"]},
     "rules": [{"name": "desktop", "min_priority": "normal", "channels": ["desktop"]},
               {"name": "phone", "min_priority": "high", "channels": ["pushover", "ntfy", "email", "text"]},
               {"name": "my names", "symbols": ["NVDA"], "kinds": ["news", "filing"], "channels": ["pushover"],
                "cooldown_minutes": 30}]}

| | |
|---|---|
| Priorities | low (logged only by the built-in rules), normal (the desktop), high (the desktop and the phone), urgent (passes the quiet hours, the mutes and the daily cap) |
| De-duplication | one alert per key: an "event" again only after its cooldown (a scan hit or a mover: once a day); an "open" problem once until its "clear" (sent as "recovered") |
| Quiet hours | the desktop and the phone wait (the log still has the event); urgent passes |
| Daily cap | sends a channel a day (the log is never capped) |
| Mutes | a symbol or a key: logged only (`ott alerts mute GME`) |

The rules can be changed by hand in alerts.json, with `ott alerts rule set|enable|disable|rm NAME`, or on the Alerts
window's Rules page (`ott_alerts --page=rules`: New rule, Edit, Enable / Disable, Remove). Each change is checked by
the manager's own reader before it is saved, and the running manager reads the file again.

| Channel | Setup |
|---|---|
| desktop | Linux: notify-send (libnotify; a systemd user service or cron needs the desktop's D-Bus: `ott manager service`); Windows: a toast through PowerShell |
| pushover | the key database's `pushover` record: password = the app token, username = your user key (`ott keys set pushover --fields password,username`; drsecrets' alerts/pushover). The manager reads it once at start and keeps it in memory; in the background it needs `--key-file` / `--password-file` (or drsecrets' master key mode) to open the database without a terminal |
| ntfy | `ntfy_topic` in alerts.json (anyone who knows a topic can read it: use a long random one; a topic on your own server via `ntfy_server`) |

| email | SMTP over TLS (DataReel's gxsSMTPClient): alerts.json's `smtp` host, port, security (`starttls` on 587 or `tls` on 465; plain text is refused), from and `email_to`; the login from the key database's `smtp` record (`ott keys set smtp --fields username,password`; with Gmail and most providers, an app password). The certificate and host name are checked |
| text | the same SMTP account to `smtp.text_to`: your carrier's e-mail to SMS address (for example the number at the carrier's gateway); a short message (at most 150 characters) with no subject |

The SMTP login is read once at start, kept in memory and never written to a file, an argument or a log; a failed
send shows the server's answer, never the password. `ott manager test high` sends one test alert to every channel
that is set up.

## Commands

| Command | What it does |
|---|---|
| `ott manager start` / `ensure` | start it in the background (ensure: only when it is not running; for cron and Task Scheduler); its output goes to `<data>/logs/manager.log` |
| `ott manager stop [--force]` | ask it to stop (its running jobs end on their own time limits); `--force` ends the process when it does not stop in 15 s |
| `ott manager status [--json]` | running or not, the market session, each job, the channels, the open problems (exit 3 when not running) |
| `ott manager run` | run it in this terminal |
| `ott manager run-now JOB`, `pause JOB`, `resume JOB`, `reload`, `test [low\|normal\|high\|urgent]` | commands to the running manager (through `<data>/manager/control/`) |
| `ott manager jobs` | the jobs with their schedules (the built-in ones with manager.json's changes) |
| `ott manager init` | write manager.json, alerts.json and watch.json with the built-in values (an existing file is left as it is) |
| `ott manager service systemd\|cron\|windows` | print a systemd user unit, a crontab line, or the Task Scheduler commands for this install (nothing is installed) |
| `ott alerts list [--day YYYY-MM-DD] [--all] [--limit N]` | the day's events (`--all` adds the low ones not sent) |
| `ott alerts follow` | the events as they come (Ctrl-C ends) |
| `ott alerts rules [--json]`, `mute WHAT`, `unmute WHAT`, `test` | the alert settings in effect and the channels; mute a symbol or key |
| `ott alerts rule set NAME [--channels desktop,pushover,ntfy,email,text] [--min-priority low\|normal\|high\|urgent] [--kinds K1,K2] [--symbols S1,S2] [--cooldown MINUTES\|default] [--enabled yes\|no]` | add a rule (it needs `--channels`) or change one (only the options given change; an empty `--kinds=` or `--symbols=` means every kind or symbol; `--cooldown default` uses the settings' cooldown) |
| `ott alerts rule enable\|disable\|rm NAME` | turn a rule on or off, or remove it (the first change writes the built-in rules out to alerts.json, so they can be changed too) |
| `ott watch gainers [--crypto]\|prices\|news\|positions\|earnings\|wash\|halts\|options [--symbol S] [--events FILE]` | one watcher by hand (`options --symbol S`: one stock, any time) |
| `ott scan sip\|swing\|cip ... --events FILE` | a scan's hits as events |
| `ott fetch news SYMBOL [--source yahoo_news\|finnhub]` | a symbol's headlines |

## The Monitor window

`ott_monitor [--data-dir DIR]`: the manager line (running, the market, the channels; Start, Stop, Reload settings,
Test alert), the jobs (Run now, Pause, Resume; a double click shows the job's log), the alert feed (newest first;
"show low" adds the logged-only ones; a double click shows an event and puts its command, such as `ott plan NVDA`, on
the clipboard), and a tray icon (green running, red a problem open, gray stopped; closing the window keeps it in the
tray, Quit ends the window, never the manager).

## Running it at log on

    ott manager service systemd > ~/.config/systemd/user/ott-manager.service
    systemctl --user daemon-reload && systemctl --user enable --now ott-manager

or the crontab line from `ott manager service cron`, or on Windows the two `schtasks` lines from
`ott manager service windows` (at log on, and `ensure` every 5 minutes).
