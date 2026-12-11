# osa_cone

OSA's SIP forecast cone model, copied unchanged from osa_prod at 9e0331a (cpp/osa_sip_cone/cone_model.h). OTT's
cone_run.h runs it (`ott cone`); test_scans checks it against osa_prod's own build byte for byte.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 (header only) |
| Builds | through `ott_scans` (a system include) |
| Development version | osa_prod cpp/osa_sip_cone |

## Files

| File | What it is for |
|---|---|
| cone_model.h | the cone's bars, features and the evaluation of a fitted forecast_model.json + calibration.json, or the baseline (the normal quantiles of the stock's own 5 minute volatility) (unchanged) |

## Notes

Not copied: osa_sip_cone.cpp (OTT's command line runs the cone), cone_spike.h (the SIP spike class cone needs
OSA's fitted spike model and its Level 2, options and news files), cone_chart.h, the forecast database and the fit
and score tools. The TAM and FAM class cones are OTT's C++ port of OSA's Python (../hold_cone.h).
