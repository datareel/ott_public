---
title: Real time feeds
description: Stream live crypto and stock quotes and poll option chains into the quote store with ott feed run, check them with ott feed status, and let the process manager keep them running.
group: Data
---
`ott feed run` keeps each symbol's latest quote as it changes and writes the changed ones into the quote store every
few seconds. Everything that reads the store then sees live prices: `ott quote`, `ott chart`, `ott chain`, the
virtual fills, the price alerts, the watchers and the windows.

A feed is **read only**: it sends only its subscribe message (and Alpaca's sign-in message). It never places an
order.

> **Note:** Every command on this page needs the network, so none is run in the examples and no output is shown as
> real. On a node where OSA, OCA or OOA already stream quotes, read their store with `--db` instead of running a
> second feed ([Market data](market-data.html#standalone-or-on-a-shared-node)).

## The feeds

| Feed | Follows | Key | How |
|---|---|---|---|
| `coinbase_ws` | crypto pairs (`--pairs BTC-USD,ETH-USD`): bid, ask, the last trade and its side, the 24 h volume | none | Coinbase Exchange's public WebSocket ticker, one connection |
| `alpaca_ws` | stocks (`--stocks AAPL,SPY`): quotes and trades from IEX | `alpaca_paper` ([Keys](keys.html)) | Alpaca's free market data stream (the IEX feed), one connection |
| `option_poll` | the option chains of `--options SPY,QQQ`: bid, ask, last, volume, open interest | the chain source's | asks the `option_chain` sources in their order every `--option-every` seconds |

The option poll is not a stream: it reads a whole chain each time, from the first `option_chain` source that answers
(yfinance by default; Cboe's free quotes, off by default, are 15 minutes delayed). See `ott sources order option_chain`.

## ott feed run

```
ott feed run [--pairs P1,P2] [--stocks S1,S2] [--options U1,U2] [--option-every S] [--option-source NAME]
             [--every S] [--seconds N] [--print] [--no-store]
```

| Option | Default | What |
|---|---|---|
| `--pairs P1,P2` | | crypto pairs for Coinbase (`BTC-USD`; a pair is `BASE-QUOTE`) |
| `--stocks S1,S2` | | stocks and ETFs for Alpaca (a pair here is refused: use `--pairs`) |
| `--options U1,U2` | | underlyings whose option chains to poll |
| `--option-every S` | 60 | seconds between two polls of the chains (never under 15) |
| `--option-source NAME` | the `option_chain` order | ask this chain source only |
| `--every S` | 5 | seconds between two writes to the store |
| `--seconds N` | run until Ctrl-C | stop after N seconds |
| `--print` | | print each changed quote (time, symbol, bid, ask, last, the trade's side) |
| `--no-store` | | do not write the store: only print (use with `--print`) |

Without `--pairs`, `--stocks` or `--options`, the feed follows the [watch list](market-data.html#the-data-folder)
(`<data>/watchlist.txt`): pairs go to Coinbase, everything else to Alpaca. With nothing to follow it stops and says
so.

The feed writes to `<data>/store`, or to the store `--db DIR` names (never one inside `osa_data`, `oca_data` or
`ooa_data`). The store is opened before any connection, so a store that cannot be written stops the feed at once.

### Examples

Watch two coins on the screen without writing anything:

```console
$ ott feed run --pairs BTC-USD,ETH-USD --print --no-store
```

Follow two coins for an hour into the store, then look at the result:

```console
$ ott feed run --pairs BTC-USD,SOL-USD --seconds 3600
$ ott quote BTC-USD SOL-USD
$ ott chart BTC-USD --1m
```

Stocks from Alpaca's IEX feed (the `alpaca_paper` key is read once, at the start):

```console
$ ott feed run --stocks AAPL,NVDA,SPY --print
```

The SPY and QQQ option chains every two minutes, from yfinance only:

```console
$ ott feed run --options SPY,QQQ --option-every 120 --option-source yfinance
```

Everything on the watch list, in the background, with the key database unlocked by a key file:

```linux
nohup ott feed run --key-file ~/.ott_keys.key > ~/ott_feed.log 2>&1 &
```
```windows
Start-Process ott -ArgumentList 'feed','run','--key-file',"$HOME\ott_keys.key" -WindowStyle Hidden
```

The process manager does this for you (below); prefer it to a hand-made background job.

### What it prints

At the start, one line saying what is followed and where it goes, for example
`feed: 2 crypto (Coinbase)  3 stocks (Alpaca IEX)  -> /home/you/ott_data/store, Ctrl-C ends`. With `--print`, a
line for each changed quote. At the end, `feed: stopped, N records written (ott feed status)`.

## ott feed status

```console
$ ott feed status
$ ott feed status --json
```

It reads `<data>/feed/status.json`, which the running feed rewrites at every store write, and prints whether the feed
is running, when it last wrote, the records written and the symbols followed, then each source's state, its quote
count, the time of its last quote and its last error. `--json` prints the file as it is (schema
`ott_feed_status/1`). Before the first `ott feed run` it says there is no feed status yet.

## When a connection drops or is refused

- **A dropped connection** is tried again after 5 seconds, then after a doubling wait up to 5 minutes.
- **A refusal** stops that feed (the others go on) and `ott feed status` shows why: a bad key, a symbol the source
  does not have, a subscription the account does not include, or Alpaca's connection limit. Trying again would not
  help, so OTT does not.
- **No `alpaca_paper` key**: the stock feed is skipped with "no alpaca_paper key (ott keys set alpaca_paper ...)";
  the crypto and option feeds still run.

### One stream per Alpaca account

> **Warning:** Alpaca's free plan allows **one** market data connection per account. When another program (for
> example an OSA trader using the same key) already holds it, Alpaca refuses OTT's with `406 connection limit
> exceeded` and the stock feed stops. OTT never takes the connection away from the other program. Use a separate
> Alpaca account's key for OTT, or read the other program's store with `--db`.

Coinbase's public ticker has no such limit, and the option poll is ordinary requests within each source's limits
([Market data](market-data.html#what-is-there)).

## The manager's feed job

The [process manager](manager-and-alerts.html) has a `feed` job that runs `ott feed run --seconds 290` every 5
minutes, so the feed restarts by itself after a crash or a reboot. It follows the watch list.

It is **off by default**, because a stock stream takes Alpaca's one connection for the key. Turn it on in
`<data>/manager/manager.json` (only the changes):

```
{"jobs": {"feed": {"enabled": true}}}
```

Then reload the manager and check the job:

```console
$ ott manager reload
$ ott manager jobs
$ ott manager run-now feed
$ ott feed status
```

The manager passes the key database's unlock options it was started with (`--key-file`, `--password-file`,
`--rsa-key`) on to the job, so start it with one of them when the watch list has stocks.

## Pitfalls

- **"nothing to follow"**: give `--pairs`, `--stocks` or `--options`, or add symbols to `<data>/watchlist.txt`
  (`ott watchlist add BTC-USD AAPL`).
- **"--stocks: BTC-USD is a crypto pair"**: pairs go in `--pairs`.
- **The stock feed stops with 406**: another program holds the account's one stream (above).
- **Quotes stop updating but the feed runs**: `ott feed status` shows each source's last quote time and error.
  Outside market hours a stock feed is quiet; crypto trades all day.
- **The store grows**: every changed quote is a record. Run the feed for the symbols you need.

## Next

- What reads the store: [Market data](market-data.html), [Virtual trading](virtual-trading.html).
- The `alpaca_paper` key: [Keys](keys.html).
- The manager, its jobs and alerts: [Manager and alerts](manager-and-alerts.html).
