# ott_ticket

The order ticket (C++ wxWidgets; docs/windows.md): one virtual order on a stock, an option (its OCC symbol), a coin
or a crypto future, or a multi-leg option combo (2 to 4 legs, each BTO / STO / BTC / STC with a ratio). Preview runs
the order through the account's rules without placing it and shows the price, the fees, the cash and buying power
before and after, the Greeks before and after and the payoff at expiry. Place asks first. The option chain hands its
position builder over with `--legs`.

The Account choice is OTT's virtual account or a broker's paper or live account (each broker in `ott broker list`).
A broker order previews with `ott broker order ... --preview --json`: the exact request and the risk gate's answer,
nothing sent. Place opens only when the gate passes, asks first, and asks twice for a live account; it sends only
while that broker's switch is on (docs/brokers.md). A broker order can carry its planned stop (Risk stop), the quote
for the gate, a bracket or oco (take profit and stop loss) or a trailing stop (2% or 0.50).

| What | The command |
|---|---|
| preview | `ott order ... --preview --json` (nothing is placed) |
| place | `ott order ... --yes` (a virtual order) |
| broker preview | `ott broker order BROKER --mode paper\|live ... --preview --json` (nothing sent) |
| broker place | `ott broker order BROKER --mode paper\|live ... --yes` (behind the switch and the gate) |
| accounts | `ott broker list --json` |

| | |
|---|---|
| Status | built (phase 3); broker accounts (phase 7) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_ticket` -> cpp/bin/ott_ticket |
| Runs from | the launcher (OTT Ticket), the plan, the chain, or `ott_ticket [--symbol=T] [--legs=BTO:OCC*1\|STO:OCC*1] [--account=BROKER:paper\|live]` |
| Reads | through `ott`: the virtual account, the quote store, the broker list (and a broker's account for its gate) |
| Writes | through `ott`: virtual orders, and broker orders behind the switch and the gate (Place, after asking) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_ticket.cpp | the window: the order fields, the combo legs, the preview text and payoff, Place |
