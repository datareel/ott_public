---
title: Troubleshooting
description: The common errors, what each one means and how to fix it, and how to collect the logs when you need help.
group: Reference
---
Each section below starts with the message you see, or the symptom, then the cause and the fix. Messages from `ott`
start with `ott:` and go to standard error.

## The command line

### ott: command not found

The shell cannot find `ott` on your `PATH`.

```linux
command -v ott || echo "not on the PATH"
export PATH="$PATH:/opt/ott/bin"         # the RPM and the tarball install here
ott version
```

```windows
Get-Command ott -ErrorAction SilentlyContinue
$env:PATH = "$HOME\ott\ott-2026.001-beta1\bin;$env:PATH"   # the zip: the bin folder you unpacked
ott version
```

- **RPM and tarball:** the programs are in `/opt/ott/bin`, which is not on the `PATH` until you run
  `/opt/ott/bin/ott_add_path` once as yourself and open a new terminal (or `export` it as above). Installed in a
  folder of your own (`./linux_install.sh ~/ott`), run `~/ott/bin/ott_add_path`.
- **Windows installer:** use the **OTT command prompt** from the Start menu, which has `ott` on the `PATH`.
- **Windows zip:** add the `bin\` folder to your user `PATH` (Settings, System, About, Advanced system settings,
  Environment Variables), then open a new terminal.

### usage: ott quote|chart|...

You gave no command, or one `ott` does not know. Check the spelling against the
[Command reference](commands.html). `ott help` prints the list. A command missing a word says which, for example
`ott: chart needs SYMBOL`.

## Data

### ott: no quote store at ... (import quotes with: ott data import --csv FILE)

The data folder has no quote store yet. Commands that read quotes (`quote`, `chart`, `chain`, `screen`, `order`)
need one. Fill it from a CSV, or from the real time feeds:

```
ott data import --csv quotes.csv
ott feed run --pairs BTC-USD --seconds 60
```

To try OTT with no data at all, make synthetic test data as in the [Quick start](quickstart.html).

Check that you are pointing at the folder you think you are: `ott data span` names the store it reads. A different
`OTT_DATA` in another terminal, or a `--data-dir` you forgot, is the usual cause.

### ott: no market data and no orders

`ott positions`, `ott journal` and `ott trades` have nothing to show: no store and no orders yet. Import quotes or
place a virtual order first.

### ott: no quote for SYMBOL

The store has no record for that symbol at or before `--at`. Check the symbol (an option needs its full OCC symbol,
such as `SPY261218C00600000`; a coin is `BTC-USD`) and the time.

### A wrong --at

`--at` reads the store **as of** a moment. A few things to know:

- A bare date means midnight Eastern at the **start** of that day, so `--at 2026-12-09` shows the previous day's
  last record. Give a time to read that day: `--at 2026-12-09T16:00`.
- Times are US Eastern unless they end in `Z` (UTC).
- A moment before the store's first record gives `no quote for SYMBOL`; `ott data span` shows the range.
- `ott: bad --at` means the text did not parse. Use `2026-12-09T16:00` or `2026-12-09T16:00:00`.

```console
$ ott quote SPY --at 2026-12-09
2026-12-08T16:00:00  SPY  last 597.03
$ ott quote SPY --at 2026-12-09T16:00
2026-12-09T16:00:00  SPY  last 586.48
```

`ott cone` and `ott patterns` are different: they take `--day YYYY-MM-DD --at HH:MM` (both, Eastern).

### ott: no contracts for SPY expiring ...

`ott chain --exp` names an expiry the store has no options for. Leave `--exp` out to list every expiry, or fetch a
chain with `ott fetch chain SYMBOL`.

### OTT refuses to write in osa_data, oca_data or ooa_data

OTT never writes inside those folders, even by mistake. Point `--data-dir` or `OTT_DATA` at OTT's own folder (by
default `~/ott_data`). OTT can still read OSA, OCA and OOA data on the same computer.

## Keys

### ott: no keys database at ... (make one with: ott keys init)

There is no keys database yet. Make one, then add each key:

```
ott keys init
ott keys set alpaca_paper
```

See [Keys](keys.html). `ott keys path` shows where OTT looks (`--keys-db` or `OTT_KEYS_DB` change it).

### The keys database will not open

| Message | Fix |
|---|---|
| `epdb_auth_tool not found ...: install EPDB, or give --epdb-auth-tool PATH` | install the EPDB package, or name the tool with `--epdb-auth-tool` or `OTT_EPDB_AUTH_TOOL` |
| `the password must be at least 8 characters` | `ott keys init` needs a password of 8 or more characters |
| `the passwords differ: nothing made` | type the same password twice |
| `no password (with no terminal the password is the first line of standard input)` | in a script, cron or the manager there is no terminal to ask: use `--key-file FILE` or `--password-file FILE` |
| `... (the database stays locked)` | a wrong password or key file; try again, or check the file named |

The manager reads its Pushover and SMTP keys once at start. Started in the background, it needs `--key-file` or
`--password-file` to open the database:

```
ott manager start --key-file ~/.ott_keyfile
```

### A source says it has no key

```
earnings  FAIL  no source answered earnings; finnhub: no key finnhub in ott keys (ott keys set finnhub)
```

A keyed source is skipped when its key is missing, and the next source in the order answers. Add the key
(`ott keys set finnhub`) or use a free source. `ott keys check NAME` tells you whether a key's fields are set (never
their values).

## Data sources

### Rate limits and refusals

Each source has a polite minimum gap between requests, and OTT retries with a doubling back-off on a network error,
a `429 Too Many Requests` or a `5xx`, honoring `Retry-After`. When a source still refuses:

- Wait, then try again. Free plans have daily caps (Alpha Vantage 25 a day, Financial Modeling Prep 250 a day, ...);
  `ott sources show NAME` lists each one's limits.
- Use another source: `--source NAME`, or change the order with `ott sources order CAP --set A,B`.
- Slow a source down: write `<data>/sources/NAME.json` with `{"min_interval_ms": 3000}`.
- `ott sources test NAME` makes one live check of each source and says what failed.

`no source answered ...` lists each source that was tried and why it did not answer. When every source fails,
`ott fetch bars` shows the bars it has in the cache and says so.

### SEC EDGAR fails

SEC asks for a User-Agent with your name and e-mail address, and OTT sends no request until you set one:

```
{"user_agent": "Your Name your-address@example.com"}
```

in `<data>/sources/sec_edgar.json`.

### Alpaca's stock feed stops with 406 connection limit exceeded

Alpaca's free plan allows one market data connection per account. Another program on the same key holds it. Stop
that program, or use another key. `ott feed status` shows the reason.

### yfinance does not answer

The yfinance source runs a small Python helper. It needs Python 3 with the `yfinance` package, and OTT's `python/`
folder (found next to the program, or set `OTT_PYTHON_DIR`).

## Orders

### ott: not confirmed (no terminal: add --yes to place it)

An order, cancel or removal asks `[y/N]` on the terminal. With no terminal (a script) and no `--yes`, nothing happens
and the exit code is 3. Add `--yes`, or use `--preview` to see the order only.

### A short is refused

| Message | Fix |
|---|---|
| `order not entered: short stock needs a margin account` | `ott account init --type margin` (this replays the account) |
| `SYMBOL is hard to borrow ...: add --locate to confirm the locate and the fee` | add `--locate` |
| the symbol is `none` in the borrow table | no shares to borrow; `ott borrow` shows the table |
| a market short during SSR | after a 10% drop the short sale rule allows only a limit short above the bid |

### ott order --mode paper is refused

`ott order` is the virtual account only (`--mode paper: ott order is virtual only; ...`). Paper and live orders go through `ott broker order`, behind the switches and the
risk gate. See [Brokers](brokers.html).

### A broker order is refused (exit 3)

The switch for that broker, mode and asset is off, or the risk gate refused it. `--preview` shows the gate's answer
and the limit that failed; `ott broker list` shows every switch; `ott broker log` lists every write sent or refused.
Most gates need `--risk-stop P` (your planned stop).

## The windows

### A window opens but shows nothing

A window runs `ott ... --json` and draws the answer. When it is empty:

1. Run the same command yourself, for example `ott positions --json`. An error there is the cause.
2. Check the data folder: the window uses `--data-dir=DIR` or `OTT_DATA`, like the command line. A window started
   from the launcher gets the launcher's environment, not your terminal's.
3. The windows find `ott` next to themselves. Keep the programs together in one folder.
4. The chart reads the data sources by default; `--source=store` reads the quote store offline.

### A window will not start on Linux

The windows need a desktop session (Wayland or X11). Over SSH without a display they cannot open. `ott_launcher
--check` tells you which tiles cannot start and why.

## Windows (the operating system)

### SmartScreen: "Windows protected your PC"

The OTT installer and programs are not code signed, so Microsoft Defender SmartScreen warns on the first run of a
download. Check the file first: compare its SHA-256 with the `.sha256sum` file published beside it.

```windows
Get-FileHash .\ott-2026.001-beta1-windows_x64-setup.exe -Algorithm SHA256
```

When the hash matches, click **More info**, then **Run anyway**. If the hash does not match, do not run it; download
it again.

### The zip's files are blocked

Windows marks downloaded files. If a program in the unpacked zip will not start, unblock the zip before unpacking:

```windows
Unblock-File .\ott-2026.001-beta1-windows_x64.zip
```

### Desktop alerts do not appear

On Windows the desktop channel shows a toast through PowerShell; check that notifications are on for PowerShell in
Settings, System, Notifications. On Linux it uses `notify-send`; a manager started from systemd or cron needs the
desktop's D-Bus (`ott manager service systemd` prints a unit that has it).

## Permissions

- **Permission denied writing the data folder:** the folder belongs to another user, or is on a read-only disk.
  Use a folder you own (`--data-dir`), or fix its owner.
- **The keys folder** is made with mode 700 and the database file is private to you. Do not loosen them. A drsecrets
  copy must be mode 600.
- **Do not run OTT as root.** Install the RPM with `sudo`, then run `ott` as yourself.
- **Two commands at once:** commands that write the account take a lock (`virtual/ott.lock`); the second waits for
  the first. Only one manager runs per data folder (`a manager already runs on ...`).

## Collecting logs

When you ask for help, collect these. None of them holds a key, a password or an account number.

| What | Where |
|---|---|
| The version | `ott version` |
| The exact command and its output | run it again and copy both; add `2>&1` to keep the errors |
| The data folder | `ott settings list` (the files OTT reads) and `ott data span` |
| The manager | `ott manager status --json`, `<data>/logs/manager.log`, `<data>/logs/job_<job>.log` |
| The manager's events | `ott alerts list --all --day YYYY-MM-DD` or `<data>/manager/events/DAY.jsonl` |
| The feeds | `ott feed status --json` (`<data>/feed/status.json`) |
| The data sources | `ott sources test NAME` |
| The broker writes | `ott broker log --json` (`<data>/trading/broker_log.jsonl`) |
| The launcher | `~/.cache/ott_launcher/` |

```linux
ott version > ott_report.txt
ott settings list >> ott_report.txt
ott manager status >> ott_report.txt 2>&1
tail -n 200 ~/ott_data/logs/manager.log >> ott_report.txt
```

```windows
ott version > ott_report.txt
ott settings list >> ott_report.txt
ott manager status *>> ott_report.txt
Get-Content $HOME\ott_data\logs\manager.log -Tail 200 >> ott_report.txt
```

> **Warning:** Never send the `keys/` folder, a key file or a password file, and never paste a key into a report.
