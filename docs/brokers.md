# Brokers: paper and live trading

Phases 5 and 6 (PLAN sections 4 and 4.1, 13): OTT talks to your broker accounts through one command, `ott broker`,
with one adapter per broker. Everything that could send an order is behind three locks: a switch per broker, mode
and asset (all off at first), the risk gate, and `--yes` on the command. Live trading stays off until you turn it on
yourself, one broker and one asset at a time. OTT is a manual trading platform: every trade is made by a person who
makes the decision; an AI agent may configure, never trade (SEC, CFTC, FINRA and NFA background:
manual/22-brokers.md, "A manual trading platform"). Not financial advice.

| Broker | Assets in OTT | Paper | Keys (`ott keys set ...`) | From |
|---|---|---|---|---|
| Alpaca | stock, short, option (single and multi-leg) | yes (paper-api.alpaca.markets) | alpaca_paper, alpaca_live: the key id as the username, the secret as the password | osa_prod broker_alpaca, ooa_prod |
| Schwab | stock, short, option (single and multi-leg) | no | schwab: the app key (username), app secret (password), refresh token (notes) | osa_prod broker_schwab |
| Webull | stock, short, option | yes (api.sandbox.webull.com) | webull_paper, webull_live: the app key (username), app secret (password), 2FA token (notes, when set) | osa_prod broker_webull (the SDK's signature in C++) |
| Coinbase | crypto_spot, crypto_future (CFM) | no | coinbase_trade: the CDP key name (username), its PEM EC private key (password); `ott keys set coinbase_trade --from-cdp FILE` reads the JSON key file Coinbase downloads | oca_prod coinbase_api / cdp_auth |

Keys come only through `ott keys` (the keys database, or the drsecrets copy for reading). A key is read when a
request is signed and wiped after it; no key is ever written to a file, an argument, the environment or a log.
**The drsecrets copy is OSA's accounts: OTT reads them (account, positions, orders) but refuses every write to
them.** OTT's own keys are looked up first and the copy only for a key OTT does not hold; to trade, store OTT's own key with `ott keys set`. drsecrets never hands out
coinbase/trade, alpaca/live, webull/* or schwab/live.

**Paper trading uses Alpaca**: OSA's paper trading runs on the Webull API, so OTT's paper orders go to
an Alpaca paper account (`alpaca_paper`), and the ticket lists `alpaca:paper` first after the virtual account. The
Webull code is there for a Webull account of your own (`webull_paper`, `webull_live`); it never uses OSA's.

## The commands

| Command | What it does |
|---|---|
| `ott broker list [--json]` | the brokers, their assets, the keys they read and every switch |
| `ott broker account BROKER [--mode paper\|live] [--json]` | cash, equity, buying power, today's change, day trades |
| `ott broker positions BROKER [--mode ...] [--json]` | the positions (a short is a negative quantity) |
| `ott broker orders BROKER [--all] [--mode ...] [--json]` | the open orders (`--all`: recent orders of every status) |
| `ott broker order BROKER --symbol S --side buy\|sell --qty N [--type market\|limit\|stop\|stop_limit] [--limit P] [--stop P] [--asset stock\|option\|crypto_spot\|crypto_future] [--intent open\|close] [--risk-stop P] [--price P] [--tif day\|gtc\|ioc\|fok] [--extended] [--legs SYM:buy:open,SYM:sell:open] [--leverage X] [--class bracket\|oco --take-profit P --stop-loss P] [--trail-percent P\|--trail-price P] [--override-limits "REASON"] [--preview\|--yes] [--json]` | an order: `--preview` shows the request and the gate's answer and sends nothing; `--yes` sends it when the switch and the gate pass |
| `ott broker cancel BROKER ID --yes` / `ott broker replace BROKER ID [--qty] [--limit] [--stop] --yes` | a working order (the broker's switch for that mode must be on) |
| `ott broker enable\|disable BROKER --mode paper\|live --asset A [--confirm "LIVE BROKER ASSET"]` | a switch; live on needs the typed confirmation |
| `ott broker risk [--mode paper\|live] [--json]`, `ott broker risk set KEY=VALUE ... --mode paper\|live` | the risk limits |
| `ott broker log [DAY] [--json]` | every write sent or refused (trading/broker_log.jsonl: no key, no account number) |

`--mode` is paper by default where the broker has a paper account, else live. `--recorded FILE` answers every
request from a recorded answers file (`{"answers": [{"method", "path", "status", "body", "location"}]}`): no network
and no key; the tests use it (automate/tests/fixtures/broker_alpaca.json). Exit codes: 0 done, 1 a broker or network
error, 2 a bad command, 3 refused (a switch, the gate, the drsecrets copy).

## The switches (trading/brokers.json)

One per broker, mode and asset: stock, short (a stock sold to open has its own switch), option, crypto_spot,
crypto_future. Every switch starts off.

* While every live switch of a broker is off, OTT sends that broker nothing at all, not even a read.
* A paper switch turns on with `ott broker enable alpaca --mode paper --asset stock`.
* A live switch also needs the typed confirmation: `ott broker enable alpaca --mode live --asset stock --confirm "LIVE alpaca stock"`.
  This is the owner's step; nothing in OTT turns live on by itself.
* `ott broker disable ...` turns one off; brokers.json keeps when each switch last changed.

## The risk gate (trading/risk.json)

Every order passes the gate before it is sent; `--preview` shows its answer. Limits per mode (0 turns one off):

| Limit | Paper default | Live default | Refuses an order when |
|---|---|---|---|
| require_stop | true | true | no `--risk-stop` (the planned stop) is named: every order's loss is known first |
| max_order_value | 25,000 | 1,000 | qty x price (x 100 for options) is above it |
| max_loss_trade | 500 | 50 | qty x (price - risk stop) is above it |
| max_loss_day | 1,500 | 150 | today's loss (the account's change today, where the broker says) has reached it: no new trades today |
| max_open_positions | 20 | 3 | that many positions are open and the order opens another symbol |
| max_position_pct | 25 | 10 | the order is above that % of the account's equity |
| max_contracts | 20 | 2 | an option or futures order is above that many contracts |
| max_orders_minute | 30 | 5 | that many orders went to this broker and mode in the last 60 seconds (closes too: a runaway loop stops either way) |
| max_orders_day | 200 | 20 | that many opening orders went to this broker and mode today |

The gate also refuses a stop on the wrong side of the price and an order above the buying power. A closing order
(`--intent close`) passes the limits (it lowers the risk) but never a switch that is off, nor max_orders_minute. The
counts come from the broker log (trading/broker_log.jsonl: the orders OTT sent). `--override-limits "REASON"` on an
order or a replace sends that one past max_orders_minute and max_orders_day (the owner's call, the reason logged with
it; a bare flag is refused); every other rule still holds.

## The kill switch

`ott broker halt [BROKER|all] [--mode live|paper|all]` turns every switch off at once (all brokers, both modes by
default). It needs no confirmation: stopping is always allowed. It sends nothing; orders already at the broker stay
there, so list them (`ott broker orders BROKER`) and cancel them (`ott broker cancel BROKER ID --yes`) or use the
broker's own app. The brokers window has a HALT button that runs it. The halt is in the broker log.

## Key permissions and privacy

Make every broker key a trade-only key: **turn off withdrawals and transfers** where the broker lets you choose
(Coinbase: an API key with view and trade, never transfer; a crypto exchange key with withdrawals off is the most
important). Alpaca's trading keys cannot move money out; Schwab and Webull keys come from their developer apps with
the access they grant. Keys live only in OTT's encrypted key store. OTT has no telemetry: no crash reports, no usage
data, nothing sent anywhere but the data sources and brokers you use; the logs hold no key, no account number and no
balance.

## Bracket, OCO and trailing stop orders

| Order | Flags | What the broker gets |
|---|---|---|
| bracket | `--class bracket --take-profit P --stop-loss P` with a limit (or market) entry | the entry, and when it fills a take profit limit and a stop loss that cancel each other |
| oco | `--class oco --take-profit P --stop-loss P` (an exit for a position you hold) | a take profit limit and a stop loss; one filling cancels the other |
| trailing stop | `--trail-percent P` or `--trail-price P` (or `--type trailing_stop`) | a stop that follows the price by that percent or amount |

The take profit sits above the stop loss for a long position (a bracket that buys, an oco that sells) and below it
for a short; a bracket's limit sits between them. A bracket's stop loss is its planned stop for the risk gate unless
`--risk-stop` names another. An oco or a trailing stop is an exit: the gate treats it as closing unless `--intent open`
is given (an oco cannot open). `--price` gives the gate the quote for an exit.

| Broker | bracket | oco | trailing stop |
|---|---|---|---|
| alpaca | stock (`order_class` bracket; day or gtc, no extended hours) | stock (`order_class` oco) | stock (`trail_percent` / `trail_price`) |
| schwab | stock, option (TRIGGER with a child OCO) | stock, option (OCO) | stock, option (TRAILING_STOP from the mark) |
| webull | stock (OTOCO: a MASTER entry and two OTOCO exits) | stock (two orders, combo_type OCO) | stock, day only (TRAILING_STOP_LOSS) |
| coinbase | spot and futures, limit entry (attached trigger_bracket_gtc) | trigger_bracket_gtc | none at Coinbase |

```
ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --class bracket --take-profit 12.60 --stop-loss 11.40 --preview
ott broker order alpaca --symbol F --side sell --qty 10 --class oco --take-profit 12.60 --stop-loss 11.40 --price 11.80 --preview
ott broker order schwab --symbol F --side sell --qty 10 --trail-percent 2 --price 11.80 --preview
```

### Webull options

`ott broker order webull --asset option --symbol AAPL261218C00200000 --side buy --intent open --qty 1 --limit 11.25` sends
one leg (option_strategy SINGLE). With `--legs` (2 to 4 legs of one underlying and one contract each) OTT names the
strategy Webull wants from the legs: VERTICAL, STRADDLE, STRANGLE, CALENDAR, DIAGONAL, BUTTERFLY, CONDOR,
IRON_BUTTERFLY or IRON_CONDOR; other leg sets are refused. `--side` is the combo's side (buy for a debit, sell for a
credit). Options are day or gtc, regular session only, with no bracket, oco or trailing stop (Webull's guide lists
those for equities only).

## Paper trading

1. `ott keys set alpaca_paper` (OTT's own paper account, not one an OSA core trades).
2. `ott broker account alpaca` and `ott broker positions alpaca` (reads).
3. `ott broker enable alpaca --mode paper --asset stock`.
4. `ott broker order alpaca --symbol F --side buy --qty 10 --limit 11.80 --risk-stop 11.40 --preview`, then the same with `--yes`.

## Live trading

Built, tested on recorded answers, and off. To turn one on: set its live key with `ott keys set`, check the live
limits (`ott broker risk --mode live`), then `ott broker enable BROKER --mode live --asset ASSET --confirm "LIVE BROKER ASSET"`.
Every live order still needs `--risk-stop`, the gate and `--yes`.

## How it is built

cpp/ott_broker (broker.h: the interface; one .cpp per broker; risk.h: the switches and the gate), the ES256 signer
in cpp/ott_common/platform/sign.cpp (OpenSSL on Linux, Windows CNG), the command in cpp/ott_cli/broker_cmd.cpp.
The tests (ctest test_broker; the brokers section of run_ott_cli_tests.sh / .ps1) never make a network request:
Webull's signature is checked against requests Webull's own Python SDK 3.0.4 signed (osa_prod's capture, a fake key).
