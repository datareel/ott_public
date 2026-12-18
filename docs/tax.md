# Taxes (`ott tax`)

OTT's tax tools: every lot and its gain, the wash sale rule, the year's tax estimate, which positions to sell or trim
for a loss to cover the year's gains, the wash sale guard before a buy, and Form 8949 rows. The plan is
[PLAN.md](PLAN.md) section 7; the code is cpp/ott_tax (no DataReel, so it builds anywhere OTT does).

**Planning estimates, not tax advice.** The broker's 1099-B / 1099-DA and a tax professional have the final word.
OTT never sells anything: every sale it recommends is an order you place by hand.

## Setting up

    ott tax profile --status single --other-income 110000 --state-rate 0.05 --ira roth
    ott tax import schwab_2026.csv          # again for each broker export; a repeated trade is skipped
    ott tax report

| File (in the data folder) | What it holds |
|---|---|
| `<data>/tax/trades.csv` | every trade, written by `ott tax import` (or give one with `--trades FILE`) |
| `<data>/tax/profile.json` | filing status, other income, carryforwards, state rate, lot method, IRA accounts, Form 8949 boxes (`ott tax profile`) |
| `<data>/tax/marks.csv` | `year,symbol,price`: Section 1256 contracts' year-end prices (optional) |
| `<data>/tax/replacements.json` | your own wash sale groups and replacement ideas (optional; else the repo's data/tax/replacements.json) |
| data/tax/<year>/federal.json | the year's federal tables, in the repo (a law change is a data change) |

### The trades CSV

    date,account,symbol,action,qty,price,fees,kind[,multiplier,underlying,lot]
    2026-03-02,schwab,NVDA,BUY,100,120,0.00,stock
    03/05/2026,schwab,AAPL261218C00250000,BTO,2,4.10,1.30,option
    2026-04-01,coinbase,ETH-USD,SELL,0.5,3900,2.10,crypto
    2026-04-01,schwab,SPX261218C05000000,BUY,1,25.00,0.65,1256

- **date** `YYYY-MM-DD` (a time after it is ignored) or `MM/DD/YYYY`.
- **action** BUY, SELL, SHORT, COVER, EXPIRE. BTO, STC, STO and BTC are read too, and so are "sell short" and "buy to cover".
- **qty** is shares, contracts or coins, and is always positive. **price** is per share or coin; for an option, per share of the option, because the multiplier makes the contract. **fees** is the whole trade's commission and fees, and `$` and commas are fine.
- **kind**:
  - stock (or etf)
  - option: an OCC symbol is read as an option even with kind empty
  - crypto
  - 1256: index options such as SPX and NDX, and regulated futures; an index option's multiplier is 100
- **multiplier** defaults to 100 for an option, else 1. **underlying** comes from the OCC symbol when empty. **lot** is a specific lot id for a sale.
- A BUY while short covers first, and a SELL of an option or future with nothing held opens a short (sell to open). A stock or coin sale beyond what is held is flagged and left out: import the earlier buys.

`--virtual` adds the virtual trader's fills (<data>/virtual/journal.jsonl as account `virtual`,
crypto_journal.jsonl as `virtual-crypto`). It is useful as a what-if; virtual trades are not taxable. Options that
expired worthless close at 0. Exercises and assignments are listed as notes to enter by hand.

## Commands

| Command | What it does |
|---|---|
| `ott tax import FILE.csv [--replace]` | add a broker export to `<data>/tax/trades.csv` (exact repeats skipped; `--replace` starts over) |
| `ott tax lots [--all] [--symbol S]` | open lots: basis (wash sale adjusted), value and gain today, the day each turns long term; `--all` adds the closed lots |
| `ott tax report [--year Y] [--account A]` | realized gains: short term, long term, Section 1256 (60 / 40), by account; every wash sale (the loss, the replacement lot, IRA losses lost for good); the flags |
| `ott tax estimate [--year Y]` | the federal tax (brackets, 0 / 15 / 20% long-term rates, 3.8% NIIT), the state tax, the $3,000 loss limit and the carryforward, the tax with and without OTT's trades, the tax on the next dollar, the room left at 0%, a trader tax status (475(f)) what-if |
| `ott tax harvest [--mode st\|all\|amount] [--amount N]` | the lots to sell or trim for a loss: `st` offsets the net short-term gain, `all` (the default) every net gain plus the $3,000 against ordinary income, `amount` a dollar figure. Each line gives the loss, the first safe day to buy back, and replacements that keep the exposure. Lots a recent buy would make a wash sale are listed as WAIT. Under "Gains": lots about to turn long term (wait N days to save $X) and the room left at 0% |
| `ott tax wash SYMBOL --qty N [--price P] [--side buy\|sell\|short\|cover] [--account A]` | one order's what-if, run through the books with every trade: the loss it washes (a buy: earlier loss sales; a sale: buys in the 30 days before it), the basis per share it adds and the new basis, the holding period carried, IRA losses lost for good, each year's change in net gain / loss, the first safe day. Warns only; exit code 3 when it washes a loss |
| `ott tax windows` | every wash sale window open today: each loss sold in the last 30 days that a buy can still wash, and each recent buy that a loss sale of another lot would wash, with the day each window closes |
| `ott tax wash SYMBOL` | the wash sale guard before a buy: WASH (a recent loss this buy would disallow, how much, and the first safe day), NOTE (an open lot at a loss that this buy would block from harvesting), CHECK (an option on the stock, a fund on the same index). Exit code 3 when a buy now is a wash sale |
| `ott tax methods SYMBOL QTY --price P [--account A]` | which lots a sale closes under FIFO, LIFO, HIFO and LOFO, and the gain and the tax each way |
| `ott tax 8949 [--year Y] [--out FILE]` | Form 8949 rows as CSV: part I / II, box, description, dates, proceeds, cost, code W and the adjustment. Section 1256 rows go on Form 6781 |
| `ott tax profile [...]` | show or set the profile (below) |

**Options**
- **Data:** `--date YYYY-MM-DD` (today by default) and `--virtual`.
- **Prices for the open lots:** `--prices FILE` (`symbol,price` lines), `--price SYM=P,SYM=P`, and `--fetch` (the last close from the data sources; options need `--price`).
- **Files:** `--trades FILE`, `--tables FILE`, `--data-dir DIR`.
- **Overrides:** `--status single|mfj|mfs|hoh`, `--method fifo|lifo|hifo|lofo` and `--year Y`.

**Profile settings**
- **Income:** `--status`, `--year`, `--other-income N` (wages, interest and ordinary dividends) and `--qualified-dividends N`.
- **Gains outside OTT:** `--other-st N` and `--other-lt N`.
- **Losses and deductions:**
  - `--st-carryforward N` and `--lt-carryforward N` (losses carried in from last year)
  - `--investment-income N` (for the NIIT)
  - `--itemized N` (-1 for the standard deduction)
- **Rules:**
  - `--state-rate 0.05`
  - `--method`
  - `--ira roth,ira` (accounts where a buy makes a loss permanent)
  - `--crypto-wash on|off`

## Wash sale warnings

OTT warns before a trade that would make a wash sale and never blocks it: buying back lower can be worth it, because
the loss moves into the new shares' basis (it is not lost unless the buy is in an IRA). The rules, with sources, are
in [wash_sales.md](wash_sales.md).

- **Before any order** (a Chase trade you place yourself, too): `ott tax wash SYM --qty N --price P --account A`.
- **Broker orders** (`ott broker order`, the order ticket): the same check runs against `<data>/tax` in the account
  named for the broker (webull, alpaca, schwab) and prints a `WASH SALE WARNING (not blocked)` above the preview or
  the send; `--json` carries it as `wash_sale`. Paper orders are checked as if they were the real account. Crypto and
  Section 1256 orders are not checked (no rule).
- **Every open window**: `ott tax windows`; the manager's wash job alerts as windows open and close.

    $ ott tax wash XYZ --qty 40 --price 30 --account chase --date 2026-12-18
    WASH SALE WARNING (not blocked): BUY 40 XYZ at $30.00 in chase on 2026-12-18 washes $400.00 of loss
      - $400.00 of the loss on 40 XYZ sold 2026-12-01 (webull, lot #2)
        deferred, not lost: +$10.00/share goes into the new shares' basis (now $40.00/share) and their holding period starts 90 days earlier; it comes back when those shares are sold
      effect on 2026's net realized gain / loss: +$400.00 (that much less loss counts this year)
      the first day this buy washes nothing: 2027-01-01

The same buy with `--account chase_ira` (listed with `ott tax profile --ira chase_ira`) prints "LOST FOR GOOD".

## The rules it applies

- **Holding period.** A lot is long term when sold more than one year after the purchase: the one-year anniversary is still short term. A short sale is short term.
- **Lot methods.** FIFO is the default; LIFO, highest cost (HIFO) and lowest cost (LOFO) are available, and a trade's `lot` column picks a specific lot. Use the method your broker uses.
- **Wash sales.** A sale at a loss is a wash sale when the same security, or one in the same "identical" group, is bought within 30 days before or after it, in any account. The rules OTT applies:
  - The disallowed loss is added to the replacement lot's basis (code W on Form 8949), and the sold lot's holding period carries over.
  - The replacement shares are matched in the order they were bought. A partial replacement splits the lot, and each share is a replacement only once.
  - Shares from the same purchase that are still held are not replacements.
  - A replacement bought in an IRA account makes the loss permanently disallowed.
  - Checked against IRS Publication 550's two examples (test_tax).
  - The full rules and what OTT adjusts, flags or leaves to you: [wash_sales.md](wash_sales.md).
- **Look-alikes (flagged, not adjusted).** Options on the same stock bought around a loss, funds on the same index (SPY / IVV / VOO, in the "similar" groups), and short sales against a long position (section 1259). Offsetting positions such as stock and a put are flagged too, because straddle rules (section 1092) may defer a loss.
- **Crypto.** Spot crypto is property, not a security: no wash sale rule under 2026 law, so a loss can be harvested and bought back at once. `--crypto-wash on` applies the rule if the law changes. Crypto ETFs are securities and follow the stock rules.
- **Section 1256.** Gains and losses are 60% long term and 40% short term. Contracts open at year end are marked at the price in marks.csv, and the next year starts from that mark. There is no wash sale rule.
- **The estimate.** It follows these steps:
  1. Net short against long term, after the carryforwards.
  2. A net loss takes up to $3,000 ($1,500 mfs) against ordinary income; the rest carries forward, short term first.
  3. Long-term gains and qualified dividends stack on top of ordinary income at 0 / 15 / 20%.
  4. The NIIT is 3.8% of the smaller of the investment income and the income over the threshold.
  5. The state tax is your rate on the gain (or the loss taken).
  6. The 475(f) what-if treats every gain as ordinary, with no wash sales and no loss limit.
- **Harvest.** It is greedy: at each step it takes the lot that saves the most tax per dollar of loss, and the last lot is trimmed to the loss still needed (whole shares and contracts; coins to 8 decimals). Lots that a buy in the last 30 days would make a wash sale wait. Replacement ideas come from replacements.json; check each fund's index yourself.

**Not covered (check by hand):**
- Exercises and assignments: the stock's basis includes the premium.
- Mutual fund and DRIP purchases that are replacements.
- Wash sales against a replacement already sold before the loss sale.
- The low-income limit on the capital loss carryover.
- Collectibles (28%) and section 1250 gains.
- AMT.
- State rules beyond a flat rate.
- Straddle loss deferral amounts.
- Constructive sale amounts.

## An example (made-up trades, 2026-12-08)

    $ ott tax report
    Realized 2026: 2 closed lot(s)
                                     proceeds           cost     wash adj           gain
      short term (8949 part I)      $18800.00      $13000.00      $100.00       $5900.00
      long term (8949 part II)          $0.00          $0.00        $0.00          $0.00
      Section 1256 (6781)                                                          $0.00  (60% long $0.00 / 40% short $0.00)
      net: $5900.00

    Wash sales (loss disallowed now; added to the replacement's basis):
      2026-11-20 sold 50 XYZ (lot #5): $100.00 -> lot #8 XYZ bought 2026-11-25 (roth)  PERMANENTLY lost (IRA)
      total disallowed $100.00

    $ ott tax estimate
    Tax estimate 2026 (single; tables: IRS Rev. Proc. 2025-32 (tax year 2026, a...)
      OTT trades: short $5900.00, long $0.00, 1256 $0.00; other ordinary income $110000.00
      after netting and carryforwards: short $5900.00, long $0.00, net $5900.00
      AGI $115900.00, taxable $99800.00 (ordinary $99800.00, long-term + qualified dividends $0.00)
      long-term rates: 0% on $0.00, 15% on $0.00, 20% on $0.00
      federal income tax $16668.00, NIIT $0.00, state $295.00
      total $16963.00; without OTT's trades $15370.00 -> the trades' tax $1593.00
      the next dollar: short term 27%, long term 20%
      wash sales disallowed this year: $100.00 (in the replacements' basis; $100.00 lost to IRA buys)
      trader tax status what-if (475(f) mark-to-market: all ordinary, no wash sales, no $3,000 limit): total $16936.00

    $ ott tax harvest --mode st --price TSLA=240,SPY=590,ETH-USD=3100,AAPL=250,AAPL261218C00250000=1.2
    Tax-loss harvest 2026-12-08 (2026): realized short $5900.00, long $0.00, 1256 $0.00
      goal (offset the net short-term gain): a loss of $5900.00
      SELL 40 TSLA lot #4 (schwab) at about $240.00: loss -$2400.00 short term
        don't buy it in any account, IRAs included, until 2027-01-08; to keep the exposure: DRIV XLY
      SELL 2 ETH-USD lot #3 (coinbase) at about $3100.00: loss -$2205.00 short term
        spot crypto: no wash sale rule under 2026 law; can be bought back at once
      SELL 20 SPY lot #6 (schwab) at about $590.00: loss -$600.00 short term
        don't buy it in any account, IRAs included, until 2027-01-08; to keep the exposure: VTI SCHX RSP
      SELL 2 AAPL261218C00250000 lot #7 (schwab) at about $1.20: loss -$581.30 short term
        don't buy it in any account, IRAs included, until 2027-01-08
      harvested -$5786.30: tax $16963.00 -> $15400.70 (saves about $1562.30)

    $ ott tax wash XYZ
    WASH  buying XYZ on 2026-12-08 makes up to $100.00 of the loss on the sale of 50 XYZ on 2026-11-20 (lot #5, schwab) a wash sale; the first safe day is 2026-12-21
          (any loss sale of XYZ in the next 30 days also washes against this buy)

    $ ott tax 8949
    form,part,box,description,date_acquired,date_sold,proceeds,cost,code,adjustment,gain,account,lot
    8949,I,A,100 sh NVDA,01/15/2026,03/02/2026,18000.00,12000.00,,0.00,6000.00,schwab,2
    8949,I,A,100 sh XYZ,05/01/2026,11/20/2026,800.00,1000.00,W,100.00,-100.00,schwab,5

## A new tax year

Copy data/tax/2026/ to data/tax/<year>/, put in that year's revenue procedure's numbers (brackets, the 0% / 15%
amounts, the standard deduction), and add checks to cpp/ott_tax/tests/test_tax.cpp against the tax amounts the
revenue procedure prints at each bracket's top.
