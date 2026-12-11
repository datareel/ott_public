# cpp

The ott_public C++17 programs and libraries, their CMake build, and the vendored DataReel 7.5 and nlohmann/json.

| | |
|---|---|
| Status | being built (phase 1: the base, the `ott` command line, virtual trading on OOA's engine) |
| Language | C++17: GCC 11 or later (RHEL 9, 10) and Visual Studio 2022 or later (x64), no fused multiply-add on either (a replay gives the same answer bit for bit) |
| Builds | `ott` -> cpp/bin/ott, `ott-utils` -> cpp/bin/ott-utils, `ott_selftest`; the libraries `ott_common`, `ooa_core`, `ooa_pricing`, `ooa_marketdata`, `ooa_trading`, `ott_tools`, `ott_utils`, `ott_keys`, `ott_data`, `ott_scans`, `ott_tax`, `ott_manager`; `ott_monitor` -> cpp/bin/ott_monitor (wxWidgets); `ott_gui` and the phase 3 windows (`ott_launcher` ...) -> cpp/bin (wxWidgets); the tests |
| Runs from | by hand |
| Reads | `<data>/store/` (`~/ott_data` unless `--data-dir` / `$OTT_DATA`), or `--db DIR` |
| Writes | `<data>/store/`, `<data>/virtual/`, `<data>/alerts.csv`, `<data>/borrow.csv` |
| Databases | the quote store: DataReel 7.5 gxDatabase + two gxBtree indexes (src/store/README.md) |

## Files

| File | What it is for |
|---|---|
| CMakeLists.txt | the build: DataReel 7.5 (64-bit engine, native types, as ooa_prod), OOA's engine libraries, ott_tools, ott_utils, ott, ott-utils, the tests |

## Directories

| Directory | What it is for |
|---|---|
| ott_common/ | the platform layer (the only POSIX / Win32 calls) and its tests |
| ott_selftest/ | the node check: DataReel 7.5, ott_common, the quote store (cpp/bin/ott_selftest) |
| ott_data/ | the data sources (`ott sources`, `ott fetch`): HTTPS on DataReel's TLS, rate limits, the fallback order, the bar cache; tests/test_data.cpp |
| ott_scans/ | the scan methods, each with a parity test against its source (`ott technicals`: OCA's CIP indicators) |
| ott_engine/ | OOA's engine (pricing, fills, ledger, journal), copied from ooa_prod; its unit tests in tests/ |
| ott_tools/ | the tools library: data folder, symbols, bars, screen, alerts, the virtual stock / options account, the short sale rules, the virtual crypto account; tests/ |
| ott_keys/ | the standalone API key database (`ott keys`, EPDB through epdb_auth_tool); tests/test_keys.cpp |
| ott_manager/ | the process manager (`ott manager`, `ott alerts`, `ott watch`): jobs on the market clock, the alert router and its channels (desktop, Pushover, ntfy), the watchers; tests/test_manager.cpp |
| ott_monitor/ | the process manager's window (C++ wxWidgets): jobs, the alert feed, Start / Stop, Run now / Pause / Resume, a tray icon |
| ott_gui/ | what the phase 3 windows share: osamon's look (through ooa_prod), the snapshot, the `ott ... --json` runner, payoff curve and list helpers |
| ott_launcher/ | the launcher: one tile per OTT window from a plain text config (~/.config/ott/ott_launcher.cfg) |
| ott_chart/ | the chart window: candles, volume, EMA 9 / 20, the plan's levels, OSA's forecast cone |
| ott_scanner/ | the scanner window: OSA's day trades, shorts, swing plans, long holds; OCA's coins in play |
| ott_plan/ | the plan window: one symbol's day trade view, swing plan, options plan and news |
| ott_cockpit/ | the cockpit window: every account, the positions, orders, today and the manager's health |
| ott_positions/ | the positions and P&L window: open positions, equity over time, closing fills |
| ott_ticket/ | the order ticket: virtual orders, single or multi-leg, preview (cash, Greeks, payoff) before Place |
| ott_chain/ | the option chain: calls and puts by strike, IV and delta, a position builder with its payoff, the ticket hand-off |
| ott_vol/ | the vol surface: IV by strike and expiry, the smiles, the term structure, the skew |
| ott_watch/ | the watch lists window: quotes, the day's change, spark lines; add, remove, more lists |
| ott_headlines/ | the news window: OSA's news ratings and the hot list test for a stock or the watch list |
| ott_alerts/ | the alerts window: the manager's feed (sent, not sent, mute) and the price alerts |
| ott_journal/ | the journal window: a day's orders, fills, refusals, cancels and notes, the realized P&L and fees; Add note |
| ott_trades/ | the trades window: the round trips, the equity curve, the net by day, symbol, instrument, hour and tag |
| ott_flow/ | the trader flow window: one lane per symbol over a day, held bands, a replay slider, the event log |
| ott_taxes/ | the taxes window: realized gains, the estimate, open and closed lots, wash sales, the harvest list, the wash check |
| ott_utilities/ | the calculators window: every `ott util` calculator with its inputs, answers, table and formula |
| ott_settings/ | the settings window: every settings file, checked before it is saved, its history (line diff) and restore |
| ott_scoreboard/ | the scoreboard window: each method's hit rate and average R, the missed wins, your trades by tag |
| ott_replay/ | the replay window: a past day's picks and what they did, your fills and notes, on a clock |
| ott_broker/ | the broker accounts: Alpaca, Schwab, Webull, Coinbase adapters, the switches and the risk gate (`ott broker`); tests/ |
| ott_brokers/ | the brokers window: the switches, the risk limits, the account, positions and open orders, the writes log |
| ott_review/ | the review tools: the round trips (`ott trades`), the picks, outcome labels and scoreboard (`ott review`); tests/ |
| ott_icon/ | the OTT icon in the wx windows (built into the program), the tray's status dot, the Windows .exe icon resource |
| ott_tax/ | the tax tools (`ott tax`): lots, wash sales, the estimate, harvesting, Form 8949; no DataReel; tests/test_tax.cpp |
| ott_utils/ | the standalone utilities (`ott util`, cpp/bin/ott-utils): no DataReel; tests/test_utils.cpp |
| ott_cli/ | the `ott` command line (cpp/bin/ott) |
| 3plibs/ | the vendored libraries: DataReel 7.5 and nlohmann/json |
| bin/ | the built programs (built on each node, never committed) |

## Build and test

    cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
    nice -n 10 cmake --build cpp/build -j4      # the workstation load rule: nice 10, -j4
    ctest --test-dir cpp/build --output-on-failure

Linux needs PCRE2's 8 bit library for the news rules (RHEL: `dnf install pcre2-devel`).

Windows (Developer PowerShell for VS 2022): PCRE2 is built from source, the copy wxWidgets carries
(`-DwxWidgets_ROOT_DIR=DIR`, its 3rdparty/pcre) or `-DOTT_PCRE2_SRC=DIR`:

    cmake -S cpp -B cpp\build -G "Visual Studio 17 2022" -A x64 -DwxWidgets_ROOT_DIR=C:\path\to\wxWidgets-3.3.4
    cmake --build cpp\build --config Release
    ctest --test-dir cpp\build -C Release --output-on-failure

## Notes

One directory per library or program, as osa_prod lays out its cpp/ (each with a README.md). `cpp/build/` and the
programs in `cpp/bin/` are made on each node and never committed. The tests are plain programs on the self-contained
runner in `ott_engine/tests/test_main.h` (from ooa_prod); the command line test is
`automate/tests/run_ott_cli_tests.sh`, and `automate/tests/utils_parity.js` checks the utilities against the OSA site's calculator code. Phase 1 has no windows
(wxWidgets comes in phase 2) and no broker (phase 3).
