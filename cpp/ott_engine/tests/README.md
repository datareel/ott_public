# ott_engine/tests

The engine's unit tests, copied from ooa_prod's cpp/tests with the engine (scratch paths from the platform layer, docs/engine.md). Each is a plain program on the self-contained runner in `test_main.h` (which ott_tools' tests use too). Files go to the system scratch folder, removed at the end.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `test_*` -> cpp/build/tests/ |
| Runs from | `ctest --test-dir cpp/build` |

## Files

| File | What it is for |
|---|---|
| test_main.h | the test runner: `TEST`, `CHECK`, `CHECK_EQ` |
| scenario.h | helpers that build quotes and orders for the session tests |
| test_occ.cpp | OCC symbols, both forms |
| test_event_queue.cpp | the event queue's order and the loop |
| test_calendar.cpp | dates, Eastern time, expiry cutoffs, rate curve, dividends |
| test_pricing.cpp | Black-Scholes, binomial, Greeks, implied volatility against reference values |
| test_store.cpp | CSV records, the synthetic source, the DataReel quote store, the quote recorder |
| test_ledger.cpp | FIFO lots, realized P&L, the ledger balances |
| test_trading.cpp | fills at the ask / bid, slippage, size caps, liquidity floor, fees, the orders script |
| test_golden.cpp | whole sessions: exercise, assignment, partial fills, expiry, cash settlement, replay determinism |
| test_margin.cpp | Reg T margin against hand-computed requirements |
| test_portfolio_margin.cpp | OTT (not from OOA): portfolio margin, the moves and hand-checked cases |
| test_datareel.cpp | DataReel 7.5 works on this node |
