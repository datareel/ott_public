---
title: Review
description: Keep each scan's picks, label what they did on the bars, score every method beside your own trades, and replay a day - the learning loop.
group: Analysis
---
Review answers two questions: **how good were the methods' picks**, and **how well did you trade them**. OTT keeps
the picks a scan makes, labels each one on its bars once its window is over (did it reach a target or the stop?),
and scores every method beside your own round trips. Everything reads your data folder and the bar cache; labelling
asks the data sources only for the bars a finished pick needs.

> **Note:** Not financial advice. What past picks did is no promise of what the next ones will do.

## The learning loop

1. **Scan and keep the picks.** `ott scan sip --record` (or `cip`, `swing`, `long`). Run it as you normally would.
2. **Trade, and tag your trades.** `ott order buy NVDA 50 --tag sip` (virtual) or your broker. The tag says which
   method or idea the trade came from.
3. **Write down what you learned.** `ott journal note "..." --kind lesson`.
4. **Label the picks.** `ott review label` after the picks' windows are over (it is safe to run every day).
5. **Read the scoreboard.** `ott review scoreboard`: each method's hit rate and average R, your trades by tag, and the
   wins you missed.
6. **Replay a day** you want to understand: `ott replay DAY`.
7. **Compare yourself with the bots.** `ott compare`: your trades next to OSA's, OCA's and OOA's rule-based and AI
   cores, by strategy and period.

The manager can run the scans with `--record` on a schedule ([The manager and alerts](manager-and-alerts.html)), and
the scoreboard, replay, journal and trades windows show the same answers ([The windows](windows.html)).

## The commands

| Command | What it does |
|---|---|
| `ott scan sip\|cip\|swing\|long ... --record` | keep the scan's picks as it runs |
| `ott review record FILE\|- [--at TIME]` | keep the picks of a saved `ott scan ... --json` answer (`-` reads standard input) |
| `ott review picks [DAY\|all] [--days N] [--json]` | the kept picks with their outcome |
| `ott review label [DAY\|all] [--days N] [--cache-only] [--source NAME] [--json]` | label each finished pick on its bars |
| `ott review scoreboard [--days N \| --from D --to D] [--json]` | each method's results, your trades by tag, the missed wins |
| `ott review import-bars FILE` | put an `ott fetch bars --json` answer in the bar cache |
| `ott replay DAY [--rerun] [--json]` | the day again: picks, saved scan runs, journal, trades |
| `ott compare [--period day\|week\|month\|all] [--platform osa,oca,ooa,me] [--mode virtual,paper] [--json]` | your trades next to OSA's, OCA's and OOA's, by strategy and period |
| `ott journal note TEXT [--kind note\|lesson\|loss_review\|missed] [--symbol SYM] [--at TIME]` | a note kept with the journal |
| `ott journal [DAY\|all]`, `ott trades [DAY\|all]` | the journal and your round trips ([Virtual trading](virtual-trading.html)) |
| `ott journal export [DAY\|all] --csv FILE`, `ott trades export [DAY\|all] --csv FILE` | the same as CSV |

## Picks

A **pick** is one candidate of a scan with a plan: an entry, a stop and at least one target. Each pick is kept once
(its id is method, day, symbol and side) in `<data>/review/picks/<day>.jsonl`, so recording the same scan twice
does no harm.

| Method | Picks from | Entry | Stop | Targets | Fill window | Over at | Bars |
|---|---|---|---|---|---|---|---|
| sip (OSA's SIP) | the day list, the session list, the short list | Entry (shorts: Short_Entry) | Stop (Stop_Cover) | Target_1 / 2 (Cover_Target_1 / 2) | the session | 16:00 ET (after hours: 20:00) | 5 minute |
| cip (OCA's CIP) | the day trade list | Entry | Stop | Target_1 | 6 hours | 24 hours | 5 minute |
| swing (OSA's TAM) | each plan | the buy range's top | the closing stop | Sell 1 / Sell 2 | the buy-by day (else a week) | 6 weeks | daily |
| long (OSA's FAM) | each plan | the zone's top | the closing stop | Sell 1 / Sell 2 | the buy-by day (else a week) | 26 weeks | daily |

A SIP run for another day, or one recorded before or after the session, starts at the session's start. A daily plan
starts the day after it was picked. A pick with its stop on the wrong side of the entry, or with no first target, is
not kept. The swing and long answers carry no time of their own, so give `--at TIME` when you record a saved one.

## Outcome labels

`ott review label` labels each kept pick whose window is over, from the last two weeks unless you give a day, `all`
or `--days N`. Bars come from the bar cache first, then the data sources in order; `--cache-only` makes no request.
A pick is labelled once, in `<data>/review/labels/<day>.jsonl` (append only).

The walk over the bars, from the pick's time:

1. **The fill.** The first bar that trades through the entry (a long: its low at or under the entry, filled at the
   entry, or at the open when the bar opens under it; a short: the mirror). No fill by the window's end:
   **no_fill**.
2. **The stop is checked first.** A bar that touches both the stop and a target counts as the stop (**stop**; a gap
   through it exits at the open). The swing and long plans' stop is a close under it.
3. **Target 1 moves the stop to the fill** (break-even). Then target 2 (**t2**, out at target 2), or back to the
   fill (**t1**, out at target 1), or the window's end with target 1 reached (**t1**).
4. **Neither by the window's end: open**, marked at the last close.

**R** is the move from the fill to the exit divided by the planned risk, |entry - stop|. A stop is about -1R; a
target 2 twice as far as the stop is about +2R. **MFE** and **MAE** are the best and worst moves, in R, while the
pick was open: a big MFE on a stopped pick says the target was too far; a big MAE on a winner says the stop was
nearly hit.

## The scoreboard

`ott review scoreboard` groups the labelled picks by method, side and asset, with a total for each method and for
all.

| Column | Meaning |
|---|---|
| `picks` | picks kept in the period |
| `filled` | picks whose entry traded |
| `wait` | picks whose window is not over (or not labelled yet) |
| `t1`, `t2` | picks that reached target 1 or target 2 |
| `stop`, `open` | picks stopped out; picks still open at the window's end |
| `hit %` | a target before the stop, out of the filled picks |
| `avg R` | the average R of the filled picks |
| `MFE R`, `MAE R` | the average best and worst move in R |

Below it come **your closed trades by tag** over the same days, and the **missed wins**: picks that reached a target
on a day you opened no trade in that symbol. `--days N` or `--from D --to D` sets the period (the default is the last
two weeks).

## Replay

`ott replay DAY` puts a day back together: the day's picks and what they did, the saved scan runs (`--save` files
under `<data>/scans/sip/`, its inputs folders, `<data>/scans/cip/`), the journal (orders, fills, notes) and the
round trips. `--rerun` runs OSA's SIP again on each of the day's saved inputs folders and says how many of its picks
match the kept ones and how many are new, so a method change shows up as new picks on the same inputs. The replay
window draws the day on a clock you move.

## Compare with the automated platforms

OTT's main purpose is to give you the same tools the automated platforms use, so your trading can be compared with
their rule-based bots and AI traders. `ott compare` reads OSA's, OCA's and OOA's own virtual and paper trade logs on
the same computer (read only: OTT never writes in their data folders) and scores them next to your closed round
trips. Each row is one platform, core, mode and strategy in one period:

| Column | What it is |
|---|---|
| `period` | the day, the week (from its Monday), the month, or `total` for the whole range |
| `who` | `you/journal` (your OTT journal), `osa/CORE`, `oca/CORE`, `ooa/CORE`, with the mode (virtual or paper); each core by its code name (`public_name` in its `core.json`, or the `code_names` of the platform's `etc/ocacore_site.json`; the folder name only while it has none) |
| `strategy` | yours: the order's tag; OSA: `sip` or `sip short`; OCA: `spot`, `tam`, `fam`, `futures`, `winter SETUP`; OOA: the method that decided the trade |
| `trades`, `win %`, `net` | the closed trades, the share that made money, the net after fees |
| `avg win`, `avg loss`, `PF`, `expect` | the average win and loss, the profit factor (won over lost), the net per trade |
| `max DD` | the largest drop of the running net |

The last 30 days by week by default; `--period day|month|all`, `--days N` or `--from D --to D` change it, and
`--platform`, `--mode` and `--core` narrow it. The folders are `~/osa_data`, `~/oca_data` and `~/ooa_data` unless
`$OSA_DATA` (and so on) or `--osa-data DIR` say otherwise; a missing folder is a note, not an error. Tag your trades
the way you think about them (`--tag gap`, `--tag swing`) and the comparison reads by strategy. The **Compare** page
of the scoreboard window shows the same table.

> **Note:** A virtual or paper result leaves out what a real fill would cost (slippage, partial fills, borrow). Compare
> like with like: your virtual trades with the bots' virtual books.

## A review, start to end

This example keeps three SIP picks on two days, loads the synthetic quotes as 5 minute bars into the bar cache,
labels the picks, places a few tagged virtual trades with a lesson note, then reads the scoreboard and replays the
last day. The picks are hand-written `ott_scan_sip/1` answers (a real `ott scan sip --json` answer has many more
fields); `--now` labels as of a fixed moment so the output never changes.

{{example 31-review}}

What it shows:

- The 12/08 long filled at the open and ran to target 2 (+3.74R). No SPY trade was opened that day, so it is a
  **missed win**.
- The 12/09 long never traded down to its entry: **no_fill**. It counts as a pick but not as filled.
- The 12/09 short filled, reached target 1, and was out at target 1 at the window's end (+2.52R).
- Your trades: the `gap` trade and the `sip` short, each with its net after fees.

## Notes and exports

Write a note when something happens, not at the end of the week:

```console
$ ott journal note "stopped out; the entry was 2% above VWAP" --kind loss_review --symbol NVDA
$ ott journal note "CIP had DOGE at 09:00, I was away" --kind missed --symbol DOGE-USD
```

The journal (text and `--json`), its CSV export and the replay show the notes in time order, in
`<data>/review/notes.jsonl`. For a spreadsheet:

```console
$ ott journal export all --csv journal.csv
$ ott trades export all --csv trips.csv
```

The journal CSV has time, event, symbol, intent, qty, price, fee, realized, order id, tag, kind and text. The trades
CSV has each round trip's opened, closed, symbol, kind, direction, tag, size, entry, exit, gross, fees, net, fills,
minutes and whether it is still open.

## Pitfalls

- **Record before you look.** Keep every pick with `--record`, not only the ones you liked, or the scoreboard flatters
  the method.
- **Tag every trade.** Untagged trades still count, but the scoreboard cannot tell which method they came from.
- **Labels need bars.** A pick whose bars no source has (an old 5 minute window, a delisted stock) stays unlabelled
  and is reported as failed. Run `ott review label` within a few days; the free sources keep about 7 days of 1 minute
  bars and more of 5 minute bars.
- **Small samples lie.** A method with ten picks and a 70% hit rate is not yet a 70% method.
