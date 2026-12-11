---
title: Options
description: Option symbols, chains and prices, single-leg orders with stops, spreads and other combos, covered calls and cash-secured puts, option margin, and the options plan - all in the virtual account.
group: Trading
---
Options trade in the same virtual account as stocks, on the same engine: buys fill at the ask, sells at the bid, with
a fee per contract (0.65 unless you set `--per-contract`). This page covers what is special about options. The basics
of the account, previews, `--at` and the journal are on [Virtual trading](virtual-trading.html).

> **Note:** OTT is for data analysis, not financial advice. The examples use synthetic test data, not market data,
> and the trades in them are illustrations, not recommendations.

## Option symbols (OCC)

OTT names a contract with its OCC symbol: the root, the expiry as YYMMDD, `C` or `P`, and the strike times 1,000 in
eight digits.

| Symbol | Root | Expiry | Right | Strike |
|---|---|---|---|---|
| `SPY261218C00600000` | SPY | 2026-12-18 | call | 600.000 |
| `SPY261211P00590000` | SPY | 2026-12-11 | put | 590.000 |
| `AAPL270115C00200000` | AAPL | 2027-01-15 | call | 200.000 |
| `F270115C00012500` | F | 2027-01-15 | call | 12.500 |

The same symbol works in `ott quote`, `ott price`, `ott order` and the combo legs. In `ott positions` an option shows
as `O:<symbol>` (a stock as `S:<ticker>`). Each contract is 100 shares.

## Chains and prices

`ott chain TICKER [--exp YYYY-MM-DD] [--rate R] [--at TIME]` prints the chain from the quote store: for each expiry and
strike, the call and put bid and ask with the implied volatility and delta (Black-Scholes on the mid). Without
`--exp`, every expiry in the store is shown.

`ott price OCC [--spot S] [--vol V] [--rate R] [--yield Q] [--at TIME]` prices one contract two ways: Black-Scholes,
and a Leisen-Reimer binomial tree (American when the contract is). It prints the price and the Greeks: delta, gamma,
theta a day, vega and rho a point. Spot and volatility come from the store (the volatility implied by the quote's
mid) unless you give them. `--vol 0.25` means 25%.

Use it to check a quote: a bid / ask far from the model price, or an IV far from its neighbours, is worth a second
look before you trade. Chains and pricing are covered in more depth, with an example, on
[Market data](market-data.html).

To get real chains into the store, run the option chain feed (`ott feed run --options NVDA`; see
[Real time feeds](feeds.html)); `ott fetch chain NVDA` prints a chain from the free sources without storing it.

## Single-leg orders

| You want to | Command |
|---|---|
| buy a call or put (buy to open) | `ott order buy SPY261218C00600000 2 --limit 5.90` |
| sell what you hold (sell to close) | `ott order sell SPY261218C00600000 2 --limit 7.50` |
| write an option (sell to open) | `ott order short SPY261218P00590000 1 --limit 12.40` |
| buy back a written option (buy to close) | `ott order cover SPY261218P00590000 1 --limit 6.00` |

Options are the one asset with **stop orders** in the virtual account:

- `--stop P`: a stop; when the option trades through P, it becomes a market order.
- `--stop P --limit L`: a stop limit; when touched, it becomes a limit at L (it may not fill in a fast move).

The preview shows each leg with its estimated price and the bid / ask behind it.

### Example: a long call with a stop

A look at the chain and the contract's price, a limit buy of two calls, then a GTC sell stop at 5.00 to cap the loss.
The stock falls the same day and the stop fills. Note the fill, **4.30**: a stop becomes a market order, and the
option gapped through 5.00 between quotes, so the exit was worse than the stop price. A stop limit would have
avoided the bad fill, at the risk of not filling at all.

{{example 25-option-stop}}

## Combos and spreads

`ott order combo LEGS QTY [--limit NET] [--tif DAY|GTC]` enters a multi-leg order whose legs fill together, at once.

- **LEGS** is `'INTENT:OCC*RATIO|INTENT:OCC*RATIO|...'`, 2 to 4 legs. INTENT is `BTO`, `STO`, `BTC` or `STC`; RATIO is 1
  to 100 (`*1` may be left off). Quote LEGS in single quotes: `|` is a pipe to the shell.
- **QTY** is the number of combos; each leg trades RATIO x QTY contracts.
- **NET** is the limit for one combo: **a debit is positive, a credit is negative**. With no `--limit` it is a market
  combo.
- The combo fills only when every leg can fill at its side (buys at the ask, sells at the bid) and the net is at the
  limit or better.
- Combos with a short leg need a margin account (`ott account init --type margin` or `--type portfolio`).

| Spread | LEGS (QTY 1) | NET |
|---|---|---|
| bull call (debit) | `'BTO:SPY261218C00600000*1\|STO:SPY261218C00610000*1'` | debit, e.g. `--limit 3.00` |
| bear put (debit) | `'BTO:SPY261218P00600000*1\|STO:SPY261218P00590000*1'` | debit |
| bull put (credit) | `'STO:SPY261218P00600000*1\|BTO:SPY261218P00590000*1'` | credit, e.g. `--limit -5.50` |
| bear call (credit) | `'STO:SPY261218C00600000*1\|BTO:SPY261218C00610000*1'` | credit |
| long straddle | `'BTO:SPY261218C00600000*1\|BTO:SPY261218P00600000*1'` | debit |
| iron condor | `'BTO:SPY261218P00580000*1\|STO:SPY261218P00590000*1\|STO:SPY261218C00610000*1\|BTO:SPY261218C00620000*1'` | credit |
| calendar | `'STO:SPY261211C00600000*1\|BTO:SPY261218C00600000*1'` | debit |

To close a spread, enter the opposite combo (`STC` for each long leg, `BTC` for each short one).

### Example: a call debit spread and a put credit spread

A margin account, the 2026-12-18 chain, then two vertical spreads. The call spread pays 2.73 (the 600 call's ask
5.97 less the 610 call's bid 3.24), under the 3.00 limit. The put spread takes in a 5.57 credit (the 600 put's bid
18.40 less the 590 put's ask 12.83), better than the -5.50 limit.

{{example 26-vertical-spread}}

### The payoff before you trade

`--preview --json` adds what the order ticket window draws: the Greeks of the book before and after, and the payoff
at the first expiry (max profit, max loss, break-evens and the curve). For the put credit spread above, in a margin
account (an excerpt of the real answer):

```console
$ ott order combo 'STO:SPY261218P00600000*1|BTO:SPY261218P00590000*1' 1 --limit -5.50 --preview --json
{
 "schema": "ott_preview/1",
 "kind": "combo",
 ...
 "requirement_after": 1000.0,
 ...
 "payoff": {
  "max_profit": 556.9999999999998,
  "max_loss": -443.00000000000364,
  "unbounded_profit": false,
  "unbounded_loss": false,
  "breakevens": [
   594.43
  ],
  ...
```

The spread is 10 points wide: the most it can lose is 10.00 - 5.57 = 4.43 a share (443.00), the most it can make is
the credit, and it breaks even at 600 - 5.57 = 594.43. The margin requirement is the width, 1,000.

`ott util payoff --legs "buy call 600 5.97, sell call 610 3.24"` draws the same kind of payoff with no account at
all ([Utilities](utilities.html)).

## Covered calls and cash-secured puts

A **cash account** allows two kinds of written options:

- a **covered call**: a short call against 100 shares you hold for each contract;
- a **cash-secured put**: a short put with the strike x 100 held in cash.

A naked short call is refused in a cash account, and so is a combo with a short leg:

```console
$ ott order short SPY261218C00610000 1 --preview
preview (virtual) at 2026-12-09T16:00:00 ET
  STO 1 SPY261218C00610000  market  DAY
  leg STO 1 SPY261218C00610000  est 3.24  (bid 3.24 / ask 3.37)
  would be rejected: naked short call not allowed in a cash account
ott: order not entered: naked short call not allowed in a cash account
```

### Example: a covered call and a cash-secured put

100 shares, a call written against them, and a put secured by cash. The call takes in 323.35 after the fee and uses
no buying power. The put takes in 1,232.35, but 59,000 (590 x 100) of cash is held to secure it, so buying power drops
from 91,646.03 to 33,878.38.

{{example 27-covered-call}}

## Expiry

The replay settles options at their expiry cutoff. A contract in the money by $0.01 or more is exercised (long) or
assigned (short): 100 shares per contract at the strike for a stock or ETF option, cash for an index option. One
out of the money expires worthless. The journal shows `exercise`, `assignment`, `cash_settlement` or
`expired_worthless`. An order for an expired contract is refused.

## Margin for options

| Account | Long options | Covered call / cash-secured put | Naked short option | Spreads and combos with short legs |
|---|---|---|---|---|
| cash | paid in full | yes | no | no |
| margin (Reg T) | paid in full | yes | Reg T's naked option requirement | the spread's max loss (a vertical: its width) |
| portfolio | paid in full | yes | the worst loss over the stress moves | the worst loss over the stress moves |

The figures, previewed in a fresh $100,000 account at the same synthetic prices (buying power used):

| Order | Cash | Reg T margin | Portfolio margin |
|---|---|---|---|
| short 1 SPY 590 put | 57,767.65 (cash-secured) | 13,013.25 | 7,858.81 |
| short 1 SPY 610 call, no stock | refused | 9,715.25 | 6,198.85 |
| 600/590 put credit spread | refused | 2,321.80 | 1,701.22 |

Portfolio margin values each underlying's shares and options together across moves of -15% to +15% (a broad index:
-8% to +6%), so a hedge lowers the requirement: a protective put can raise buying power. There is a worked example on
[Virtual trading](virtual-trading.html) and the method is described there.

## The options plan: `ott options`

`ott options SYMBOL` is OOA's options plan for one stock. It reads the option chain, the bars and the short interest
from the data sources (it needs the network) and prints:

- **the flow read**: 30 day call / put volume, the ratio, the put share, near-the-money volume, the busiest strikes and
  a tag (heavy calls, heavy puts, balanced or thin), and the same for the near expiry (7 days)
- **who is buying**: each contract's volume at the ask, at the bid or between
- **the history and today's session**: 5 to 60 day changes, the 20 day range, RSI, the 50 and 200 day averages, the
  streak; today against the open, VWAP and the prior close; the short interest and days to cover
- **the lean**: every signal's vote added up; 2 or more is bull, -2 or less bear
- **defined risk ideas** on the first expiry 7 to 45 days out: long call, bull call spread, bull put credit spread,
  long put, bear put spread, bear call credit spread, iron condor and long straddle, each priced at the bid / ask with
  its net, max loss, max gain, break-evens, each leg's IV, delta, open interest and volume, a liquidity note and
  whether it agrees with the lean

| Option | What it does |
|---|---|
| `--days N` | how far out the chain and the ideas reach (45 days unless set); the flow read stays 30 days |
| `--chain` | also print the near-the-money chain |
| `--expiries N`, `--strikes N` | how many expiries, and strikes each side, `--chain` shows |
| `--source NAME` | the data source to use |
| `--json` | the answer as JSON (the option chain and vol surface windows read it) |

```
ott options NVDA
ott options NVDA --chain --expiries 3 --strikes 5
ott options AAPL --days 10 --json
```

Nothing is ordered. To trade an idea, enter its legs as a combo (above) or open it in the order ticket. Not financial
advice: the plan is a reading of the data, and you decide.

## The windows

- **Option chain** (`ott_chain`): calls and puts by strike for an expiry, with bid, ask, IV, delta, volume and open
  interest, the flow read and the lean. Double click a call or put to build a position; **Ticket** hands its legs to
  the order ticket.
- **Vol surface** (`ott_vol`): the implied volatility by strike and expiry as a heat map, the smiles, the term
  structure, the at-the-money IV and its implied move, and the skew. Use it to see whether options are cheap or dear
  before you pick a strategy.
- **Order ticket** (`ott_ticket --legs='BTO:OCC*1|STO:OCC*1'`): a single option or a 2 to 4 leg combo, with the payoff
  and the Greeks before and after.

See [The windows](windows.html).

## Pitfalls

- **The combo limit's sign.** A debit is positive and a credit negative. On a credit spread, `--limit 5.50` means
  "pay up to 5.50", which protects nothing: it fills at whatever net the market gives. Write `--limit -5.50` to take
  in at least 5.50.
- **"multi-leg orders with short legs need a margin account"**: `ott account init --type margin` (with `--reset` once
  the account has orders).
- **A stop is not a guaranteed price.** It becomes a market order, and options can gap between quotes.
- **Wide markets.** A contract with a wide bid / ask or little open interest costs you the spread twice. The options
  plan's liquidity note flags them.
- **Expiry in the replay.** An option you hold through its expiry is settled by the replay; an in-the-money short
  call or put becomes a stock position.

## Next

- Paper trading options at Alpaca, Schwab and Webull: [Brokers](brokers.html).
- Stocks and coins in play, and the swing plans: [Scans and plans](scans-and-plans.html).
- The option and payoff calculators: [Utilities](utilities.html).
