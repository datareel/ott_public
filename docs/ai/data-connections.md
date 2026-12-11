# Connecting market data

Rules: [AGENTS.md](../../AGENTS.md) section 1 (rules 2, 5 and 6 above all). People's versions:
[../manual/10-market-data.md](../manual/10-market-data.md), [../manual/11-keys.md](../manual/11-keys.md),
[../manual/12-feeds.md](../manual/12-feeds.md), [../data_sources.md](../data_sources.md).

## 1. Where quotes come from

| Data | Where | Written by |
|---|---|---|
| quotes (stocks, options, crypto) for `quote`, `chain`, `price`, virtual fills | the quote store `<data>/store` | `ott data import --csv`, `ott feed run` |
| bars for charts, scans, plans, cones, patterns | the bar cache `<data>/cache/bars` | `ott fetch bars`, the scans (through the sources' fallback order) |
| reference tables (symbols, short volume, rates, earnings) | `<data>/ref` | `ott jobs` (standalone) |

`--db DIR` reads another quote store read only. OTT never writes into `osa_data`, `oca_data` or `ooa_data`; when
OSA, OCA or OOA run on the same computer, leave `OTT_STANDALONE` unset so their data jobs are not repeated.
`--source cache` makes a bar reader use the cache alone (offline).

## 2. The free sources (no key)

    ott sources list                 # every source, on / off, key needed, the polite gap between requests
    ott sources show yfinance        # its settings: endpoint, limits, terms
    ott sources order bars_daily     # the fallback order for one capability

Free sources answer first; keyed ones come last. Each source's free plan limits and terms are in its settings
(`limits`, `terms`) and in [../manual/10-market-data.md](../manual/10-market-data.md). `cboe` and `stooq` are off
by default (they answer browsers only); do not turn them on by imitating a browser.

SEC EDGAR needs a User-Agent with the person's name and e-mail. Ask the person to set it
(`ott keys set sec_edgar`, or `user_agent` in `<data>/sources/sec_edgar.json`); never invent one and never use an
address you saw elsewhere.

A read-only network check, one small request per source (ask before running it on a metered or shared link):

    ott sources test yfinance coinbase treasury

## 3. Keys (`ott keys`)

The keys database is an encrypted EPDB file, `<data>/keys/ott_keys.ehd`, opened through `epdb_auth_tool` (the EPDB
package, installed separately: OTT's packages do not include it). Every key is encrypted: OTT ships no
plain text keys file (a person who wants one may have the code changed in their own copy; see brokers.md). Live keys are typed by the person (see brokers.md). The default unlock is the database password with no other service; a
smart card (`--smartcard`), an unlock command or a KMS / vault (`ott keys kms setup`: AWS KMS, Google Cloud KMS,
Azure Key Vault, HashiCorp Vault, through their own CLIs) are the person's options: setup needs the person to type
the password, so an agent only explains it and runs `ott keys kms status` / `test`. Every value goes in on standard
input, typed by the person:

    ott keys init                     # the person picks the password (asked twice)
    ott keys set alpaca_paper         # the person types the key id and secret; nothing echoes
    ott keys list                     # names only
    ott keys check alpaca_paper       # set / missing, never the value

| Key name | For |
|---|---|
| `alpaca_paper` | Alpaca IEX bars, the stock stream, the Alpaca paper account |
| `finnhub`, `fred`, `tiingo`, `twelvedata`, `massive`, `fmp`, `alphavantage` | those sources |
| `coingecko`, `bls` (optional), `bea`, `census` | those sources |
| `sec_edgar` | the SEC User-Agent (name and e-mail) |
| `pushover`, `smtp` | alert channels |
| `alpaca_live`, `schwab`, `webull_paper`, `webull_live`, `coinbase_trade` | brokers ([brokers.md](brokers.md)) |

**The agent never types, pastes, echoes or reads back a key.** Hand the person the `ott keys set NAME` command;
they run it themselves. With no terminal (a service), the unlock options are `--password-file` (a file the person
creates, mode 600) or an EPDB key file ([../manual/11-keys.md](../manual/11-keys.md)).

### A drsecrets copy (a node shared with OSA / OCA)

`<data>/keys/drsecrets.json` points OTT at a copy of an existing drsecrets database. It is read only; trade, live
and mail records are refused by name. Copying the database is the person's step:

    ott keys drsecrets status
    ott keys drsecrets list            # what OTT may read from it, and what it refuses

## 4. Real time feeds

    ott feed run --pairs BTC-USD,ETH-USD --seconds 30 --print      # Coinbase ticker, no key
    ott feed run --options SPY --seconds 120 --print               # the option chain poll (every 60 s, never under 15)
    ott feed run --stocks SPY,QQQ                                  # Alpaca IEX stream: needs alpaca_paper
    ott feed status

Alpaca allows **one** market data stream per account: if another program (OSA, a trading tool) uses the same key,
starting `--stocks` cuts one of them off. Ask the person before any `--stocks` run. The manager's `feed` job is off
by default; turning it on (`{"jobs": {"feed": {"enabled": true}}}` in `<data>/manager/manager.json`) is the
person's choice.

## 5. Standalone (OTT alone on the computer)

    export OTT_STANDALONE=1
    ott jobs list
    ott jobs run all          # symbols, short volume, rates, earnings, bars into <data>/ref and the bar cache

With `OTT_STANDALONE=1` set when the manager starts, its `data_jobs` job runs `ott jobs due` every 10 minutes.

## 6. Done when

`ott sources test NAME` answers ok for the sources the person wants, `ott keys check` shows the keys they set, and
`ott feed status` shows each feed's last quote time with no error.
