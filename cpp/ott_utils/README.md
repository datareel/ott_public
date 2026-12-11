# ott_utils

The standalone utilities (docs/PLAN.md section 8): calculators that need no account, no data feed and no database,
so they run on any computer. `ott util <name>` and the separate `ott-utils` program run the same code. The OSA site
calculators (average down, price targets, day trade targets, percent change, profit / loss return) give the site's
answers to the cent, proven against the site's own JavaScript by automate/tests/utils_parity.js.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott_utils` (static library), `ott-utils` -> cpp/bin/ott-utils |
| Runs from | by hand: `ott-utils -i` (the menu, inputs asked one by one, as on the OSA site), `ott-utils --list`, `ott-utils average_down --held 100 --avg 20 --add 100 --price 14` |
| Reads | nothing (the inputs are options) |
| Writes | nothing |

## Files

| File | What it is for |
|---|---|
| utils.h | the utilities: their inputs, results, notes and formulas; `run_command()` (the text and `--tsv` output) |
| utils.cpp | the 17 utilities |
| js_format.h | parseFloat and the site's number text (toLocaleString, toFixed, String) in C++, so the text matches |
| js_format.cpp | the number text code |
| ott_utils_main.cpp | the `ott-utils` program |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_utils.cpp (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target ott-utils test_utils
    cpp/build/tests/test_utils && node automate/tests/utils_parity.js cpp/bin/ott-utils

## Notes

No DataReel: the library links only the C++ standard library and OOA's pricing code (`ooa_pricing`, `ooa_core`), so
`ott-utils` builds and runs without the database engine. The utilities: average_down, price_targets,
day_trade_targets, percent_change, pl_return (the OSA site), position_size, reward_risk, short_pl, fees, option,
payoff, expected_move, margin, futures, compound, dca, wash_sale. The tax on a sale (section 8's last row) waits for
section 7's tax tables.
