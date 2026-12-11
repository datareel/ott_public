---
title: Scans and plans
description: Find day trades, swing trades, long holds and coins in play with OSA's and OCA's own methods, then check one symbol with its plan, forecast cone, patterns, indicators and news.
group: Analysis
---
OTT finds trades with the same methods OSA (stocks), OCA (crypto) and OOA (options) use. Each method was ported
on its own and only went in once it gave the same answers as its source on the same inputs. A **scan** looks at
many symbols and lists the best; a **plan** command looks at one symbol in depth. Nothing here places an order:
every trade is yours to place, virtual ([Virtual trading](virtual-trading.html)) or through a broker
([Brokers](brokers.html)).

> **Note:** Not financial advice. The scans and plans are the methods' answers on public market data. A plan is a
> set of levels, not a promise, and the examples on this page use synthetic test data, not market data.

## Which command for which trade

| You want | Command | Method | Time frame |
|---|---|---|---|
| Today's stocks in play (day trades, long and short) | `ott scan sip` | OSA's SIP | minutes to the close |
| Swing trades | `ott scan swing` | OSA's TAM | days to months |
| Long holds | `ott scan long` | OSA's FAM | months to years |
| Coins in play (crypto day trades and swings) | `ott scan cip` | OCA's CIP | hours to days |
| One stock: day view and swing plan | `ott plan SYMBOL` | SIP + TAM | |
| One coin | `ott cip PAIR` | OCA's CIP | |
| Where the price may be in 5 to 60 minutes | `ott cone SYMBOL` | OSA's SIP cone | intraday |
| Candlestick and chart patterns | `ott patterns SYMBOL` | OSA's detectors | 1, 5, 15 minute and daily |
| The indicators behind the scores | `ott technicals SYMBOL` | OCA's CIP indicators | any interval |
| Rated headlines | `ott news [SYMBOL ...]` | OSA's news rules | the last 48 hours |
| Today's biggest moves in your quote store | `ott screen gainers\|losers` | | the store |
| An options plan for a stock | `ott options SYMBOL` | OOA | see [Options](options.html) |

Every scan and plan command reads bars from the data sources ([Market data](market-data.html)) through the bar
cache (`<data>/cache/bars/`), so a second run asks only for the new bars. `--source NAME` asks one source only; `--source cache` reads the bar cache alone and asks nothing (offline, as the example below does).
`--json` prints the answer as JSON (the windows read it), with progress lines on standard error.

## Offline or online

Most of these commands need live data: they ask the data sources for today's bars, screens and headlines. Two
commands can replay a **past moment** from bars you already have, so they also run offline:

| Command | Needs the network | Offline |
|---|---|---|
| `ott scan sip`, `swing`, `long`, `cip`, `ott plan`, `ott cip`, `ott technicals`, `ott news`, `ott options` | yes | no (`ott scan sip --inputs DIR` reruns a saved inputs folder offline) |
| `ott cone`, `ott patterns` | for today | yes, with `--day` and `--at` and the bars in the bar cache |
| `ott screen` | no | yes: it reads the quote store |
| `ott watchlist`, `watchlist add\|rm\|lists` | no | yes (`--quotes` and `--json` read daily bars) |

To fill the bar cache by hand, save an `ott fetch bars SYMBOL --json` answer (or an `ott chart SYMBOL --json`
answer from the quote store) and load it with `ott review import-bars FILE`. The example below does this with
synthetic quotes.

## Stocks in play: `ott scan sip`

OSA's whole stocks in play run: the selection, OSA's score for each stock, the day trade list, the short day trade
list and every scored stock best first.

```console
$ ott scan sip                        # OSA's free screen picks the stocks
$ ott scan sip NVDA AMD MU            # the run on the stocks you name
$ ott scan sip --top 10 --save        # keep OSA's stage and report files
$ ott scan sip --record               # keep the picks for the scoreboard (Review)
$ ott scan sip --inputs ~/ott_data/scans/sip/inputs/STAMP   # rerun a saved inputs folder (offline)
```

| Option | What it does |
|---|---|
| `TICKER ...` | run on these stocks instead of the screen |
| `--candidates N` | how many of the screen's best stocks to take (OSA's default 50) |
| `--gainers N` | up to N more stocks up 2% or more (20) |
| `--top N` | how many scored rows to print (15) |
| `--save` | OSA's stage and report files to `<data>/scans/sip/<day>_<phase>/` |
| `--record` | keep the picks for `ott review` ([Review](review.html)) |
| `--events FILE` | write the hits as manager events ([The manager and alerts](manager-and-alerts.html)) |
| `--inputs DIR` | run on an inputs folder instead of gathering one |
| `--source NAME`, `--json` | one data source; the answer as JSON (`ott_scan_sip/1`) |

With no tickers, the Nasdaq screener gives every listed stock in one request. OSA's pre-screen keeps stocks of $1
and up with 1 million shares traded or more, drops ETFs, and orders them by its pre-score. Each picked stock's
daily (1 year) and 5 minute (5 day) bars are read, with SPY, QQQ and SOXX for the market regime. The inputs are kept
in `<data>/scans/sip/inputs/<stamp>/`, so you can run the same inputs again later.

> **Note:** OTT gathers the bars, the screen and the price measures. Finviz Elite, the Yahoo screens, the company
> profile (float, short interest) and the news are not in OTT's SIP inputs yet, so the scores lean on the bars.

### What the output means

The first line names the session, its phase (`regular` in market hours) and how many stocks were selected,
scored and failed. Then:

**Day trades (OSA's day list)** - the long day trades, best first. Outside regular hours a second list, **This
session's list**, follows.

| Column | Meaning |
|---|---|
| `#` | the rank on OSA's day list |
| `score` | the day trade score |
| `dir` | the direction OSA reads (UP, DOWN, ...) |
| `risk` | the collapse risk: how likely the move gives back its gains |
| `entry` | the entry style (for example a pullback entry or a breakout) |
| `buy` | the price to start buying |
| `add` | the price to add to the position |
| `stop` | the stop: get out if the price trades here |
| `target 1`, `target 2` | where to sell part, then the rest |
| `window` | the time window for the entry |

**Short day trades** - sell short at `short`, add at `add`, buy to cover at `stop` if it goes wrong, and cover at
`cover 1` and `cover 2`. `squeeze` is the short squeeze risk; `warnings` are OSA's short warnings. A short needs a
margin account and shares to borrow.

**Scored, best first** - every scored stock, long and short:

| Column | Meaning |
|---|---|
| `score` | OSA's SIP score |
| `action` | OSA's verdict (for example BUY_PULLBACK or WATCH) |
| `dir`, `side` | the direction and the side of the trade (long or short) |
| `close`, `change` | the last price and the change from the previous close |
| `rvol` | relative volume: today's volume against a normal day so far |
| `entry`, `stop`, `target 1` | the plan's levels |
| `reasons` | why the stock scored as it did |

Failed stocks (no bars, a short history) are listed last.

## Swing trades: `ott scan swing`

OSA's TAM swing trade model on closed daily bars. With no tickers, TAM's pool comes from the Nasdaq screen: $10 and
up, a $2B market cap, $20M traded a day, the most traded first (`--pool N`, 60).

```console
$ ott scan swing
$ ott scan swing AAPL MSFT NVDA --top 10
$ ott scan swing --record
```

The score is out of 100: trend 30, momentum against SPY 25, setup 25, room to the 52 week high 20. The rating is
BUY, PULLBACK, WATCH or AVOID. The output starts with SPY's context (its close, the 50 and 200 day averages and the
30 and 90 day change). Then each BUY or PULLBACK stock gets a plan:

| Line | Meaning |
|---|---|
| ticker, rating, score, price, status | "in the buy zone now" or "waiting for the buy zone" |
| `buy LOW - HIGH by DATE` | the buy range and the last day to buy in it |
| the add levels | two average-down prices |
| `stop` | the stop price and how it is checked |
| the sell points | three targets, the part of the position to sell at each, and the expected date |
| the time stop | when to get out if nothing happens |
| the cone | OSA's class cone: the 80% range 1, 3, 5, 10 and 20 trading days out, and the odds Sell 1 comes before the stop |
| `why`, `warning` | the reasons, and any sell warnings |

**Every stock, best score first** lists the rest with the reason each has no plan. `--top N` (20) sets how many.

## Long holds: `ott scan long`

OSA's FAM long hold model. It needs long price history (1,900 days of daily bars, 300 at least) and each company's
fundamentals. With no tickers, FAM's pool is the Nasdaq screen's largest companies: $5 and up, a $10B market cap,
$10M traded (`--pool N`, 120). ETFs and funds are skipped.

```console
$ ott scan long
$ ott scan long KO PG JNJ
$ ott scan long --refresh          # read the fundamentals again (the cache keeps them 72 hours)
$ ott scan long --no-elite         # do not ask Finviz Elite even with a key
```

The score is fundamentals 50, value 20, health 30. A toxic company (reverse splits, negative equity, a short cash
runway, a low Altman Z'' score, under $1) never gets a plan. Each BUY or ACCUMULATE company gets the same kind of
plan as a swing trade, with an accumulation zone instead of a buy range, a weekly-close stop, and a class cone 5, 10,
20, 40 and 60 trading days out. The fundamentals come from Yahoo's company profile and, with a Finviz Elite key in
`ott keys`, from Finviz first; they are cached in `<data>/cache/fam/fundamentals/`.

## Coins in play: `ott scan cip` and `ott cip`

OCA's coins in play run on the live crypto market (Coinbase's snapshot of every product, the order book of each day
trade pick, and the Fear & Greed index).

```console
$ ott scan cip
$ ott scan cip SOL-USD DOGE-USD --candidates 20 --save
$ ott cip SOL-USD
```

| Option | What it does |
|---|---|
| `PAIR ...` | analyze these pairs too (BTC and ETH always are) |
| `--candidates N` | analyze the N most active coins (40) |
| `--no-book` | skip the order book check |
| `--save` | OCA's report files to `<data>/scans/cip/<stamp>/` |
| `--top N`, `--record`, `--events FILE`, `--json` | as for `scan sip` |

The screen keeps USD pairs with $1M of 24 hour volume and drops stablecoins and wrapped coins. The output has three
parts:

- **Day trade top 10**: rank, pair, score, risk, entry style, `buy`, `add`, `stop`, `target 1`, `target 2`, and the
  market's peak hours. OCA says when to be out by.
- **Candidates, best first** (long and short; the swing plan): the score (activity up to 60, setup up to 40), the
  action (for example `SHORT WATCH`), the direction, the side, the close, the 1, 4 and 24 hour change, the entry,
  stop and target 1, and the reasons.
- **Gainers 24h**: the biggest 24 hour gainers.

`ott cip PAIR` prints one coin's whole CIP row from 30 days of hourly bars: its measures, score, direction, swing
plan and reasons.

## One stock: `ott plan`

`ott plan SYMBOL` runs SIP on the one stock (its day trade view) and TAM (its swing plan) and prints both, under
`== SYMBOL: the day trade view` and `== SYMBOL: the swing plan`. For a coin, use `ott cip PAIR`.

```console
$ ott plan NVDA
$ ott plan NVDA --json
```

## The forecast cone: `ott cone`

OSA's SIP forecast cone: where the price may be 5, 15, 30 and 60 minutes after the last closed 5 minute bar.

| Option | What it does |
|---|---|
| `--buy P`, `--t1 P`, `--t2 P`, `--t3 P`, `--stop P` | your levels; printed with the cone |
| `--atr-pct N`, `--score N` | the stock's ATR % (blended into the volatility) and day trade score |
| `--model F [--calibration F]` | a forecast model osa_prod fitted (read only, under 7 days old) |
| `--day YYYY-MM-DD --at HH:MM` | a past moment (US Eastern) |

The columns are the price quantiles: 10% of outcomes below the first number, 25%, the median, 75% and 90%. `P(up)`
is the odds the price is higher. The worst dip line is the drop to expect in the next hour. Without `--model`, the
cone is OSA's baseline: the normal quantiles of the stock's own 5 minute volatility, so `P(up)` is 50%. With a
model, the quantiles come from the model, and so do the odds Sell 1 (`--t1`) comes before `--stop` and the odds of a
new high of the day.

> **Note:** The free bar sources have no pre or post market bars, so outside 9:30-16:00 the cone starts from the
> regular session's last bar.

## Patterns: `ott patterns`

OSA's candlestick and chart pattern detectors on the day's 1 minute bars (resampled to 5 and 15 minutes) and the
daily bars.

| Option | What it does |
|---|---|
| `--tf 1m,5m,15m` | the time frames |
| `--lookback N` / `--all` | patterns in the last N bars (3) / the whole day |
| `--no-daily` | skip the daily bars |
| `--patterns-dir DIR` | osa_prod's `var/patterns` folder (read only): the back test verdicts |
| `--general-rules` | use the general rules too for the entry, stop and target |
| `--day YYYY-MM-DD --at HH:MM` | a past moment (the free sources keep about 7 days of 1 minute bars) |

Each row is one pattern: the time frame, the bar's time, the pattern, its direction, the **verdict**, its score, the
price, the pattern's level, its own stop and target, and the session phase. The verdict comes from OSA's back tests:
**EDGE** (a tested edge, scored by its lift), **NEUTRAL** (tested, no edge) or **UNTESTED**. Without
`--patterns-dir` every verdict is UNTESTED. The `candles` line is OSA's check of the last 12 one minute bars: close
over VWAP, holding the first low, the last bar's relative volume, and higher lows.

## The cone and patterns offline

This example makes five days of synthetic SPY quotes, turns them into 5 and 1 minute bars with `ott chart --json`,
loads those into the bar cache, and runs the cone and the pattern detectors at 15:00 on the last day. It also shows
the store's gainers and a watch list.

{{example 30-cone-patterns}}

The synthetic quotes come every half hour, so the "1 minute" bars are sparse and the cone's volatility is rough;
with real bars from the data sources the same commands give OSA's real reading.

## Indicators: `ott technicals`

OCA's CIP indicators on any symbol's bars: SMA 50 and 200, EMA 9 and 20, VWAP, Parabolic SAR, MACD and its signal,
RSI 14, ADX 14 with +DI and -DI, and ATR 14.

```console
$ ott technicals BTC-USD                      # hourly bars, the last 5 shown
$ ott technicals AAPL --interval 1d --bars 10
$ ott technicals ETH-USD --interval 15m --days 10
```

`--interval` is 1m, 5m, 15m, 1h (the default), 6h or 1d. By default it reads enough history for SMA 200 (60 days of
hourly bars, 450 of daily). Intraday bars use the Eastern day's VWAP; daily bars a rolling 20 bar VWAP. In the
`sar` column, `up` or `dn` is the SAR trend. A `-` means not enough bars yet for that indicator.

## News: `ott news`

The latest headlines about each stock, rated by OSA's news rules.

```console
$ ott news NVDA AMD
$ ott news                      # the default watch list's and your holdings' stocks
$ ott news NVDA --hot           # only what passes OSA's hot list test
$ ott news NVDA --hours 24 --limit 10 --all
```

| Rating | Score | Meaning |
|---|---|---|
| explode | +3 | a story that can make the stock jump |
| up_lot | +2 | a strong positive story |
| up_little | +1 | a mild positive story |
| down_little | -1 | a mild negative story |
| down_lot | -2 | a strong negative story |
| dumped | -3 | a story that can make the stock collapse |

Each item shows its time (Eastern), the rating, the rule that matched and its confidence, the catalyst tags in
brackets, then the headline and publisher. The same story from two sources is one item. By default only items about
the company are listed (its ticker or name in the headline), the newest `--limit` (20) of the last `--hours` (48);
`--all` adds the ones that only mention it.

**The hot list test.** A strong item is **HOT** when the rating is explode, up_lot, down_lot or dumped, about this
company, with a confidence of 0.5 or more, seen within 4 hours, on a stock of $0.01 or more trading 300,000 shares a
day or more on average. A HOT line says to check the stock now with `ott plan` and `ott patterns`. A strong item
that fails says why (`not hot: ...`). An up_little item of a reacting kind (a contract, an FDA filing, a raised price
target, a beat, a buyback) is a reaction watch for 30 minutes. `--hot` lists only what passes.

The headlines come from Yahoo's RSS (free) and Finnhub with a key; `--source` picks one of them, or Tiingo, Massive or
Alpha Vantage. OTT uses each rule's own confidence (OSA calibrates its own over time).

## Screens: `ott screen`

`ott screen gainers|losers` reads your quote store, not the network: every underlying's last price against its
previous close (or the day's first print when there is no earlier day).

```console
$ ott screen gainers --limit 10 --min-price 5
$ ott screen losers --at 2026-12-08T16:00
```

For the market's movers, the manager's gainers watcher reads the Nasdaq screen (`ott watch gainers`,
[The manager and alerts](manager-and-alerts.html)).

## Watch lists as scan input

The watch lists are plain text files, one symbol a line, `#` for comments: `default` is `<data>/watchlist.txt`, and
named lists are `<data>/watchlists/NAME.txt`.

```console
$ ott watchlist add NVDA AMD MU --list chips
$ ott watchlist lists
$ ott watchlist --list chips
```

The default list feeds `ott news` (with no symbol), the manager's watchers and the data jobs. The scans take
tickers on the command line, so to scan a list, pass its symbols:

```linux
ott scan swing $(grep -v '^#' ~/ott_data/watchlists/chips.txt)
ott scan sip $(grep -v '^#' ~/ott_data/watchlist.txt) --top 10
```

```windows
ott scan swing (Get-Content $HOME\ott_data\watchlists\chips.txt | Where-Object { $_ -and $_ -notmatch '^#' })
ott scan sip (Get-Content $HOME\ott_data\watchlist.txt | Where-Object { $_ -and $_ -notmatch '^#' }) --top 10
```

To run scans on a schedule and get the hits as alerts, use the manager's scan jobs
([The manager and alerts](manager-and-alerts.html)). The scanner and plan windows show the same answers
([The windows](windows.html)).

## Pitfalls

- **A scan is a starting point.** Check the stock with `ott plan`, `ott patterns` and `ott news` before you trade,
  and size the trade with `ott util position_size` ([Utilities](utilities.html)).
- **Data gaps lower the scores.** A stock with no bars or a short history fails or scores low; the failures are
  listed at the end.
- **Free sources have limits.** A full `scan sip` or `scan cip` makes many bar requests the first time; later runs
  use the bar cache. See [Market data](market-data.html) for each source's limits.
- **Keep the picks** with `--record` if you want to know later how a method did: [Review](review.html).
