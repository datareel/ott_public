#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# run_window_snapshots.sh: every OTT window (the phase 3 wx windows) opens, gets its data and draws: each one is
# started with --snapshot=FILE.png in a headless mutter (never the desktop's display), on a scratch home folder and a
# scratch data folder, and its PNG must be written. Linux only; skipped (exit 0) when mutter is not installed.
#
#   automate/tests/run_window_snapshots.sh BIN_DIR [KEEP_DIR]
#   BIN_DIR   cpp/bin (the windows and ott)
#   KEEP_DIR  copy the PNGs here to look at them (optional)
set -u
BIN=$(cd "${1:?usage: run_window_snapshots.sh BIN_DIR [KEEP_DIR]}" && pwd)
KEEP=${2:-}
if ! command -v mutter >/dev/null 2>&1 || ! command -v dbus-run-session >/dev/null 2>&1; then
    echo "skip no mutter / dbus-run-session: the window snapshots need a headless mutter"
    exit 0
fi
W=$(mktemp -d "${TMPDIR:-/tmp}/ott_snap.XXXXXX") || exit 2
trap 'rm -rf "$W"' EXIT
mkdir -p "$W/home" "$W/data"
FAIL=0
N=0

# snap NAME PROGRAM ARGS...: the window's PNG in $W/NAME.png (GTK on X11 through mutter's Xwayland: a window's own
# pixels read back from a headless Wayland surface can come back blank)
snap() {
    name=$1
    shift
    N=$((N + 1))
    out="$W/$name.png"
    env -u DISPLAY -u WAYLAND_DISPLAY -u DBUS_SESSION_BUS_ADDRESS -u OSA_DATA -u OCA_DATA -u OOA_DATA HOME="$W/home" OTT_DATA="$W/data" \
        OTT_LAUNCHER_CONFIG="$W/home/launcher.cfg" GDK_BACKEND=x11 NO_AT_BRIDGE=1 GTK_A11Y=none \
        timeout 90 dbus-run-session -- mutter --headless --wayland --virtual-monitor 1400x900 \
        --wayland-display="ott-snap-$$-$N" -- "$@" --snapshot="$out" >"$W/$name.log" 2>&1
    size=$(wc -c <"$out" 2>/dev/null || echo 0)
    if [ "$size" -gt 2000 ]; then
        echo "ok   $name ($size bytes)"
        [ -n "$KEEP" ] && mkdir -p "$KEEP" && cp "$out" "$KEEP/"
    else
        echo "FAIL $name: no snapshot (log below)"
        tail -20 "$W/$name.log"
        FAIL=$((FAIL + 1))
    fi
}

# The data: synthetic SPY stock and options in the quote store, a few orders (as run_ott_cli_tests.sh)
OTT_DATA="$W/data" "$BIN/ott" data synth --out "$W/syn.csv" --underlying SPY --spot 600 --days 3 --seed 1 \
    --strikes 590,600,610 >/dev/null || { echo "FAIL synthetic data"; exit 1; }
OTT_DATA="$W/data" "$BIN/ott" data import --csv "$W/syn.csv" >/dev/null || { echo "FAIL import"; exit 1; }
cat >"$W/crypto.csv" <<'EOF'
time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest
2026-12-08T23:00:00,U,BTC-USD,89990,90010,90000,,,,
2026-12-09T00:02:00,U,BTC-USD,91490,91510,91500,,,,
EOF
OTT_DATA="$W/data" "$BIN/ott" data import --csv "$W/crypto.csv" >/dev/null || { echo "FAIL import crypto"; exit 1; }
for o in "buy SPY 10" "sell SPY 4" "buy SPY261218C00600000 2 --limit 5" "buy BTC-USD 0.25" \
    "buy SPY261218C00610000 1" "sell SPY261218C00610000 1" "buy SPY 3 --limit 1" "cancel 6"; do
    # shellcheck disable=SC2086
    OTT_DATA="$W/data" "$BIN/ott" order $o --yes >/dev/null || { echo "FAIL order $o"; exit 1; }
done

snap launcher "$BIN/ott_launcher"
snap chart "$BIN/ott_chart" --symbol=SPY --source=store
snap cockpit "$BIN/ott_cockpit"
snap positions "$BIN/ott_positions"
snap ticket "$BIN/ott_ticket" --symbol=SPY261218C00600000
snap ticket_combo "$BIN/ott_ticket" "--legs=BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1"
# the windows whose commands read the network: their answers from fixtures/windows/<command>.json (--answers)
A="$(cd "$(dirname "$0")" && pwd)/fixtures/windows"
snap scanner "$BIN/ott_scanner" --answers="$A"
snap plan "$BIN/ott_plan" --answers="$A" --symbol=ALFA
snap chain "$BIN/ott_chain" --answers="$A" --symbol=ALFA "--legs=BTO:ALFA261218C00024000*1|STO:ALFA261218C00026000*1"
snap vol "$BIN/ott_vol" --answers="$A" --symbol=ALFA
snap ticket_broker "$BIN/ott_ticket" --answers="$A" --account=alpaca:paper --symbol=ALFA
snap watch "$BIN/ott_watch" --answers="$A"
snap headlines "$BIN/ott_headlines" --answers="$A"
snap alerts "$BIN/ott_alerts" --answers="$A"
snap alerts_rules "$BIN/ott_alerts" --answers="$A" --page=rules
snap journal "$BIN/ott_journal"
snap trades "$BIN/ott_trades"
snap flow "$BIN/ott_flow"
# the review (phase 4): the SIP fixture's picks, their bars in the bar cache, the labels, a note
FX="$(dirname "$0")/fixtures/windows"
OTT_DATA="$W/data" "$BIN/ott" review record "$FX/scan_sip.json" >/dev/null || { echo "FAIL review record"; exit 1; }
OTT_DATA="$W/data" "$BIN/ott" review record "$FX/scan_swing.json" --at 2026-12-09T18:00 >/dev/null || { echo "FAIL review record swing"; exit 1; }
printf '%s\n' '{"schema":"ott_bars/1","symbol":"ALFA","interval":"5m","source":"test","bars":[[1796826600,24.2,24.3,24.0,24.1,1],[1796826900,24.0,24.1,23.8,24.0,1],[1796827200,24.0,25.3,23.95,25.0,1],[1796827500,25.0,26.5,24.9,26.2,1]]}' >"$W/alfa.json"
printf '%s\n' '{"schema":"ott_bars/1","symbol":"BRVO","interval":"5m","source":"test","bars":[[1796826600,60.5,60.6,60.2,60.5,1],[1796829600,60.5,60.6,60.3,60.4,1],[1796832600,60.4,60.5,58.5,58.7,1]]}' >"$W/brvo.json"
printf '%s\n' '{"schema":"ott_bars/1","symbol":"CHRL","interval":"5m","source":"test","bars":[[1796826600,8.5,8.7,8.45,8.65,1],[1796830200,8.6,8.62,7.85,7.95,1],[1796831100,7.95,8.65,7.9,8.6,1]]}' >"$W/chrl.json"
for f in alfa brvo chrl; do OTT_DATA="$W/data" "$BIN/ott" review import-bars "$W/$f.json" >/dev/null || { echo "FAIL import-bars"; exit 1; }; done
OTT_DATA="$W/data" "$BIN/ott" review label all --cache-only --now 2026-12-10T12:00 >/dev/null
OTT_DATA="$W/data" "$BIN/ott" journal note "waited for a better entry on ALFA and missed the move" --kind missed --symbol ALFA --at 2026-12-09T10:05 >/dev/null || { echo "FAIL note"; exit 1; }
snap scoreboard "$BIN/ott_scoreboard"
# the compare page: made-up OSA, OCA and OOA logs in the scratch home (~/osa_data and so on), never the real ones
mkdir -p "$W/home/osa_data/cores/alpha/trading/webull/virtual" "$W/home/oca_data/cores/beta/trading/coinbase/virtual_winter" \
    "$W/home/ooa_data/cores/gamma"
cat >"$W/home/osa_data/cores/alpha/trading/webull/virtual/2026-12-09.jsonl" <<'EOF'
{"time": "2026-12-09T09:40:00", "event": "placed", "intent": {"ticker": "ALFA", "side": "BUY", "quantity": 100, "client_order_id": "o1"}}
{"time": "2026-12-09T09:41:00", "event": "status", "client_order_id": "o1", "status": "FILLED", "filled_qty": 100, "filled_price": 24}
{"time": "2026-12-09T10:20:00", "event": "placed", "intent": {"ticker": "ALFA", "side": "SELL", "quantity": 100, "client_order_id": "o2"}}
{"time": "2026-12-09T10:21:00", "event": "status", "client_order_id": "o2", "status": "FILLED", "filled_qty": 100, "filled_price": 25.1}
EOF
cat >"$W/home/oca_data/cores/beta/trading/coinbase/virtual_winter/2026-12-09.jsonl" <<'EOF'
{"time":"2026-12-09T03:00:00","event":"closed","product":"BTC-USD","setup":"trend_short","side":"short","how":"stop","entry":90000,"price":91000,"qty":0.1,"gross":-100,"fee":2,"net":-104}
EOF
cat >"$W/home/ooa_data/cores/gamma/journal.jsonl" <<'EOF'
{"time": "2026-12-09T10:00:00", "event": "fill", "symbol": "SPY261218C00600000", "intent": "BTO", "qty": 2, "price": 5, "fee": 0.65, "decision": {"method": "calls"}}
{"time": "2026-12-09T14:00:00", "event": "fill", "symbol": "SPY261218C00600000", "intent": "STC", "qty": 2, "price": 6.2, "fee": 0.65, "realized": 240, "decision": {"method": "calls"}}
EOF
snap scoreboard_compare "$BIN/ott_scoreboard" --page=compare
snap replay "$BIN/ott_replay" --day=2026-12-09
# the brokers (phases 5 and 6): the switches and limits only (Read account is not pressed: no request)
OTT_DATA="$W/data" "$BIN/ott" broker enable alpaca --mode paper --asset stock >/dev/null || { echo "FAIL broker enable"; exit 1; }
snap brokers "$BIN/ott_brokers"
# the taxes: the tax records of run_ott_cli_tests.sh (IRS Publication 550's wash sale), a profile
cat >"$W/trades.csv" <<'EOF'
date,account,symbol,action,qty,price,fees,kind
2026-03-02,brk,XYZ,BUY,100,10,0,stock
2026-04-01,brk,XYZ,SELL,100,7.5,0,stock
2026-04-15,brk,XYZ,BUY,100,8,0,stock
2026-01-15,brk,NVDA,BUY,100,120,0,stock
2026-03-02,brk,NVDA,SELL,100,180,0,stock
2026-06-01,brk,TSLA,BUY,40,300,0,stock
2026-11-02,brk,ABC,BUY,10,50,0,stock
2026-11-20,brk,ABC,SELL,10,40,0,stock
EOF
OTT_DATA="$W/data" "$BIN/ott" tax import "$W/trades.csv" >/dev/null || { echo "FAIL tax import"; exit 1; }
OTT_DATA="$W/data" "$BIN/ott" tax profile --status single --other-income 100000 >/dev/null || { echo "FAIL tax profile"; exit 1; }
snap taxes "$BIN/ott_taxes" --symbol=ABC
snap utilities "$BIN/ott_utilities" --symbol=price_targets
# the settings: the manager's example files, one change (so alerts has an older version)
OTT_DATA="$W/data" HOME="$W/home" "$BIN/ott" manager init >/dev/null || { echo "FAIL manager init"; exit 1; }
sed 's/"daily_cap": 60/"daily_cap": 40/' "$W/data/manager/alerts.json" >"$W/alerts2.json"
OTT_DATA="$W/data" HOME="$W/home" "$BIN/ott" settings set alerts --file "$W/alerts2.json" >/dev/null || { echo "FAIL settings set"; exit 1; }
snap settings "$BIN/ott_settings" --symbol=alerts

[ "$FAIL" -eq 0 ] && echo "$N windows drew" && exit 0
echo "FAIL $FAIL of $N windows"
exit 1
