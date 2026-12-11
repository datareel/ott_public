# ott_vol

The implied volatility surface (C++ wxWidgets; docs/windows.md). Each strike's IV over the first expiries (Black-Scholes
on the mid, the out of the money side: puts below the price, calls above) as a heat map of strike by expiry, the smile
of each expiry and the term structure (the at the money IV by days to expiry). The cards show the at the money IV and
the one standard deviation move it implies by the first expiry, whether the term structure is upward or inverted,
and the skew (the 10% down IV less the 10% up IV).

| What | The command |
|---|---|
| the chain with IV | `ott options SYM --chain --expiries N --strikes N --json` |

| | |
|---|---|
| Status | being built (phase 3) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_vol` -> cpp/bin/ott_vol |
| Runs from | the launcher (OTT Vol Surface), or `ott_vol --symbol=T [--data-dir=DIR]` |
| Reads | through `ott`: the option chain |
| Writes | nothing |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| ott_vol.cpp | the window: the cards, the heat map, the smiles, the term structure |
