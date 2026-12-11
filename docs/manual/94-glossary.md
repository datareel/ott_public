---
title: Glossary
description: The trading, options, crypto, tax and OTT terms used on these pages, each in a few plain sentences.
group: Reference
---
Terms are in alphabetical order. Where OTT has a command for the idea, it is named.

### ATR (average true range)

The average size of a bar's full range, gaps included, over recent bars. A measure of how far a price usually moves.
`ott cone --atr-pct N` gives it as a percent of the price.

### Ask

The lowest price a seller offers. A market buy fills at the ask. See also **bid** and **spread**.

### Assignment

When the holder of an option exercises it, the seller (the short side) is assigned: a short call must deliver
shares, a short put must buy them. A short option in the money near expiry carries assignment risk; the manager's
`positions` watcher warns about it.

### Average down

Buying more of a position after the price fell, which lowers the average cost. `ott util average_down` shows the new
average and break-even. It also raises the size of a losing position.

### Basis (cost basis)

What a position cost, with fees. Gains and losses are the sale price less the basis. A wash sale adds the
disallowed loss to the replacement lot's basis.

### Bid

The highest price a buyer offers. A market sell fills at the bid.

### Borrow fee

The fee for borrowing shares to sell short, as an annual rate. In the virtual account each short held overnight pays
shares x the close x the rate x days / 360 at each close. Set rates with `ott borrow`.

### Bracket order

An entry order with two exits attached: a take profit limit and a stop loss. When the entry fills, the two exits work
together as an **OCO**. `ott broker order ... --class bracket --take-profit P --stop-loss P`.

### Buying power

How much you can buy now: cash in a cash account; more in a margin account, after the requirements of what you
hold.

### CIP (coins in play)

OCA's crypto day trade scan: each coin's score, direction, plan and reasons. `ott cip PAIR`, `ott scan cip`.

### Combo

A multi-leg option order (2 to 4 legs) that fills as one at a net price: a debit you pay or a credit you receive.
`ott order combo 'BTO:OCC*1|STO:OCC*1' 1 --limit 3.00`.

### Day order, GTC, IOC, FOK (time in force)

How long an order works. **DAY** ends at the 4:00 PM ET close. **GTC** (good till cancelled) works until it fills or
you cancel it. **IOC** (immediate or cancel) fills what it can at once and cancels the rest. **FOK** (fill or kill)
fills completely at once or not at all.

### Delta

How much an option's price moves for a $1 move in the underlying: about 0.5 at the money, near 1 (calls) or -1
(puts) deep in the money, near 0 far out of it. Often read as a rough chance of finishing in the money.

### Drawdown

The fall from a peak in equity to the low after it. `ott trades` reports the worst one.

### Equity

What the account is worth now: cash plus the market value of the positions (less what is owed on shorts).

### Expected move

The move the options market prices in for a period, from the implied volatility: about price x IV x
sqrt(days / 365). `ott util expected_move`.

### FAM (long hold model)

OSA's fundamentals-based long hold model: accumulation zone, average-down levels, a weekly-close stop and sell points
with dates. `ott scan long`.

### Fill

An order, or part of it, trading. A partial fill leaves the rest working.

### Funding (perpetual futures)

A payment between the long and short sides of a perpetual future that keeps its price near the coin's spot price. In
the virtual crypto account it is paid every 8 hours (00:00, 08:00 and 16:00 UTC) at 0.01% of the position's value;
longs pay shorts when the rate is positive.

### Greeks

The sensitivities of an option's price: **delta** (to the underlying's price), **gamma** (how fast delta changes),
**theta** (to time passing, per day), **vega** (to a one point change in volatility) and **rho** (to interest rates).
`ott price OCC` shows them.

### Hard to borrow (HTB), easy to borrow (ETB)

Whether a broker can find shares to lend for a short sale. Hard-to-borrow shares cost more and need a **locate**.

### IV (implied volatility)

The volatility that makes an option pricing model match the option's market price: the market's guess at how much the
underlying will move, as an annual percent. `ott chain` shows each contract's IV.

### Leverage

Trading a position larger than the cash put up. At 5x, a 1% move is a 5% gain or loss on the margin. The virtual
crypto futures allow 1x to 20x (`--leverage N`).

### Limit order

An order to buy at the limit or lower, or sell at the limit or higher. It may not fill.

### Liquidation

A leveraged position closed by force when its losses use up its margin. In the virtual crypto account a future is
closed at its liquidation price when the mark reaches it.

### Locate

Confirmation that shares can be borrowed before a short sale. In OTT, `--locate` on a hard-to-borrow short
acknowledges the locate and the fee.

### Lot

One purchase of a security, kept apart for taxes: its date, quantity and basis. A sale closes lots by a method
(FIFO, LIFO, HIFO, LOFO). `ott tax lots`.

### Margin, Reg T

Borrowing from the broker against the account. **Reg T** (Federal Reserve Regulation T) sets the initial requirement
for stock at 50%; a short needs 150% of its value (the proceeds plus 50%). A **maintenance** requirement must hold at
every close, else a margin call. `ott account init --type margin`.

### Mark

The price a position is valued at: the last trade, or the middle of the bid and ask.

### Market order

An order to trade now at the best price there is: buys at the ask, sells at the bid.

### MFE, MAE

Maximum favorable and maximum adverse excursion: the best and worst move a trade made while open, measured in **R**.
`ott review label` reports both for each pick.

### OCC symbol

The standard option symbol: the underlying, the expiry as YYMMDD, C or P, and the strike x 1000 in eight digits.
`SPY261218C00600000` is the SPY call expiring 2026-12-18 at a $600 strike.

### OCO (one cancels the other)

Two exit orders, a take profit and a stop loss; when one fills, the other is cancelled. `--class oco`.

### Open interest

The number of option contracts open (not yet closed or expired) for one contract.

### Paper trading

Trading in a broker's simulated account, with no real money, on the broker's own fills. In OTT, through
`ott broker` with a paper key (Alpaca paper recommended). See **virtual** and **live**.

### Perp (perpetual future)

A crypto future with no expiry date, kept near the spot price by **funding**. `BTC-PERP` in OTT. It can be long or
short with leverage.

### Portfolio margin

A margin method that sets the requirement from the risk of the whole account (how much it could lose in a range of
price moves), not from fixed percentages a position. It usually needs less margin for hedged positions.
`ott account init --type portfolio`.

### Profit factor

Gross profits divided by gross losses. Above 1 means the winners outweighed the losers. `ott trades`.

### R multiple (R)

A trade's result measured in units of its planned risk, |entry - stop|. A stop hit is about -1R; a target three times
the risk is +3R. It makes trades of different sizes comparable.

### Round trip

A trade from flat to flat: the entry and every fill until the position is closed. `ott trades` lists them with the
net after every fee.

### SIP (stocks in play)

OSA's stock day trade scan: the stocks moving with volume and a catalyst today, with an entry, add, stop and targets
for long and short day trades. `ott scan sip`, `ott plan SYMBOL`, `ott cone`.

### Slippage

The difference between the price you expected and the fill you got.

### Spread

The gap between the bid and the ask. A wide spread makes a round trip cost more.

### SSR (short sale restriction, Rule 201)

After a stock falls 10% or more from the previous close, short sales for the rest of that day and all of the next
trading day must be above the bid. The virtual account applies it.

### Stop order, stop limit

A **stop** becomes a market order when the price reaches the stop. A **stop limit** becomes a limit order instead,
which may not fill in a fast move.

### Strike

The price at which an option can be exercised.

### TAM (swing trade model)

OSA's swing trade model: buy range and buy-by date, average-down levels, a closing stop and sell points with dates
for the stocks in a buy or pullback setup. `ott scan swing`.

### Trailing stop

A stop that follows the price by a percent or an amount as it moves your way, and stays put when it moves against
you. `--trail-percent P` or `--trail-price P` on a broker order.

### Virtual, paper, live

OTT's three modes. **Virtual**: OTT's own ledger in your data folder, filled at realistic prices from the quote store;
no broker, no money. **Paper**: a broker's simulated account. **Live**: a real broker account with real money, off
until you turn on one broker and asset, and every order passes the risk gate.

### Wash sale

Under US tax rules, a loss on a sale is disallowed when you buy the same (or a substantially identical) security
within 30 days before or after the sale. The loss is added to the replacement's basis. `ott tax wash SYMBOL` checks
before a buy. Planning estimates only, not tax advice.

### Win rate

The share of round trips that made money. On its own it says little: compare it with the average win and loss, or the
profit factor.
