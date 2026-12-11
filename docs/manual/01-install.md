---
title: Install
description: Install OTT from the RPM, the Linux tarball, the Windows installer or zip, or build it from source.
group: Start
---
OTT ships as source and as packages for Linux and Windows. Every package holds the `ott` command line, `ott-utils`,
the windows, the data files and this documentation.

> **Keys need EPDB.** OTT's packages do not include EPDB. To keep API keys in OTT's encrypted key database
> (`ott keys`), install the EPDB package as well (free, no additional cost, and no cloud service or subscription): the EPDB RPM on Linux, or its Windows installer, which puts
> `epdb_auth_tool` on the `PATH`. Everything that needs no key works without it. Every key is kept encrypted:
> OTT ships no plain text keys file (see [Keys](keys.html) if you want one anyway).

## Linux

### The RPM (Red Hat Enterprise Linux, Rocky, Alma, Fedora)

```console
$ sudo dnf install ./ott-2026.001-0.beta1.el10.x86_64.rpm
$ ott version
```

The RPM installs everything in `/opt/ott`: the programs in `/opt/ott/bin`, the shared files and documentation in
`/opt/ott/share/ott` (this manual is `/opt/ott/share/ott/docs/html/index.html`). Outside it there are only the
**OTT** entries (the launcher, the monitor and this manual) in the desktop menu and their icons. There are no links
in `/usr/bin` and no system-wide `PATH` change: each user puts `/opt/ott/bin` on their own `PATH` once, as
themselves (not with `sudo`):

```console
$ /opt/ott/bin/ott_add_path
added /opt/ott/bin to the PATH in /home/you/.bashrc
open a new terminal, or in this one: export PATH="$PATH:/opt/ott/bin"
```

`ott_add_path` adds two lines, marked `# OTT (Open Trading Tools) PATH`, to `~/.bashrc` (and to `~/.zshrc`,
`~/.cshrc` or `~/.tcshrc` when you have them). Running it again replaces those lines instead of adding more; `ott_add_path --remove`
takes the lines out.

### The tarball (any x86_64 Linux)

```console
$ tar -xzf ott-2026.001-beta1-linux_x86_64.tar.gz
$ cd ott-2026.001-beta1
$ sudo ./linux_install.sh
```

`linux_install.sh` installs the same layout as the RPM: the programs in `/opt/ott/bin`, the shared files in
`/opt/ott/share/ott`, the menu entries and icons in `/usr/share`; then each user runs `/opt/ott/bin/ott_add_path`
as above. Without root, name a folder of your own: `./linux_install.sh ~/ott` puts the programs in `~/ott/bin`
(`~/ott/bin/ott_add_path` adds that folder to your `PATH`) and the menu entries in `~/.local/share` for you alone. `sudo ./linux_install.sh --uninstall` (or
`./linux_install.sh --uninstall ~/ott`) removes it again.

### Check the download

Each package has a `.sha256sum` file beside it:

```console
$ sha256sum -c ott-2026.001-beta1-linux_x86_64.tar.gz.sha256sum
ott-2026.001-beta1-linux_x86_64.tar.gz: OK
```

## Windows

### The installer

Run `ott-2026.001-beta1-windows_x64-setup.exe`. It installs for your user alone (no administrator prompt) into
`%LOCALAPPDATA%\Programs\OTT` and adds an **OTT** Start menu folder: **OTT Apps** (the launcher), **OTT Monitor**,
**OTT command prompt** (a prompt with `ott` on the `PATH`) and **OTT Documentation** (this manual).

### The zip

Unzip `ott-2026.001-beta1-windows_x64.zip` anywhere. The programs are in `bin\`; they are static builds that need no
Visual C++ runtime, so they run on a bare Windows 10 or 11. Add `bin\` to your `PATH`, or run them from there.

```windows
Get-FileHash .\ott-2026.001-beta1-windows_x64.zip -Algorithm SHA256
Expand-Archive .\ott-2026.001-beta1-windows_x64.zip -DestinationPath $HOME\ott
$env:PATH = "$HOME\ott\ott-2026.001-beta1\bin;$env:PATH"
ott version
```

## Build from source

You need CMake 3.20 or later, a C++17 compiler (GCC 11+ on Linux, Visual Studio 2022 or 2026 on Windows),
OpenSSL 3 and PCRE2 on Linux (Windows uses its own TLS, and PCRE2 comes with wxWidgets), and wxWidgets 3.3 for the
windows (the command line builds without it). DataReel 7.5 and nlohmann/json come with the source. An AI agent can
walk you through it: see [AI agents](ai-agents.html).

```linux
git clone <the OTT repository> ott_public
cd ott_public
cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
cmake --build cpp/build -j4
ctest --test-dir cpp/build --output-on-failure
cpp/bin/ott version
```

```windows
# in a Visual Studio 2022 developer PowerShell (x64)
git clone <the OTT repository> ott_public
cd ott_public
cmake -S cpp -B cpp\build -DCMAKE_BUILD_TYPE=Release -DwxWidgets_ROOT_DIR=C:\path\to\wxWidgets-3.3
cmake --build cpp\build --config Release -j4
ctest --test-dir cpp\build -C Release --output-on-failure
cpp\bin\ott.exe version
```

The programs land in `cpp/bin`. `docs/windows.md` and `docs/ai/building.md` in the source have the build details
(the static wxWidgets, the static Windows runtime).

## Where OTT keeps its files

| What | Linux | Windows |
|---|---|---|
| Your data (the quote store, the virtual ledger, the journal, settings) | `~/ott_data` | `%USERPROFILE%\ott_data` |
| Another data folder | `OTT_DATA=DIR` or `--data-dir DIR` | `$env:OTT_DATA = "DIR"` or `--data-dir DIR` |
| The keys | an encrypted database, through `ott keys` only (see [Keys](keys.html)) | the same |
| The launcher's tiles | `~/.config/ott/ott_launcher.cfg` | `%USERPROFILE%\.config\ott\ott_launcher.cfg` |

OTT writes only in its own data folder. When OSA, OCA or OOA run on the same computer OTT can read their data, and
never writes to it.

## Uninstall

| Package | How |
|---|---|
| RPM | `sudo dnf remove ott` |
| Tarball | `./linux_install.sh --uninstall` from the unpacked folder |
| Windows installer | Settings, Apps, **OTT**, Uninstall |
| Zip | delete the folder |

Your data folder is never removed by an uninstall; delete it yourself if you want it gone.
