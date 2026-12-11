# ott_engine

OOA's virtual trading engine (pricing, fills, ledger, journal), copied from ooa_prod and kept as OOA wrote it (namespace `ooa`, libraries `ooa_core`, `ooa_pricing`, `ooa_marketdata`, `ooa_trading`) so a later OOA fix carries over with a plain diff. ooa_prod splits these files into core/, pricing/, portfolio/, marketdata/, store/ and trading/; here they sit in one directory, as osa_prod keeps a library's files together. The first word of each row below names the ooa_prod folder.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ooa_core`, `ooa_pricing`, `ooa_marketdata`, `ooa_trading` (static libraries) |
| Source | ooa_prod master a0f84dc (2026-12-06), copied 2026-12-08 ([docs/engine.md](../../docs/engine.md)) |
| Databases | the quote store: `quotes.gxd`, `by_contract.btx`, `by_time.btx` (chain_store.h) |

## Files

| File | What it is for |
|---|---|
| types.h | core: `Timestamp` (ns UTC) and `Price` (1/10,000 dollar) |
| occ.h | core: OCC option symbols, the 21-character and compact forms, validation, ordering |
| occ.cpp | core: the OCC symbol code |
| contract.h | core: contract terms from the root (multiplier, American / European, physical / cash, AM / PM) |
| contract.cpp | core: the contract terms code |
| clock.h | core: `SimClock` (a replay jumps to the next event, live follows the wall clock) |
| clock.cpp | core: the clock code |
| event_queue.h | core: the time-ordered event queue and the order, quote and timer records |
| event_queue.cpp | core: the event queue code |
| calendar.h | core: civil dates, weekdays, US Eastern time with DST, time and date text |
| calendar.cpp | core: the calendar code |
| json_writer.h | core: the journal's ordered JSON writer (OSA ledger spacing, exact money), money parsing |
| json_writer.cpp | core: the JSON writer code |
| bsm.h | pricing: Black-Scholes-Merton with a dividend yield, closed-form Greeks, no-arbitrage bounds |
| bsm.cpp | pricing: the Black-Scholes code |
| binomial.h | pricing: American / European binomial tree (CRR, Leisen-Reimer, cash dividends), Greeks |
| binomial.cpp | pricing: the binomial tree code |
| iv.h | pricing: implied volatility (Newton-Raphson with a Brent fallback; Brent on the tree) |
| iv.cpp | pricing: the implied volatility code |
| inputs.h | pricing: expiry cutoffs, years to expiry, the rate curve, the dividend schedule |
| inputs.cpp | pricing: the inputs code |
| vol_surface.h | pricing: IV by strike per expiry, total-variance interpolation, calendar check |
| vol_surface.cpp | pricing: the vol surface code |
| ledger.h | portfolio: double-entry books in Price units, FIFO lots, realized P&L, invariant checks |
| ledger.cpp | portfolio: the ledger code |
| margin.h | portfolio: Reg T / CBOE strategy-based margin for margin accounts |
| margin.cpp | portfolio: the margin code |
| portfolio_margin.h | OTT (not from OOA): risk-based portfolio margin, the account type `portfolio` (docs/engine.md) |
| portfolio_margin.cpp | OTT: the portfolio margin code |
| analytics.h | portfolio: Greek P&L attribution and what-if grids on the BSM model |
| analytics.cpp | portfolio: the analytics code |
| market_data.h | marketdata: `MarketRecord`, the CSV format, the CSV / synthetic / in-memory sources |
| market_data.cpp | marketdata: the market data code |
| chain_store.h | store: the DataReel 7.5 quote store (gxDatabase + two gxBtree indexes), importer, DB replay |
| chain_store.cpp | store: the quote store code |
| quote_recorder.h | store: records live quotes into the store once a minute (for the live feeds of a later phase) |
| quote_recorder.cpp | store: the recorder code |
| orders.h | trading: orders, intents, fees, the fill simulator (ask / bid, slippage, size cap, liquidity floor), stops, combos |
| orders.cpp | trading: the orders and fills code |
| session.h | trading: `Session`, the engine: cash and margin accounts, settlement, marks, the journal, the orders script format |
| session.cpp | trading: the session code (OTT change: crypto pairs in `validate_stock`, see Notes) |
| ticket.h | trading: a ticket's payoff summary at expiry (the order preview) |
| ticket.cpp | trading: the ticket code |
| report.h | trading: the daily report from a journal |
| report.cpp | trading: the report code |
| recovery.h | trading: rebuild the books and working orders from a journal |
| recovery.cpp | trading: the recovery code |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | the engine's unit tests, copied from ooa_prod (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ooa_trading
    ctest --test-dir cpp/build -R 'test_(occ|event_queue|calendar|pricing|store|ledger|trading|golden|margin|datareel)'

## Notes

OTT change (12/08/2026): `Session::validate_stock` (session.cpp) also takes crypto pairs (a ticker with '-', up to 15 characters, the store's limit), so `BTC-USD` trades as whole coins in phase 1. Known limits (from OOA): expiry cutoffs ignore early closes and holidays.
