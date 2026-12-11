---
title: Quick start
description: Ten minutes with OTT, offline and with no money at risk - test data, a quote, an option chain, a virtual buy and your positions.
group: Start
---
This walk-through needs no account, no key and no network. It makes **synthetic** test data (not market data),
loads it into the quote store, and places a **virtual** order.

> **Note:** Every example on these pages runs in a scratch data folder that is removed afterwards, so your own
> `~/ott_data` is never touched. To follow along by hand, set `OTT_DATA` to an empty folder first.

## 1. Test data

`ott data synth` writes three days of SPY quotes and option quotes around a spot price; `ott data import` loads
them into the quote store (`$OTT_DATA/store`).

## 2. A quote and a chain

`ott quote` prints the last price; `ott chain` the option chain for one expiry, with the implied volatility and
delta of each side. `--at` reads the store as of a moment in time.

## 3. A virtual order

`ott order buy SPY 10` previews the order (the estimated fill, fees and the change in buying power) and asks before
it places it; `--yes` answers for you. The virtual account starts with $100,000 cash.

## 4. Positions

`ott positions` shows cash, buying power, equity, and each position marked to the last price.

{{example 01-quickstart}}

## Next

- Real quotes from the free sources: [Market data](market-data.html).
- Orders of every kind, shorts, crypto and options: [Virtual trading](virtual-trading.html).
- Today's stocks and coins in play: [Scans and plans](scans-and-plans.html).
- The same in windows: [The windows](windows.html).
