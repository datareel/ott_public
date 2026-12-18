---
title: Taxes
description: Every lot and its gain, wash sales, the year's tax estimate, which positions to sell for a loss, the wash sale guard before a buy, and Form 8949 rows - from your broker exports or the virtual trades.
group: Analysis
---
`ott tax` keeps your lots, finds wash sales, estimates the year's tax, suggests which positions to sell or trim for a
loss, checks a buy against the wash sale rule before you place it, and writes Form 8949 rows. It works on your
brokers' trade exports, and on the virtual trades for a what-if.

> **Warning:** Planning estimates, not tax advice. Your broker's 1099-B or 1099-DA and a tax professional have the
> final word. OTT never sells anything: every sale it suggests is an order you place by hand.

## Setting up

Three steps: your profile, your trades, then the reports.

```console
$ ott tax profile --status single --other-income 110000 --state-rate 0.05 --ira roth
$ ott tax import schwab_2026.csv
$ ott tax import coinbase_2026.csv
$ ott tax report
```

`ott tax import` adds a broker export to `<data>/tax/trades.csv`. Run it again for each broker; a trade already there
is skipped, and `--replace` starts over.

| File (in the data folder) | What it holds |
|---|---|
| `tax/trades.csv` | every trade, written by `ott tax import` (or give one with `--trades FILE`) |
| `tax/profile.json` | filing status, other income, carryforwards, state rate, lot method, IRA accounts (`ott tax profile`) |
| `tax/marks.csv` | `year,symbol,price`: Section 1256 contracts' year-end prices (optional) |
| `tax/replacements.json` | your own wash sale groups and replacement ideas (optional) |

### The trades CSV

```
date,account,symbol,action,qty,price,fees,kind[,multiplier,underlying,lot]
2026-03-02,schwab,NVDA,BUY,100,120,0.00,stock
03/05/2026,schwab,AAPL261218C00250000,BTO,2,4.10,1.30,option
2026-04-01,coinbase,ETH-USD,SELL,0.5,3900,2.10,crypto
2026-04-01,schwab,SPX261218C05000000,BUY,1,25.00,0.65,1256
```

| Column | What to put |
|---|---|
| `date` | `YYYY-MM-DD` (a time after it is ignored) or `MM/DD/YYYY` |
| `account` | any name: `schwab`, `roth`, `coinbase`. Name your IRA accounts in the profile (`--ira`) |
| `action` | BUY, SELL, SHORT, COVER, EXPIRE; BTO, STC, STO, BTC, "sell short" and "buy to cover" are read too |
| `qty` | shares, contracts or coins, always positive |
| `price` | per share or coin; for an option, per share of the option (the multiplier makes the contract) |
| `fees` | the whole trade's commission and fees (`$` and commas are fine) |
| `kind` | stock (or etf), option (an OCC symbol is read as an option even when empty), crypto, or 1256 (index options such as SPX and NDX, regulated futures) |
| `multiplier`, `underlying`, `lot` | optional: 100 for an option unless set; the underlying from the OCC symbol; a specific lot id for a sale |

A BUY while short covers first, and a SELL of an option or future with nothing held opens a short. A stock or coin
sale beyond what is held is flagged and left out: import the earlier buys.

### The profile

`ott tax profile` with no options shows it; with options it sets them.

| Option | What it sets |
|---|---|
| `--status single\|mfj\|mfs\|hoh`, `--year Y` | filing status and tax year |
| `--other-income N`, `--qualified-dividends N` | wages, interest and ordinary dividends; qualified dividends |
| `--other-st N`, `--other-lt N` | gains outside OTT (short and long term) |
| `--st-carryforward N`, `--lt-carryforward N` | losses carried in from last year |
| `--investment-income N` | other investment income (for the 3.8% NIIT) |
| `--itemized N` | itemized deductions (-1 for the standard deduction) |
| `--state-rate 0.05` | a flat state rate |
| `--method fifo\|lifo\|hifo\|lofo` | the lot method (use your broker's) |
| `--ira roth,ira` | accounts where a buy makes a loss permanent |
| `--crypto-wash on\|off` | apply the wash sale rule to spot crypto (off under 2026 law) |

## The commands

| Command | What it does |
|---|---|
| `ott tax lots [--all] [--symbol S]` | open lots: basis (wash sale adjusted), value and gain today, the day each turns long term; `--all` adds the closed lots |
| `ott tax report [--year Y] [--account A]` | realized gains: short term, long term, Section 1256 (60 / 40), by account; every wash sale; the flags |
| `ott tax estimate [--year Y]` | federal tax, NIIT, state tax, the $3,000 loss limit and carryforward, the tax with and without OTT's trades, a trader tax status what-if |
| `ott tax harvest [--mode st\|all\|amount] [--amount N]` | the lots to sell or trim for a loss, the first safe day to buy back, replacements |
| `ott tax wash SYMBOL` | the wash sale guard before a buy |
| `ott tax wash --all [--events FILE]` | every recent loss's wash window (the manager's wash job) |
| `ott tax wash SYMBOL --qty N [--price P] [--side S] [--account A]` | one order's what-if: the loss it washes, the basis it moves, IRA losses lost for good, the first safe day |
| `ott tax windows` | every wash sale window open today and the day each closes |
| `ott tax methods SYMBOL QTY --price P [--account A]` | which lots a sale closes under FIFO, LIFO, HIFO and LOFO, and the tax each way |
| `ott tax 8949 [--year Y] [--out FILE]` | Form 8949 rows as CSV; Section 1256 rows for Form 6781 |
| `ott tax import FILE.csv [--replace]` | add a broker export |
| `ott tax profile [...]` | show or set the profile |

Options for every command:

- `--date YYYY-MM-DD`: "today" (default: the real today). `--year Y`: the tax year.
- `--virtual`: add the virtual trader's fills (account `virtual` for stocks and options, `virtual-crypto` for crypto).
- Prices for the open lots: `--price SYM=P,SYM=P`, `--prices FILE` (`symbol,price` lines), or `--fetch` (the last
  close from the data sources; options still need `--price`).
- `--trades FILE`, `--tables FILE`, `--data-dir DIR`; `--status` and `--method` override the profile.
- `--json` on lots, report, estimate, harvest and wash.

## A year in a few commands

This example makes three days of synthetic SPY and ETH-USD quotes and places virtual trades: SPY bought and sold at
a loss on 12/07 and bought back on 12/08 and 12/09 (a wash sale), and ETH-USD sold at a loss on 12/08 and bought back
on 12/09 (no wash sale: spot crypto). Then it runs every report with `--virtual`.

{{example 32-taxes}}

> **Note:** Virtual trades are not taxable. `--virtual` is a what-if: what your tax would look like if those trades
> were real. Your real trades come from `ott tax import`.

### Reading the report

- **Realized gains** are split into short term (Form 8949 part I), long term (part II) and Section 1256 (Form 6781),
  with proceeds, cost, the wash sale adjustment and the gain, then the net by account.
- **Wash sales** lists each loss that was disallowed: which sale, how much, and which replacement lot got it added
  to its basis. In the example, the 12/07 SPY loss is spread over the two buy-backs: 60 shares on 12/08 and 20 on 12/09.
  The remaining 20 shares' loss (-$345.43) is the part still allowed.
- **Lots** shows `wash +$...` on each replacement lot: the disallowed loss is in its basis, so you get it back when
  you sell that lot.

### The wash sale guard

Before you buy, ask:

```console
$ ott tax wash SPY --virtual --date 2026-12-09
WASH  buying SPY on 2026-12-09 makes up to $690.86 of the loss on the sale of 40 SPY on 2026-12-07 (lot #1, virtual) a wash sale; the first safe day is 2027-01-07
      (any loss sale of SPY in the next 30 days also washes against this buy)
```

(That answer is from the same kind of data with only the 12/08 buy-back.) The verdicts:

| Verdict | Meaning |
|---|---|
| `WASH` | a recent loss this buy would disallow: how much, and the first safe day |
| `NOTE` | an open lot at a loss that this buy would block from harvesting |
| `CHECK` | a look-alike: an option on the stock, a fund on the same index, or spot crypto (no rule today) |
| `OK` | no recent loss in OTT's records |

The exit code is 3 when a buy now is a wash sale, so a script can stop before a buy. `ott tax wash --all` lists every
recent loss's window; the manager runs it as its wash job and can alert you ([The manager and alerts](manager-and-alerts.html)).

### Before an order: the wash sale warning

OTT warns and never blocks: buying back lower can be worth a wash sale, because the loss moves into the new shares'
basis instead of being lost (unless the buy is in an IRA). Ask before any order, at any broker:

```console
$ ott tax wash XYZ --qty 40 --price 30 --account chase --date 2026-12-18
WASH SALE WARNING (not blocked): BUY 40 XYZ at $30.00 in chase on 2026-12-18 washes $400.00 of loss
  - $400.00 of the loss on 40 XYZ sold 2026-12-01 (webull, lot #2)
    deferred, not lost: +$10.00/share goes into the new shares' basis (now $40.00/share) and their holding period starts 90 days earlier; it comes back when those shares are sold
  effect on 2026's net realized gain / loss: +$400.00 (that much less loss counts this year)
  the first day this buy washes nothing: 2027-01-01
```

- In an IRA account (`ott tax profile --ira chase_ira`) the same buy prints **LOST FOR GOOD**: an IRA buy takes the
  loss away for good.
- `--side sell --price P` checks a sale: buys of the same stock in the 30 days before it wash its loss now.
- A December loss bought back in January leaves December's year: the order check shows each year's change.
- `ott broker order` and the order ticket run the same check and print the warning above the preview; the order
  still goes.
- `ott tax windows` lists every window open today.

The rules, with their sources (accounts, IRAs, your spouse, options, short sales, partial lots, crypto bills):
docs/wash_sales.md in the source tree.

### Harvesting losses

`ott tax harvest` picks the lots to sell or trim for a loss. At each step it takes the lot that saves the most tax per
dollar of loss, and trims the last one to the loss still needed (whole shares and contracts; coins to 8 decimals).

| `--mode` | The goal |
|---|---|
| `st` | offset the net short-term gain |
| `all` (the default) | offset every net gain plus $3,000 against ordinary income |
| `amount --amount N` | a dollar loss you choose |

Each line gives the loss, the first safe day to buy back, and replacements that keep a similar exposure (from
`replacements.json`: check each fund's index yourself). A lot that a buy in the last 30 days would turn into a wash sale
is listed as **WAIT**, as in the example: both SPY lots were bought within 30 days, so selling either at a loss now
would be washed by the other. Under "Gains" it lists lots about to turn long term and the room left at the 0% rate.

To price the lots from the data sources instead of `--price`:

```console
$ ott tax harvest --fetch
$ ott tax lots --fetch
```

### The estimate

`ott tax estimate` nets short against long term after the carryforwards, takes up to $3,000 of a net loss ($1,500
married filing separately) against ordinary income and carries the rest forward, stacks long-term gains and qualified
dividends at 0 / 15 / 20%, adds the 3.8% NIIT and your state rate. It prints the total with and without OTT's trades
(**the trades' tax**), the rate on the next dollar of short and long term gain, and a trader tax status (475(f))
what-if: every gain ordinary, no wash sales, no loss limit.

## The rules it applies

- **Holding period.** Long term when sold more than one year after the purchase; the one-year anniversary is still
  short term. A short sale is short term.
- **Wash sales.** A loss sale is a wash sale when the same security, or one in the same identical group, is bought
  within 30 days before or after it, in any account. The disallowed loss goes into the replacement lot's basis (code W
  on Form 8949) and the holding period carries over. Replacement shares are matched in the order bought, each share
  once. A replacement bought in an IRA makes the loss **permanently** lost.
- **Look-alikes are flagged, not adjusted:** options on the same stock, funds on the same index (SPY / IVV / VOO),
  short sales against a long position, and offsetting positions such as stock and a put (straddle rules).
- **Crypto.** Spot crypto is property, not a security: no wash sale rule under 2026 law, so a loss can be harvested and
  bought back at once (the ETH-USD trade in the example). `--crypto-wash on` applies the rule if the law changes.
  Crypto ETFs are securities and follow the stock rules. On Form 8949 the crypto rows get their own box (G in the
  example).
- **Section 1256** contracts are 60% long term and 40% short term, marked at year end from `marks.csv`, with no wash
  sale rule.

**Not covered; check by hand:** exercises and assignments (the premium is in the stock's basis), mutual fund and DRIP
buys that are replacements, wash sales against a replacement already sold before the loss sale, the low-income limit
on the carryover, collectibles and section 1250 gains, AMT, state rules beyond a flat rate, straddle loss deferral
amounts, and constructive sale amounts.

## Pitfalls

- **Import every account.** A wash sale can come from a buy in another account, an IRA included. Leave one out and
  OTT cannot see it.
- **Use your broker's lot method.** `ott tax methods` shows how much the choice changes the tax.
- **Look at the date.** The reports use today unless you give `--date` and `--year`; for last year's return use
  `--year`.
- **A new tax year** needs that year's federal tables in `data/tax/<year>/federal.json` (a law change is a data
  change).
