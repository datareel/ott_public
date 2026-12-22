---
title: Brokers
description: Connect OTT to Alpaca, Webull, Schwab and Coinbase - paper trading first at Alpaca, every order previewed and checked by the risk gate, and live trading off until you turn it on.
group: Trading
---
`ott broker` talks to your broker accounts: Alpaca, Webull, Schwab and Coinbase, one adapter for each. It reads the
account, positions and orders, and it can send orders. Paper accounts come first. Live trading is built and tested,
and it is **off**. OTT is a **manual trading platform**: every trade is made by a person who makes the decision
([A manual trading platform](#a-manual-trading-platform)).

Everything that could send an order sits behind three locks:

1. **a switch** for each broker, mode (paper or live) and asset; every switch starts off;
2. **the risk gate**: limits on order size, loss per trade, loss per day and more, checked before every order;
3. **`--yes`** on the command: without it, an order is only a preview.

> **Note:** OTT is for data analysis, not financial advice. Practice in the virtual account
> ([Virtual trading](virtual-trading.html)) and then on a paper account before you think about real money.

The commands on this page reach a broker over the network, so they are shown as plain commands, not as runnable
examples, and no output is shown for them.

## The brokers

| Broker | Assets in OTT | Paper account | Keys (`ott keys set ...`) |
|---|---|---|---|
| Alpaca | stock, short, option (single and multi-leg) | yes | `alpaca_paper`, `alpaca_live`: the key id as the username, the secret as the password |
| Webull | stock, short, option | yes (Webull's sandbox) | `webull_paper`, `webull_live`: the app key (username), the app secret (password), a 2FA token (notes, when set) |
| Schwab | stock, short, option (single and multi-leg) | no | `schwab`: the app key (username), the app secret (password), the refresh token (notes) |
| Coinbase | crypto spot, crypto futures (CFM) | no | `coinbase_trade`: the CDP key name (username), its PEM EC private key (password) |

Keys live in OTT's encrypted keys database and nowhere else ([API keys](keys.html)). A key is read when a request is
signed and wiped after it; OTT never writes a key to a file, an argument, the environment or a log.

```
ott keys init
ott keys set alpaca_paper
ott keys check alpaca_paper
```

`ott keys set` asks for each field with no echo. Paste the key id and the secret when it asks; never put a key on the
command line.

> **Note:** If OTT reads its keys from a shared drsecrets copy ([API keys](keys.html)), those are another program's
> accounts: OTT reads them (account, positions, orders) but refuses every order, cancel and change on them. To trade,
> store OTT's own keys with `ott keys set`.

## Paper trading at Alpaca

**Alpaca paper is the paper broker to use with OTT.** It supports stocks, shorts and options (single and
multi-leg), and it is the first account the order ticket lists after the virtual account (`alpaca:paper`).

Webull has a paper sandbox too, and OTT supports it for a Webull account of your own (`webull_paper`). If your Webull
paper account is already used by another tool, keep it out of OTT and use Alpaca paper, so two programs never trade
the same paper account.

1. Open an Alpaca account and make a **paper** API key in Alpaca's dashboard.
2. Store it: `ott keys set alpaca_paper`.
3. Read the account and positions, to check the key works.
4. Turn on the paper switch for stocks.
5. Preview an order: the request OTT would send and the risk gate's answer. Nothing is sent.
6. When the preview is what you want, run the same command with `--yes` in place of `--preview` to send it to the
   paper account.

```
ott keys set alpaca_paper
ott broker account alpaca
ott broker positions alpaca
ott broker enable alpaca --mode paper --asset stock
ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --risk-stop 11.40 --preview
ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --risk-stop 11.40 --yes
```

`--mode` is `paper` by default for a broker that has a paper account (Alpaca, Webull), else `live`.

## The commands

| Command | What it does |
|---|---|
| `ott broker list [--json]` | the brokers, their assets, the keys they read, and every switch |
| `ott broker account BROKER [--mode paper\|live] [--json]` | cash, equity, buying power, today's change, day trades |
| `ott broker positions BROKER [--mode ...] [--json]` | the positions (a short is a negative quantity) |
| `ott broker orders BROKER [--all] [--mode ...] [--json]` | the open orders; `--all`: recent orders of every status |
| `ott broker order BROKER ... --preview` / `--yes` | an order (below) |
| `ott broker cancel BROKER ID --yes` | cancel a working order |
| `ott broker replace BROKER ID [--qty N] [--limit P] [--stop P] --yes` | change a working order |
| `ott broker enable\|disable BROKER --mode paper\|live --asset A [--confirm "LIVE BROKER ASSET"]` | turn a switch on or off |
| `ott broker risk [--mode paper\|live] [--json]` | the risk limits |
| `ott broker risk set KEY=VALUE ... --mode paper\|live` | change risk limits |
| `ott broker log [DAY] [--json]` | every write sent or refused (no key, no account number) |

Cancel and replace need the broker's switch for that mode to be on. Exit codes: 0 done, 1 a broker or network error,
2 a bad command, 3 refused (a switch, the risk gate, or a key OTT may only read).

### An order

```
ott broker order BROKER --symbol S --side buy|sell --qty N
    [--type market|limit|stop|stop_limit] [--limit P] [--stop P]
    [--asset stock|option|crypto_spot|crypto_future] [--intent open|close]
    [--risk-stop P] [--price P] [--tif day|gtc|ioc|fok] [--extended]
    [--legs SYM:buy:open,SYM:sell:open] [--leverage X]
    [--class bracket|oco --take-profit P --stop-loss P] [--trail-percent P | --trail-price P]
    [--override-limits "REASON"] [--preview | --yes] [--json]
```

| Option | Meaning |
|---|---|
| `--risk-stop P` | your planned stop: where you are wrong. The gate needs it to know the trade's loss before it is sent |
| `--intent open\|close` | opening a position or closing one; a close that lowers a held position passes the gate's limits (it lowers risk) |
| `--price P` | the quote the gate uses for an exit order that has no limit price |
| `--extended` | allow pre-market and after-hours trading where the broker allows it |
| `--legs` | a multi-leg option order in place of `--symbol`: each leg `OCC:buy\|sell[:open\|close[:ratio]]`, comma separated; `--side` is the combo's side (buy for a debit, sell for a credit) |
| `--preview` | show the request and the gate's answer; send nothing |
| `--yes` | send it, when the switch and the gate pass |

### Bracket, OCO and trailing stop orders

These are broker orders; the virtual account does not have them.

| Order | Flags | What the broker gets |
|---|---|---|
| bracket | `--class bracket --take-profit P --stop-loss P` with a limit (or market) entry | the entry, then, once it fills, a take profit limit and a stop loss that cancel each other |
| OCO | `--class oco --take-profit P --stop-loss P` (an exit for a position you hold) | a take profit limit and a stop loss; one filling cancels the other |
| trailing stop | `--trail-percent P` or `--trail-price P` (or `--type trailing_stop`) | a stop that follows the price by that percent or amount |

For a long position the take profit sits above the stop loss (a bracket that buys, an OCO that sells); for a short,
below it. A bracket's limit sits between them. A bracket's stop loss is its planned stop for the risk gate unless
`--risk-stop` names another. An OCO or a trailing stop is an exit: the gate treats it as closing unless you give
`--intent open` (an OCO cannot open).

```
ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --class bracket --take-profit 12.60 --stop-loss 11.40 --preview
ott broker order alpaca --symbol F --side sell --qty 10 --class oco --take-profit 12.60 --stop-loss 11.40 --price 11.80 --preview
ott broker order alpaca --symbol F --side sell --qty 10 --trail-percent 2 --price 11.80 --preview
```

| Broker | Bracket | OCO | Trailing stop |
|---|---|---|---|
| Alpaca | stock (day or gtc, no extended hours) | stock | stock |
| Schwab | stock, option | stock, option | stock, option (from the mark) |
| Webull | stock | stock | stock, day only |
| Coinbase | spot and futures, with a limit entry | yes | none |

### Options at a broker

```
ott broker order alpaca --asset option --symbol SPY261218C00600000 --side buy --intent open --qty 1 --limit 5.90 --risk-stop 3.00 --preview
ott broker order alpaca --asset option --side buy --qty 1 --limit 2.80 --legs SPY261218C00600000:buy:open,SPY261218C00610000:sell:open --risk-stop 1.40 --preview
```

At Webull, a multi-leg order (2 to 4 legs of one underlying, one contract each) is sent as the strategy Webull names
for those legs: vertical, straddle, strangle, calendar, diagonal, butterfly, condor, iron butterfly or iron condor;
other leg sets are refused. `--side` is the combo's side (buy for a debit, sell for a credit). Webull options are day
or gtc, regular session only, with no bracket, OCO or trailing stop.

### Crypto at Coinbase

```
ott broker order coinbase --asset crypto_spot --symbol BTC-USD --side buy --qty 0.01 --limit 88000 --risk-stop 85000 --preview
```

Coinbase has no paper account, so every Coinbase order is live and needs the live switch (below).

## The risk gate

Every order passes the gate before it is sent, and `--preview` shows the gate's answer. The limits are kept per mode
in `<data>/trading/risk.json`; 0 turns a limit off.

| Limit | Paper default | Live default | Refuses an order when |
|---|---|---|---|
| `require_stop` | true | true | no `--risk-stop` is given: every order's loss is known first |
| `max_order_value` | 25,000 | 1,000 | qty x price (x 100 for options) is above it |
| `max_loss_trade` | 500 | 50 | qty x (price - risk stop) is above it |
| `max_loss_day` | 1,500 | 150 | today's loss (the account's change today, where the broker reports it) has reached it: no new trades today |
| `max_open_positions` | 20 | 3 | that many positions are open and the order opens another symbol |
| `max_position_pct` | 25 | 10 | the order is above that % of the account's equity |
| `max_contracts` | 20 | 2 | an option or futures order is above that many contracts |
| `max_orders_minute` | 30 | 5 | that many orders went to this broker and mode in the last 60 seconds (closes too: a runaway script stops either way) |
| `max_orders_day` | 200 | 20 | that many opening orders went to this broker and mode today |

The gate also refuses a stop on the wrong side of the price and an order above the buying power. A closing order
(`--intent close`) passes the limits, because it lowers the risk, but never a switch that is off, nor
`max_orders_minute`. The gate checks the claim first: a close must be the other side of a position the account
holds (a sell against a long, a buy against a short; every leg of a combo) and no bigger than that position less the
orders already open on the same side. Anything else (no position, a buy that adds to a long, a size that would flip the
position) is held to every limit as an opening order, and counts toward `max_orders_day`. The order counts come from the broker log: an order or a replace that was sent counts even when the
broker's answer was an error (it may have arrived), a refused one never does. One order is sent at a time per data folder,
so scripts running side by side cannot all pass the count. An order is not sent when the log cannot be written or read.
A replace counts toward `max_orders_minute` too, and a new size at a known price must stay within `max_order_value`.
When you mean to send one order past the two counts (a burst of year-end sells, say), add `--override-limits "REASON"`
to that order or replace: it goes past `max_orders_minute` and `max_orders_day` only, the reason is written to the
broker log, and a bare `--override-limits` with no reason is refused. Every other rule still holds.

```
ott broker risk --mode paper
ott broker risk set max_loss_trade=200 max_order_value=5000 --mode paper
```

## The kill switch

```
ott broker halt                      # every switch of every broker off, paper and live
ott broker halt alpaca --mode live   # one broker, one mode
```

`ott broker halt` turns the switches off at once, with no confirmation: stopping is always allowed. It sends nothing
to the broker, so orders already there stay: list them with `ott broker orders BROKER` and cancel them with `ott
broker cancel BROKER ID --yes`, or in the broker's own app. The Brokers window's **HALT** button does the same.

## Key permissions and privacy

> **Important:** Make every broker key a **trade-only key, with withdrawals and transfers turned off** wherever the
> broker lets you choose. For crypto (Coinbase) this matters most: give the API key view and trade, never transfer.

Alpaca's trading keys cannot move money out of the account; Schwab and Webull keys come from their developer apps
with the access those grant. Keys live only in OTT's encrypted key store ([Keys](keys.html)). OTT has **no
telemetry**: no crash reports, no usage data, nothing sent anywhere except the data sources and brokers you use, and
its logs hold no key, no account number and no balance.

Size your trades so the gate rarely has to stop you: `ott util position_size` works out the shares for a given
account, risk and stop ([Utilities](utilities.html)).

## A manual trading platform

OTT is a manual trading platform: **every trade is made by a person who makes the decision.** As shipped, OTT does
not decide or place a trade by itself. An AI agent may help install and configure OTT, including the live key in the
encrypted key store, but it does not decide, place, change or cancel a trade: you type the live key, turn the live
switch on, type its confirmation and send every live order.

**Scripted, rule-based trading is allowed, live too.** A script or a set of rules you write yourself (for example a
shell script that runs `ott broker order ... --yes` when your conditions are met) carries out your own decisions: it
is rule-based trading, not AI. An AI agent may help write such a script; you run it.

**You can make any necessary change on your end, with the appropriate warnings.** Everything above is how OTT
ships, and your copy is yours to change: a flat file for keys, looser
limits, live trading, your own order program, or anything else. An AI agent may make such a change when you ask for
it, after warning you of the risk first (for a flat key file: encrypt it if at all possible; the changed code prints
that warning each time it reads the file). An agent never reads your key values, even if you ask, and whatever you change, you answer for
the orders your copy sends.

OTT is free source code that runs on your own computer, with your own broker account and your own keys (encrypted on
your computer, never on a server). It gives no personalized advice and trades for no one else. It is built to stay a
self-directed tool, clear of the U.S. requirements for firms that trade or advise for others: the **Securities and
Exchange Commission (SEC)** (broker-dealer and investment adviser rules, for stocks and options) and the **Commodity
Futures Trading Commission (CFTC)** (commodity trading advisor rules, for futures, including crypto futures), with
**FINRA** and the **National Futures Association (NFA)**, the self-regulatory organizations they oversee, and the
state securities regulators. This is not legal or financial advice.

## The switches and live trading

The switches are kept in `<data>/trading/brokers.json`, one for each broker, mode and asset: `stock`, `short` (a
stock sold to open has its own switch), `option`, `crypto_spot` and `crypto_future`. Every switch starts off, and
`brokers.json` records when each one last changed.

- While every **live** switch of a broker is off, OTT sends that broker nothing at all, not even a read.
- A **paper** switch turns on with `ott broker enable alpaca --mode paper --asset stock`.
- A **live** switch also needs a typed confirmation of the broker, mode and asset.
- `ott broker disable ...` turns a switch off.

> **Warning:** Live orders spend real money, and losses can exceed what you planned: prices gap, stops slip, and
> options and futures can lose fast. OTT never turns live trading on by itself. Leave it off unless you have
> practiced the same trades in the virtual and paper accounts, understand every order you send, and accept the risk.
> Not financial advice.

To turn on live trading for one broker and one asset, all of these are your own steps:

1. Store the live key: `ott keys set alpaca_live` (or `schwab`, `webull_live`, `coinbase_trade`).
2. Check the live limits, and tighten them if you like: `ott broker risk --mode live`.
3. Turn on that one switch, typing the confirmation exactly: `--confirm "LIVE alpaca stock"` for Alpaca stocks.
4. Every live order still needs `--risk-stop`, must pass the gate, and is sent only with `--yes`. Preview first.

```
ott keys set alpaca_live
ott broker risk --mode live
ott broker enable alpaca --mode live --asset stock --confirm "LIVE alpaca stock"
ott broker order alpaca --mode live --symbol F --side buy --qty 5 --limit 11.80 --risk-stop 11.40 --preview
```

Turn it off again at any time:

```
ott broker disable alpaca --mode live --asset stock
```

`ott broker log` keeps every write that was sent or refused, by day, so you can always see what OTT did.

## The order ticket's broker mode

The order ticket window (`ott_ticket`) has an **Account** choice: the virtual account (the default), or a broker's
paper or live account (`alpaca:paper` first). With a broker account chosen, **Preview** shows the request and the
risk gate's answer (from `ott broker order ... --preview --json`), and **Place** opens only when the gate passes. The
ticket offers the bracket, OCO and trailing stop orders there.

To open the ticket on a broker account: `ott_ticket --account=alpaca:paper --symbol=F`. The **Brokers** window
(`ott_brokers`) shows every switch, the risk limits, the accounts, positions and open orders, and the log; it turns
switches on and off (live: with the typed confirmation). See [The windows](windows.html).

## Pitfalls

- **"refused" with exit code 3**: a switch is off, the gate said no, or the key is one OTT may only read. The
  preview says which.
- **"require_stop"**: add `--risk-stop P`. It is the price where your trade idea is wrong, even if you do not place a
  stop order there.
- **A read of a live-only broker does nothing**: with every live switch of a broker off, OTT does not contact it.
  Schwab and Coinbase have no paper account, so they stay silent until you turn a live switch on.
- **Paper fills are not real fills.** A paper account fills more easily than a real market, especially for options
  and small stocks.

## Next

- The keys database: [API keys](keys.html).
- The virtual account, where to practice first: [Virtual trading](virtual-trading.html).
- Options and combos: [Options](options.html).
