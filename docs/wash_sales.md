# Wash sales: the rules, and how OTT warns

The wash sale rule in plain words, what OTT does about each part of it, and what it leaves to you. OTT **warns and
never blocks**: a wash sale can be worth taking (the loss is deferred into the new shares, not lost, unless the buy
is in an IRA). The commands are in [tax.md](tax.md); the plan is [PLAN.md](PLAN.md) section 7.

**Planning help, not tax advice.** Your broker's 1099-B and a tax professional have the final word.

Sources: Internal Revenue Code section 1091 (and 1223 for the holding period), IRS Publication 550 (2025),
"Wash Sales", Rev. Rul. 2008-5 (IRA purchases), Rev. Rul. 85-87 (puts), and the Form 8949 instructions (code W).
Crypto status checked on 2026-12-18 from public reporting on H.R. 10357 and the Senate ADAPT Act (section 12).

## 1. The rule

You sell or trade stock or securities **at a loss**, and within **30 days before or after** the sale you:

1. buy substantially identical stock or securities,
2. get them in a fully taxable trade,
3. get a **contract or option to buy** them, or
4. buy them **in your IRA or Roth IRA**.

Then the loss is not deductible now. The window is 61 calendar days: 30 before, the sale day, 30 after. Days are
trade dates, weekends and holidays included. The first day a buy back is safe is **the sale day + 31**.

OTT: the books (`build_book`) apply this to every account in `<data>/tax/trades.csv`; `ott tax wash` and the broker
order warning check one order against it before you place it.

## 2. What happens to the loss: deferred, not lost

- The disallowed loss is **added to the basis** of the replacement shares.
- The sold shares' **holding period carries over** to the replacement shares (it can make them long term sooner).
- The loss comes back when you sell the replacement shares (unless that sale is washed too).

Why a wash sale can be worth taking: you sold 100 shares bought at $50 for $40 (a $1,000 loss) and buy 100 back at
$30 two weeks later. The new shares' basis is $30 + $10 = $40. If they bounce to $45 and you sell, the gain is $500
instead of $1,500: the $1,000 loss was moved, not lost. What you give up is **timing**: the loss no longer counts in
the year you sold. That matters most in December, when you are aiming the year's net at a target such as the
$3,000 loss limit (section 10).

OTT prints both: the loss washed, the basis per share it adds (and the new basis), the days of holding period carried,
and how the order changes each year's net realized gain or loss.

## 3. Partial lots

- Buy back **fewer** shares than you sold: only that many shares' loss is disallowed; the rest is allowed.
- Buy back **more**: only as many as you sold are replacements; the extra shares keep their own basis.
- Several loss sales and several buys: matched in the order bought, each share used once.

OTT: replacement lots are split so the adjustment goes on the replacement shares only (Publication 550's two
examples are in its tests).

## 4. Every account counts, and the broker only checks one

The rule looks at **all** of your accounts. Your broker's 1099-B reports wash sales only inside that one account and
for the identical security. A loss at Webull washed by a buy at Chase, or by a buy in your IRA, is not on either
1099-B: finding and reporting it is up to you.

OTT: import every account (`ott tax import`, the Chase and Webull importers). Accounts are named by broker:
`webull`, `chase`, `chase_ira`. A broker order is checked in the account named for the broker.

## 5. IRA and Roth IRA buys: the loss is gone for good

Rev. Rul. 2008-5: when the replacement is bought in your IRA or Roth IRA, the loss is disallowed **and is not added
to anything**: the IRA has no basis to carry it. It is lost for good, not deferred. Watch automatic buys in the IRA:
dividend reinvestment and scheduled contributions that buy the same fund count.

OTT: `ott tax profile --ira chase_ira` (any number of accounts). An IRA replacement prints "LOST FOR GOOD".

## 6. Your spouse

Publication 550: if your spouse (or a corporation you control) buys substantially identical stock within the window,
it is a wash sale too. OTT: import your spouse's accounts under their own names (`spouse_webull`); they count like
yours. List a spouse's IRA with `--ira` as well.

## 7. Substantially identical

| Case | The rule | OTT |
|---|---|---|
| The same company's stock | identical | the same symbol |
| Share classes of one company (GOOG / GOOGL, BRK.B spellings) | usually identical when they trade as one | the "identical" groups in `data/tax/replacements.json`: adjusted |
| Funds on the same index (SPY / IVV / VOO, QQQ / QQQM, bitcoin ETFs) | not settled by the IRS; many treat them as possibly identical | the "similar" groups: flagged (CHECK), not adjusted |
| Another company in the same industry, a sector fund | not identical | nothing (a common replacement) |
| A company's bonds or preferred stock | usually not, unless convertible to the common at about its value | nothing; check by hand |

Edit your own groups in `<data>/tax/replacements.json`.

## 8. Options

- **Buying a call** on a stock you sold at a loss is getting "an option to buy" it: a wash sale under section 1091(a).
- **Selling a put** deep in the money can be one when it is very likely to be assigned (Rev. Rul. 85-87).
- A loss on an option and a buy of **the same option** (same strike and expiry) is a wash sale. A different strike or
  expiry, or the stock after an option loss, is not settled.
- Brokers rarely match options against stock.

OTT: the same option symbol is adjusted like a stock. Option-to-stock and stock-to-option are flagged (CHECK) with the
amount at risk, not adjusted: decide with your 1099-B and your tax professional.

## 9. Short sales

Section 1091(e): a loss on closing a short sale is a wash sale when, within 30 days before or after the close, you
sell the same security or sell it short again. OTT adjusts short to short; a short against a long you hold is flagged
(a possible constructive sale, section 1259).

## 10. The year end

- A loss sold in December and bought back in January within 30 days: **the loss leaves December's year** and moves
  into the January shares.
- A buy in early December, then a sale of an *older* lot at a loss later in December: the December buy washes it
  (the look back).
- Only the allowed losses count toward the net and the $3,000 limit against ordinary income ($1,500 married filing
  separately).

OTT: the order check prints each year's change; `ott tax windows` lists every loss and every recent buy whose window is
still open, with the day it closes.

## 11. Gains, same-day trades and automatic buys

- The rule never touches gains: a gain is taxed even if you buy back at once.
- A loss and a gain on the same stock the same day do not cancel inside the rule: the loss can still be washed.
- Dividend reinvestment and other automatic buys are buys. Turn them off for the window, in every account, and import
  them if they happened.

## 12. What is outside the rule

- **Spot crypto** is property, not a security: no wash sale rule under the law in force on 2026-12-18. Two bills would
  change that: H.R. 10357 (the Digital Asset Tax Certainty Act; out of the Ways and Means Committee 38-5 on
  2026-09-16) would apply it to crypto sold after **2026-09-14**, and the Senate's ADAPT Act from its enactment.
  Neither is law as of the last check. If one passes as written, a 2026 crypto loss bought back within 30 days could
  be washed after the fact. OTT: `ott tax profile --crypto-wash on` applies the rule to crypto. Crypto **ETFs** are
  securities and follow the stock rules today.
- **Section 1256 contracts** (index options such as SPX, regulated futures) are marked to market at each year end;
  OTT applies no wash sale rule to them.
- **Trader tax status with the 475(f) election**: mark to market, no wash sales (`ott tax estimate` shows the what-if).

## 13. Reporting

Form 8949: the loss row gets code **W** and the disallowed amount in column (g) as a positive adjustment; the
replacement's basis includes it when it is sold. `ott tax 8949` writes the rows.

## How OTT warns

| Where | What it says |
|---|---|
| `ott tax wash SYM --qty N --price P --account A [--side buy\|sell\|short\|cover]` | one order's what-if: the loss it washes (for a buy: earlier loss sales; for a sale: buys in the 30 days before it), the basis it adds, IRA losses lost for good, each year's change, the first safe day. Exit 3 when it washes a loss |
| `ott broker order ...` | the same check, printed above the preview or send (and in its `--json` as `wash_sale`); the order goes ahead |
| the order ticket window | the warning in the broker preview |
| `ott tax windows` | every window open today: losses a buy would wash, recent buys a loss sale would wash, the day each closes |
| `ott tax wash SYM`, `ott tax wash --all`, the manager's wash job | the guard before a buy, and alerts as windows open and close |
| `ott tax harvest` | which lots to sell for a loss, and the first safe day to buy each back |

Not covered (check by hand): a replacement bought and sold again before the loss sale, exercises and assignments,
mutual fund buys the records do not have, and the amounts for options against stock.
