# osa_patterns

OSA's candlestick and chart pattern detectors, copied from osa_prod cpp/osa_trader at 9e0331a with the headers they
need. OTT's ../patterns_run.h runs them (`ott patterns`); test_scans checks them against osa_prod's own build byte for
byte (automate/tests/parity/patterns_case.h).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 (header only) |
| Builds | through `ott_scans` (a system include) |
| Development version | osa_prod cpp/osa_trader |

## Files

| File | What it is for |
|---|---|
| patterns.h | the detectors (candles, gaps, opening range, VWAP, flags, double tops and bottoms, ...), the back test verdicts from a patterns folder, the book's levels, candle_checks (stand-in: the folder and the general rules switch are set by the program, patterns_root_ref() / general_rules_ref(), not read from the environment) |
| patterns_catalog.h | the pattern catalog and the book's level rules, generated in osa_prod from its Python catalog (unchanged) |
| pandas_lite.h | the pandas / numpy behavior the bar rules depend on, bit for bit, and the bar frame (Frame, iso_secs) (unchanged) |
| pyjson.h | reading a JSON file exactly as CPython's json module does, errors included (unchanged) |
| trader_py.h | the Python behavior the SIP trader's rules depend on (num, truthy, Opt) (unchanged) |
| reg_py.h | the Python behavior the regression fits depend on: json, float repr, round (stand-in: stamp() and epoch_of() left out; they use localtime_r / timegm and nothing here calls them) |

## Notes

Not copied: the pattern study (osa_patterns' back tests, which write the patterns folder: edge_patterns.json,
edges.json, book_refs.json), the trader that acts on the verdicts, osa_analogs. `ott patterns --patterns-dir` reads
an osa_prod patterns folder read only.
