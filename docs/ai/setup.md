# Setting up OTT

Rules: [AGENTS.md](../../AGENTS.md) section 1. People's versions: [../manual/01-install.md](../manual/01-install.md),
[../manual/91-config.md](../manual/91-config.md), [../manual/40-manager-and-alerts.md](../manual/40-manager-and-alerts.md).

## 1. Install (ask first: it changes the computer)

| Package | Command | Programs in |
|---|---|---|
| RPM | `sudo dnf install ./ott-VERSION-1.elN.x86_64.rpm` | `/opt/ott/bin`, shared files in `/opt/ott/share/ott`; each user runs `/opt/ott/bin/ott_add_path` once (adds it to their `~/.bashrc`; ask first) |
| Tarball | `tar -xzf ott-VERSION-linux_x86_64.tar.gz && cd ott-VERSION && sudo ./linux_install.sh` | `/opt/ott/bin` like the RPM (`sudo ./linux_install.sh --uninstall` removes it); without root `./linux_install.sh ~/ott`, then `~/ott/bin/ott_add_path` |
| Windows installer | `ott-VERSION-windows_x64-setup.exe` (per user, no admin) | `%LOCALAPPDATA%\Programs\OTT\bin` (added to the user PATH) |
| Windows zip | unzip anywhere | `ott-VERSION\bin` |

Check each download with its `.sha256sum` first (`sha256sum -c FILE.sha256sum`; `Get-FileHash` on Windows).

## 2. The data folder

Everything OTT writes is in one folder: `~/ott_data` (Windows `%USERPROFILE%\ott_data`), or `OTT_DATA`, or
`--data-dir DIR`. It is made on first use; nothing else needs creating. The layout is in
[../manual/91-config.md](../manual/91-config.md). The launcher's tiles live in `~/.config/ott/ott_launcher.cfg`.

For trying things, always a scratch folder:

    export OTT_DATA=$(mktemp -d)               # PowerShell: $env:OTT_DATA = (New-Item -ItemType Directory (Join-Path $env:TEMP ("ott_" + [guid]::NewGuid()))).FullName

## 3. First run, no keys, no network

    ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610
    ott data import --csv syn.csv
    ott quote SPY
    ott order buy SPY 10 --yes                  # virtual
    ott positions
    ott_launcher                                # the windows (a desktop session is needed)

`ott account init --cash N --type cash|margin|portfolio` sets the virtual account (it is the person's choice).

## 4. Market data and keys

Next: [data-connections.md](data-connections.md). The free sources need no key; the keyed ones need
`ott keys init` and `ott keys set NAME`, typed by the person.

## 5. The process manager (optional)

The manager runs the scans, watchers, feeds and alerts on a schedule:

    ott manager init                 # writes <data>/manager/manager.json, alerts.json, watch.json with defaults
    ott manager jobs                 # what would run and when
    ott manager start                # runs in the background; ott manager status / stop
    ott manager service systemd      # PRINTS a systemd user unit (or: cron, windows); installs nothing

Installing the printed unit, crontab line or scheduled task changes the computer: show it to the person, then
install it only on their go. Alert channels (desktop, Pushover, ntfy, e-mail, text) are set in
`<data>/manager/alerts.json`; their keys go through `ott keys` (`pushover`, `smtp`). Do not run `ott alerts test`
or `ott manager test` unless the person wants a real test message.

On a computer where OSA, OCA or OOA already fetch data, leave `OTT_STANDALONE` unset. On a computer with OTT alone,
`OTT_STANDALONE=1` turns on OTT's own data jobs.

## 6. Done when

`ott positions` shows the virtual account, `ott sources list` lists the sources, and (if set up)
`ott manager status` says running with no job in error.
