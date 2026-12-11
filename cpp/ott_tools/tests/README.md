# ott_tools/tests

The tools library's unit tests (on ott_engine/tests/test_main.h). Files go to the system scratch folder, removed at the end.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `test_tools`, `test_trade_types` -> cpp/build/tests/ |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_tools.cpp | symbols, bars, the screen, alerts, the write guard, settings, tickets, the virtual account (stock and option orders; replay byte-identical) |
| test_trade_types.cpp | the phase 1 trade types: short stock (borrow table, locate, SSR, the borrow fee, Reg T margin), option combos, crypto spot (fractional), crypto futures (margin, funding, liquidation, dated settlement), the crypto order log |
