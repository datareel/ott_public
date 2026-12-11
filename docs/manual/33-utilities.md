---
title: Utilities
description: Seventeen trading calculators - average down, targets, position size, reward / risk, short P/L, fees, options, payoff, expected move, margin, futures, compound growth, dollar cost average and wash sale dates - from the command line, an interactive menu, or the standalone ott-utils program.
group: Analysis
---
The utilities are calculators. They need no account, no data folder, no keys and no network: you give the numbers,
they print the answer, a note and the formula. Use them to size a trade before you place it, to check a plan's
levels, or to see what averaging down or a short would do.

There are three ways to run them:

| Way | Command | For |
|---|---|---|
| One calculator | `ott util NAME --INPUT VALUE ...` | quick answers, scripts |
| The menu | `ott util -i` or `ott-utils -i` | answering prompts, like the OSA site's pages |
| The standalone program | `ott-utils NAME ...` | any computer: copy the one file, nothing else needed |

The utilities window shows the same calculators with input boxes ([The windows](windows.html)).

## The calculators

`ott util --list` lists them; `ott util NAME --help` lists one calculator's inputs and their defaults.

| Utility | Inputs | What it answers |
|---|---|---|
| `average_down` | `--held --avg --add --price [--target]` | the new average cost and break-even after buying more lower; the P/L at a target before and after |
| `price_targets` | `--price --shares [--tp "3 5 7 10"] [--sl "3 5 7"]` | take profit and stop loss prices at each percent, and the gain or loss |
| `day_trade_targets` | `--price` | the +10% target and -7% stop |
| `percent_change` | `--start --end` | the change in percent, and the move back to the start |
| `pl_return` | `--buy --shares --sell` | the profit or loss and the return |
| `position_size` | `--account --risk % --entry --stop [--multiplier 100] [--decimals 8]` | how many shares (contracts, coins) to risk a percent of the account |
| `reward_risk` | `--entry --stop --targets "P P"` | each target's R multiple and the win rate it needs to break even |
| `short_pl` | `--short --cover --shares [--rate % a year] [--days]` | a short sale's P/L after the borrow fee, and its break-even |
| `fees` | `--price --shares [--commission] [--per-share] [--sec-rate] [--taf] [--taf-cap] [--fee-pct]` | a round trip's fees and the break-even sale price |
| `option` | `--spot --strike --days [--vol %] [--rate %] [--yield %] [--right call\|put] [--price P]` | the option's price (European and American), the Greeks; with `--price`, the implied vol |
| `payoff` | `--legs "buy call 100 2.50, sell call 110 1.00"` | max profit, max loss, break-evens and the P/L at expiry |
| `expected_move` | `--price --iv % --days` | the one standard deviation move and the 68% and 95% ranges |
| `margin` | `--price --shares [--side long\|short] [--initial %] [--maintenance %]` | Reg T requirement and the margin call price |
| `futures` | `--entry --leverage --qty [--side] [--maint-fraction] [--funding % per 8h] [--hours] [--fee-pct]` | margin, liquidation price, funding and fees of a perpetual future |
| `compound` | `--start --rate % --periods [--add]` | compound growth with a deposit each period |
| `dca` | `--buys "PRICE:AMOUNT ..." [--price NOW]` | the average cost of several buys and their value now |
| `wash_sale` | `--date YYYY-MM-DD` | the 61 day wash sale window around a loss sale and the first safe buy |

Percent inputs are in percent: `--risk 1` is 1%, `--vol 20` is 20%. The five OSA site calculators
(`average_down`, `price_targets`, `day_trade_targets`, `percent_change`, `pl_return`) give the site's rows and text
to the cent; OTT's tests check them on more than 2,000 cases.

### Output formats

| Option | Output |
|---|---|
| (none) | the inputs, the result rows, a note and the formula |
| `--tsv` | the result only, tab separated (label, value): easy to paste into a spreadsheet or read in a script |
| `--json` | the answer as JSON (`ott_util/1`; `ott util --list --json` is `ott_utils/1`) |

## Stock calculators

This example runs the stock calculators: averaging down, take profit and stop loss levels, a position size for a 1%
risk, the R multiples of two targets, a percent change as TSV, a short's P/L with its borrow fee, fees and
break-even, compound growth, dollar cost averaging and the wash sale window.

{{example 33-utilities}}

How to read a few of them:

- **average_down**: buying 100 more at $14 lowers the average from $20 to $17, so the price needs +21.43% instead of
  +42.86% to break even. It also doubles the position: the loss at a lower price doubles too.
- **position_size**: risking 1% of $25,000 is $250; with $2 between the entry and the stop that is 125 shares. The
  size comes from the stop, not from how much you like the trade.
- **reward_risk**: a 2R target needs a win rate over 33.33% to break even; a 4R target over 20%.
- **fees**: `--sec-rate` is dollars per million of sale proceeds and `--taf` is per share sold. Enter your broker's
  commission and the current SEC and FINRA rates; they change.

## Options, margin and futures calculators

{{example 34-option-calculators}}

- **option**: the first run prices a 30 day call at 20% vol (Black-Scholes and the American binomial agree for a
  call with no dividend). The second gives the market price instead and gets the implied vol, 14.47%. The put shows
  the early exercise value: the American price is higher than the European.
- **payoff**: a bull call spread. Each leg is `buy|sell [count] call|put STRIKE PREMIUM`, or `buy|sell [shares] stock
  PRICE` for stock; separate legs with commas.
- **margin**: shorting 200 shares at $50 needs $15,000 (150% of the proceeds) and gets a margin call at $57.69.
- **futures**: a 5x short of 0.5 BTC-PERP at $90,000 is liquidated at $98,181.82, +9.09% away. A positive funding
  rate pays the shorts.

## The interactive menu

`ott util -i` (or `ott-utils -i`) shows a numbered menu. Pick a number or a name, answer each input (Enter takes the
default in brackets, or leaves an optional input out), read the answer, then press Enter for the menu or `q` to quit.

```console
$ ott-utils -i
ott-utils: the standalone utilities (no account, no data feed, no network)
   1  Average down  (OSA site average_down.php)
   2  Take profit and stop loss  (OSA site price_targets.php)
   ...
   6  Position size  (new)
   ...
pick a number or a name (q = quit): 6

Position size  (new)
  account size: 25000
  risk, % of the account [1]:
  entry price: 50
  stop price: 48
  100 for option contracts [1]:
  8 for crypto coins [0]:

Position size  (new)
  inputs: account 25000, risk 1, entry 50, stop 48, multiplier 1, decimals 0
  Side                    long (stop below the entry)
  Risk budget             $250.00 (1.00% of $25,000.00)
  Risk per unit           $2.00
  Size                    125 shares
  ...

Enter for the menu (q = quit): q
```

`ott-utils -i average_down` goes straight to one calculator and asks again after each answer.

## ott-utils on its own

`ott-utils` is the same code as `ott util`, built as its own small program with nothing else: no data folder, no
keys, no network. Copy it to any computer and run it.

```linux
cp /opt/ott/bin/ott-utils /media/usb/   # the RPM's and linux_install.sh's copy
/media/usb/ott-utils position_size --account 25000 --risk 1 --entry 50 --stop 48
```

```windows
Copy-Item "$env:LOCALAPPDATA\Programs\OTT\bin\ott-utils.exe" E:\
E:\ott-utils.exe position_size --account 25000 --risk 1 --entry 50 --stop 48
```

The install folder depends on how you installed OTT ([Install](install.html)); from a build, it is
`cpp/bin/ott-utils` (`ott-utils.exe` on Windows).

## Pitfalls

- **These are what-ifs.** The calculators know nothing about the market; they compute what you give them. A wrong
  stop gives a wrong size.
- **Quote lists.** Inputs with spaces (`--targets "54 58"`, `--legs "..."`, `--buys "..."`) need quotes in every
  shell.
- **Option prices are models.** The option calculator prices with a flat volatility; the market's prices include
  skew. Compare with `ott chain` and `ott price` ([Options](options.html)).
- **The wash sale dates** count calendar days. For the guard against your actual trades, use `ott tax wash`
  ([Taxes](taxes.html)).
