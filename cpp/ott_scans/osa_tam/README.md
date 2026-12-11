# osa_tam

OSA's TAM swing trade model and the hold plan engine it runs on, copied from osa_prod at 9e0331a (cpp/osa_hold and
osa_sip_inputs/py_json.h), and OSA's FAM long hold model with its company fundamentals reader. OTT's tam_run.h and
fam_run.h run them; test_scans checks them against osa_prod's own build byte for byte.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 (header only) |
| Builds | through `ott_scans` (a system include) |
| Development version | osa_prod cpp/osa_hold |

## Files

| File | What it is for |
|---|---|
| tam_model.h | the TAM model: indicators, the analysis (score, rating, reasons), the levels, the sell warnings (unchanged) |
| fam_model.h | the FAM long hold model: the score (fundamentals 50, value 20, health 30), the rating, the levels, the sell warnings (unchanged) |
| fam_fund.h | FAM's company fundamentals: extract, Finviz Elite merge, fam_score, the toxic assessment (reverse splits, distress, delisting), the reader and its cache (stand-in: chrono for the clock and the sleep, hold_time.h day numbers, the Finviz token from `ott keys finviz`, OTT's own User-Agent, no environment folders) |
| finviz.h | osa_fetch finviz.h's parsers and Finviz Elite export, copied, read through an HTTP hook OTT sets on cpp/ott_data (stand-in: no curl) |
| yahoo_serve.h | the Yahoo reader: python/ott_yahoo/ticker_serve.py run once an ask through the platform layer (stand-in: no fork / pipes, no record / replay) |
| hold_log.h | hold_run.h's LOG(), the part fam_model.h uses (stand-in: a sink function) |
| hold_model.h | the hold model interface and DailyBars (unchanged) |
| hold_plans.h | the plan engine: new plans, fills, targets, the warnings applied (unchanged) |
| hold_html.h | the hold pages' HTML helpers (unchanged; the pages are not used here) |
| hold_text.h | the hold pages' text (unchanged) |
| hold_params.h | a core's params over the built-in values (unchanged) |
| hold_universe.h | the stock pool (unchanged; OTT picks the pool from its own screen) |
| hold_fmt.h | Python formats and JSON (stand-in: the atomic file writer uses standard C++ files, no mkstemp / write / chmod) |
| hold_time.h | US Eastern time and NYSE days (stand-in: wall / from_wall / strf use ooa's Eastern calendar, no process time zone) |
| py_json.h | Python's json.dumps byte for byte (osa_prod osa_sip_inputs, unchanged; tam_run.h defines its float repr) |

## Notes

The stand-ins keep every name, field and number; only the platform calls changed (docs/PLAN.md section 12).
Not used here: the TAM pages, the plan book kept across runs, the earnings dates file, the news warnings.
