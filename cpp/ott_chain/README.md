# ott_chain

The option chain (C++ wxWidgets; docs/windows.md): the near-the-money chain of the first expiries from OOA's reads
(bid, ask, open interest, volume, IV and delta), calls on the left and puts on the right of each strike, with the
flow read and the lean on top. A double click on a call or a put adds it to the position builder (again: one more
sold); the builder shows the legs, the net debit or credit at the bid / ask, the position's delta and its payoff at
expiry. Ticket opens the order ticket with the builder's legs.

| What | The command |
|---|---|
| the chain, the flow read, the lean | `ott options SYM --chain --expiries 4 --strikes N --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_chain` -> cpp/bin/ott_chain |
| Runs from | the launcher (OTT Chain), the plan, or `ott_chain --symbol=T [--legs=BTO:OCC*1\|STO:OCC*1]` |
| Reads | through `ott`: the option chain |
| Writes | nothing (the ticket places the orders) |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_chain.cpp | the window: the chain by strike, the position builder, its payoff and delta, the ticket hand-off |
