# The ott command line

`ott` is one program with a subcommand per task. `ott order` trades **virtual only**: orders fill in OOA's engine
against the quotes in the store, with realistic fills (buys at the ask, sells at the bid, size caps, fees). `--mode paper`
and `--mode live` are refused there: broker paper and live orders go through `ott broker order` (docs/brokers.md).

## The data folder

Every command takes `--data-dir DIR`; without it the folder is `$OTT_DATA`, else `~/ott_data`. OTT never writes
inside a folder named `osa_data`, `oca_data` or `ooa_data` (the command stops with an error).

| Path | What it holds |
|---|---|
| `<data>/store/` | the quote store (DataReel 7.5, OOA's format), filled by `ott data import` |
| `<data>/virtual/account.json` | the virtual account's settings: starting cash, cash or margin, fees |
| `<data>/virtual/orders.csv` | every order entered, in time order (OOA's orders script format) |
| `<data>/virtual/cancels.csv` | every cancel request (`time,order_id`) |
| `<data>/virtual/journal.jsonl` | the books (OOA's journal: one JSON object a line), rebuilt from the store and the orders on every command that reads the account |
| `<data>/virtual/crypto_orders.csv` | the crypto account's orders (`time,id,action,symbol,qty,limit,leverage,tif,tag`) |
| `<data>/virtual/crypto_cancels.csv` | the crypto account's cancels (`time,id`) |
| `<data>/virtual/crypto_journal.jsonl` | the crypto account's books, rebuilt the same way |
| `<data>/borrow.csv` | the borrow table for short stock (`symbol,status,annual_rate`; `ott borrow`) |
| `<data>/alerts.csv` | price alerts |
| `<data>/sources/` | the data sources' settings changes (`NAME.json`) and fallback order (`order.json`) |
| `<data>/cache/bars/` | the bar cache (DataReel 7.5): every bar `ott fetch bars` was answered |
| `<data>/keys/` | the API key database (`ott keys`) |
| `<data>/watchlist.txt` | the watch list the data jobs fetch bars for (one symbol a line, `#` comments) |
| `<data>/ref/`, `<data>/jobs/` | the standalone data jobs' files and state (`ott jobs`) |

`--db DIR` reads quotes from another store in place of `<data>/store` (read only).

The books are never edited by hand: `journal.jsonl` is a replay of the store with `orders.csv` and `cancels.csv`, so
the same inputs give the same journal byte for byte. The account stands at "now", the later of the store's last
record and the last order; a replay never runs past it (no future expiries).

**TIME** (for `--at`): Eastern `2026-12-08T09:30:00`, UTC `...Z`, a date, or integer ns. The default is the store's
last record time.

## Commands

| Command | What it does |
|---|---|
| `ott quote SYMBOL...` | the last quote of each stock, crypto pair (`BTC-USD`) or OCC option, at `--at` |
| `ott chart SYMBOL [--1m\|--5m\|--15m\|--30m\|--1h\|--4h\|--1d \| --interval 5m] [--bars N] [--height H] [--at TIME] [--json]` | OHLC bars from the store as a text chart (default 5m, 60 bars): `\|` the bar's range, `o` its close; `--json`: the bars as `fetch bars --json` gives them (`ott_bars/1`, the volume the number of prints) |
| `ott screen gainers\|losers [--limit N] [--min-price P]` | every underlying's last print against its previous close (or the day's first print when there is no earlier day) |
| `ott chain TICKER [--exp YYYY-MM-DD] [--rate R]` | the option chain by expiry and strike, with IV and delta (Black-Scholes on the mid) |
| `ott price OCC [--spot S] [--vol V] [--rate R] [--yield Q]` | Black-Scholes and binomial (Leisen-Reimer, American when the contract is) price and Greeks; spot and vol from the store unless given |
| `ott order buy\|sell\|short\|cover SYMBOL QTY [--limit P] [--stop P] [--tif DAY\|GTC] [--tag T] [--at TIME] [--yes]` | preview the order, ask to confirm, then enter it and replay the account; `--preview` shows the preview only (nothing placed; with `--json`: the preview as JSON, `ott_preview/1`, with the payoff curve for options and combos: the order ticket window) |
| `ott order short TICKER QTY [--limit P] [--locate]` | a short stock sale: the borrow table, `--locate` for a hard-to-borrow name, SSR (below) |
| `ott order combo LEGS QTY [--limit NET] [--tif DAY\|GTC]` | a multi-leg option order: LEGS `'BTO:OCC*1\|STO:OCC*1'` (2 to 4 legs, intents BTO STO BTC STC, ratio 1 to 100); NET a combo: debit > 0, credit < 0, none: market |
| `ott order buy\|sell\|short\|cover PAIR-OR-FUTURE QTY [--limit P] [--leverage N] [--tif GTC\|IOC]` | a crypto order (below): `BTC-USD` 0.25, `BTC-PERP`, `BTC-20261226` |
| `ott order cancel ID [--yes]` | cancel a working order (after a confirmation); a crypto order: `cancel C3` |
| `ott order list [--json]` | every order with its state, fills and reason (stock and option orders `#N`, crypto `CN`) |
| `ott positions [--json]` (or `ott account`) | the account (cash, buying power, equity, P&L) and the open positions with their marks; then the crypto account when it has orders |
| `ott account init [--cash N] [--type cash\|margin\|portfolio] [--per-contract P] [--per-share P] [--borrow-rate R] [--crypto-cash N] [--reset]` | the virtual accounts' settings; `--borrow-rate` the general annual borrow rate (0.03 = 3%), `--crypto-cash` the crypto account's starting cash; `--reset` moves both old accounts to `virtual/reset_<date>_<time>/` and starts over |
| `ott borrow [list]`, `ott borrow set TICKER etb\|htb\|none [--rate R]`, `ott borrow rm TICKER` | the borrow table (below) |
| `ott keys init\|list\|set NAME\|rm NAME\|check [NAME...]\|info\|path` | the API key database (below) |
| `ott sources list\|show NAME\|order [CAP] [--set A,B\|--reset]\|test [NAME...]` | the data sources, their settings and fallback order, a live check (docs/data_sources.md) |
| `ott fetch bars SYMBOL [--interval 1d] [--days N\|--from D --to D] [--source NAME] [--refresh] [--no-cache] [--format csv \| --json]` | bars from the sources in order, through the bar cache (`--source cache`: the cache alone, nothing is asked; every command that reads bars takes it) (`--json`: `ott_bars/1`, each bar `[time, open, high, low, close, volume]`, time in seconds UTC); the other `fetch` tables take `--json` too (`ott_table/1`: columns and rows) |
| `ott feed run [--pairs P1,P2] [--stocks S1,S2] [--options U1,U2] [--option-every S] [--option-source NAME] [--every S] [--seconds N] [--print] [--no-store] [--alpaca-url URL]`, `ott feed status [--json]` | the real time feeds (Coinbase's ticker, Alpaca's IEX stream, the option chain poll) into the quote store: `--every` the store write gap (5 s), `--option-every` the chain poll (60 s, never under 15), `--alpaca-url` another Alpaca stream (default the IEX one) (docs/data_sources.md "Real time feeds") |
| `ott fetch symbols\|filings SYM\|short-volume\|rates\|series ID\|earnings [--source fmp\|alphavantage]` | the other data: listed symbols, SEC filings, FINRA short volume, Treasury yields, FRED series, earnings dates |
| `ott jobs list\|run NAME...\|run all\|due` | the standalone data jobs (OTT_STANDALONE=1 only; docs/data_sources.md) |
| `ott technicals SYMBOL [--interval 1h] [--days N] [--bars 5] [--source NAME]` | OCA's CIP indicators on the symbol's bars (docs/scans.md) |
| `ott cip PAIR [--json]` | OCA's coins in play for one pair: score, direction, plan, reasons (docs/scans.md) |
| `ott scan cip [PAIR ...] [--candidates N] [--no-book] [--source NAME] [--save] [--top N] [--json]` | OCA's whole coins in play run: the day trade top 10, every analyzed coin best first (long and short), the gainers; `--save`: OCA's report files to `<data>/scans/cip/<stamp>/` (docs/scans.md) |
| `ott news [SYMBOL ...] [--hours N] [--limit N] [--hot] [--all] [--source NAME] [--json]` | the latest headlines about each stock (no symbol: the watch list and holdings) rated by OSA's news rules (explode, up_lot, up_little, down_little, down_lot, dumped; the rule, its confidence, the catalyst tags) and OSA's hot list test (`--hot`: only what passes) (docs/scans.md) |
| `ott options SYMBOL [--days N] [--expiries N] [--strikes N] [--chain] [--source NAME] [--json]` | OOA's options plan: the flow read and who is buying, the history and today's session, short interest, the near-the-money chain with IV and delta, the lean from every signal and defined risk ideas priced at the bid / ask; read only, nothing is ordered (docs/scans.md) |
| `ott patterns SYMBOL [--day D --at HH:MM] [--tf 1m,5m,15m] [--lookback N \| --all] [--patterns-dir DIR] [--general-rules] [--no-daily] [--json]` | OSA's candlestick and chart patterns on the day's 1, 5 and 15 minute bars and the daily bars, each with its stop, target and back test verdict (EDGE / NEUTRAL / UNTESTED, from an osa_prod patterns folder), and OSA's candle checks (docs/scans.md) |
| `ott cone SYMBOL [--buy P] [--t1 P] [--stop P] [--atr-pct N] [--model F [--calibration F]] [--day D --at HH:MM] [--json]` | OSA's SIP forecast cone: the price range 5 to 60 minutes out from the last closed 5 minute bar, the odds it is higher, the worst dip to expect; with an osa_prod fitted model, the odds Sell 1 comes before the stop (docs/scans.md) |
| `ott plan SYMBOL [--source NAME] [--json]` | one stock: OSA's day trade view (the SIP run on it) and its swing plan (TAM); for a coin, `ott cip PAIR` |
| `ott scan swing [TICKER ...] [--pool N] [--source NAME] [--top N] [--json]` | OSA's TAM swing trade model: the swing plans (buy range and buy-by date, average-down levels, stop, sell points with dates, warnings) for the BUY / PULLBACK stocks, and every stock's score and why it has no plan; with no tickers, TAM's pool from the Nasdaq screen (docs/scans.md) |
| `ott scan long [TICKER ...] [--pool N] [--source NAME] [--top N] [--no-elite] [--refresh] [--json]` | OSA's FAM long hold model: the long hold plans (accumulation zone and buy-by date, average-down levels, weekly-close stop, sell points with dates, warnings) for the BUY / ACCUMULATE companies, and every stock's score and why it has no plan; the company fundamentals cached 72 hours in `<data>/cache/fam/fundamentals/`; with no tickers, FAM's pool from the Nasdaq screen (docs/scans.md) |
| `ott scan sip [TICKER ...] [--candidates N] [--gainers N] [--source NAME]`, `ott scan sip --inputs DIR` (`[--save] [--top N] [--json]`) | OSA's whole stocks in play run: on OSA's free Nasdaq screen (no tickers), on the named stocks (the inputs gathered from OTT's bars into `<data>/scans/sip/inputs/<stamp>/`), or on a run inputs folder (meta.json with the settings, universe.csv, gainers.csv, bars.jsonl, news_hot.json, picks.json, ...; the folder OSA's osa_sip_inputs writes): the day trade list, this session's list, the short day trade list, every scored stock best first; `--save`: OSA's stage and report files to `<data>/scans/sip/<day>_<phase>/` (docs/scans.md) |
| `ott fetch products [--quote USD]\|book PAIR\|fear-greed` | Coinbase's market snapshot, a pair's order book summary, the Fear & Greed index, as OCA's client reads them |
| `ott tax import\|lots\|report\|estimate\|harvest\|wash\|methods\|8949\|profile` | the tax tools: lots and gains, wash sales, the year's estimate, the positions to sell or trim for a loss, the wash sale guard, Form 8949 rows (docs/tax.md) |
| `ott tax import-chase FILE.csv --account chase\|chase_ira [--ira]` | a J.P. Morgan Self-Directed Investing (Chase) activity CSV into trades.csv, or its realized gain / loss CSV into realized.csv (that account's sales then come from the file) |
| `ott tax pnl [--by-account] [--csv FILE]` | realized this year and unrealized now, by ticker (options under their stock), every taxable account together |
| `ott tax harvest --rank eps [--target-net -3000] [--eps FILE\|--eps-value\|--fetch-eps]` | sell or trim from the weakest EPS until the year's net realized reaches the target; wash sale windows (IRA buys: permanent), the cash raised, the year-end trade date |
| `ott broker watchlist BROKER --name NAME --symbols A,B,... [--yes]` | a watch list in the broker's app (Webull): made when none has the name, else the symbols are added; never an order; with no --yes it only shows what it would do; needs the broker's switch on, like every live call |
| `ott broker fills\|pnl BROKER [--from D] [--out FILE\|--csv FILE]` | a broker's filled orders (Webull) as trades.csv rows, and P&L by ticker from them (FIFO, options under their stock, opening lots from the positions held) |
| `ott manager start\|stop\|status\|ensure\|run\|run-now JOB\|pause JOB\|resume JOB\|reload\|test\|jobs\|init\|service` | the process manager: screener movers, price alerts, news, positions, earnings, wash sale windows and the scans on a schedule, alerts to the desktop, Pushover, ntfy, e-mail and text (docs/manager.md) |
| `ott alerts list\|follow\|rules [--json]\|mute WHAT\|unmute WHAT\|test` | the manager's event log and alert rules (docs/manager.md) |
| `ott alerts rule set NAME [--channels C1,C2] [--min-priority P] [--kinds K1,K2] [--symbols S1,S2] [--cooldown M\|default] [--enabled yes\|no]`, `rule enable\|disable\|rm NAME` | add or change a rule (a new one needs `--channels`; the options given change, the rest stay), turn it on or off, remove it; alerts.json is checked before it is saved and the running manager reads it again |
| `ott watch gainers [--crypto]\|prices\|news\|positions\|earnings\|wash\|halts\|options [--symbol S] [--events FILE]` | one of the manager's watchers by hand (without `--events` it prints what it finds) |
| `ott watchlist [--list NAME] [--quotes] [--json]`, `watchlist add\|rm SYMBOL... [--list NAME]`, `watchlist lists`, `watchlist delete --list NAME` | the watch lists: `default` is `<data>/watchlist.txt` (the one the manager's watchers and `ott news` read), the others `<data>/watchlists/NAME.txt`; `--quotes` reads each symbol's last daily close, change and volume (read only) |
| `ott fetch news SYMBOL [--source yahoo_news\|finnhub\|tiingo\|massive\|alphavantage]` | a stock's latest headlines (Yahoo Finance RSS, free; the others keyed) |
| `ott fetch chain SYMBOL [--expiry D] [--source yfinance\|cboe]` | an option chain: bid, ask, last, volume, open interest, IV (Cboe adds the greeks; off by default) |
| `ott fetch short-interest SYMBOL [--from D]` / `--date SETTLEMENT_DATE` | FINRA's consolidated short interest: shares short, the change, days to cover (twice a month) |
| `ott fetch facts SYMBOL [--concept Revenues]` | SEC XBRL company facts: each concept's latest value, or one concept's history |
| `ott fetch coins [--top N] [--vs usd]` | CoinGecko coin markets: price, 24 h change, volume, market cap, ATH |
| `ott fetch fomc\|bea-calendar\|census-calendar` | the FOMC meetings and minutes, BEA's and the Census Bureau's release schedules (day, time ET, importance) |
| `ott fetch bls ID [--from YYYY --to YYYY]` / `bea TABLE [--frequency Q] [--year LAST5]` / `census DATASET [--category C] [--data-type T] [--adjusted yes]` | BLS series (free), BEA NIPA tables (key `bea`), Census time series (key `census`) |
| `ott fetch rss --feed nasdaq_halts\|sec_press\|fed_press\|prnewswire` / `--url URL [--symbol S]` / `halts` | exchange and company RSS / Atom feeds as headlines; `halts`: Nasdaq's trade halts and resumptions |
| `ott util --list`, `ott util NAME [--INPUT VALUE ...] [--tsv]` | the standalone utilities (below); no data folder needed. `ott-utils` is the same as its own program |
| `ott journal [today\|YYYY-MM-DD\|all] [--events all] [--json]` | the journal's orders, fills, cancels, settlements and borrow fees for a day, with the crypto journal's events (named `crypto_...`) in time order (`--events all` adds snapshots) |
| `ott settings [list]\|show NAME [--at STAMP]\|set NAME --file FILE\|history NAME\|diff NAME STAMP\|restore NAME STAMP [--json]` | the settings files (account, manager, alerts, watch, tax_profile, sources, watchlist, borrow, launcher): each checked by the loader that reads it before it is saved, the version before kept in `<data>/settings_history/NAME/` (Eastern time stamps), restore puts one back |
| `ott trades [today\|YYYY-MM-DD\|all] [--json]` | the round trips (flat to flat; the net after every fee) and what works: win rate, average win and loss, profit factor, the worst drawdown, net by day, symbol, instrument, direction, hour and tag (cpp/ott_review) |
| `ott journal note TEXT [--kind note\|lesson\|loss_review\|missed] [--symbol SYM] [--at TIME]` | a note kept with the journal (`<data>/review/notes.jsonl`); the journal, its export and the replay show it |
| `ott journal export [DAY\|all] --csv FILE`, `ott trades export [DAY\|all] --csv FILE` | the journal or the round trips as CSV |
| `ott broker list\|account\|positions\|orders BROKER [--mode paper\|live] [--json]` | the broker accounts (Alpaca, Schwab, Webull, Coinbase): reads; a live broker is sent nothing while its live switches are off (docs/brokers.md) |
| `ott broker order BROKER --symbol S --side buy\|sell --qty N [--limit P] [--risk-stop P] [--preview\|--yes]` | an order behind the switch and the risk gate; also `cancel`, `replace`, `enable`, `disable`, `risk`, `log`, `halt` (the kill switch: every switch off at once); `--recorded FILE` answers from recorded answers |
| `ott review record FILE\|- [--at TIME]` | keep the picks of an `ott scan ... --json` answer for the scoreboard (`ott scan ... --record` does it as it runs; docs/review.md) |
| `ott review picks [DAY\|all] [--days N] [--json]` | the kept picks with their outcome labels |
| `ott review label [DAY\|all] [--days N] [--cache-only] [--source NAME] [--now TIME] [--json]` | label each finished pick on its bars: t2, t1, stop, open or no_fill, R, MFE, MAE; `--now` labels as of that time (the examples and tests: a fixed answer) |
| `ott review scoreboard [--days N\|--from D --to D] [--json]` | each method's hit rate and average R by side and asset, the missed wins, your trades by tag |
| `ott compare [DAY\|all] [--days N\|--from D --to D] [--period day\|week\|month\|all] [--platform osa,oca,ooa,me] [--mode virtual,paper] [--core NAME,...] [--osa-data DIR] [--oca-data DIR] [--ooa-data DIR] [--json]` | your closed trades next to OSA's, OCA's and OOA's virtual and paper trades (their logs read only), by platform, core, mode, strategy and period (docs/review.md) |
| `ott review import-bars FILE` | put an `ott fetch bars --json` answer in the bar cache |
| `ott replay DAY [--rerun] [--json]` | the day again: its picks and what they did, the saved scan runs, the journal, the trades (`--rerun`: OSA's SIP on the saved inputs) |
| `ott alert add SYMBOL --above P\|--below P` | a price alert; `alert list`, `alert rm ID`, `alert check [--at TIME]` (an alert fires once) |
| `ott data synth --out FILE.csv [--underlying SYN --spot 100 --vol 0.3 --days 5 --seed 1 --start DATE --expiries D,D --strikes K,K]` | seeded synthetic quotes (test data, not market data) |
| `ott data import --csv FILE [--db DIR]` | import a quotes CSV into the store; `ott data span`: the store's first and last time |
| `ott docs [--path]` | open the bundled manual (docs/html/index.html, installed with every package) in the browser; `--path` only prints where it is. Online: https://ocacore.com/tools/docs/ |
| `ott version`, `ott help` | the version (version.txt) and a short usage |

Exit codes: 0 success, 1 a usage or data error (or an order the engine would reject), 2 a replay saw an invariant
violation, 3 an order or cancel was not confirmed.

## Orders

Stocks and options trade in the virtual account on OOA's engine; crypto trades in its own virtual crypto account
(a Coinbase account is separate from a stock broker's), below.

| Action | Stocks | Options |
|---|---|---|
| `buy` | buy shares (BTO; BTC when the position is short, up to its size) | BTO (BTC when short) |
| `sell` | sell what is held (STC), never more than the long position | STC |
| `short` | sell short (STO); the position must not be long; the short rules below | STO (cash account: covered calls, cash-secured puts) |
| `cover` | buy to cover (BTC), never more than the short position | BTC |

- Market or `--limit P`; `--stop P` (with `--limit`: stop limit) for options only in phase 1.
- `--tif DAY` (the default; expires at the 4:00 PM ET close) or `GTC`.
- Every order is previewed first (the estimated fill, fees, the cash change, buying power before and after). An order
  the engine would reject is not entered. Without `--yes`, `ott` asks `[y/N]` on the terminal; with no terminal and no
  `--yes`, nothing is entered (exit 3).
- An order's time is `--at`, else just after the later of the store's last record and the last order; orders keep
  time order, and an order's number is its line in `orders.csv`.
- Shares and contracts are whole units.

### Short stock

- **Margin account.** A cash account refuses a short; `ott account init --type margin`. The engine holds Reg T's
  150%: the proceeds plus 50%, and checks maintenance at each close.
- **Borrow table** (`<data>/borrow.csv`, `ott borrow`): `etb` easy to borrow (the general rate, `--borrow-rate`,
  3% a year unless set, or the symbol's own rate), `htb` hard to borrow (its own rate; the order needs `--locate`, your
  acknowledgement of the locate and the fee), `none` (no shares: the short is refused). A symbol not in the table is
  `etb`.
- **Borrow fee.** At each close every short position held over night pays |shares| x the close mark x the annual rate
  x days / 360 (a Friday close pays three days): a `borrow_fee` journal event and a fee in the account. The replay
  charges the rates in the table now (the table keeps no history).
- **SSR (rule 201).** When a print is 10% or more below the previous close, the restriction holds for the rest of that
  day and all of the next trading day: no market short, and a short limit must be above the bid.

### Option combos

`ott order combo 'BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1' 1 --limit 3.00` enters OOA's COMBO order: all
legs fill together at the net (buys at the ask, sells at the bid), the limit is the net a combo (debit > 0, credit
< 0). Two to four legs; each leg's ratio times QTY is its contracts.

### Crypto

The virtual crypto account (its own cash, `--crypto-cash`, $100,000 unless set) is a replay of the store's crypto
prints with `crypto_orders.csv`, like the stock account. Order numbers are `C1`, `C2`, ...

| Symbol | What it trades |
|---|---|
| `BTC-USD` | spot: fractional coins to 8 decimals (`0.25`, `0.00012345`); buy needs the cash, sell needs the coins; no spot short (trade the future) |
| `BTC-PERP` | the perpetual future: long (`buy`, reduce with `sell`) or short (`short`, reduce with `cover`) with `--leverage N` (1 to 20) |
| `BTC-20261226` | a dated future: cash settled at the mark at 4:00 PM ET on that date |

- Fills: market buys at the ask and sells at the bid (no quote: the last print +/- max(0.01, 0.05%)); a limit fills
  when the ask (buy) / bid (sell) reaches it. Spot fees: 0.6% taker (filled at entry), 0.4% maker (a resting limit
  filled later); futures 0.05%. `--tif GTC` (the default) or `IOC` (a limit that does not fill at once is cancelled).
- A future's mark is its own print in the store, else its coin's spot pair (BTC-PERP and BTC-20261226 follow BTC-USD).
- Isolated margin: initial margin = notional / leverage, taken from cash into the position; maintenance rate =
  0.5 / leverage. Liquidation price: long (entry x qty - margin) / (qty x (1 - m)), short (entry x qty + margin) /
  (qty x (1 + m)). When the mark reaches it the position closes there and the margin left is the liquidation fee.
- Funding: perpetuals pay every 8 hours (00:00, 08:00, 16:00 UTC), qty x mark x 0.01% (longs pay shorts when the rate
  is positive), from the position's margin; the liquidation price moves with it.
- Adding to a future keeps its leverage (an order at another leverage is refused).

## Keys

`ott keys` keeps the broker and data source keys in an Encrypted Password Database (EPDB) file, opened only through
EPDB's `epdb_auth_tool` (installed with the EPDB RPM, or `--epdb-auth-tool PATH`). The shared node's keys stay in
drsecrets; this database is for OTT on its own. OTT never prints, logs or writes a key's value. Every key is
encrypted (OTT ships no plain text keys file; a person who wants one changes the code in their own copy, warned
that a flat file should be encrypted if at all possible).

| Command | What it does |
|---|---|
| `ott keys init` | make the database (`<data>/keys/ott_keys.ehd`, the folder mode 700; `--keys-db FILE` or `$OTT_KEYS_DB` for another) |
| `ott keys set NAME [--fields username,password,...]` | add a key or change its fields: asked one at a time with no echo (an empty answer keeps a field); with no terminal, `field=value` lines on standard input |
| `ott keys set NAME --from-cdp FILE` | a Coinbase CDP API key file as Coinbase downloads it (JSON `name`, `privateKey`): the key name as the username, the PEM private key as the password, never shown; delete the file afterwards (`ott keys set coinbase_trade --from-cdp cdp_api_key.json`) |
| `ott keys list` | the key names |
| `ott keys check [NAME...]` | each key and whether its username and password are set (never the values); exit 3 when one is missing |
| `ott keys rm NAME [--yes]` | remove a key (after a confirmation) |
| `ott keys info`, `ott keys path` | the database's format, key count and users; its path |
| `ott keys drsecrets [status\|list]` | the drsecrets copy (below): its settings, the map and the refused records; `list` = the copy's record titles marked data, never or unused (no values) |

Unlocking: the database password (the default: EPDB alone, no other service), asked with no echo (8 characters or
more; with no terminal, the first line of standard input), or `--key-file FILE` (an EPDB key file; `init` makes it
when missing), `--password-file FILE`, `--rsa-key [--rsa-passphrase-file FILE]` (the user's EPDB RSA key),
`--smartcard [--smartcard-slot N] [--smartcard-cert-id ID] [--smartcard-provider MODULE]` (a PKCS#11 card or token
with access to the database; the PIN asked like the password and sent on standard input), or
`--unlock-command "PROGRAM ARGS"` (the password is that command's first line of output; run with no shell). The
password and the values reach epdb_auth_tool on its standard input, never its command line.

| Command | What it does |
|---|---|
| `ott keys smartcard add [--smartcard-cert-id ID] [--smartcard-slot N] [--smartcard-provider MODULE]` | give the smart card in the reader access to the database (through epdb_auth_tool), unlocked as usual |
| `ott keys kms setup --provider aws\|gcp\|azure\|vault\|command ...` | keep the database password with a KMS, a vault or a command and unlock through it from then on (`<data>/keys/ott_keys_unlock.json`, mode 600, no secret): `aws --key-id ID [--region R] [--profile P]` (AWS KMS encrypt / decrypt), `gcp --key projects/.../cryptoKeys/K` (Cloud KMS), `azure --vault NAME --secret NAME` (Key Vault secret), `vault --kv-path PATH [--field F]` (Vault KV), `command --unlock-command "PROGRAM ARGS"`; `--tool PATH` when the tool is not on the PATH. The password typed is checked against the database, stored, read back and compared before the settings are saved; it reaches the tool on standard input (gcloud, vault) or a mode 600 temporary file zeroed and removed at once (aws fileb://, az --file), never its arguments |
| `ott keys kms status\|test\|remove [--yes]\|providers` | the settings and the tool; unlock and count the keys; remove the settings; the providers |
| `--no-kms` | on any command that opens the database: ask for the password even with KMS settings saved |

Fields: `username` (the API key id), `password` (the secret), `account-information`, `website-link`, `notes`. Names:
`alpaca_paper`, `alpaca_live`, `coinbase`, `finnhub`, ... (letters, digits, `_ - . /`).

```
$ ott keys init
keys database password:
the same password again:
made the keys database /home/you/ott_data/keys/ott_keys.ehd

$ ott keys set alpaca_paper
keys database password:
alpaca_paper API key id (username):
alpaca_paper API secret (password):
saved alpaca_paper (username, password)

$ ott keys check alpaca_paper finnhub
keys database password:
alpaca_paper  username set password set
finnhub  missing
```

### A copy of drsecrets

OTT can read a copy of the drsecrets database the OSA / OCA / OOA node uses, in place of its own. Copy the
database's two files into `<data>/keys/` (mode 600) and write `<data>/keys/drsecrets.json` (or the file
`$OTT_DRSECRETS` names):

```
mkdir -p ~/ott_data/keys && chmod 700 ~/ott_data/keys
install -m 600 /path/of/drtrade_secrets.ehd /path/of/drtrade_secrets.ehx ~/ott_data/keys/
{"database": "~/ott_data/keys/drtrade_secrets.ehd",
 "master_key": "/the/master/key/file/at/its/own/path",
 "alpaca_paper": "<name of the alpaca/paper/<name> record>"}
```

The master key file is never copied: `master_key` names it where it is, and it unlocks the copy (`epdb_auth_tool
--key`). `--key-file`, `--password-file` or `--rsa-key` still work in its place. With the settings file present, a
source's key name is looked up in drsecrets' titles:

| OTT key | drsecrets record |
|---|---|
| alpaca_paper | alpaca/paper/<name> (username, password): Alpaca's IEX data |
| coinbase | coinbase/view (username, notes) |
| finviz | finviz |
| sec_edgar | news/sec (the SEC User-Agent, name and e-mail) |
| news_alpaca, massive, finnhub, alphavantage, marketaux, benzinga, polygon, tiingo, fred, twelvedata, fmp, coingecko, bls, bea, census | news/<name> |
| databento | databento |
| pushover | alerts/pushover |

Never read (refused by name before epdb_auth_tool runs): coinbase/trade, alpaca/live, webull/paper, webull/live,
schwab/live, alerts/gmail. OTT loads only view and data keys.

## Utilities

`ott util NAME` (or `ott-utils NAME`, the same code as its own program, with no DataReel) runs a calculator: no
account, no data folder, no network. Each prints its inputs, the result, a note and the formula; `--tsv` prints the
result only, tab separated. `ott util NAME --help` lists its inputs.

**Interactive, like the OSA site's pages:** `ott-utils -i` (or `ott util -i`) shows the menu; pick a number or a
name, answer each input (Enter takes the default shown in brackets, or leaves an optional input out), read the
result, then Enter for the menu or q to quit. `ott-utils -i average_down` goes straight to one calculator and asks
again after each answer. `ott-utils` needs no data folder, keys or network, so it can be copied to any computer on
its own (cpp/bin/ott-utils, ott-utils.exe on Windows).

    $ ott-utils -i
    ott-utils: the standalone utilities (no account, no data feed, no network)
       1  Average down  (OSA site average_down.php)
       2  Take profit and stop loss  (OSA site price_targets.php)
       ...
    pick a number or a name (q = quit): 1

    Average down  (OSA site average_down.php)
      shares you hold now: 100
      your average cost a share: 50
      shares to add: 100
      price to add at: 40
      target price (optional):

    Average down  (OSA site average_down.php)
      inputs: held 100, avg 50, add 100, price 40
      New average cost             $45.00 / share
      ...

| Utility | Inputs | From |
|---|---|---|
| `average_down` | `--held --avg --add --price [--target]` | the OSA site (the same answers) |
| `price_targets` | `--price --shares [--tp "3 5 7 10"] [--sl "3 5 7"]` | the OSA site |
| `day_trade_targets` | `--price` (+10% / -7%) | the OSA site |
| `percent_change` | `--start --end` (and the move back to the start) | the OSA site |
| `pl_return` | `--buy --shares --sell` | the OSA site |
| `position_size` | `--account --risk % --entry --stop [--multiplier 100] [--decimals 8]` | new |
| `reward_risk` | `--entry --stop --targets "P P"` | new |
| `short_pl` | `--short --cover --shares [--rate % a year] [--days]` | new |
| `fees` | `--price --shares [--commission] [--per-share] [--sec-rate] [--taf] [--taf-cap] [--fee-pct]` | new |
| `option` | `--spot --strike --days [--vol %] [--rate %] [--yield %] [--right call\|put] [--price P: implied vol]` | OOA pricing |
| `payoff` | `--legs "buy call 100 2.50, sell call 110 1.00"` (`buy\|sell [count] call\|put STRIKE PREMIUM`, `buy\|sell [shares] stock PRICE`) | OOA |
| `expected_move` | `--price --iv % --days` | new |
| `margin` | `--price --shares [--side long\|short] [--initial %] [--maintenance %]` | Reg T |
| `futures` | `--entry --leverage --qty [--side] [--maint-fraction] [--funding % per 8h] [--hours] [--fee-pct]` | as the crypto account |
| `compound` | `--start --rate % --periods [--add]` | new |
| `dca` | `--buys "PRICE:AMOUNT ..." [--price NOW]` | new |
| `wash_sale` | `--date YYYY-MM-DD` | section 7 |

The five OSA site calculators give the site's rows and text to the cent: `automate/tests/utils_parity.js` runs the
site's own JavaScript (a copy, `automate/tests/fixtures/osa_utils.js`) and `ott-utils` on 2,000+ cases (rounding
ties, -0, thousands, junk and missing inputs, seeded random ones) and every one matches.

## The CSV quotes format

OOA's format: a header `time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest`, then one row per
record; `kind` is `U` (an underlying: stock, ETF, index or crypto pair) or `O` (an option, OCC symbol); `time` is
integer ns UTC or Eastern ISO text; empty fields are unknown. For example:

    time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest
    2026-12-08T23:00:00,U,BTC-USD,89990,90010,90000,,,,

## A session (real output, synthetic data)

```
$ ott data synth --out syn.csv --underlying SPY --spot 600 --days 3 --strikes 590,600,610
wrote 507 records to syn.csv

$ ott data import --csv syn.csv
imported 507 records into /home/you/data/store (store now 507)

$ ott data span
/home/you/data/store: 2026-12-07T09:30:00 ET .. 2026-12-09T16:00:00 ET (507 records)

$ ott quote SPY SPY261211C00600000
2026-12-09T16:00:00  SPY  last 586.48
2026-12-09T16:00:00  SPY261211C00600000  bid 1.04 x 50  ask 1.09 x 50  last 1.06  vol 520  oi 1000

$ ott chart SPY --1h --height 6
SPY  1h bars: 24, 2026-12-07T09:30:00 .. 2026-12-09T16:00:00 ET
      603.55                   o|    
             ooo|           ooo oo   
                oo|       oo      oo 
                  oo     o|         o
                    o  oo|           
      572.54         oo              
last bar  open 586.48  high 586.48  low 586.48  close 586.48  (1 prints)

$ ott screen losers
losers on 2026-12-09 (as of 2026-12-09T16:00:00 ET)
  SPY           -1.77%  last       586.48  close       597.03

$ ott chain SPY --exp 2026-12-11
SPY  spot 586.48  as of 2026-12-09T16:00:00 ET  (IV and delta: Black-Scholes on the mid, rate 0.04)

expiry 2026-12-11  (2 days)
   call bid  call ask      iv  delta |    strike |   put bid   put ask      iv  delta
       3.62      3.77   30.0%  +0.40 |    590.00 |      6.94      7.22   30.0%  -0.60
       1.04      1.09   30.0%  +0.16 |    600.00 |     14.16     14.74   30.0%  -0.84
       0.20      0.22   30.0%  +0.04 |    610.00 |     23.12     24.06   29.9%  -0.96

$ ott price SPY261218P00590000
SPY261218P00590000  american physical, x100, 2026-12-18 (9 days)
  spot 586.4800 (the store at 2026-12-09T16:00:00 ET), vol 30.00% (implied by the quote's mid), rate 0.0400, yield 0.0000
  quote: bid 12.33  ask 12.83  (2026-12-09T16:00:00 ET)
  Black-Scholes          price    12.5800  delta -0.5329  gamma 0.01439  theta/day -0.5746  vega/pt 0.3661  rho/pt -0.0802
  binomial (American, LR) price    12.6206  delta -0.5351  gamma 0.01454  theta/day -0.5968  vega/pt 0.3657  rho/pt -0.0681

$ ott order buy SPY 10 --yes
preview (virtual) at 2026-12-09T16:00:00 ET
  BTO 10 SPY  market  DAY
  est price 586.7732  fees 0.00  cash change -5867.732
  buying power 100000.00 -> 94132.268
order #1 filled: filled 10 at 586.7732

$ ott order buy SPY261218C00600000 2 --limit 5 --yes
preview (virtual) at 2026-12-09T16:00:00 ET
  BTO 2 SPY261218C00600000  limit 5.00  DAY
  leg BTO 2 SPY261218C00600000  est 5.00  (bid 5.74 / ask 5.97)
  est price 5.00  fees 1.30  cash change -1001.30
  buying power 94132.268 -> 93130.968
order #2 accepted

$ ott order list
  #1    BTO      10 SPY                    market     DAY    filled          filled 10 avg 586.7732
  #2    BTO       2 SPY261218C00600000     limit      DAY    accepted        filled 0 avg 0.00

$ ott order cancel 2 --yes
order #2 cancelled

$ ott positions
virtual cash account, as of 2026-12-09T16:00:00 ET
  cash 94132.268  buying power 94132.268  equity 99997.068
  realized 0.00  unrealized -2.932  fees 0.00
  instrument                      qty        basis         mark from            value   unrealized
  S:SPY                            10     5867.732       586.48 last          5864.80       -2.932

$ ott journal 2026-12-09
2026-12-09T16:00:00  order order_id=1 symbol=SPY stock=true intent=BTO side=buy type=market limit=null qty=10 tif=DAY tag= state=new
2026-12-09T16:00:00  accepted order_id=1 reserved=5867.732
2026-12-09T16:00:00  fill order_id=1 symbol=SPY stock=true intent=BTO qty=10 price=586.7732 fee=0 cash=-5867.732 realized=0 bid=0 ask=0 last=586.48 multiplier=1 filled=10 remaining=0 state=filled position=10
2026-12-09T16:00:00  order order_id=2 symbol=SPY261218C00600000 intent=BTO side=buy type=limit limit=5 qty=2 tif=DAY tag= state=new
2026-12-09T16:00:00  accepted order_id=2 reserved=1001.3
2026-12-09T16:00:00  cancelled order_id=2 filled=0 unfilled=2 reason=cancel requested

$ ott alert add NVDA --above 200
alert #1: NVDA above 200.00

$ ott alert add SPY --below 590
alert #2: SPY below 590.00

$ ott alert check
1 alert(s) fired at 2026-12-09T16:00:00 ET
  #2   SPY                    below       590.00  fired  set 2026-12-08T12:49:27, fired 2026-12-09T16:00:00 at 586.48

$ ott alert list
  #1   NVDA                   above       200.00  active set 2026-12-08T12:49:27
  #2   SPY                    below       590.00  fired  set 2026-12-08T12:49:27, fired 2026-12-09T16:00:00 at 586.48
```

Shorts, a combo and crypto (real output, the same synthetic data):

```
$ ott account init --type margin --reset
virtual margin account: starting cash 100000.00, fees 0.65 a contract, 0.00 a share, borrow 3.00% a year
virtual crypto account: starting cash 100000.00 (/home/you/data/virtual/account.json)

$ ott borrow set SPY htb --rate 0.30
SPY: htb at 30.00% a year

$ ott order short SPY 10 --at 2026-12-08T10:00 --yes
ott: SPY is hard to borrow (fee 30.00% a year): add --locate to confirm the locate and the fee

$ ott order short SPY 10 --at 2026-12-08T10:00 --locate --yes
borrow: SPY (hard to borrow, located), fee 30.00% a year on the short value, charged at each close
preview (virtual) at 2026-12-08T10:00:00 ET
  STO 10 SPY  market  DAY
  est price -573.0034  fees 0.00  cash change 5730.034
  buying power 100000.00 -> 97130.684
order #1 filled: filled 10 at 573.0034

$ ott journal all | grep borrow_fee
2026-12-08T16:00:01  borrow_fee symbol=SPY shares=10 price=597.03 annual_rate=0.3 days=1 fee=4.9753 cash=-4.9753

$ ott order combo 'BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1' 1 --limit 3 --yes
preview (virtual) at 2026-12-09T16:00:00 ET
  COMBO 1 2-leg combo  limit 3.00  DAY
  leg BTO 1 SPY261218C00600000  est 5.97  (bid 5.74 / ask 5.97)
  leg STO 1 SPY261218C00610000  est 3.24  (bid 3.24 / ask 3.37)
  est price 2.73  fees 1.30  cash change -274.30
  buying power 96927.8587 -> 96323.0587
order #2 filled: filled 1 at 2.73

$ ott order buy BTC-USD 0.25 --yes
preview (virtual crypto) at 2026-12-09T16:00:00 ET
  buy 0.25 BTC-USD  market  GTC
  est price 91510.00  notional 22877.50  fee 137.265
  crypto cash 100000.00
order C1 filled: filled 0.25 at 91510.00, fee 137.265

$ ott order short BTC-PERP 0.5 --leverage 5 --yes
preview (virtual crypto) at 2026-12-09T16:00:00 ET
  short 0.5 BTC-PERP  market  GTC  5x
  est price 91490.00  notional 45745.00  fee 22.8725  initial margin 9149.00
  crypto cash 76985.235
order C2 filled: filled 0.5 at 91490.00, fee 22.8725
  BTC-PERP -0.5 at 91490.00, 5x, margin 9149.00, liquidation price 99807.2727

$ ott util average_down --held 100 --avg 20 --add 100 --price 14 --target 22
Average down  (OSA site average_down.php)
  inputs: held 100, avg 20, add 100, price 14, target 22
  New average cost               $17.00 / share
  Total shares                   200.00
  Total cost basis               $3,400.00
  Cash to add                    $1,400.00
  Break-even price               $17.00
  Move to break even - before    +42.86%
  Move to break even - after     +21.43%
  At target $22.00 - P/L before  $200.00 (+10.00%)
  At target $22.00 - P/L after   $1,000.00 (+29.41%)
  Averaging down lowers your break-even from $20.00 to $17.00 - the price has to rise +21.43% to break even instead of +42.86%.
  formula: new average = (held x avg + add x price) / (held + add)
  formula: move to break even = (average / price - 1) x 100
  formula: P/L at target = (target - average) x shares
```

## --json (the windows)

The C++ windows (phase 3) show what the command line computes: each runs `ott ... --json` and draws the answer. With
`--json` standard output is the JSON alone (progress lines go to standard error) and money is in dollars. The
schemas: `ott_positions/1` (`stock` and `crypto` accounts with their positions), `ott_orders/1`, `ott_preview/1`,
`ott_journal/1` (the journal's own entries), `ott_bars/1`, `ott_table/1`, `ott_scan_sip/1` (OSA's rows with OSA's
own keys: `daytrade`, `session`, `shorts`, `scored` best first), `ott_scan_swing/1` and `ott_scan_long/1` (`context`,
then each stock's `row`, `plan`, `warnings` and class `cone`), `ott_plan/1` (`sip` and `swing`: the two scans' answers), `ott_scan_cip/1` (OCA's rows: `daytrade`, `ranked`, `gainers`),
`ott_news`, `ott_settings/1`, `ott_setting/1`, `ott_setting_history/1`, `ott_setting_diff/1`, `ott_utils/1` and `ott_util/1` (`util --list --json`, `util NAME ... --json`), `ott_trades/1` (`trades --json`: `summary`, `trips`, `by_day` ... `by_tag`), `ott_watchlist/1` and `ott_watchlists/1`, `ott_price_alerts/1` (`alert list --json`), `ott_events/1`
(`alerts list --json`: the manager's events as it logged them), `ott_alert_rules/1` (`alerts rules --json`: the settings, the channels a rule may name, their state in the running manager), the tax answers (`ott_tax_lots/1`, `ott_tax_report/1`,
`ott_tax_estimate/1`, `ott_tax_harvest/1`, `ott_tax_harvest_risk/1`, `ott_tax_pnl/1`, `ott_tax_wash/1`), and the cip, options, patterns and cone answers.
`scan ... --json` does not save files or write events.

