# ott_brokers

The broker accounts (C++ wxWidgets; docs/brokers.md, docs/windows.md). The cards (live switches, paper switches, the
chosen mode's risk limits, the writes sent or refused, and the account once read); every broker's switches by mode
and asset (all off at first); the account's positions and open orders after Read account; the writes log. Enable
and Disable change the selected switch (live asks for the typed confirmation "LIVE broker asset"); Cancel order
cancels the selected open order after asking. Orders are sent from the command line (`ott broker order ...
--preview`, then `--yes`), each through the switch and the risk gate.

| What | The command |
|---|---|
| the switches, keys and limits | `ott broker list --json` |
| the writes | `ott broker log --json` |
| the account (Read account) | `ott broker account|positions|orders BROKER --mode paper|live --json` (a live broker: nothing while its live switches are off) |
| a switch | `ott broker enable|disable BROKER --mode M --asset A [--confirm "LIVE BROKER ASSET"]` |
| cancel | `ott broker cancel BROKER ID --mode M --yes` |

| | |
|---|---|
| Status | being built (phases 5 and 6) |
| Language | C++17, wxWidgets 3.3 (cpp/ott_gui) |
| Builds | `ott_brokers` -> cpp/bin/ott_brokers |
| Runs from | the launcher (OTT Brokers), or `ott_brokers [--data-dir=DIR]` |
| Reads | through `ott`: trading/brokers.json, risk.json, broker_log.jsonl; the broker's account on Read account |
| Writes | through `ott`: brokers.json (Enable / Disable); a cancel at the broker (Cancel order, asked first) |
| Databases | the keys database (through `ott`, when a request is signed) |

## Files

| File | What it is for |
|---|---|
| ott_brokers.cpp | the window: the cards, the switches list, the account list (positions, open orders), the writes log |
