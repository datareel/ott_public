# ott_tools

The OTT tools library: the data folder and its write guard, symbols, bars and the text chart, the movers screen, price alerts, the virtual stock and options account (OOA's session replayed over the quote store with the orders entered: long and short stock, single and multi-leg options), the short sale rules (borrow table, locate, SSR), and the virtual crypto account (spot with fractional coins, perpetual and dated futures long and short). The `ott` command line is built on it, and the windows of phase 2 will be too.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott_tools` (static library) |
| Reads | `<data>/store/` (`~/ott_data` unless `--data-dir` / `$OTT_DATA`), or `--db DIR` (read only) |
| Writes | `<data>/virtual/`, `<data>/alerts.csv`, `<data>/borrow.csv`; never inside osa_data, oca_data or ooa_data |

## Files

| File | What it is for |
|---|---|
| workspace.h | the data folder (`--data-dir`, `$OTT_DATA`, `~/ott_data`), its layout, the write guard, account settings, atomic writes |
| workspace.cpp | the data folder code |
| market_views.h | symbol kinds (stock, crypto pair, OCC option), OHLC bars, the text chart, the gainers / losers screen |
| market_views.cpp | the market views code |
| alerts.h | price alerts (above / below a level, fire once) in `<data>/alerts.csv` |
| alerts.cpp | the alerts code |
| virtual_account.h | tickets (buy / sell / short / cover) to engine orders, the order and cancel logs, the replay |
| virtual_account.cpp | the virtual account code |
| short_rules.h | the short sale rules: the borrow table (`<data>/borrow.csv`: etb / htb / none, rates), locate, SSR (rule 201) |
| short_rules.cpp | the short sale rules code |
| crypto_account.h | the virtual crypto account: spot pairs (fractional coins), perpetual and dated futures (leverage, isolated margin, funding, liquidation, settlement), its order log and journal |
| crypto_account.cpp | the crypto account code |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_tools.cpp, test_trade_types.cpp (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_tools test_trade_types && cpp/build/tests/test_tools && cpp/build/tests/test_trade_types
