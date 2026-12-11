# ott_public: Open Trading Tools

OTT is a manual set of trading tools, command line and GUI, for stocks, crypto and options. It matches the
functionality of OSA (Open Stock Analysis), OCA (Open Crypto Analysis) and OOA (Open Options Analysis) in one
toolset that a person drives by hand: a manual trading platform, where every trade is made by a person who makes the
decision. Every live order goes through a risk gate and a confirmation.

> **Beta.** The first public release is a beta, **2026.001-beta1**. Try it with the virtual account and a broker's
> paper account first, keep live trading off until you know how it behaves, and report problems. Nothing in a beta is
> final: commands, settings and file formats can still change before 2026.001.

The main purpose of OTT is to give a human trader the same tools the automated OSA, OCA and OOA platforms use, so
human trading can be compared with rule-based algorithmic bots and AI traders.

| | |
|---|---|
| Status | phases 1 to 7 built and merged (the base, scans and plans, the windows, review, broker paper and live trading behind the risk gate, live off; the follow-ups: bracket / OCO / trailing orders, Webull options, the ticket's broker mode, e-mail and text alerts, real time feeds, halt / IV / flow watchers, the alert rules editor, portfolio margin; Windows programs static); phase 8, the documentation: the manual (docs/manual, built into docs/html and bundled with every package; `ott docs`), runnable examples, ocacore.com/tools/docs/ |
| Home | https://ocacore.com/tools/ (the download page) |
| Remote | GitHub `datareel/ott_public` (private until the code and programs work, then public) |
| Language | C++17 on DataReel 7.5 (object databases with B-tree and vector indexes), wxWidgets windows |
| Builds | `cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release && cmake --build cpp/build -j4` -> `cpp/bin/ott` |
| Runs from | by hand |
| Reads | `~/ott_data/store` (or `--data-dir` / `$OTT_DATA`, `--db DIR`) |
| Writes | `~/ott_data/` only (never inside osa_data, oca_data or ooa_data) |
| Modes | virtual (realistic fills), paper, live (gated) |

## What it covers

| Area | From | In OTT |
|---|---|---|
| Stocks | OSA | quotes, charts, screens (SIP-style gainers), watch lists, TAM / FAM hold plans, news, market regime |
| Crypto | OCA | CIP-style coins in play, 24/7 clock, Coinbase spot and futures (shorts) |
| Options | OOA | OCC symbols, chains, Black-Scholes and binomial pricing, Greeks, IV, vol surface, Reg T margin |
| Trading | all three | order ticket (enter, change, cancel), positions and P&L, round trips, journal, alerts |

## Command line

One program, `ott`, with a subcommand per task:

    ott quote SPY            ott chart BTC-USD --1m       ott screen gainers
    ott chain AAPL --exp 2027-01-15                       ott price AAPL270115C00200000
    ott order buy SPY 10 --limit 600                      ott positions
    ott broker order alpaca --symbol F --side buy --qty 1 --limit 11 --risk-stop 10.5 --preview   (paper)
    ott journal today        ott alert add NVDA --above 200

## Windows

A launcher, plus windows for the order ticket, positions and P&L, the option chain with payoff and Greeks, watch
lists and charts, the journal, and settings. The shared window layer comes from osamon / ocamon.

## Brokers

One adapter interface for stocks, crypto and options:

| Broker | Assets |
|---|---|
| Alpaca | stocks, options (OPRA quotes) |
| Webull | stocks |
| Schwab | stocks |
| Coinbase | crypto spot, futures |

## Data

OTT reads `osa_data`, `oca_data` and `ooa_data` when they are on the same node, so no feed is paid for twice. A
standalone switch (as in OOA) lets it run on a node of its own with its own feeds.

## Phases

The full plan, section by section: [docs/PLAN.md](docs/PLAN.md).

1. The base, the `ott` CLI and virtual trading, built from OOA's engine (pricing, fills, ledger, journal).
2. The scans and plans, the process manager and alerts.
3. The windows.
4. Review and learning (and the tax tools).
5. Paper trading with each broker.
6. Live trading behind the risk gate, each broker and asset turned on separately (built, off).
7. The follow-ups: more order types, Webull options, the ticket's broker mode, e-mail and text alerts, real-time
   feeds, more watchers, the alert rules editor, portfolio margin; static Windows programs.
8. The documentation: the bundled guides, reference and runnable examples, and the same set on ocacore.com/tools/docs/.

## Build and test

The layout is osa_prod's: automate/, bash/, bin/, cpp/ (one directory per program or library), data/, docs/,
python/.

    cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
    nice -n 10 cmake --build cpp/build -j4
    ctest --test-dir cpp/build --output-on-failure
    automate/readme_check.sh

    cpp/bin/ott data synth --out /tmp/syn.csv --underlying SPY --spot 600   # test data, not market data
    cpp/bin/ott data import --csv /tmp/syn.csv
    cpp/bin/ott quote SPY && cpp/bin/ott order buy SPY 10 && cpp/bin/ott positions

Every command: [docs/cli.md](docs/cli.md). OOA's engine and its source commit: [docs/engine.md](docs/engine.md).

## Files

| File | What it is for |
|---|---|
| version.txt | the version (`ott version`): year.number, as osa_prod and oca_prod |
| LICENSE | the license: the GNU General Public License version 3 (OTT is GPL-3.0-or-later; the owner, 12/08/2026) |
| NOTICE | the copyright, the GPL grant and its section 7 additional terms (not financial advice, keep the notices, mark modified versions, the names and logos) |
| COPYING.LESSER | the GNU Lesser General Public License version 3 (the vendored DataReel 7.5) |
| THIRD_PARTY_NOTICES.txt | every bundled or linked component and its license (DataReel LGPL, nlohmann/json MIT, wxWidgets, OpenSSL, ...) |
| .gitignore | build output, cpp/bin, data folders |
| .readme_skip | vendored trees automate/readme_check.sh does not go inside |
| AGENTS.md | the rules and the shortest paths for an AI agent that helps a person build, set up, connect and test OTT (guides in docs/ai/) |
| CLAUDE.md | imports AGENTS.md (one tool's instruction file) |
| GEMINI.md | imports AGENTS.md (another tool's instruction file) |
| llms.txt | the index for AI agents (llms.txt format): what OTT is, the guides, the references |
| llms-full.txt | AGENTS.md and every docs/ai guide in one file (automate/docs/build_llms.py writes it; the docs check fails when stale) |

## Directories

| Directory | What it is for |
|---|---|
| cpp/ | the C++ programs and libraries, one directory each (ott_engine, ott_tools, ott_cli), and the vendored libraries (it has its own README.md) |
| automate/ | scripts: the README check, tests/ (it has its own README.md) |
| bash/ | the shell environment: env/set_vars.sh, env/make_ott_dirs.sh (it has its own README.md) |
| bin/ | reserved, as osa_prod's (it has its own README.md) |
| data/ | reviewed reference data the programs read: none yet (it has its own README.md) |
| docs/ | the command line, OOA's engine in OTT, the README format (it has its own README.md) |
| share/ | the OTT icon (SVG, PNG 16-1024, the Windows .ico) and the GNOME menu entry (it has its own README.md) |
| python/ | Python only where a vendor library is Python only: none yet (it has its own README.md) |
