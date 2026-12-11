---
title: FAQ
description: Short answers to the questions people ask first - money, data, accounts, keys, platforms and what OTT will and will not do.
group: Reference
---
## The basics

### What is OTT?

Open Trading Tools: a command line (`ott`) and a set of desktop windows for stocks, crypto and options. It brings the
scans and plans of OSA (stocks), OCA (crypto) and OOA (options) to one toolset you drive by hand, with virtual
trading, broker paper trading, and live trading that stays off until you turn it on. It is a manual trading
platform: every trade is made by a person.

Its main purpose is to give a human trader the same tools the automated OSA, OCA and OOA platforms use, so human
trading can be compared with rule-based algorithmic bots and AI traders.

### Is it financial advice?

No. OTT is for data analysis. The scans, plans, cones and scoreboards describe data; they do not tell you what to
buy. You decide and place every trade.

### Does OTT trade on its own?

No. The process manager watches, scans and sends alerts, and never places an order. Every order is one you enter,
and it asks before it is placed (or you add `--yes`).

### What does it cost?

OTT is free software under the GNU GPL version 3 or later. Most data sources it uses are free; a few optional ones
need your own (often free) key. See [Market data](market-data.html).

### Which systems does it run on?

Linux (an RPM for Red Hat style systems, and a tarball for any x86_64 Linux) and Windows 10 and 11 (an installer and a
zip). The same commands and windows run on both. See [Install](install.html).

## Money and accounts

### Can I lose money with OTT?

Not in the **virtual** account (the default) or a broker **paper** account: neither uses real money. Only **live**
trading uses real money, and it is off until you turn on one broker and asset yourself, behind the risk gate. OTT is
a manual trading platform: every trade, live or not, is your decision. See [Brokers](brokers.html).

### How do I start over in the virtual account?

```
ott account init --reset
```

The old accounts move to `virtual/reset_<date>_<time>/`; the new ones start with $100,000 each (or `--cash N`,
`--crypto-cash N`).

### Are the virtual fills realistic?

Yes, as far as the quotes allow: buys fill at the ask and sells at the bid, with size caps, commissions, borrow fees
for shorts, funding for perpetual futures and liquidation for leveraged crypto. See
[Virtual trading](virtual-trading.html).

### Which broker should I use for paper trading?

An Alpaca paper account (`ott keys set alpaca_paper`). It is free and covers stocks and options. The order ticket
lists `alpaca:paper` first after the virtual account.

### Why is `ott order --mode paper` refused?

`ott order` is the virtual account. Paper and live orders go through `ott broker order` (or the ticket's Account
choice), because they must pass the switches and the risk gate.

### Can I short stock?

In the virtual account, yes, with a margin account (`ott account init --type margin`). The borrow table decides
whether shares are easy or hard to borrow and what the fee is. See [Virtual trading](virtual-trading.html).

### Can I short crypto?

Not spot coins. Use a perpetual future (`ott order short BTC-PERP 0.5 --leverage 2`) or a dated future.

## Data

### Do I need a market data subscription?

No. The free sources cover daily and intraday bars for stocks and coins, option chains, the Nasdaq screen, SEC
filings, short volume and interest, Treasury rates and economic calendars. Keyed sources are optional and come last
in every fallback order.

### Are the quotes real time?

The free sources are mostly delayed or end of day. `ott feed run` follows Coinbase's live ticker (crypto) and
Alpaca's free IEX stream (stocks) into the quote store. Option quotes from the free sources are about 15 minutes
delayed.

### Where does OTT keep my data?

In one folder, `~/ott_data` by default (`%USERPROFILE%\ott_data` on Windows). See [Configuration](config.html).

### Can I use OTT offline?

Yes, for everything that reads the quote store: quotes, charts, chains, prices, virtual orders, the journal, trades
and the review of kept picks. The scans, news and fetches need the network. Every example in this manual runs
offline on synthetic data.

### What is synthetic data?

`ott data synth` makes seeded random quotes and option quotes around a price you pick. It is **test data**, not
market data: use it to learn the commands and test scripts.

### OSA, OCA or OOA already run on this computer. Will OTT fetch everything twice?

No. On a shared computer OTT reads their data and its own data jobs stay off. Set `OTT_STANDALONE=1` only on a
computer where OTT runs alone.

## Keys and security

### Where are my API keys stored?

In an encrypted database (`<data>/keys/ott_keys.ehd`), through `ott keys` only. OTT never prints, logs or writes a
key's value, and keeps it in memory only while it signs a request. See [Keys](keys.html).

### I forgot the keys database password.

The database cannot be opened without it. Move the old file away, run `ott keys init` again, and add your keys again
from each provider's site.

## Windows and the command line

### Do the windows and the command line agree?

Always. Every window runs `ott ... --json` and draws the answer, so a window never computes anything of its own.

### Can I script OTT?

Yes. Every command runs in a script; `--json` gives a stable machine readable answer, `--yes` answers the
confirmations, and the exit codes say what happened (0 success, 1 an error, 3 not confirmed or refused). See the
[Command reference](commands.html).

### Where is the manual on my computer?

`ott docs` opens it in your browser; `ott docs --path` prints where it is. It is also online at
https://ocacore.com/tools/docs/.

### Something does not work.

See [Troubleshooting](troubleshooting.html).
