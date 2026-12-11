# OOA's engine in OTT

Phase 1 reuses OOA's engine (pricing, fills, ledger, journal) by copying it from ooa_prod, so OTT's virtual trading
behaves exactly as OOA's: the same fill rules, fees, settlement, marks and journal format.

| | |
|---|---|
| Source | ooa_prod master **a0f84dc861663a6eb5474b90878922dfe4fe28df** (2026-12-06 01:43 ET, "Merge osa-signals-20261206") |
| Copied | 2026-12-08 with `cp` from a clean checkout of that commit (`git status` clean) |
| Namespace | `ooa` and the `ooa_*` library names are kept, so a later OOA fix carries over with a plain diff |
| Layout | OOA's per-layer folders are flattened into one directory, `cpp/ott_engine/`, in osa_prod's one-directory-per-library layout (the file names do not collide; the code includes bare file names, so nothing changed) |

## What was copied

| From ooa_prod | To ott_public | Changed |
|---|---|---|
| `cpp/src/core/` (all code) | `cpp/ott_engine/` | no |
| `cpp/src/pricing/` (all code) | `cpp/ott_engine/` | no |
| `cpp/src/portfolio/` (all code) | `cpp/ott_engine/` | no |
| `cpp/src/store/` (all code) | `cpp/ott_engine/` | `quote_recorder.cpp`: disk guard (below) |
| `cpp/src/marketdata/market_data.{h,cpp}` | `cpp/ott_engine/` | no |
| `cpp/src/trading/{orders,session,ticket,report,recovery}.{h,cpp}` | `cpp/ott_engine/` | `session.{h,cpp}`: the borrow fee (below) |
| `cpp/3plibs/datareel/`, `cpp/3plibs/third_party/` | `cpp/3plibs/` | no (third_party/README.md rewritten) |
| `cpp/tests/` test_main.h, scenario.h, test_occ, test_event_queue, test_calendar, test_pricing, test_store, test_ledger, test_trading, test_golden, test_margin, test_datareel | `cpp/ott_engine/tests/` | scratch paths (below) |

Not copied (OOA's own programs, or later OTT phases): `marketdata/alpaca`, `oi_import`, `options_activity` (live feeds:
phase 3), `trading/strategy`, `strategies` (automated strategies: OTT is manual), `api/` (OOA's HTTP API and CLI),
`agents/` (the AI traders), `manager/`, `gui/` (windows: phase 2 brings osamon / ocamon's window layer), and the tests
of those (test_ticket, test_rules, test_live, test_analysis, test_agents).

## OTT changes to the copied code

| File | Change | Why |
|---|---|---|
| `cpp/ott_engine/quote_recorder.cpp` (the disk guard) | `std::filesystem::space` in place of POSIX `statvfs` | the Windows build (docs/PLAN.md section 12) |
| `cpp/ott_engine/tests/` test_store, test_trading, test_golden, test_datareel | scratch files from `ott::platform::temp_dir()` and `process_id()` in place of `$TMPDIR` / `/tmp` and `getpid()` | the Windows build |
| `cpp/ott_engine/session.{h,cpp}` `Session::charge_borrow`, `SessionConfig::borrow_default_rate` / `borrow_rates` | at each close every short stock position held over night pays \|shares\| x mark x annual rate x days / 360 (a Friday close pays three days), a `borrow_fee` journal event and a ledger fee | docs/PLAN.md section 1: the hard-to-borrow fee of short stock. OOA's stock validation is unchanged: crypto trades in OTT's own crypto account (`cpp/ott_tools/crypto_account.h`) |
| `cpp/ott_engine/session.{h,cpp}` `Session::margin_account`, `Session::requirement`; new `portfolio_margin.{h,cpp}` | the account type `portfolio` (a margin account whose requirement is risk based); every `account_type == "margin"` check is `margin_account()` | docs/PLAN.md section 4: portfolio margin. A `cash` or `margin` account works exactly as OOA's |

### Portfolio margin

`ott account init --type portfolio` makes the virtual stock and options account a portfolio margin account. The
requirement, per underlying, is the largest loss of its shares and options together across moves of the underlying:
-15% to +15% in 3% steps for a stock or a narrow index, -8% to +6% in 2% steps for a broad-based index (SPX, NDX, RUT
and the others margin.h names), each option valued with Black-Scholes at the implied volatility of its mark (an
option without one: its intrinsic value plus today's time value), and at least $37.50 a contract. That is the method
of the OCC's TIMS that brokers start from; a broker adds its own house rules (concentration, volatility, a higher
minimum), so OTT's figure is an estimate for practice. A hedged book needs far less than Reg T (a stock with its
protective put: about the distance to the strike), and a naked position about its 15% move.

## Found while copying (for OOA)

- `orders_csv_row()` (`trading/session.cpp`) writes a stock order's symbol as the empty option contract, not
  `S:<ticker>`, so a stock order written by it does not load back with `load_orders_csv()`. OTT writes its own rows
  (`cpp/ott_tools/virtual_account.cpp` `order_row`) and leaves the function as copied.
- ooa_prod's `LICENSE`, `NOTICE` and `version.txt` are empty files at a0f84dc. OTT is GPL-3.0-or-later (LICENSE,
  NOTICE, COPYING.LESSER, THIRD_PARTY_NOTICES.txt from the owner's ocacore license set, 12/08/2026); the copied engine
  files keep their headers as copied, covered by OTT's LICENSE and NOTICE.

## Carrying OOA changes over

    git -C ~/git/ooa_prod diff a0f84dc..master -- cpp/src/core cpp/src/pricing cpp/src/portfolio cpp/src/store \
        cpp/src/marketdata/market_data.h cpp/src/marketdata/market_data.cpp cpp/src/trading/orders.* \
        cpp/src/trading/session.* cpp/src/trading/ticket.* cpp/src/trading/report.* cpp/src/trading/recovery.*

Each ooa_prod file lands in `cpp/ott_engine/` under its own name (tests in `cpp/ott_engine/tests/`). Apply what fits,
keep the change table above current, and move the source commit forward.
