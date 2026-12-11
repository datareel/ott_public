# Connecting a broker

Rules: [AGENTS.md](../../AGENTS.md) section 1 (rules 1 to 4 above all). People's version:
[../manual/22-brokers.md](../manual/22-brokers.md); maintainers' [../brokers.md](../brokers.md).

## 1. What an agent may do

| Step | Agent | Person |
|---|---|---|
| read the docs, `ott broker list`, `ott broker risk --mode paper` | yes | |
| store a broker key (`ott keys set alpaca_paper`) | no: hands the person the command | types it |
| turn on a **paper** switch (`ott broker enable alpaca --mode paper --asset stock`) | only on the person's go | decides |
| read a paper account (`ott broker account alpaca`, `positions`, `orders`) | yes, once the switch is on and the person agreed | |
| `ott broker order ... --preview` | yes (nothing is sent) | |
| send, change or cancel a paper order | **never on its own**: only an order the person spelled out, in their words | decides each one |
| explain and prepare the live setup, read-only live checks (`ott broker risk --mode live`, `--preview`) | yes | |
| live key values, the live switch and its `--confirm "LIVE ..."`, live orders, loosening risk limits (OTT as shipped) | **not on its own** | the person alone (OTT is a manual trading platform: every trade is a person's decision) |
| change anything in the person's own copy when the person asks (code, settings, limits, switches) | yes, after the warning that goes with it (below), said before the change | decides; answers for the changed copy |
| key values, in any form | **never** read, print or write them, even when the person asks | writes them (prompt or their own file) |

The end user can make any necessary change on their end, with the appropriate warnings. Warnings an agent gives before such a change:

| Change the person asks for | Warning to give first |
|---|---|
| flat file keys (code in their copy reads a plain file) | a flat file should be encrypted if at all possible; anyone or anything that can read the file can trade the account; keep it owner-read-only and out of git, backups and shared folders. The changed code prints that warning whenever it reads the file. |
| looser risk limits (`ott broker risk ... set`) | bigger orders, more orders and bigger losses go through before OTT stops them |
| live switch on, or a live order | real money: losses are real and the broker may not undo a fill |
| a script, program or agent that sends orders | the person answers for every order it sends, including errors and repeats; keep the limits and the HALT switch in place |
| any other change to OTT's safeguards | what the safeguard protects against, and that the person now carries that risk |
| help write the person's own rule-based script (`ott broker order ... --yes` on the person's rules; scripted is not AI) | help write only, never run it | runs it (live or paper); no AI model decides a trade in it |

Paper accounts may be shared with other tools (an OSA core may trade the same paper account): an agent's "test
order" can disturb them. Use virtual orders (`ott order`) in a scratch data folder to test order logic.

## 2. Brokers

| Broker | Assets | Paper | Key names |
|---|---|---|---|
| Alpaca | stocks, short sales, options | yes (the paper broker to use) | `alpaca_paper`, `alpaca_live` |
| Webull | stocks, short sales, options | yes (its sandbox) | `webull_paper`, `webull_live` |
| Schwab | stocks, short sales, options | no | `schwab` |
| Coinbase | crypto spot, futures | no | `coinbase_trade` |

## 3. Paper at Alpaca, step by step

1. The person makes a paper key at Alpaca and stores it: `ott keys set alpaca_paper`.
2. The person agrees to turn on the paper stock switch: `ott broker enable alpaca --mode paper --asset stock`.
3. Read only: `ott broker account alpaca` and `ott broker positions alpaca`.
4. Preview: `ott broker order alpaca --symbol F --side buy --qty 1 --limit 11 --risk-stop 10.5 --preview`
   (the risk gate's answer, nothing sent).
5. Sending (`--yes` in place of `--preview`) is the person's call, order by order.

## 4. The risk gate and the switches

- Switches: `<data>/trading/brokers.json`, one per broker, mode and asset (`stock`, `short`, `option`,
  `crypto_spot`, `crypto_future`). All start off. While every live switch of a broker is off, OTT sends that broker
  nothing, not even a read.
- Limits: `<data>/trading/risk.json` per mode (`require_stop`, `max_order_value`, `max_loss_trade`,
  `max_loss_day`, `max_open_positions`, `max_position_pct`, `max_contracts`, `max_orders_minute`, `max_orders_day`);
  `ott broker risk --mode paper` shows
  them. Tightening them is fine on the person's go; loosening them is the person's own step.
- Every broker write, sent or refused, is in `ott broker log`.
- The kill switch, `ott broker halt`, turns every switch off and sends nothing. Stopping is always allowed: an agent
  may run it when the person asks, or suggest it when something looks wrong (a loop, a data glitch).
- When the person creates a broker key, tell them to make it trade-only, with withdrawals and transfers off (most of
  all for Coinbase).

## 5. Done when

`ott broker list` shows the switches the person chose, `ott broker account alpaca` answers, and a `--preview` passes
the gate. Nothing live is on.
