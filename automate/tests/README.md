# automate/tests

Test scripts for the programs, as osa_prod's automate/tests/ (run_<name>_tests.sh). The tests that write work in a scratch folder under `$TMPDIR` (or /tmp), removed at the end: never `~/ott_data`, `~/osa_data`, `~/oca_data` or `~/ooa_data`.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | sh |
| Runs from | `ctest --test-dir cpp/build` (test_cli, test_portability, test_utils_parity, test_windows), or by hand |

## Files

| File | What it is for |
|---|---|
| run_portability_check.sh | no POSIX-only or Win32-only call outside cpp/ott_common/platform (ctest: test_portability) |
| run_ott_cli_tests.sh | the `ott` command line end to end on synthetic data: data, views, orders (confirm, fills, refusals, cancel), positions, journal, alerts, account, shorts (borrow table, locate, SSR, borrow fee), option combos, crypto spot and futures, `ott util` |
| run_window_snapshots.sh | every OTT window (phase 3) opens and draws: `--snapshot` in a headless mutter on a scratch home and data folder (Linux; skipped without mutter; ctest: test_windows) |
| utils_parity.js | `ott-utils` against the OSA site's own calculator code (fixtures/osa_utils.js): 2,000+ cases must match byte for byte (node; ctest: test_utils_parity) |

## Directories

| Directory | What it is for |
|---|---|
| fixtures/ | test inputs copied from other repos, and the parity fixtures their code made (it has its own README.md) |
| fakes/ | made-up cloud CLIs (aws, gcloud, az, vault), a password command and an epdb_auth_tool stand-in for the `ott keys kms` and smart card tests (it has its own README.md) |
| parity/ | the programs that make the parity fixtures from a source repo's own code (it has its own README.md) |

## Build and test

    automate/tests/run_ott_cli_tests.sh cpp/bin/ott
    node automate/tests/utils_parity.js cpp/bin/ott-utils
    automate/tests/run_window_snapshots.sh cpp/bin [DIR to keep the PNGs]
