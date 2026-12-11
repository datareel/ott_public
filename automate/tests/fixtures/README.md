# automate/tests/fixtures

Test inputs copied from other repos, kept byte for byte so a test can run their code without that repo on the node.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | JavaScript (data for the tests) |
| Runs from | read by automate/tests/utils_parity.js |

## Files

| File | What it is for |
|---|---|
| broker_alpaca.json | made-up Alpaca paper answers (account, positions, orders, a placed and a cancelled order) for `ott broker --recorded` in run_ott_cli_tests.sh / .ps1: no real account |
| cip_indicators.tsv | OCA's CIP indicators on 1,500 synthetic hourly bars and their 64 Eastern day bars, made by oca_prod's own cpp/oca_cip/indicators.h at f0a2fbe (automate/tests/parity/cip_indicators_gen.cpp; ctest: test_scans), sha256 a62289a2844c26fbc435922af909fc7fddc6f6629a156bcaa64ea660a25d8a4e |
| cip_daytrade.tsv | OCA's whole analyzed coin rows, block levels and day trade lists (weekday and weekend, a coin with no order book) for the CIP cases, made by oca_prod's own daytrade.h at f0a2fbe (automate/tests/parity/cip_daytrade_gen.cpp; ctest: test_scans), sha256 c679888a49ee0d905bf1a211b9c2d8fdd9f2d29ae232e1795acd8e7040d5a9b2 |
| cip_universe.tsv | OCA's market snapshot filter, coin universe (two settings) and gainers on 80 made-up products, and records.h's UTC text, made by oca_prod's own universe.h / records.h at f0a2fbe (automate/tests/parity/cip_universe_gen.cpp; ctest: test_scans), sha256 76662844ac7f2e6d915c316080b7f6de1b37b38192643901848e39cf1f24b8e9 |
| cip_signals.tsv | OCA's coins in play (measures, score, direction, plan, reasons, peak status) for 24 synthetic coin cases, made by oca_prod's own signals.h / peak.h at f0a2fbe (automate/tests/parity/cip_signals_gen.cpp; ctest: test_scans), sha256 1b02c47df55b21ebc9a8b3e85f656a334fdfca92b5b253d5c49102b5d4b467a1 |
| cip_run.tsv | OCA's whole CIP run on a made-up market (22 Coinbase products, 12 coins' hourly bars, order books, one failing book, a short history, a missing pair): every report file, the failures and the log, made by oca_prod's own cip_run.h run() and providers.h Coinbase client at f0a2fbe (automate/tests/parity/cip_run_gen.cpp; ctest: test_scans), sha256 a05a698d3f3716523f263bf55e31a22bb93083f22ed8e2a05b9a18734cec647d |
| sip_run.tsv | OSA's SIP run (stages select -> csv: the stage files and every CSV file) on the made-up inputs folder of automate/tests/parity/sip_run_case.h, made by osa_prod's own osa_sip_run built from source at 9e0331a (automate/tests/parity/sip_run_gen.sh; ctest: test_scans), sha256 6dbfb06b3e9d30e0a9870bb2c3942d04956cd1ffdaecd3ab124e521db7fe4c65 |
| tam.tsv | OSA's TAM swing model and hold plan engine on tam_case.h's bars, made by osa_prod's own cpp/osa_hold headers at 9e0331a (automate/tests/parity/tam_gen.cpp; ctest: test_scans), sha256 cfd18e1674010dd7b0caa7e7576dc2fbbfd67d310551d2c104b972e6aa42cb65 |
| cone.tsv | OSA's SIP forecast cone on cone_case.h's bars, rows and models, made by osa_prod's own cpp/osa_sip_cone/cone_model.h at 9e0331a (automate/tests/parity/cone_gen.cpp; ctest: test_scans), sha256 4130a12664b5fd79b743104445f990b7e48dc4bf15bb1d3efd392455e90516a9 |
| news.tsv | OSA's news items on news_case.h's made-up headlines (each item as OSA's store writes it, the subjects, each symbol's rating, the rule hits, a merge, the text and time helpers), made by osa_prod's own cpp/osa_managers/news_items.cpp at 9e0331a (automate/tests/parity/news_gen.cpp; ctest: test_scans), sha256 4ac951e41204b2e88f99b5df401bc563dd741607d196799b8fc4cbc89effd715 |
| options.tsv | OOA's options flow reads on options_case.h's made-up quotes and bars (options_read, read_tag, flow_side, short_interest, feed_history, feed_intraday), made by ooa_prod's own strategy.cpp and agents/osa_signals.cpp at a0f84dc (automate/tests/parity/options_gen.cpp; ctest: test_scans), sha256 298d5691966cf90b5897e6557a58dc625253052b758d13800ae6ae6ca4818c71 |
| patterns.tsv | OSA's pattern detectors on patterns_case.h's made-up 1 minute days, daily bars and patterns folder (each name's count, the last 60 detections, the verdicts at three moments with the general rules off and on, the candle checks, the daily detections), made by osa_prod's own cpp/osa_trader/patterns.h at 9e0331a (automate/tests/parity/patterns_gen.cpp; ctest: test_scans), sha256 bfc2a70ef01a08d42d2bf80ae7a2efca9109f50df79b2a04198ea052b27b947c |
| hold_cone_tam.json | OSA's TAM class cone model (fit date taken out) and cones on hold_cone_case.h's bars and rows, made by osa_prod's own python/osa_forecast_classes/hold_cone.py at 9e0331a (automate/tests/parity/hold_cone_gen.sh; ctest: test_scans), sha256 2713f4b9c30fe756e1112e208ecb522d861394c84be76b4d9cc5c555aac228b1 |
| hold_cone_fam.json | the same for the FAM class, sha256 5fc154e1e5aece1c006a2440890df34008ab1154ee0a43a03b92c3d186749b3c |
| fam.tsv | OSA's FAM long hold model and hold plan engine on fam_case.h's bars and fundamentals rows, made by osa_prod's own cpp/osa_hold headers at 9e0331a (automate/tests/parity/fam_gen.cpp; ctest: test_scans), sha256 3390d266bc82b71f57f5a4a8bc97ea37463569a6a036b35f0c11cbc9b46fd9d7 |
| fam_fund.tsv | OSA's FAM company fundamentals (row, checks, toxic signals) for fam_fund_case.h's five made-up companies, made by osa_prod's own fam_fund.h at 9e0331a (automate/tests/parity/fam_fund_gen.cpp; ctest: test_scans), sha256 eaa0a5d7acf7db0de9ba922994f00be398844faa5b0dc855e9a5d1f693dbe085 |
| osa_utils.js | the OSA site's calculators, from the websites repo `datareel/ocacore/stocks/utils/osa_utils.js` at 35367bb (2026-12-03), sha256 589f5b1c0e1afbc2ee1f743663b78aa8269e34ee5cf8e5238545ef68bda12661 |

## Notes

When oca_prod's indicators or signals change, rebuild the cip_*.tsv fixtures with the command in
automate/tests/parity/cip_indicators_gen.cpp (from an oca_prod checkout), update the commit and sha256 above, and
run `ctest --test-dir cpp/build -R test_scans`: a difference is a change cpp/ott_scans/oca_cip must follow.


When the site's calculators change, copy the new osa_utils.js here, update the commit and sha256 above, and run
`node automate/tests/utils_parity.js cpp/bin/ott-utils`: a difference is a change `ott util` must follow.

## Directories

| Directory | What it is for |
|---|---|
| windows/ | made-up answers of the command line for the window snapshot test (it has its own README.md) |
