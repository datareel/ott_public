# ott_scans/osa_sip

OSA's SIP (stocks in play) run code, copied from osa_prod at 9e0331a (12/08/2026) in osa_prod's own folder layout,
so OTT computes what OSA's SIP run does (`../sip_run.h` calls it). Three files are OTT's stand-ins for code that
uses POSIX-only calls or reads OSA's own settings; every other file is unchanged.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 (header only) |
| Builds | through `ott_scans` (a system include: osa_sip_run/, osa_core_eval/) |
| Development version | osa_prod cpp/osa_sip_run, cpp/osa_core_eval, cpp/osa_managers |

## Directories

| Directory | What it is for |
|---|---|
| osa_sip_run/ | osa_prod cpp/osa_sip_run's run headers: io, rows (stand-in), csv, select, score, tech, bars, intraday, regress, etf, daytrade, lists, outputs (stand-in), shorts. Not copied: the HTML, charts, plot, quick charts, cone and ETF list (OTT's windows and pages come later) |
| osa_core_eval/ | osa_core_lib.h, unchanged: OSA's model (analyze: indicators, score, plan) |
| osa_managers/ | market_calendar.h (stand-in): the US market's early closes |
| osa_sip_driver/ | sip_settings_defaults.h, unchanged: the SIP run's settings defaults (OSA's generated record) |

## Stand-ins

| File | What changed |
|---|---|
| osa_sip_run/sip_run_rows.h | US Eastern time: osa_prod sets TZ for the process and uses localtime_r / timegm / gmtime_r; here local() uses ooa's Eastern rule (calendar.h) and the day numbers use civil date arithmetic. The same fields and numbers |
| osa_sip_run/sip_run_outputs.h | the file writers (open / write / fsync / getpid) use standard C++ files; replace_watchlist's file stamp uses local(). OTT's run uses the tables, not the writers |
| osa_managers/market_calendar.h | from_env: the built-in early closes, or the file OTT_CALENDAR names (osa_prod reads OSA's SIP manager settings) |

## Notes

To take an OSA change: copy the files again (keep the stand-ins' changes), rebuild the fixture
(automate/tests/parity/sip_run_gen.sh) and run test_scans. `diff` against osa_prod must show only the stand-ins'
changes.
