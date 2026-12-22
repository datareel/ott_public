---
title: Keys
description: Keep the data source and broker keys in OTT's encrypted key database with ott keys, or read a drsecrets copy on a shared node - never in a file, the environment or an argument.
group: Data
---
OTT needs no key to start: the quote store, the virtual accounts and the free data sources work without one. A key is
needed for a keyed data source (Alpaca's IEX bars and stream, FRED, Finnhub, ...), for a broker account, and for the
Pushover and e-mail alerts.

Keys live in one place: an **Encrypted Password Database (EPDB)** file that `ott keys` manages. OTT reads a key only
when it sends a request, keeps it in memory, and wipes it after. **A key is never written to a file, a command line
argument, the environment or a log, and OTT never prints one.** There is no `--api-key` option and no `ALPACA_KEY`
variable, on purpose. Every key is encrypted: OTT ships no plain text keys file. If you want flat file keys anyway, you can change the code in your own copy to read them (an AI agent may make the
change at your request; the changed code should print this warning each time it reads the file). OTT warns
against it: **a flat file should be encrypted if at all possible**, so keep the
file private (owner read only), never in a git repository, a backup that leaves the machine or a shared folder.

> **Note:** OTT is a manual trading platform: every trade is made by a person. A live trading key (`alpaca_live`,
> `webull_live`, `schwab`, `coinbase_trade`) is typed by you, into the encrypted database, like any other key
> ([Brokers](brokers.html#a-manual-trading-platform)).

> **Note:** No command on this page is run in the examples, and the values below are placeholders. Type your own
> keys only at the hidden prompts `ott keys set` shows.

## What you need

`ott keys` opens the database through EPDB's `epdb_auth_tool`, which OTT's packages do **not** include: install the
EPDB package (free, no additional cost; it runs on your computer with no cloud key service) (Linux RPM, or the Windows installer, which puts `epdb_auth_tool` on the `PATH`) first. When it is not
on the `PATH`, give `--epdb-auth-tool PATH` on every `ott keys` command (and on the commands that read keys).
Without it the command stops with "epdb_auth_tool not found ...: install EPDB, or give --epdb-auth-tool PATH".
Without EPDB, everything that needs no key still works.

## The database

| | |
|---|---|
| File | `<data>/keys/ott_keys.ehd` (the `keys` folder mode 700) |
| Another file | `--keys-db FILE`, or `OTT_KEYS_DB=FILE` in the environment (a path, never a key) |
| Never | inside `osa_data`, `oca_data` or `ooa_data`: the shared node's keys stay in drsecrets (below) |
| Records | one a key, by name (`alpaca_paper`, `finnhub`, ...): letters, digits, `_ - . /`, up to 64 |
| Fields | `username` (the API key id), `password` (the secret), `account-information`, `website-link`, `notes` |

### Unlocking it

Each command that opens the database unlocks it one of these ways. Give at most one option. **The default is the
password: EPDB on your computer, with no other service.** The smart card, the unlock command and the KMS / vault
settings below are optional and used only when you set them up.

| Option | Unlocks with |
|---|---|
| (none) | the database password, asked on the terminal with no echo (8 characters or more); with no terminal, the first line of standard input |
| `--key-file FILE` | an EPDB key file (`ott keys init --key-file FILE` makes it when it is missing) |
| `--password-file FILE` | a file holding the password |
| `--rsa-key [--rsa-passphrase-file FILE]` | your EPDB RSA key |
| `--smartcard [--smartcard-slot N] [--smartcard-cert-id ID] [--smartcard-provider MODULE]` | a smart card or token with PKCS#11 that has access to the database (`ott keys smartcard add`); the PIN asked with no echo |
| `--unlock-command "PROGRAM ARGS"` | the first line a command prints (a password manager's command line, a script) |
| (saved) `ott keys kms setup` | the password kept in AWS KMS, Google Cloud KMS, Azure Key Vault or HashiCorp Vault, read through that service's own command line tool (below); `--no-kms` asks for the password instead |

The password and every value reach `epdb_auth_tool` on its standard input, never on its command line, so they do not
show in a process list. A program that runs in the background (the process manager, a cron line, a scheduled task) has
no terminal to ask on: give it `--key-file` or `--password-file`, and keep that file readable by you alone.

### A smart card

EPDB can open the database with a smart card or USB token (PKCS#11: a PIV card, a YubiKey-type token, an HSM with a
PKCS#11 module). Give the card access once, unlocking with the password, then use it:

```console
$ ott keys smartcard add --smartcard-cert-id 01
keys database password:
the smart card has access to /home/you/ott_data/keys/ott_keys.ehd (unlock with: ott keys --smartcard list)

$ ott keys --smartcard list
smart card PIN:
alpaca_paper
```

The PIN goes to `epdb_auth_tool` on its standard input, never on a command line. `--smartcard-slot`,
`--smartcard-cert-id` and `--smartcard-provider` (the PKCS#11 module, default OpenSC's) pick the card when there are
several. A new database is always made with a password (or `--key-file`); add the card after.

### A KMS, a vault or a command (optional)

With `ott keys kms setup` the database's **password** is kept by a key service you already use, and OTT asks that
service for it instead of asking you. OTT builds in no cloud library and sends nothing itself: it runs the
service's own command line tool, which you install and sign in to first. The keys stay in the EPDB file either way.

| Provider | Tool | Setup | The password is kept |
|---|---|---|---|
| `aws` | AWS CLI (`aws`) | `--key-id ID\|ARN\|alias/NAME [--region R] [--profile P]` | encrypted by your KMS key; the ciphertext (useless without the key) in the settings |
| `gcp` | Google Cloud CLI (`gcloud`) | `--key projects/P/locations/L/keyRings/R/cryptoKeys/K` | encrypted by your Cloud KMS key, as aws |
| `azure` | Azure CLI (`az`) | `--vault NAME --secret NAME` | as a Key Vault secret |
| `vault` | HashiCorp Vault CLI (`vault`) | `--kv-path PATH [--field password]` (`VAULT_ADDR`, `VAULT_TOKEN` as the tool reads them) | in a KV secret |
| `command` | any program | `--unlock-command "PROGRAM ARGS"` | where that program keeps it (OTT stores nothing) |

```console
$ ott keys kms setup --provider aws --key-id alias/ott-keys --region us-east-1
keys database password:
the keys database's password now comes from aws (/home/you/ott_data/keys/ott_keys_unlock.json)
ott keys and every command that reads a key unlock through it; --no-kms asks for the password instead

$ ott keys kms test
aws unlocked /home/you/ott_data/keys/ott_keys.ehd (1 keys)
```

`setup` first checks the password you type opens the database, stores it with the provider, reads it back and
compares, and only then saves `<data>/keys/ott_keys_unlock.json` (mode 600, no secret in it). The password never
goes in a tool's arguments: `gcloud` and `vault` get it on standard input; `aws` and `az` read it from a temporary
file in the private keys folder, mode 600, which is zeroed and removed at once. `--tool PATH` names the tool when it
is not on the `PATH`.

| Command | What it does |
|---|---|
| `ott keys kms setup --provider P ...` | store the password with P and save the settings |
| `ott keys kms status` | the provider and its settings (no secret), and whether its tool is found |
| `ott keys kms test` | unlock through the provider and count the keys |
| `ott keys kms remove [--yes]` | remove the settings (the password is asked again); an Azure or Vault secret stays there until you remove it |
| `ott keys kms providers` | the providers and their options |

Any service charges and sign-ins are the provider's. When it cannot be reached, the command says so;
`--no-kms` (or `ott keys kms remove`) goes back to the password.

## The commands

| Command | What it does |
|---|---|
| `ott keys init` | make the database (asks for the password twice) |
| `ott keys set NAME [--fields username,password,...]` | add a key or change its fields: each field asked with no echo; an empty answer keeps the field as it is |
| `ott keys list` | the key names (`ott keys` alone does the same) |
| `ott keys check [NAME...]` | each key and whether its username and password are set (never the values); exit 3 when one is missing |
| `ott keys rm NAME [--yes]` | remove a key, after a `[y/N]` confirmation |
| `ott keys info` | the database's EPDB format, key count, RSA / smart card users and key generation |
| `ott keys path` | the database's path (no unlock) |
| `ott keys drsecrets [status\|list]` | the drsecrets copy: its settings and the map (below) |

### Make the database and add a key

```console
$ ott keys init
keys database password:
the same password again:
made the keys database /home/you/ott_data/keys/ott_keys.ehd

$ ott keys set alpaca_paper
keys database password:
alpaca_paper API key id (username): <paste the key id>
alpaca_paper API secret (password): <paste the secret>
saved alpaca_paper (username, password)
```

Nothing you paste is shown. A key with only an API key (FRED, Finnhub, Tiingo, ...) goes in the password field:

```console
$ ott keys set fred --fields password
keys database password:
fred API secret (password): <paste the API key>
saved fred (password)
```

Other fields are asked for by name, for example a refresh token in `notes`:

```console
$ ott keys set schwab --fields username,password,notes
```

### Check, list, remove

```console
$ ott keys check alpaca_paper finnhub
keys database password:
alpaca_paper  username set password set
finnhub  missing

$ ott keys list
$ ott keys rm finnhub
$ ott keys info
$ ott keys path
```

`ott keys check` with no names checks every key in the database.

### With no terminal

With no terminal, `ott keys set` reads the password from the first line of standard input (unless a `--key-file`,
`--password-file` or `--rsa-key` unlocks), then `field=value` lines; `#` lines are skipped. Use it only from a pipe
that never touches the disk; the terminal prompt is the safer way.

## Which key each part of OTT needs

Data sources ([Market data](market-data.html)):

| Key name | Fields | Used by |
|---|---|---|
| `alpaca_paper` | username = key id, password = secret | Alpaca's IEX bars (`ott fetch bars`), the stock stream ([Real time feeds](feeds.html)), the Alpaca paper account |
| `fred` | password = API key | FRED series (`ott fetch series`) |
| `finnhub` | password = API key | the earnings calendar, news; the `earnings` data job |
| `tiingo` | password = API key | Tiingo bars and news |
| `twelvedata` | password = API key | Twelve Data bars |
| `massive` | password = API key | Massive bars and news |
| `fmp` | password = API key | FMP daily bars and earnings |
| `alphavantage` | password = API key | Alpha Vantage bars, earnings, news |
| `coingecko` | password = demo key (optional) | CoinGecko coin markets: a higher limit |
| `bls` | password = v2 key (optional) | BLS series: 500 queries a day in place of 25 |
| `bea` | password = UserID | BEA NIPA tables (`ott fetch bea`) |
| `census` | password = API key | Census time series (`ott fetch census`) |
| `sec_edgar` | password = `<your name> <your e-mail address>` | SEC EDGAR's User-Agent (or `user_agent` in `<data>/sources/sec_edgar.json`) |

Brokers ([Brokers](brokers.html)):

| Key name | Fields | Broker |
|---|---|---|
| `alpaca_paper` | username = key id, password = secret | Alpaca paper (the paper broker to use) |
| `alpaca_live` | username = key id, password = secret | Alpaca live |
| `schwab` | username = app key, password = app secret, notes = refresh token | Schwab |
| `webull_paper`, `webull_live` | username = app key, password = app secret, notes = 2FA token (when set) | Webull |
| `coinbase_trade` | username = CDP key name, password = its PEM private key | Coinbase |

Alerts ([Manager and alerts](manager-and-alerts.html)):

| Key name | Fields | Channel |
|---|---|---|
| `pushover` | password = app token, username = user key | Pushover (`ott keys set pushover --fields password,username`) |
| `smtp` | username = login, password = password (an app password with most mail providers) | e-mail and text alerts |

A keyed source without its key is skipped with the reason ("no key finnhub in ott keys (ott keys set finnhub)") and
the next source in the order answers.

## Commands that read keys

`ott fetch`, `ott sources test`, `ott feed run`, `ott broker`, `ott manager`, the scans and the news read keys. Each
takes the same unlock options as `ott keys` (`--key-file`, `--password-file`, `--rsa-key`, `--keys-db`,
`--epdb-auth-tool`) and asks for the password, once, the first time it needs a key:

```console
$ ott fetch series DGS10 --limit 5
keys database password:
```

The process manager passes the unlock options you start it with on to its jobs (paths only, never a value).

## A copy of drsecrets (shared node)

On a node where OSA, OCA or OOA run, their keys are in **drsecrets**. OTT can read a copy of that database in place of
its own, so the same data keys are not stored twice. It reads only **view and data keys**.

### Set it up

Copy the database's two files into `<data>/keys/` (mode 600) and write `<data>/keys/drsecrets.json` (or the file
`OTT_DRSECRETS` names):

```linux
mkdir -p ~/ott_data/keys && chmod 700 ~/ott_data/keys
install -m 600 /path/of/drtrade_secrets.ehd /path/of/drtrade_secrets.ehx ~/ott_data/keys/
```
```windows
New-Item -ItemType Directory -Force "$HOME\ott_data\keys" | Out-Null
Copy-Item C:\path\of\drtrade_secrets.ehd, C:\path\of\drtrade_secrets.ehx "$HOME\ott_data\keys\"
```

`<data>/keys/drsecrets.json`:

```
{"database": "~/ott_data/keys/drtrade_secrets.ehd",
 "master_key": "/the/master/key/file/at/its/own/path",
 "alpaca_paper": "<name of the alpaca/paper/<name> record>"}
```

The master key file is **never copied**: `master_key` names it where it is, and it unlocks the copy. `--key-file`,
`--password-file` or `--rsa-key` still work in its place. Without `alpaca_paper` set, Alpaca data is off.

### What it reads

With the settings file present, each OTT key name is looked up in drsecrets' record titles:

| OTT key | drsecrets record |
|---|---|
| `alpaca_paper` | `alpaca/paper/<name>` (username, password): Alpaca's IEX data |
| `coinbase` | `coinbase/view` (username, notes): the view-only key |
| `finviz` | `finviz` |
| `sec_edgar` | `news/sec` (the SEC User-Agent) |
| `news_alpaca`, `massive`, `finnhub`, `alphavantage`, `marketaux`, `benzinga`, `polygon`, `tiingo`, `fred`, `twelvedata`, `fmp`, `coingecko`, `bls`, `bea`, `census` | `news/<name>` |
| `databento` | `databento` |
| `pushover` | `alerts/pushover` |

### What it refuses

These records are **never read**, refused by name before `epdb_auth_tool` runs: `coinbase/trade`, `alpaca/live`,
`webull/paper`, `webull/live`, `schwab/live`, `alerts/gmail`. A trade, live or mail key from drsecrets is not
available to OTT at all.

The broker accounts drsecrets can reach are the other programs' accounts: OTT reads them (account, positions,
orders) but refuses every order to them. OTT's own keys database is always looked at first, and the copy only for a
key it does not hold: to trade through a broker, store OTT's own key with `ott keys set` (for example `ott keys set
webull_live`, or `ott keys set coinbase_trade --from-cdp FILE`); the copy can stay. The copy is read only: change
its keys with the drsecrets tools, not `ott keys`.

### Look at it

```console
$ ott keys drsecrets
$ ott keys drsecrets list
```

`ott keys drsecrets` (or `status`) prints the settings file, whether the database, its index and the master key are
present, the Alpaca record, the map above and the refused records. `ott keys drsecrets list` unlocks the copy and
prints each record title marked `data` (OTT reads it), `never` (refused) or `unused`, with no value.

## Pitfalls

- **"no keys database at ..."**: run `ott keys init` first (or check `--keys-db` / `OTT_KEYS_DB`).
- **"the password must be at least 8 characters"**: EPDB's rule.
- **A background job stops at "keys database password:"**: it has no terminal; start it with `--key-file` or
  `--password-file`.
- **Forgotten password**: the database cannot be opened without it (or the key file / RSA key that unlocks it). Make
  a new one with `ott keys init --keys-db NEWFILE` and set the keys again from the providers' sites.
- **A key in drsecrets that OTT will not use**: it is a trade, live or mail record, refused on purpose.

## Next

- The sources these keys open: [Market data](market-data.html).
- Alpaca's stream with the `alpaca_paper` key: [Real time feeds](feeds.html).
- Paper and live accounts: [Brokers](brokers.html).
