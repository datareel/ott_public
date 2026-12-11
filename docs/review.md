# Review and learning

Phase 4 (PLAN section 6): what each method's picks did, scored, beside what you did. Everything here reads the data
folder and the bar cache; labelling asks the data sources only for the bars a finished pick needs (read only, at
each source's polite rate). Not financial advice: what past picks did is no promise of what the next ones will do.

| Tool | Command | Window |
|---|---|---|
| Journal: fills, refusals, notes, lessons, loss reviews, missed trades | `ott journal DAY`, `ott journal note ...` | ott_journal |
| Trades: round trips and what works | `ott trades DAY` | ott_trades |
| Trader flow | `ott journal all --json` | ott_flow |
| Picks kept for scoring | `ott scan ... --record`, `ott review record FILE` | |
| Outcome labels | `ott review label` | ott_scoreboard (Label now) |
| Scoreboard | `ott review scoreboard` | ott_scoreboard |
| Replay | `ott replay DAY [--rerun]` | ott_replay |
| Compare: you next to OSA, OCA and OOA | `ott compare` | ott_scoreboard (Show: Compare) |
| Export | `ott journal export --csv FILE`, `ott trades export --csv FILE` | |

## Picks

A pick is one candidate of a scan with a plan. `--record` on `ott scan sip|cip|swing|long` keeps them (with `--json`
or not), and `ott review record FILE|-` keeps those of a saved `--json` answer (`--at TIME` for an answer with no time
of its own: the swing and long answers). Each pick is kept once (its id: method|day|symbol|side), in
`<data>/review/picks/<day>.jsonl`.

| Method | From the answer | Entry | Stop | Targets | Fill window | Over at | Bars |
|---|---|---|---|---|---|---|---|
| sip (OSA's SIP) | the day list, the session list, the short list | Entry (Short_Entry) | Stop (Stop_Cover) | Target_1 / 2 (Cover_Target_1 / 2) | the session | 16:00 ET (after hours: 20:00) | 5m |
| cip (OCA's CIP) | the day trade list | Entry | Stop | Target_1 | 6 hours | 24 hours | 5m |
| swing (OSA's TAM) | each pick's plan | the zone's top (entry_high) | the closing stop | Sell 1 / Sell 2 | the buy-by day (else a week) | 6 weeks | 1d |
| long (OSA's FAM) | each pick's plan | the zone's top | the closing stop | Sell 1 / Sell 2 | the buy-by day (else a week) | 26 weeks | 1d |

A SIP run for another day (or one recorded before the session or after it) starts at the session's start; a pick
whose stop is on the wrong side of its entry, or with no first target, is not kept. A daily plan starts the day after
it was picked.

## Outcome labels

`ott review label [DAY|all] [--days N] [--cache-only] [--source NAME]` labels each kept pick whose window is over (two
weeks back by default), on its bars from the bar cache and then the sources in order (`--cache-only`: the cache
alone, no request; `ott review import-bars FILE` puts an `ott fetch bars --json` answer in the cache). A pick is
labelled once: `<data>/review/labels/<day>.jsonl`, append only.

The walk over the bars, from the pick's time:

1. The fill: the first bar that trades through the entry (a long: its low at or under the entry, filled at the entry,
   or at the open when the bar opens under it; a short: the mirror). None by the fill window's end: **no_fill**.
2. From the fill bar on, the stop is checked first: a bar that touches the stop and a target counts as the stop
   (**stop**; a gap through it exits at the open). The hold plans' stop is a close under it.
3. Target 1 reached moves the stop to the fill (break-even). Then target 2 (**t2**, out at target 2), or back to the
   fill (**t1**, out at target 1), or the window's end with target 1 reached (**t1**).
4. The window's end with neither: **open**, marked at the last close.

R is the move from the fill to the exit over the planned risk |entry - stop|, so a stop is about -1R; MFE and MAE are
the best and worst moves in R while it was open.

    $ ott review label all
      sip ALFA long: t2 +3.12R
      sip BRVO long: stop -1.00R
      sip CHRL short: no_fill
    labelled 3, waiting 1, failed 0

## Scoreboard

`ott review scoreboard [--days N | --from D --to D] [--json]` (`ott_scoreboard/1`): by method, side and asset, then a
total per method and in all: the picks, how many filled, are still waiting, reached target 1 or 2, were stopped,
ended open or never filled; the hit rate (a target before the stop, of the filled), the average and summed R, the
average MFE and MAE. Beside it, your closed round trips over the same days by tag, and the **missed wins**: picks
that reached a target while no trade in that symbol was opened that day.

    $ ott review scoreboard
    method side  asset   picks filled   wait   t1   t2  stop  open    hit %    avg R    MFE R    MAE R
    sip    long  stock       2      2      0    0    1     1     0     50.0     1.06     1.69    -0.70
    sip    short stock       1      0      0    0    0     0     0      0.0     0.00     0.00     0.00
    sip    all   all         3      2      0    0    1     1     0     50.0     1.06     1.69    -0.70

## Compare

`ott compare [DAY|all] [--days N | --from D --to D] [--period day|week|month|all] [--platform osa,oca,ooa,me]
[--mode virtual,paper] [--core LIST] [--json]` (`ott_compare/1`, `cpp/ott_review/compare.h`): OTT's main purpose is
to give a person the same tools the automated platforms use and to compare the person's trading with their
rule-based and AI cores. This scores your closed round trips (the OTT journal, strategy = the order's tag) next to the
closed trades in OSA's, OCA's and OOA's own logs, by platform, core, mode, strategy and period (week by default, the
last 30 days by default), with the numbers of `ott trades`: trades, win rate, net, average win and loss, profit
factor, expectancy and the largest drawdown; then the whole range per core and per platform.

The logs are read only (no lock, no database, no write): the data folders come from `--osa-data` / `$OSA_DATA` /
`~/osa_data` (and the same for OCA and OOA; `none` skips one). Every core is referenced by its code name
(`public_name` in its `cores/CORE/core.json`, else the `code_names` map of the platform's `etc/ocacore_site.json`, as
OSA keeps them); a core with none yet shows its folder name. The JSON's `core` is the
code name and `folder` the folder name; `--core` takes either.

| Platform | Log | Mode | Strategy |
|---|---|---|---|
| OSA | `trading/webull/paper/DAY.jsonl` (core public), `cores/CORE/trading/webull/virtual/DAY[_short].jsonl` | paper, virtual | sip, sip short |
| OCA | `trading/coinbase/BOOK/DAY.jsonl` (core public), `cores/CORE/trading/coinbase/BOOK/DAY.jsonl` | virtual | spot, tam, fam, futures, winter SETUP |
| OOA | `cores/CORE/journal.jsonl` | virtual | the decision's method |
| you | the OTT journal | virtual | the order's tag |

OSA's and OCA's order logs carry each order's cumulative fill: a fill is the change since the last status, priced by
the change of the filled value, and the round trip's P/L is by average cost (OSA's logs carry no fees). OCA's futures
trades take the closing P/L the log gives less both fees; its winter trades the net the log gives. OOA's trades take
the realized P/L of its journal less every fee: a combo's legs are one trade (an iron condor is one), and a leg
closed on its own, expired worthless, exercised, assigned or cash settled closes into the trade that opened it (the
shares an exercise or assignment makes are not followed; a note says so). A trade counts on the day it closed; a position still open is counted in the
sources, not in the scores. Your broker paper fills are not in the journal yet, so the person's side is the virtual
account.

    $ ott compare all --period week
    period     who                                strategy           trades  win %          net    avg win   avg loss     PF     expect     max DD
    2026-12-07 osa/public paper                   sip                     1  100.0       $50.00     $50.00      $0.00   0.00     $50.00      $0.00
    2026-12-07 ooa/kestrel virtual                puts                    1    0.0      -$51.30      $0.00    -$51.30   0.00    -$51.30    -$51.30

    The whole range:
    total      osa                                (all)                   1  100.0       $50.00     $50.00      $0.00   0.00     $50.00      $0.00
    total      osa/public paper                   (all)                   1  100.0       $50.00     $50.00      $0.00   0.00     $50.00      $0.00
    total      ooa                                (all)                   1    0.0      -$51.30      $0.00    -$51.30   0.00    -$51.30    -$51.30
    total      ooa/kestrel virtual                (all)                   1    0.0      -$51.30      $0.00    -$51.30   0.00    -$51.30    -$51.30

(the made-up logs of the CLI tests: an OSA paper round trip and an OOA core with the code name kestrel)

Not financial advice: past trades, virtual or paper, are no promise of the next ones.

## Replay

`ott replay DAY [--rerun] [--json]` (`ott_replay/1`): the day's picks and what they did, the saved scan runs of the
day (`<data>/scans/sip/`, its inputs folders, `<data>/scans/cip/`), the journal (fills, orders, notes) and the
round trips. `--rerun` runs OSA's SIP again on each of the day's saved inputs folders (`ott scan sip --save` keeps
them) and says how many of its picks are the kept ones and how many are new: a method change shows up as new picks
on the same inputs. The replay window draws the day on a clock you move.

## Notes

`ott journal note TEXT [--kind note|lesson|loss_review|missed] [--symbol SYM] [--at TIME]` keeps a note in
`<data>/review/notes.jsonl`; the journal (text and `--json`), its export and the replay show them in time order.

## Export

`ott journal export [DAY|all] --csv FILE`: time, event, symbol, intent, qty, price, fee, realized, order id, tag,
kind, text. `ott trades export [DAY|all] --csv FILE`: each round trip's opened, closed, symbol, kind, direction, tag,
size, entry, exit, gross, fees, net, fills, minutes, open.

## Tests

`cpp/ott_review/tests/test_review.cpp` (the picks of each scan schema, every label case on made-up bars, the
scoreboard, the compare on made-up OSA, OCA and OOA logs), the review section of `automate/tests/run_ott_cli_tests.sh` and its PowerShell twin (record, cached bars,
labels, scoreboard, replay, notes, exports, the data folder guard), and the scoreboard and replay window snapshots.
