---
title: Virtual trading
description: Trade stocks, shorts, crypto spot and perpetual futures in OTT's virtual accounts - market and limit orders, option stops, margin, positions, the journal and your round trips - with no money at risk.
group: Trading
---
The virtual accounts let you practice with realistic fills and no money at risk. Orders fill against the quotes in
your quote store: buys at the ask, sells at the bid, with size caps and fees. Stocks and options trade in one
account; crypto trades in a second account of its own, the way a crypto exchange account is separate from a stock
broker's.

`ott order` is always virtual. For a broker's paper or live account, use `ott broker` ([Brokers](brokers.html)).
Options, combos and option margin have their own page: [Options](options.html).

> **Note:** OTT is for data analysis, not financial advice. The examples use synthetic test data, not market data.

## How the virtual account works

The account is a **replay**, not a database you edit. OTT keeps two lists in `<data>/virtual/`: the orders you
entered (`orders.csv`) and the cancels (`cancels.csv`). Every command that reads the account replays the quote store
with those lists and rewrites the books (`journal.jsonl`). The same quotes and the same orders always give the same
books, byte for byte.

Three things follow from this:

- **The account stands at "now"**: the later of the store's last quote and your last order. A real time feed or a
  new import moves "now" forward, and working orders fill as the new quotes arrive.
- **`--at TIME` places an order at an earlier moment.** The replay then runs every later quote through it, so the
  confirmation already tells you what happened next. The examples on this page use `--at` to show a whole trade in a
  few lines. Orders keep time order: an order cannot be placed before your last one.
- **An order's number is its line in `orders.csv`**: `#1`, `#2`, ... for stocks and options, `C1`, `C2`, ... for
  crypto.

TIME is Eastern time (`2026-12-08T09:30`), UTC (`2026-12-08T14:30:00Z`), a date, or integer nanoseconds.

## The account

`ott account init` sets up both virtual accounts. You can run it before your first order; with no settings, the
account is a **cash** account with $100,000, and the crypto account has $100,000 of its own.

| Option | What it sets |
|---|---|
| `--cash N` | the stock and options account's starting cash |
| `--type cash\|margin\|portfolio` | a cash account, a Reg T margin account, or a portfolio margin account (see Margin, below) |
| `--per-contract P` | the fee per option contract (0.65 unless set) |
| `--per-share P` | the fee per share (0.00 unless set) |
| `--borrow-rate R` | the general annual borrow rate for short stock (0.03 = 3%) |
| `--crypto-cash N` | the crypto account's starting cash |
| `--reset` | moves both old accounts to `virtual/reset_<date>_<time>/` and starts over |

Once an account has orders, `account init` refuses to change it unless you add `--reset`. The old orders and journal
are moved aside, never deleted.

```console
$ ott account init --type margin --cash 50000 --reset
```

`ott positions` (or plain `ott account`) shows the account: cash, buying power, equity, realized and unrealized P&L,
fees, and each open position marked to its last price. The `from` column says where a mark came from: `last` (the
last print), `mid` (the middle of the bid and ask) or a model price. When the crypto account has orders, it follows.

| Settings and books | File |
|---|---|
| the settings (starting cash, type, fees, borrow rate) | `<data>/virtual/account.json` |
| stock and option orders, cancels, journal | `orders.csv`, `cancels.csv`, `journal.jsonl` |
| crypto orders, cancels, journal | `crypto_orders.csv`, `crypto_cancels.csv`, `crypto_journal.jsonl` |
| the borrow table | `<data>/borrow.csv` |

Never edit the journals by hand: the next command rebuilds them.

## Orders

```
ott order buy|sell|short|cover SYMBOL QTY [--limit P] [--stop P] [--tif DAY|GTC] [--tag T] [--at TIME] [--preview] [--yes]
```

| Action | Stocks | Options |
|---|---|---|
| `buy` | buy shares (buy to open; buy to cover when you are short, up to the short size) | buy to open (BTO) |
| `sell` | sell shares you hold (sell to close), never more than the long position | sell to close (STC) |
| `short` | sell short (STO); you must not be long; the short sale rules apply | sell to open (STO) |
| `cover` | buy to cover (BTC), never more than the short position | buy to close (BTC) |

Shares and contracts are whole numbers. Coins can be fractions (see Crypto, below).

### Order types

| Type | How you write it | Notes |
|---|---|---|
| market | no price | fills at once at the ask (buy) or the bid (sell) |
| limit | `--limit P` | fills when the price reaches P or better; it can fill better than P |
| stop | `--stop P` | options only (stocks and crypto: market or limit) |
| stop limit | `--stop P --limit L` | options only; becomes a limit at L when the stop is touched |
| combo | `ott order combo LEGS QTY --limit NET` | 2 to 4 option legs that fill together ([Options](options.html)) |

Time in force: `--tif DAY` (the default for stocks and options; the order ends at the 4:00 PM ET close) or
`--tif GTC` (good until cancelled). Crypto orders are `GTC` (the default) or `IOC`.

`--tag T` labels an order with your setup or reason (`dip`, `breakout`, `earnings`). Tags carry into the journal and
`ott trades` reports your net by tag, so you can see which setups work.

> **Note:** The virtual account has no bracket, OCO or trailing stop orders, and no stop orders for stocks. Those are
> broker orders: `ott broker order ... --class bracket|oco` and `--trail-percent` ([Brokers](brokers.html)). In the
> virtual account, plan the exit as a limit order, and watch a stock's stop level with a price alert
> (`ott alert add SYMBOL --below P`).

### Preview and confirm

Every order is previewed first: the estimated price, the fees, the change in cash, and the buying power before and
after. An order the engine would reject is not entered, and the preview says why. Then:

| You add | What happens |
|---|---|
| nothing | `ott` asks `[y/N]` on the terminal; with no terminal, nothing is entered (exit code 3) |
| `--yes` | the order is entered without asking |
| `--preview` | the preview only; nothing is entered |
| `--preview --json` | the preview as JSON (`ott_preview/1`), with the Greeks before and after and, for options, the payoff curve; the order ticket window reads this |

### List, change and cancel

`ott order list` shows every order with its state (`accepted` = working, `filled`, `cancelled`, `rejected`, ...), the
filled quantity, the average price and any reason. Add `--json` for `ott_orders/1`.

`ott order cancel ID` cancels a working order after asking (`--yes` skips the question); crypto IDs start with C
(`ott order cancel C3`). A filled order cannot be cancelled.

There is no "replace" for a virtual order: to change one, cancel it and enter a new one. The cancel and the new
order both keep their place in time, so the replay is still exact.

### Example: a stock round trip

A limit buy below the market that waits for its price, then a limit sell above it. The preview first shows what the
order would do; the buy is GTC so it lives past the close. It fills at the next morning's open, which gapped below
the limit (a limit can fill better than its price). The sell fills the day after.

{{example 20-stock-round-trip}}

Read the output this way:

- `est price 575.00` is the preview's estimate at the limit; the fill (`573.5766`) came later, at a better price.
- `buying power 100000.00 -> 88500.00`: a cash account's buying power is its cash less what working orders hold.
- `ott trades` pairs the buy and the sell into one round trip (flat to flat) and nets it after fees.

## Short selling

A short sale needs a **margin account** (`ott account init --type margin` or `--type portfolio`); a cash account
refuses it. The engine holds Reg T's 150% for a short: the proceeds plus 50%, and checks maintenance at each close.

### The borrow table

Before you can short, the shares must be borrowable. OTT keeps a borrow table in `<data>/borrow.csv`:

| Status | Meaning | The order |
|---|---|---|
| `etb` | easy to borrow; pays the general rate (`--borrow-rate`, 3% a year unless set) or its own rate | allowed |
| `htb` | hard to borrow; pays its own rate (you must give one) | needs `--locate`: your acknowledgement of the locate and the fee |
| `none` | no shares to borrow | refused |

A symbol not in the table is `etb`.

```
ott borrow                                  the table and the general rate
ott borrow set GME htb --rate 0.35          hard to borrow at 35% a year
ott borrow set XYZ none                     no shares to borrow
ott borrow rm GME                           back to easy to borrow
```

A hard-to-borrow short without `--locate` is refused, with the fee in the message:

```console
$ ott order short SPY 10 --at 2026-12-08T10:00 --yes
ott: SPY is hard to borrow (fee 30.00% a year): add --locate to confirm the locate and the fee
```

### The borrow fee

At each close, every short position held overnight pays |shares| x the close price x the annual rate x days / 360.
A Friday close pays three days. Each charge is a `borrow_fee` line in the journal and a fee in the account. The replay
charges the rates in the table now (the table keeps no history), so set a rate before you short.

### SSR (rule 201)

When a stock prints 10% or more below the previous close, the short sale restriction holds for the rest of that day
and all of the next trading day: no market short, and a short limit must be above the bid.

```console
$ ott order short XYZ 10 --yes
ott: SSR (rule 201) triggered 2026-12-09T10:00:00 ET: 89 is 11.0% below the previous close 100: a short sale must be a limit above the bid
```

### Example: a located short and its cover

A margin account, a hard-to-borrow stock at 35% a year, a limit short with `--locate`, and a GTC limit to cover lower.
The position is held over one close, so the journal shows one day of borrow fee.

{{example 21-short-sale}}

> **Note:** The borrow fee is an account fee: it lowers the account's cash and shows under `fees` in
> `ott positions`, but `ott trades` nets a round trip on its fills, so the trip's net does not include it.

## Crypto: spot and futures

The virtual crypto account has its own cash (`--crypto-cash`, $100,000 unless set) and its own order numbers (`C1`,
`C2`, ...). It is a replay of the store's crypto quotes with `crypto_orders.csv`, like the stock account.

| Symbol | What it trades |
|---|---|
| `BTC-USD` | spot: fractional coins to 8 decimals (`0.25`, `0.00012345`); a buy needs the cash, a sell needs the coins; no spot short (trade the future) |
| `BTC-PERP` | the perpetual future: long (`buy`, reduce with `sell`) or short (`short`, reduce with `cover`), with `--leverage N` from 1 to 20 |
| `BTC-20261226` | a dated future: cash settled at the mark at 4:00 PM ET on that date |

### Fills and fees

- A market buy fills at the ask and a sell at the bid (with no quote: the last print plus or minus the larger of 0.01
  and 0.05%). A limit fills when the ask (buy) or the bid (sell) reaches it.
- Spot fees: 0.6% taker (filled at entry), 0.4% maker (a resting limit filled later). Futures: 0.05%.
- `--tif GTC` (the default) or `--tif IOC` (a limit that does not fill at once is cancelled).
- A future's mark is its own print in the store, else its coin's spot pair (`BTC-PERP` and `BTC-20261226` follow
  `BTC-USD`).

### Leverage, margin and liquidation

Futures use isolated margin, one position at a time:

- **Initial margin** = notional / leverage, taken from cash into the position.
- **Maintenance rate** = 0.5 / leverage.
- **Liquidation price**: long (entry x qty - margin) / (qty x (1 - m)); short (entry x qty + margin) / (qty x (1 + m)).
  When the mark reaches it, the position closes there and the margin left is the liquidation fee.
- **Funding**: perpetuals pay every 8 hours (00:00, 08:00 and 16:00 UTC), qty x mark x 0.01%, from the position's
  margin. When the rate is positive, longs pay shorts. Funding moves the liquidation price.
- Adding to a future keeps its leverage; an order at another leverage is refused. Leave `--leverage` off to add or
  reduce at the position's leverage.

### Example: spot, a perpetual short, a cancel and funding

The first line writes six hand-made BTC-USD quotes to a CSV (the quote store's format; see
[Market data](market-data.html)). Then: buy a quarter coin, open a 5x perpetual short, rest a limit buy far below the
market and cancel it, sell part of the spot, and cover part of the short.

{{example 22-crypto-perp}}

What to look for:

- The perp short reports its margin and **liquidation price** after each fill, as of now (the replay has already
  run to the last quote): the margin was 9,249.00 at entry (46,245 / 5) and is 9,258.215 after two funding payments
  received.
- The journal's `crypto_funding` lines: `paid=-4.625` means the short **received** 4.625 (BTC's rate was positive,
  so longs paid shorts). In `ott positions`, `funding -9.215` is the net paid, so a negative number is money in.
- `realized 564.00` is the spot sale's 48.00 plus the partial cover's 516.00; the fees are counted separately.

## Margin: cash, Reg T and portfolio margin

| Account | `--type` | What it allows | Buying power |
|---|---|---|---|
| Cash | `cash` | long stock, long options, covered calls, cash-secured puts | the cash, less what working orders hold |
| Reg T margin | `margin` | short stock, naked options, spreads and combos with short legs | 50% initial on stock; Reg T's option rules; maintenance checked at each close |
| Portfolio margin | `portfolio` | the same as margin | a risk-based requirement per underlying (below) |

**Portfolio margin** works out, for each underlying, the largest loss of its shares and options together across a
range of moves: -15% to +15% in 3% steps for a stock or a narrow index, -8% to +6% in 2% steps for a broad-based
index (SPX, NDX, RUT and the like). Each option is valued with Black-Scholes at the implied volatility of its mark,
with at least $37.50 a contract. This is the method of the OCC's TIMS that brokers start from; a real broker adds its
own house rules, so OTT's figure is an estimate for practice. A hedged book needs far less than Reg T, and a naked
position about its 15% move.

The same orders, each previewed on its own in a fresh $100,000 account (synthetic SPY at 586.48; the buying power
each one uses):

| Order | Cash | Reg T margin | Portfolio margin |
|---|---|---|---|
| buy 100 SPY (about $58,677) | 58,677.32 | 29,353.32 | 8,826.52 |
| short 100 SPY | refused (short stock needs a margin account) | 29,353.32 | 8,826.52 |
| short 1 SPY 590 put (cash-secured in a cash account) | 57,767.65 | 13,013.25 | 7,858.81 |
| short 1 SPY 610 call, no stock | refused (naked short call) | 9,715.25 | 6,198.85 |
| 600/590 put credit spread | refused (short legs need a margin account) | 2,321.80 | 1,701.22 |

### Example: a protective put in a portfolio margin account

100 shares use 8,826.52 of buying power. A protective put caps the loss, so the requirement drops: buying the put
**raises** buying power, from 91,173.48 to 97,722.99, even though it costs 1,283.65.

{{example 24-portfolio-margin}}

## The journal

`ott journal` shows the books for a day: orders, accepts, fills, cancels, settlements, borrow fees and, merged in time
order, the crypto journal's events (named `crypto_...`) and your notes.

```
ott journal                        today
ott journal 2026-12-09             one day
ott journal all                    every day
ott journal all --events all       also the snapshots and end-of-day lines
ott journal all --json             ott_journal/1
```

Each fill line has the order, symbol, intent, quantity, price, fee, cash change, realized P&L, the bid / ask / last
at the fill, and the position after it.

### Notes, lessons and loss reviews

Write down why you took a trade and what you learned. Notes live in `<data>/review/notes.jsonl`, and the journal, its
export and the day replay show them.

```
ott journal note "waited for the 5 minute close, good entry" --symbol SPY
ott journal note "took the gap too early" --kind lesson --symbol SPY
ott journal note "stop was too tight for the ATR" --kind loss_review --at 2026-12-09T15:30
ott journal note "NVDA broke out without me" --kind missed --symbol NVDA
```

Kinds: `note` (the default), `lesson`, `loss_review`, `missed`. `--at` sets the note's time (Eastern); without it,
the note is stamped now.

### Export

```
ott journal export all --csv journal.csv          time, event, symbol, intent, qty, price, fee, realized, order_id, tag, kind, text
ott journal export 2026-12-09 --csv day.csv
```

## Your round trips: `ott trades`

`ott trades` turns the fills into **round trips**: a position from flat to flat, netted after every fee. Then it
works out what is working:

- each trip: when it opened, the symbol, its kind (stock, option, crypto_spot, crypto_future), long or short, size,
  entry, exit, net and minutes held (`open` when it is still on)
- the totals: closed trips (won and lost), open trips, net, fees, win rate, average win, average loss, profit factor
  (gross wins / gross losses) and the worst drawdown
- with `--json` (`ott_trades/1`): also the net by day, symbol, instrument, direction, hour and tag

```
ott trades                 today
ott trades all             every day (a trip that opened earlier still counts on the day it closes)
ott trades 2026-12-09
ott trades all --json
ott trades export all --csv trips.csv
```

The CSV has one row per trip: `opened, closed, symbol, kind, direction, tag, size, entry, exit, gross, fees, net,
fills, minutes, open`.

### Example: two tagged trades, a loss review and the report

A `dip` trade that worked, a late `breakout` that did not, a loss review note, then the day's journal, the round trips
and both exports.

{{example 23-journal-trades}}

With one win of 593.43 and one loss of 139.77, the profit factor is 593.43 / 139.77 = 4.25 and the worst drawdown is
the one loss. Note the journal for 2026-12-09 starts with the sell of the `dip` trade: that order was entered the day
before and filled on this day.

> **Note:** With no losing trip yet, the profit factor prints as `n/a (no losing trip)`: there is nothing to divide
> by. Read it once you have both wins and losses.

## Pitfalls

- **"order not entered"**: the preview found a problem (buying power, a sell larger than the position, a short in a
  cash account, a naked call in a cash account). The message says which; nothing was written.
- **Exit code 3**: you ran an order with no terminal and without `--yes`, so it was not confirmed.
- **"--at is before the last order"**: orders keep time order. Use a later `--at`, or `ott account init --reset` to
  start over.
- **A DAY order placed after the close** expires at once (`day order expired at the close`). Use `--tif GTC` for an
  order meant for the next day.
- **A sell that is larger than the position is refused.** To go from long to short, sell to flat, then `short`.
- **`--mode paper` or `--mode live` on `ott order` is refused**: `ott order` is virtual only. Paper and live orders
  go through `ott broker order` ([Brokers](brokers.html)).
- **The account changes after an import.** New quotes can fill working orders; that is the replay doing its job.

## Next

- Option chains, combos and spreads: [Options](options.html).
- Paper trading at Alpaca and the live switches: [Brokers](brokers.html).
- The order ticket and positions windows: [The windows](windows.html).
- Labels, the scoreboard and the day replay: [Review](review.html).
