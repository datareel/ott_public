#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# run_ott_cli_tests.sh OTT_BINARY: the ott command line end to end on synthetic data (no market data, no keys).
#   data synth / import -> quote / chart / screen / chain / price -> order (preview, confirm, fill, cancel, refusals)
#   -> positions / journal -> alerts -> account init / reset -> shorts (borrow table, locate, SSR, borrow fee), option
#   combos, crypto futures, taxes, the process manager. Everything runs in a scratch data folder under
#   $TMPDIR (or /tmp), removed at the end: never ~/ott_data, osa_data, oca_data or ooa_data.
set -u
OTT=$1
T=$(mktemp -d "${TMPDIR:-/tmp}/ott_test_cli.XXXXXX") || exit 1
trap '"$OTT" --data-dir "$T/data" manager stop --force >/dev/null 2>&1; rm -rf "$T"' EXIT   # a failed test leaves no manager
OTT_DATA="$T/data"
export OTT_DATA
fail() { echo "FAIL $*"; exit 1; }
ok() { echo "ok   $*"; }

"$OTT" version | grep -q "^ott " || fail version
ok version

# Data: synthetic SPY stock and options, and a few hand-made crypto prints
"$OTT" data synth --out "$T/syn.csv" --underlying SPY --spot 600 --days 3 --seed 1 --strikes 590,600,610 >/dev/null || fail synth
cat > "$T/crypto.csv" <<'EOF'
time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest
2026-12-08T23:00:00,U,BTC-USD,89990,90010,90000,,,,
2026-12-09T00:01:00,U,BTC-USD,90490,90510,90500,,,,
2026-12-09T00:02:00,U,BTC-USD,91490,91510,91500,,,,
EOF
"$OTT" data import --csv "$T/syn.csv" | grep -q "imported 507 records" || fail "import synthetic"
"$OTT" data import --csv "$T/crypto.csv" | grep -q "store now 510" || fail "import crypto"
"$OTT" data span | grep -q "2026-12-07T09:30:00 ET .. 2026-12-09T16:00:00 ET (510 records)" || fail span
ok "data synth / import / span"

# The data folder guard: no writes inside the production data folders
"$OTT" --data-dir "$T/x/ooa_data" data import --csv "$T/crypto.csv" 2>&1 | grep -q "inside ooa_data" || fail "guard ooa_data"
"$OTT" data import --csv "$T/crypto.csv" --db "$T/osa_data/store" 2>&1 | grep -q "inside osa_data" || fail "guard osa_data"
[ -e "$T/x" ] || [ -e "$T/osa_data" ] && fail "guard created a folder"
ok "write guard"

# Market views
"$OTT" quote SPY | grep -q "SPY  last 586.48" || fail "quote stock"
"$OTT" quote btc-usd | grep -q "BTC-USD  last 91500.00  bid 91490.00  ask 91510.00" || fail "quote crypto"
"$OTT" quote SPY261211C00600000 | grep -q "bid 1.04 x 50  ask 1.09 x 50" || fail "quote option"
"$OTT" quote NOPE 2>/dev/null && fail "quote of an unknown symbol"
"$OTT" chart SPY --30m --height 6 | grep -q "SPY  30m bars: 39" || fail "chart stock"
"$OTT" chart BTC-USD --1m | grep -q "BTC-USD  1m bars: 3" || fail "chart crypto"
"$OTT" chart SPY --7m 2>/dev/null && fail "chart took a bad interval"
"$OTT" screen losers --at 2026-12-09T16:00 | grep -q "SPY  *-1.77%" || fail "screen losers"
"$OTT" screen gainers --at 2026-12-09T00:02 | grep -q "BTC-USD  *+1.67%" || fail "screen gainers"
"$OTT" chain SPY --exp 2026-12-11 --at 2026-12-09T16:00 | grep -q "1.04  *1.09  *30.0%  *+0.16 |  *600.00" || fail chain
"$OTT" price SPY261218P00590000 --at 2026-12-09T16:00 | grep -q "Black-Scholes  *price  *12.5800" || fail "price from the store"
"$OTT" price AAPL270115C00200000 --spot 190 --vol 0.25 --at 2026-12-08 | grep -q "binomial (American, LR) price  *2.7640" || fail "price given spot and vol"
ok "quote / chart / screen / chain / price"

# Orders: preview, confirmation, fills, refusals, cancel
"$OTT" order buy SPY 10 </dev/null >"$T/o0" 2>&1; [ $? = 3 ] || fail "an order placed without confirmation"
grep -q "not confirmed" "$T/o0" || fail "no confirmation message"
[ -e "$OTT_DATA/virtual/orders.csv" ] && fail "an unconfirmed order was written"
"$OTT" order buy SPY 10 --yes | grep -q "order #1 filled: filled 10 at 586.7732" || fail "market stock order"
"$OTT" order buy SPY261218C00600000 2 --limit 5 --yes | grep -q "order #2 accepted" || fail "limit option order"
"$OTT" order buy BTC-USD 0.25 --yes | grep -q "order C1 filled: filled 0.25 at 91510.00, fee 137.265" || fail "crypto order"
"$OTT" order sell BTC-USD 0.1 --yes | grep -q "order C2 filled: filled 0.1 at 91490.00, fee 54.894" || fail "crypto sell"
"$OTT" order sell SPY 20 --yes 2>&1 | grep -q "more than the long position of 10" || fail "oversell refused"
"$OTT" order buy SPY 1 --mode live --yes 2>&1 | grep -q "ott order is virtual only" || fail "live mode refused"
"$OTT" order buy SPY 1 --mode paper --yes 2>&1 | grep -q "ott order is virtual only" || fail "paper mode refused"
"$OTT" order buy SPY 1000 --yes 2>&1 | grep -q "order not entered" || fail "buying power check"
"$OTT" order list | grep -q "#2 .*accepted" || fail "order list"
"$OTT" order cancel 2 --yes | grep -q "order #2 cancelled" || fail cancel
"$OTT" order cancel 1 --yes 2>&1 | grep -q "is not working" || fail "cancel of a filled order"
"$OTT" order sell SPY 10 --yes | grep -q "order #3 filled" || fail "sell to close"
ok "order (confirm, stock, option, crypto, refusals, cancel, close)"

# --json (the windows read these) and --preview (the order ticket: nothing placed)
"$OTT" order buy SPY 5 --limit 580 --preview --json >"$T/pv" || fail "preview --json"
grep -q '"schema": "ott_preview/1"' "$T/pv" || fail "preview schema"
grep -q '"bp_after": ' "$T/pv" || fail "preview buying power"
"$OTT" order buy BTC-USD 0.01 --preview --json | grep -q '"kind": "crypto"' || fail "crypto preview --json"
"$OTT" order buy SPY 5 --limit 580 --preview | grep -q "est price 580.00" || fail "preview text"
"$OTT" order list --json >"$T/ol" || fail "order list --json"
[ "$(grep -c '"state": ' "$T/ol")" = 5 ] || fail "previews placed an order (or the list is off)"
"$OTT" positions --json | grep -q '"schema": "ott_positions/1"' || fail "positions --json"
"$OTT" journal all --json | grep -q '"event": "crypto_fill"' || fail "journal --json"
ok "--json (positions, orders, journal) and --preview"

"$OTT" positions >"$T/p1" || fail positions
grep -q "BTC-USD  *spot  *0.15 " "$T/p1" || fail "crypto position"
grep -q "S:SPY" "$T/p1" && fail "closed position still shown"
"$OTT" positions >"$T/p2"
cmp -s "$T/p1" "$T/p2" || fail "positions differ between two replays"
cp "$OTT_DATA/virtual/journal.jsonl" "$T/j1"
cp "$OTT_DATA/virtual/crypto_journal.jsonl" "$T/cj1"
"$OTT" positions >/dev/null
cmp -s "$T/j1" "$OTT_DATA/virtual/journal.jsonl" || fail "journal not byte-identical on a rebuild"
cmp -s "$T/cj1" "$OTT_DATA/virtual/crypto_journal.jsonl" || fail "crypto journal not byte-identical on a rebuild"
grep -q '"event": "invariant_violation"' "$T/j1" && fail "invariant violation"
ok "positions (replay byte-identical, no violations)"

"$OTT" journal 2026-12-09 >"$T/jn" || fail journal
grep -q "fill order_id=1 symbol=SPY" "$T/jn" || fail "journal fill"
grep -q "cancelled order_id=2" "$T/jn" || fail "journal cancel"
grep -q "crypto_fill order_id=1 symbol=BTC-USD kind=spot action=buy qty=0.25" "$T/jn" || fail "journal crypto fill"
"$OTT" journal 2026-12-01 | grep -q "no journal entries on 2026-12-01" || fail "journal empty day"
"$OTT" trades all | grep -q "closed (.* won, .* lost), .* open; net" || fail "trades"
"$OTT" trades all --json | grep -q '"schema": "ott_trades/1"' || fail "trades --json"
"$OTT" trades 2026-13-40 2>&1 | grep -q "trades \[today" || fail "trades bad day"
ok journal

# Review and learning (docs/review.md): notes, CSV exports, picks, outcome labels on cached bars (no request), the
# scoreboard, replay
FX="$(dirname "$0")/fixtures/windows"
"$OTT" journal note "took the gap too early" --kind lesson --symbol spy --at 2026-12-09T10:40 | grep -q "noted (lesson) at 2026-12-09T10:40:00" || fail "journal note"
"$OTT" journal note --kind bogus x 2>&1 | grep -q "journal note TEXT" || fail "journal note bad kind"
"$OTT" journal 2026-12-09 | grep -q "2026-12-09T10:40:00  note kind=lesson symbol=SPY text=took the gap too early" || fail "journal shows the note"
"$OTT" journal 2026-12-09 --json | grep -q '"event": "note"' || fail "journal --json note"
"$OTT" journal export all --csv "$T/journal.csv" | grep -q "wrote .* journal entries" || fail "journal export"
head -1 "$T/journal.csv" | grep -q "^time,event,symbol,intent,qty,price,fee,realized,order_id,tag,kind,text$" || fail "journal csv header"
grep -q ",note,SPY,.*,lesson,took the gap too early$" "$T/journal.csv" || fail "journal csv note"
"$OTT" trades export all --csv "$T/trips.csv" | grep -q "wrote .* round trips" || fail "trades export"
head -1 "$T/trips.csv" | grep -q "^opened,closed,symbol,kind,direction" || fail "trades csv header"
"$OTT" review record "$FX/scan_sip.json" --at 2026-12-09T09:00 | grep -q "kept 3 picks" || fail "review record sip"
"$OTT" review record "$FX/scan_sip.json" --at 2026-12-09T09:00 | grep -q "(3 already kept)" || fail "review record twice"
"$OTT" review record "$FX/scan_swing.json" --at 2026-12-09T18:00 | grep -q "swing  ECHO long  entry 121 stop 109.8" || fail "review record swing"
"$OTT" review record "$FX/plan.json" 2>&1 | grep -q "not a scan answer" || fail "review record refuses a plan"
"$OTT" review picks 2026-12-09 | grep -q "^2026-12-09T09:30:00 sip    ALFA .* waiting" || fail "review picks"
printf '%s\n' '{"schema":"ott_bars/1","symbol":"ALFA","interval":"5m","source":"test","bars":[[1796826600,24.2,24.3,24.0,24.1,1],[1796826900,24.0,24.1,23.8,24.0,1],[1796827200,24.0,25.3,23.95,25.0,1],[1796827500,25.0,26.5,24.9,26.2,1]]}' > "$T/alfa.json"
printf '%s\n' '{"schema":"ott_bars/1","symbol":"BRVO","interval":"5m","source":"test","bars":[[1796826600,60.5,60.6,58.5,58.7,1]]}' > "$T/brvo.json"
printf '%s\n' '{"schema":"ott_bars/1","symbol":"CHRL","interval":"5m","source":"test","bars":[[1796826600,8.5,8.55,8.45,8.5,1]]}' > "$T/chrl.json"
for f in alfa brvo chrl; do "$OTT" review import-bars "$T/$f.json" | grep -q "^imported" || fail "review import-bars $f"; done
"$OTT" review label all --cache-only --now 2026-12-10T12:00 > "$T/lab"
grep -q "sip ALFA long: t2 +3.12R" "$T/lab" || fail "label t2"
grep -q "sip BRVO long: stop -1.00R" "$T/lab" || fail "label stop"
grep -q "sip CHRL short: no_fill" "$T/lab" || fail "label no fill"
grep -q "labelled 3, waiting 1, failed 0" "$T/lab" || fail "label counts"
"$OTT" review label all --cache-only --now 2026-12-10T12:00 | grep -q "labelled 0, waiting 1" || fail "labels kept once"
"$OTT" review scoreboard > "$T/sb"
grep -q "^sip    all   all  *3  *2  *0  *0  *1  *1  *0  *50.0  *1.06" "$T/sb" || fail "scoreboard sip"
grep -q "2026-12-09  sip ALFA long: t2 +3.12R" "$T/sb" || fail "scoreboard missed win"
"$OTT" review scoreboard --json | grep -q '"schema": "ott_scoreboard/1"' || fail "scoreboard --json"
"$OTT" replay 2026-12-09 > "$T/rp"
grep -q "09:30  sip BRVO long: stop -1.00R" "$T/rp" || fail "replay picks"
grep -q "10:40:00  note symbol=SPY kind=lesson" "$T/rp" || fail "replay note"
grep -q "fill" "$T/rp" || fail "replay journal"
"$OTT" replay 2026-12-09 --json | grep -q '"schema": "ott_replay/1"' || fail "replay --json"
"$OTT" replay 2026-99-01 2>&1 | grep -q "replay DAY" || fail "replay bad day"
"$OTT" review --data-dir "$T/x/osa_data" record "$FX/scan_sip.json" 2>&1 | grep -q "inside osa_data" || fail "review guard"
ok "review (notes, exports, picks, labels, scoreboard, replay)"
# compare: made-up OSA and OOA logs in a scratch folder (never the real data folders)
C="$T/cmp"
mkdir -p "$C/osa/trading/webull/paper" "$C/ooa/cores/rules_x"
cat > "$C/osa/trading/webull/paper/2026-12-08.jsonl" <<'JL'
{"time": "2026-12-08T09:40:00", "event": "placed", "intent": {"ticker": "ABC", "side": "BUY", "quantity": 100, "client_order_id": "o1"}}
{"time": "2026-12-08T09:41:00", "event": "status", "client_order_id": "o1", "status": "FILLED", "filled_qty": 100, "filled_price": 10}
{"time": "2026-12-08T10:00:00", "event": "placed", "intent": {"ticker": "ABC", "side": "SELL", "quantity": 100, "client_order_id": "o2"}}
{"time": "2026-12-08T10:01:00", "event": "status", "client_order_id": "o2", "status": "FILLED", "filled_qty": 100, "filled_price": 10.5}
JL
cat > "$C/ooa/cores/rules_x/journal.jsonl" <<'JL'
{"time": "2026-12-08T10:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "BTO", "qty": 1, "price": 1, "fee": 0.65, "decision": {"method": "puts"}}
{"time": "2026-12-08T11:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "STC", "qty": 1, "price": 0.5, "fee": 0.65, "realized": -50, "decision": {"method": "puts"}}
JL
printf '%s\n' '{"public_name": "kestrel"}' > "$C/ooa/cores/rules_x/core.json"
cott() { "$OTT" compare all --osa-data "$C/osa" --oca-data none --ooa-data "$C/ooa" "$@"; }
cott --period week > "$T/cmp.txt"
grep -q "^2026-12-07 osa/public paper  *sip  *1  *100.0  *\$50.00" "$T/cmp.txt" || fail "compare osa paper"
grep -q "^2026-12-07 ooa/kestrel virtual  *puts  *1  *0.0  *-\$51.30" "$T/cmp.txt" || fail "compare ooa"
grep -q "^total  *osa  *(all)  *1" "$T/cmp.txt" || fail "compare totals"
cott --json | grep -q '"schema": "ott_compare/1"' || fail "compare --json"
cott --platform osa --json > "$T/cmp_p.json"
grep -q '"platform": "osa"' "$T/cmp_p.json" || fail "compare --platform: osa missing"
grep -q '"platform": "ooa"' "$T/cmp_p.json" && fail "compare --platform"
cott --mode virtual > "$T/cmp_m.txt"
grep -q "ooa/kestrel" "$T/cmp_m.txt" || fail "compare --mode: ooa missing"
grep -q "osa/public" "$T/cmp_m.txt" && fail "compare --mode"
grep -q "rules_x" "$T/cmp.txt" && fail "compare: a core by its folder name"
cott --core kestrel | grep -q "ooa/kestrel" || fail "compare --core by code name"
cott --period year 2>&1 | grep -q "period is day, week" || fail "compare bad period"
"$OTT" compare all --osa-data "$C/none" --oca-data none --ooa-data none --platform osa | grep -q "note: osa: no folder" || fail "compare missing folder"
ok "compare (OSA paper, OOA virtual, periods, filters, read only)"

"$OTT" alert add spy --below 590 | grep -q "alert #1: SPY below 590.00" || fail "alert add"
"$OTT" alert add NVDA --above 200 >/dev/null || fail "alert add 2"
"$OTT" alert add NVDA 2>/dev/null && fail "alert add without a level"
"$OTT" alert check --at 2026-12-09T16:00 | grep -q "1 alert(s) fired" || fail "alert check"
"$OTT" alert check --at 2026-12-09T16:00 | grep -q "0 alert(s) fired" || fail "alert fired twice"
"$OTT" alert rm 2 | grep -q "removed alert #2" || fail "alert rm"
"$OTT" alert list | grep -q "#1 .*fired" || fail "alert list"
"$OTT" alert list --json | grep -q '"state": "fired"' || fail "alert list --json"
ok "alert add / check / rm / list"

# The watch lists (offline: no --quotes)
"$OTT" watchlist add spy btc-usd | grep -q "default: 2 symbol" || fail "watchlist add"
"$OTT" watchlist add NVDA AMD --list tech | grep -q "tech: 2 symbol" || fail "watchlist add --list"
"$OTT" watchlist rm SPY | grep -q "default: 1 symbol" || fail "watchlist rm"
"$OTT" watchlist lists --json | grep -q '"name": "tech"' || fail "watchlist lists --json"
grep -q "^BTC-USD$" "$OTT_DATA/watchlist.txt" || fail "watchlist file"
"$OTT" watchlist add X --list "bad name" 2>&1 | grep -q "letters, digits" || fail "watchlist bad name"
"$OTT" watchlist delete --list tech | grep -q "deleted the tech list" || fail "watchlist delete"
"$OTT" watchlist rm BTC-USD >/dev/null || fail "watchlist empty again"
ok "watchlist add / rm / lists / delete"

# The settings: checked before saving, the history, diff, restore
"$OTT" settings list | grep -q "^alerts " || fail "settings list"
echo '{"cooldown_minutes": 30}' >"$T/al.json"
"$OTT" settings set alerts --file "$T/al.json" | grep -q "alerts: saved" || fail "settings set"
echo '{"cooldown_minutes": 31}' >"$T/al.json"
"$OTT" settings set alerts --file "$T/al.json" | grep -q "the version before is " || fail "settings set twice"
echo '{bad' >"$T/bad.json"
"$OTT" settings set alerts --file "$T/bad.json" 2>&1 | grep -q "not saved" || fail "settings set refuses a bad file"
grep -q '"cooldown_minutes": 31' "$OTT_DATA/manager/alerts.json" || fail "settings: the bad file left the good one"
ST=$("$OTT" settings history alerts | head -1)
"$OTT" settings diff alerts "$ST" | grep -q '^-{"cooldown_minutes": 30}' || fail "settings diff"
"$OTT" settings restore alerts "$ST" | grep -q "restored $ST" || fail "settings restore"
grep -q '"cooldown_minutes": 30' "$OTT_DATA/manager/alerts.json" || fail "settings restored file"
"$OTT" settings history alerts --json | grep -q '"schema": "ott_setting_history/1"' || fail "settings history --json"
rm -rf "$OTT_DATA/manager/alerts.json" "$OTT_DATA/settings_history"
"$OTT" util --list --json | grep -q '"name": "average_down"' || fail "util --list --json"
"$OTT" util average_down --held 100 --avg 20 --add 100 --price 14 --json | grep -q '"\$17.00 / share"' || fail "util --json"
ok "settings set / history / diff / restore; util --json"

"$OTT" account init --cash 10000 2>&1 | grep -q "has orders" || fail "account init over orders"
"$OTT" account init --cash 10000 --reset | grep -q "starting cash 10000.00" || fail "account reset"
ls -d "$OTT_DATA"/virtual/reset_* >/dev/null 2>&1 || fail "reset did not keep the old account"
"$OTT" positions | grep -q "cash 10000.00" || fail "account after reset"
ok "account init / reset (old account moved aside)"

# Shorts: a margin account, the borrow table, locate, the borrow fee, SSR
"$OTT" account init --type margin --borrow-rate 0.05 --reset | grep -q "borrow 5.00% a year" || fail "margin account"
"$OTT" order short SPY 1 --at 2026-12-08T10:00 --yes | grep -q "borrow: SPY (easy to borrow), fee 5.00% a year" || fail "etb short"
"$OTT" account init --type margin --reset >/dev/null || fail "reset again"
"$OTT" borrow set SPY htb --rate 0.30 | grep -q "SPY: htb at 30.00% a year" || fail "borrow set"
"$OTT" borrow set SPY htb 2>&1 | grep -q "needs its --rate" || fail "htb without a rate"
"$OTT" borrow | grep -q "SPY  *htb  *30.00%" || fail "borrow list"
"$OTT" order short SPY 10 --at 2026-12-08T10:00 --yes 2>&1 | grep -q "add --locate" || fail "htb short without --locate"
"$OTT" order short SPY 10 --at 2026-12-08T10:00 --locate --yes | grep -q "order #1 filled: filled 10 at 573.0034" || fail "located short"
"$OTT" journal all | grep -q "borrow_fee symbol=SPY shares=10 price=597.03 annual_rate=0.3 days=1 fee=4.9753" || fail "borrow fee"
"$OTT" borrow set SPY none >/dev/null || fail "borrow none"
"$OTT" order short SPY 5 --locate --yes 2>&1 | grep -q "no shares to borrow" || fail "short with no borrow"
"$OTT" borrow rm SPY | grep -q "removed SPY" || fail "borrow rm"
cat > "$T/ssr.csv" <<'END'
time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest
2026-12-08T15:59:00,U,XYZ,,,100,,,,
2026-12-09T10:00:00,U,XYZ,88.9,89.1,89,,,,
END
"$OTT" data import --csv "$T/ssr.csv" >/dev/null || fail "import ssr"
"$OTT" order short XYZ 10 --yes 2>&1 | grep -q "SSR (rule 201) triggered 2026-12-09T10:00:00 ET: 89 is 11.0% below the previous close 100:" || fail "SSR market short"
"$OTT" order short XYZ 10 --limit 88.9 --yes 2>&1 | grep -q "must be above the bid 88.9" || fail "SSR limit at the bid"
"$OTT" order short XYZ 10 --limit 89.05 --yes | grep -q "order #2 " || fail "SSR limit above the bid"
ok "shorts (margin, borrow table, locate, borrow fee, SSR)"

# Option combos and crypto futures
"$OTT" order combo 'BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1' 1 --limit 3 --yes | grep -q "order #3 filled: filled 1 at 2.73" || fail combo
"$OTT" order combo 'BTO:SPY261218C00600000' 1 --yes 2>&1 | grep -q "2 to 4 legs" || fail "one-leg combo"
"$OTT" order list | grep -q "#3 .*COMBO .*2-leg combo .*filled" || fail "combo in the order list"
"$OTT" order short BTC-PERP 0.5 --leverage 5 --yes | grep -q "BTC-PERP -0.5 at 91490.00, 5x, margin 9149.00, liquidation price 99807.2727" || fail "perp short"
"$OTT" order short BTC-USD 1 --yes 2>&1 | grep -q "cannot be sold short" || fail "spot short refused"
"$OTT" order buy BTC-PERP 0.1 --limit 80000 --yes | grep -q "order C2 accepted" || fail "resting perp order"
"$OTT" order cancel C2 --yes | grep -q "order C2 cancelled" || fail "crypto cancel"
"$OTT" order buy BTC-USD 0.000000001 --yes 2>&1 | grep -q "to 8 decimals" || fail "finer than 1e-8"
"$OTT" order buy BTC-USD 1 --leverage 2 --yes 2>&1 | grep -q "leverage is for futures" || fail "spot leverage"
"$OTT" positions | grep -q "BTC-PERP  *perpetual  *-0.5 .*5x  *9149.00  *99807.2727" || fail "perp position"
ok "combos and crypto futures"
# Standalone utilities: ott util needs no data folder (OTT_DATA points nowhere for it)
OTT_DATA="$T/none" "$OTT" util --list | grep -q "average_down" || fail "util list"
OTT_DATA="$T/none" "$OTT" util average_down --held 100 --avg 20 --add 100 --price 14 | grep -q "New average cost  *\$17.00 / share" || fail "util average_down"
OTT_DATA="$T/none" "$OTT" util nope 2>&1 | grep -q "no utility nope" || fail "util unknown"
printf '1\n100\n50\n100\n40\n\nq\n' | OTT_DATA="$T/none" "$OTT" util -i | grep -q "New average cost  *\$45.00 / share" || fail "util interactive"
printf '100\n50\n100\n40\n\nq\n' | "$OTT"-utils average_down -i 2>/dev/null | grep -q "\$45.00" || [ ! -x "$OTT-utils" ] || fail "ott-utils interactive"
[ -e "$T/none" ] && fail "ott util created a data folder"
ok "util"
# The key database: a scratch EPDB database in the scratch data folder, made-up values (skipped without EPDB)
if command -v epdb_auth_tool >/dev/null 2>&1; then
  PW=scratch-password-1
  echo short | "$OTT" keys init 2>&1 | grep -q "at least 8 characters" || fail "keys short password"
  echo $PW | "$OTT" keys init | grep -q "made the keys database $OTT_DATA/keys/ott_keys.ehd" || fail "keys init"
  echo $PW | "$OTT" keys list | grep -q "no keys" || fail "keys list empty"
  printf '%s\nusername=MADE-UP-ID\npassword=MADE-UP-SECRET\n' $PW | "$OTT" keys set alpaca_paper > "$T/k1" || fail "keys set"
  grep -q "saved alpaca_paper (username, password)" "$T/k1" || fail "keys set output"
  grep -q "MADE-UP" "$T/k1" && fail "keys set printed a value"
  echo $PW | "$OTT" keys check alpaca_paper finnhub > "$T/k2"; [ $? = 3 ] || fail "keys check exit code"
  grep -q "alpaca_paper  username set password set" "$T/k2" || fail "keys check"
  grep -q "finnhub  missing" "$T/k2" || fail "keys check missing"
  echo wrong-password | "$OTT" keys list 2>&1 | grep -q "not correct" || fail "keys wrong password"
  echo $PW | "$OTT" keys rm alpaca_paper --yes | grep -q "removed alpaca_paper" || fail "keys rm"
  "$OTT" keys --keys-db "$T/x/osa_data/k.ehd" list 2>&1 | grep -q "inside osa_data" || fail "keys guard"
  grep -rq "MADE-UP" "$OTT_DATA" --exclude-dir=keys && fail "a key value in a file"
  ok "keys (scratch EPDB database)"
else
  echo "skip keys (no epdb_auth_tool)"
fi
# Every key is encrypted: no plain text keys file, no keys encrypt (no EPDB needed)
PK="$T/pk"
OTT_DATA="$PK" "$OTT" keys init --plain --yes </dev/null >/dev/null 2>&1
ls "$PK/keys" 2>/dev/null | grep -q '\.json$' && fail "a plain text keys file was made"
OTT_DATA="$PK" "$OTT" keys encrypt </dev/null >/dev/null 2>&1 && fail "keys encrypt is gone"
ok "keys (encrypted only)"
# The keys database's password from a KMS, a vault or a command (ott keys kms), and the smart card wiring: made-up
# CLIs from automate/tests/fakes first on the PATH (no network, no account), a scratch EPDB database
if command -v epdb_auth_tool >/dev/null 2>&1; then
  FAKES=$(cd "$(dirname "$0")/fakes" && pwd)
  KD="$T/kms"; KPW=scratch-password-3
  export FAKE_LOG="$T/fake.log" FAKE_STORE="$T/fakestore"; mkdir -p "$FAKE_STORE"; : > "$FAKE_LOG"
  kott() { PATH="$FAKES:$PATH" OTT_DATA="$KD" "$OTT" "$@"; }
  echo $KPW | kott keys init > /dev/null || fail "kms: keys init"
  kott keys kms status | grep -q "no KMS or vault unlock" || fail "kms status with none"
  kott keys kms providers | grep -q "^  azure" || fail "kms providers"
  echo wrong-password-1 | kott keys kms setup --provider vault --kv-path secret/ott 2>&1 | grep -q "nothing stored" || fail "kms setup with a wrong password"
  [ -e "$KD/keys/ott_keys_unlock.json" ] && fail "kms setup saved with a wrong password"
  echo $KPW | kott keys kms setup --provider aws 2>&1 | grep -q "aws needs --key-id" || fail "kms setup checks its settings"
  for P in aws gcp azure vault command; do
    case $P in
      aws) set -- --key-id alias/ott-test --region us-east-1 ;;
      gcp) set -- --key projects/p/locations/global/keyRings/r/cryptoKeys/k ;;
      azure) set -- --vault ott-test --secret ott-keys ;;
      vault) set -- --kv-path secret/ott/keys ;;
      command) printf '%s\n' $KPW > "$FAKE_STORE/cmdpw"; set -- --unlock-command "pwcmd --get ott" ;;
    esac
    echo $KPW | kott keys kms setup --provider $P "$@" | grep -q "password now comes from $P" || fail "kms setup $P"
    kott keys kms status | grep -q "provider:  $P" || fail "kms status $P"
    kott keys kms test </dev/null | grep -q "$P unlocked" || fail "kms test $P"
    kott keys list </dev/null | grep -q "no keys" || fail "kms: keys list through $P"
    grep -q "$KPW" "$KD/keys/ott_keys_unlock.json" && fail "kms: the password in the settings ($P)"
    kott keys kms remove --yes | grep -q "removed" || fail "kms remove $P"
  done
  grep -q "$KPW" "$FAKE_LOG" && fail "kms: the password in a tool's arguments"
  ls -A "$KD/keys" | grep -q '^\.ott_unlock_' && fail "kms: a temporary file left"
  [ "$(stat -c %a "$KD/keys")" = 700 ] || fail "kms: keys folder mode"
  # --unlock-command on one command; --no-kms asks for the password even with settings saved
  kott keys --unlock-command "pwcmd --get ott" list </dev/null | grep -q "no keys" || fail "kms: --unlock-command"
  echo $KPW | kott keys kms setup --provider vault --kv-path secret/ott/keys > /dev/null || fail "kms setup vault again"
  echo $KPW | kott keys --no-kms list | grep -q "no keys" || fail "kms: --no-kms"
  rm -f "$FAKE_STORE"/vault_*
  kott keys list </dev/null 2>&1 | grep -q "vault unlock: vault failed.*--no-kms asks for the password" || fail "kms: a failing provider"
  kott keys kms remove --yes > /dev/null
  # the smart card: the PIN goes to epdb_auth_tool on standard input, never in its arguments
  export FAKE_PIN=246813
  echo $FAKE_PIN | kott keys --smartcard --smartcard-slot 1 --epdb-auth-tool "$FAKES/fake_epdb" list > /dev/null || fail "smartcard list"
  grep -q "epdb --non-interactive --quiet --smartcard --smartcard-pin-fd=0 --smartcard-slot=1 --db-list" "$FAKE_LOG" || fail "smartcard arguments"
  grep -q "epdb pin-on-stdin" "$FAKE_LOG" || fail "smartcard PIN on standard input"
  grep -q "$FAKE_PIN" "$FAKE_LOG" && fail "smartcard PIN in the arguments"
  printf '%s\n' $FAKE_PIN | kott keys --smartcard init 2>&1 | grep -q "add a smart card after" || fail "smartcard init refused"
  echo $KPW | kott keys smartcard add --smartcard-cert-id 02 --epdb-auth-tool "$FAKES/fake_epdb" | grep -q "the smart card has access" || fail "smartcard add"
  grep -q "epdb --non-interactive --quiet --password-fd=0 --add-smartcard-cert --smartcard-cert-id=02" "$FAKE_LOG" || fail "smartcard add arguments"
  ok "keys kms (aws, gcp, azure, vault, command; fake CLIs) and smart card wiring"
else
  echo "skip keys kms and smart card (no epdb_auth_tool)"
fi
# The data sources, offline (no request is sent: list, show, order; an unknown source or interval)
"$OTT" sources list | grep -q "^coinbase  \[free\]" || fail "sources list"
"$OTT" sources show finra | grep -q '"min_interval_ms": 1000' || fail "sources show"
"$OTT" sources order bars_daily | grep -qF "bars_daily: coinbase, yfinance, alpaca, kraken, stooq (off), tiingo, twelvedata, massive, fmp, alphavantage" || fail "sources order"
"$OTT" sources order bars_daily --set yfinance,coinbase | grep -q "yfinance, coinbase, alpaca, kraken, .*  (order.json)" || fail "sources order set"
grep -q '"yfinance"' "$OTT_DATA/sources/order.json" || fail "sources order.json"
"$OTT" sources order bars_daily --set finra 2>&1 | grep -q "finra has no bars_daily" || fail "sources order refused"
"$OTT" sources order bars_daily --reset | grep -qF "bars_daily: coinbase, yfinance, alpaca, kraken, stooq (off), tiingo, twelvedata, massive, fmp, alphavantage" || fail "sources order reset"
echo '{"name":"finra","enabled":false}' > "$OTT_DATA/sources/finra.json"
"$OTT" sources list | grep -q "^finra (off)" || fail "sources settings file"
echo '{"name":"finra","bogus":1}' > "$OTT_DATA/sources/finra.json"
"$OTT" sources list 2>&1 | grep -q "unknown setting bogus" || fail "sources bad settings"
rm "$OTT_DATA/sources/finra.json"
"$OTT" fetch bars AAPL --source nobody 2>&1 | grep -q "no source nobody" || fail "fetch unknown source"
"$OTT" fetch bars AAPL --interval 2m 2>&1 | grep -q "interval" || fail "fetch bad interval"
"$OTT" fetch earnings </dev/null 2>&1 | grep -q "no key finnhub" || fail "fetch keyed without keys"
"$OTT" fetch bea T10101 </dev/null 2>&1 | grep -q "no key bea in ott keys" || fail "fetch bea without a key"
"$OTT" fetch rss --feed nope 2>&1 | grep -q "no feed nope (fed_press" || fail "fetch rss unknown feed"
"$OTT" fetch chain AAPL --source cboe 2>&1 | grep -q "cboe: turned off" || fail "fetch chain cboe off"
"$OTT" fetch short-interest 2>&1 | grep -q "short-interest SYMBOL" || fail "fetch short-interest usage"
"$OTT" sources --data-dir "$T/x/osa_data" order bars_daily --set coinbase 2>&1 | grep -q "inside osa_data" || fail "sources guard"
# the repo's data/sources/<name>.json are the built-in settings, written out (they must not drift)
for f in "$(dirname "$0")"/../../data/sources/*.json; do
  n=$(basename "$f" .json)
  OTT_DATA="$T/none" "$OTT" sources show "$n" | cmp -s - "$f" || fail "data/sources/$n.json differs from the built-in settings"
done
ok "sources (offline)"
# The standalone data jobs: refused on a shared node; settings checked (no job is run here: they read the network)
OTT_STANDALONE= "$OTT" jobs list | grep -q "^shared node: the jobs do not run" || fail "jobs list shared"
OTT_STANDALONE=1 "$OTT" jobs list | grep -q "^bars_intraday  the watch list" || fail "jobs list"
OTT_STANDALONE= "$OTT" jobs run all 2>&1 | grep -q "this is a shared node" || fail "jobs refused on a shared node"
echo '{"bars_intraday": {"every_minutes": 15}}' > "$OTT_DATA/jobs.json"
OTT_STANDALONE=1 "$OTT" jobs list | grep -q "every 15 min" || fail "jobs.json"
echo '{"nope": {}}' > "$OTT_DATA/jobs.json"
OTT_STANDALONE=1 "$OTT" jobs list 2>&1 | grep -q "no job nope" || fail "jobs.json unknown job"
rm "$OTT_DATA/jobs.json"
OTT_STANDALONE=1 "$OTT" jobs run nope --data-dir "$T/y/ooa_data" 2>&1 | grep -q "inside ooa_data" || fail "jobs guard"
ok "jobs (offline)"
"$OTT" technicals 2>&1 | grep -q "technicals SYMBOL" || fail "technicals usage"
"$OTT" technicals AAPL --interval 2m 2>&1 | grep -q "interval" || fail "technicals bad interval"
"$OTT" cip 2>&1 | grep -q "cip PAIR" || fail "cip usage"
"$OTT" scan sip --help 2>&1 | grep -q "scan sip --inputs DIR" || fail "scan sip usage"
"$OTT" plan --help 2>&1 | grep -q "plan SYMBOL" || fail "plan usage"
"$OTT" scan swing --help 2>&1 | grep -q "TAM swing trade model" || fail "scan swing usage"
"$OTT" scan long --help 2>&1 | grep -q "FAM long hold" || fail "scan long usage"
"$OTT" cone --help 2>&1 | grep -q "SIP forecast cone" || fail "cone usage"
"$OTT" patterns --help 2>&1 | grep -q "pattern detectors" || fail "patterns usage"
"$OTT" options --help 2>&1 | grep -q "options plan" || fail "options usage"
"$OTT" news --help 2>&1 | grep -q "news rating" || fail "news usage"
"$OTT" scan sip --inputs "$T/nope" 2>&1 | grep -q "sip: " || fail "scan sip without inputs"
# Taxes (offline): import, wash sales (IRS Publication 550's example), the estimate, Form 8949, harvest, the guard
cat > "$T/trades.csv" <<'EOF2'
date,account,symbol,action,qty,price,fees,kind
2026-03-02,brk,XYZ,BUY,100,10,0,stock
2026-04-01,brk,XYZ,SELL,100,7.5,0,stock
2026-04-15,brk,XYZ,BUY,100,8,0,stock
2026-01-15,brk,NVDA,BUY,100,120,0,stock
2026-03-02,brk,NVDA,SELL,100,180,0,stock
2026-06-01,brk,TSLA,BUY,40,300,0,stock
2026-11-02,brk,ABC,BUY,10,50,0,stock
2026-11-20,brk,ABC,SELL,10,40,0,stock
EOF2
"$OTT" tax import "$T/trades.csv" | grep -q "imported 8 trade" || fail "tax import"
"$OTT" tax import "$T/trades.csv" | grep -q "8 already there" || fail "tax import twice"
"$OTT" tax profile --status single --other-income 100000 | grep -q "(saved)" || fail "tax profile"
"$OTT" tax profile --status bogus 2>&1 | grep -q "single|mfj|mfs|hoh" || fail "tax profile status"
"$OTT" tax report | grep -q "250.00 -> lot #" || fail "tax report wash sale"
"$OTT" tax report | grep -q "short term (8949 part I) .*5900.00" || fail "tax report short term"
"$OTT" tax estimate | grep -q "the trades' tax \$1298.00" || fail "tax estimate"
"$OTT" tax 8949 | grep -q "^8949,I,A,100 sh XYZ,03/02/2026,04/01/2026,750.00,1000.00,W,250.00,0.00,brk" || fail "tax 8949"
"$OTT" tax harvest --price TSLA=240 --date 2026-12-08 --mode st | grep -q "SELL 40 TSLA lot" || fail "tax harvest"
"$OTT" tax wash ABC --date 2026-12-08 | grep -q "first safe day is 2026-12-21" || fail "tax wash guard"
"$OTT" tax wash ABC --date 2026-12-21 | grep -q "^OK" || fail "tax wash guard after the window"
"$OTT" tax methods TSLA 10 --price 250 --date 2026-12-08 | grep -q "fifo: lot #" || fail "tax methods"
"$OTT" tax report --json | grep -q '"disallowed": 250' || fail "tax report --json"
"$OTT" tax estimate --json | grep -q '"trades_tax": 1298' || fail "tax estimate --json"
"$OTT" tax lots --json | grep -q '"schema": "ott_tax_lots/1"' || fail "tax lots --json"
"$OTT" tax harvest --price TSLA=240 --date 2026-12-08 --mode st --json | grep -q '"symbol": "TSLA"' || fail "tax harvest --json"
"$OTT" tax wash ABC --date 2026-12-08 --json | grep -q '"safe_day": "2026-12-21"' || fail "tax wash --json"
ok "tax (lots, wash sales, estimate, 8949, harvest, guard)"
# the wash sale warning for one order (docs/tax.md, "Wash sale warnings"): it warns, exit 3, never blocks
"$OTT" tax wash ABC --qty 5 --price 30 --account brk --date 2026-12-08 > "$T/ww"
[ $? = 3 ] && grep -q "washes \$50.00 of loss" "$T/ww" && grep -q "+\$10.00/share" "$T/ww" || fail "tax wash --qty (a buy back)"
"$OTT" tax wash ABC --qty 5 --price 30 --account brk --date 2026-12-21 | grep -q "^OK" || fail "tax wash --qty after the window"
"$OTT" tax wash TSLA --side sell --qty 40 --price 240 --account brk --date 2026-12-08 | grep -q "before 2027-01-08 washes" ||
  fail "tax wash --side sell (the buy back date)"
"$OTT" tax wash ABC --qty 5 --price 30 --account brk --date 2026-12-08 --json | grep -q '"disallowed": 50' || fail "tax wash --qty --json"
"$OTT" tax windows --date 2026-12-08 | grep -q "LOSS  ABC sold 2026-11-20 .*window closes 2026-12-20" || fail "tax windows"
"$OTT" tax windows --date 2026-12-08 --json | grep -q '"schema": "ott_tax_windows/1"' || fail "tax windows --json"
ok "tax wash sale warnings (one order's what-if, the open windows)"
# Brokers (docs/brokers.md): recorded answers only (--recorded: no network, no key); the switches, the risk gate and
# the refusals
BA="$(dirname "$0")/fixtures/broker_alpaca.json"
"$OTT" broker list | grep -q "^  live    stock off, short off, option off" || fail "broker list: everything starts off"
"$OTT" broker account alpaca --mode live >/dev/null 2>&1; [ $? = 3 ] || fail "live is off: no request at all"
"$OTT" broker account alpaca --recorded "$BA" | grep -q "equity        25000.00" || fail "broker account (recorded)"
"$OTT" broker positions alpaca --recorded "$BA" --json | grep -q '"schema": "ott_broker_positions/1"' || fail "broker positions --json"
"$OTT" broker orders alpaca --recorded "$BA" | grep -q "ord-1  *F  *buy" || fail "broker orders"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --preview > "$T/bp" 2>&1
[ $? = 3 ] && grep -q "paper stock trading on alpaca is off" "$T/bp" || fail "the gate refuses while paper is off"
"$OTT" broker enable alpaca --mode live --asset stock >/dev/null 2>&1 && fail "live on without the typed confirmation"
"$OTT" broker enable alpaca --mode paper --asset stock | grep -q "stock: ON" || fail "broker enable paper"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --recorded "$BA" --preview > "$T/bp" 2>&1
[ $? = 3 ] && grep -q "name the planned stop" "$T/bp" || fail "the gate wants a risk stop"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --preview --json > "$T/bp" ||
  fail "order preview passes"
grep -q '"ok": true' "$T/bp" && grep -q '"url": "https://paper-api.alpaca.markets/v2/orders"' "$T/bp" || fail "preview request"
# the wash sale warning on a broker order: F sold at a loss 5 days ago in the alpaca account (a scratch data folder)
W="$T/wash_data"
printf 'date,account,symbol,action,qty,price,fees,kind\n%s,alpaca,F,BUY,10,14,0,stock\n%s,alpaca,F,SELL,10,12,0,stock\n' \
  "$(date -d '-60 days' +%F)" "$(date -d '-5 days' +%F)" > "$T/wash.csv"
"$OTT" tax import "$T/wash.csv" --data-dir "$W" >/dev/null && "$OTT" broker enable alpaca --mode paper --asset stock --data-dir "$W" >/dev/null ||
  fail "wash sale warning setup"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --preview --data-dir "$W" > "$T/bp" 2>&1
[ $? = 0 ] && grep -q "WASH SALE WARNING (not blocked): BUY 2 F at alpaca" "$T/bp" && grep -q "gate: passes" "$T/bp" ||
  fail "a broker buy warns of a wash sale and is not blocked"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --preview --json --data-dir "$W" |
  grep -q '"disallowed": 4' || fail "the wash sale in the preview's JSON"
"$OTT" broker order alpaca --symbol F --side sell --intent open --qty 2 --limit 11.80 --risk-stop 12.20 --recorded "$BA" --preview 2>&1 |
  grep -q "paper short trading on alpaca is off" || fail "a short has its own switch"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" 2>&1 | grep -q "add --yes" ||
  fail "an order needs --yes"
# bracket, oco and trailing stop orders (previews: nothing sent, nothing logged)
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --class bracket --take-profit 12.60 --stop-loss 11.40 \
  --recorded "$BA" --preview --json > "$T/bp" || fail "bracket preview (its stop loss is the planned stop)"
grep -q '"order_class": "bracket"' "$T/bp" && grep -q '"stop_price": "11.40"' "$T/bp" || fail "bracket request"
"$OTT" broker order alpaca --symbol F --side sell --qty 2 --class oco --take-profit 12.60 --stop-loss 11.40 --price 11.80 \
  --recorded "$BA" --preview | grep -q "gate: passes" || fail "oco preview (an exit)"
# a close must lower a held position (F: 10 long, an open buy of 5): anything else is an opening order to the gate
"$OTT" broker order alpaca --symbol F --side sell --intent close --qty 10 --limit 11.80 --recorded "$BA" --preview | grep -q "gate: passes" ||
  fail "a close of the position passes the limits"
"$OTT" broker order alpaca --symbol XYZ --side sell --intent close --qty 2 --limit 11.80 --recorded "$BA" --preview > "$T/bp" 2>&1
[ $? = 3 ] && grep -q "taken as an opening order: --intent close but no position in XYZ" "$T/bp" || fail "a close with nothing held"
"$OTT" broker order alpaca --symbol F --side sell --intent close --qty 12 --limit 11.80 --recorded "$BA" --preview > "$T/bp" 2>&1
[ $? = 3 ] && grep -q "12 of F is more than the position (10)" "$T/bp" || fail "a close bigger than the position"
"$OTT" broker order alpaca --symbol F --side sell --qty 2 --trail-percent 1.5 --price 11.80 --recorded "$BA" --preview --json |
  grep -q '"trail_percent": "1.5"' || fail "trailing stop preview"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --class bracket --take-profit 11.00 --stop-loss 11.40 \
  --recorded "$BA" --preview > "$T/bp" 2>&1
[ $? = 2 ] && grep -q "take profit is above the stop loss" "$T/bp" || fail "a bracket's prices on the wrong sides"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --yes | grep -q "order ord-2 accepted" ||
  fail "order sent (recorded)"
printf '{"database": "%s/none.ehd"}\n' "$T" > "$T/drs.json"   # a drsecrets copy (no database: no key, no request)
OTT_DRSECRETS="$T/drs.json" "$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --yes 2>&1 |
  grep -q "drsecrets copy (OSA's accounts): OTT only reads them" || fail "no write with the drsecrets copy's keys"
"$OTT" broker cancel alpaca ord-2 --recorded "$BA" --yes | grep -q "cancel sent" || fail "cancel (recorded)"
"$OTT" broker risk set max_order_value=10 --mode paper | grep -q "max_order_value *10" || fail "risk set"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --yes 2>&1 | grep -q "over max_order_value" ||
  fail "the gate's max_order_value"
"$OTT" broker risk set max_order_value=nope --mode paper >/dev/null 2>&1 && fail "a bad limit"
# the throttles (a runaway loop): one order was sent this minute and today
"$OTT" broker risk set max_order_value=25000 max_orders_minute=1 --mode paper | grep -q "max_orders_minute *1" || fail "risk set throttle"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --yes 2>&1 |
  grep -q "orders sent in the last minute: max_orders_minute is 1" || fail "the gate's max_orders_minute"
"$OTT" broker replace alpaca ord-2 --qty 2 --limit 11.80 --recorded "$BA" --yes 2>&1 |
  grep -q "orders and replaces in the last minute: max_orders_minute is 1" || fail "a replace is throttled too"
"$OTT" broker replace alpaca ord-2 --qty 5000 --limit 11.80 --recorded "$BA" --yes 2>&1 |
  grep -q "over max_order_value" || fail "a replace cannot grow past max_order_value"
"$OTT" broker risk set max_orders_minute=0 max_orders_day=1 --mode paper >/dev/null || fail "risk set max_orders_day"
"$OTT" broker order alpaca --symbol F --side buy --qty 2 --limit 11.80 --risk-stop 11.40 --recorded "$BA" --yes 2>&1 |
  grep -q "1 opening orders sent today: max_orders_day is 1" || fail "the gate's max_orders_day"
"$OTT" broker risk --mode live | grep -q "max_orders_minute *5" || fail "live throttle default"
"$OTT" broker log | grep -c "alpaca" | grep -q "^8$" || { "$OTT" broker log; fail "broker log (2 sent, 6 refused; a preview is not logged)"; }
"$OTT" broker disable alpaca --mode paper --asset stock | grep -q "stock: off" || fail "broker disable"
grep -q '"stock": false' "$OTT_DATA/trading/brokers.json" || fail "brokers.json"
# the kill switch: every switch off at once, no confirmation, nothing sent
"$OTT" broker enable alpaca --mode paper --asset stock >/dev/null && "$OTT" broker enable alpaca --mode paper --asset option >/dev/null ||
  fail "enable two switches"
"$OTT" broker halt | grep -q "HALT: 2 switch(es) turned off" || fail "broker halt"
grep -q '"stock": true\|"option": true' "$OTT_DATA/trading/brokers.json" && fail "halt left a switch on"
"$OTT" broker halt alpaca --mode live | grep -q "HALT: 0 switch(es)" || fail "halt with nothing on"
"$OTT" broker halt nobroker >/dev/null 2>&1 && fail "halt of an unknown broker"
"$OTT" broker log | grep -q "halt" || fail "the halt is logged"
printf 'not json\n' > "$OTT_DATA/trading/risk.json"   # a damaged risk file never stops the kill switch
"$OTT" broker halt | grep -q "HALT" || fail "halt with a damaged risk.json"
rm -f "$OTT_DATA/trading/risk.json"
grep -rq "APCA-API-SECRET\|PA00TEST" "$OTT_DATA/trading/broker_log.jsonl" && fail "the log holds no key and no account"
ok "brokers (recorded: list, reads, switches, risk gate, throttles, halt, preview, order, cancel, log)"

# The process manager (offline: no job reads the network, no channel sends): the watchers on the local files, the
# manager started in the background, a test event through the router to the event log, a job run, stopped
"$OTT" tax wash --all --date 2026-12-08 --events "$T/wash.ev" | grep -q "^wash sale windows (1 symbols.*1 event" || fail "tax wash --all"
grep -q '"key":"wash:ABC:2026-12-21"' "$T/wash.ev" || fail "wash event"
"$OTT" watch positions --events "$T/pos.ev" | grep -q "^positions (" || fail "watch positions"
"$OTT" watch bogus 2>&1 | grep -q "watch gainers" || fail "watch usage"
"$OTT" manager jobs | grep -q "^scan_sip .*at 08:45 09:45" || fail "manager jobs"
"$OTT" manager jobs | grep -q "^feed  *no  *any" || fail "manager jobs: the feed is off until turned on"
# the real time feeds: only the checks before a connection (the suite never connects)
"$OTT" feed status 2>&1 | grep -q "no feed status yet" || fail "feed status before a run"
"$OTT" feed run --pairs AAPL 2>&1 | grep -q "is not a pair" || fail "feed run refuses a stock as a pair"
"$OTT" feed run --stocks BTC-USD 2>&1 | grep -q "is a crypto pair" || fail "feed run refuses a pair as a stock"
"$OTT" feed bogus 2>&1 | grep -q "feed run \[--pairs" || fail "feed usage"
"$OTT" manager init | grep -q "wrote .*alerts.json" || fail "manager init"
"$OTT" manager service systemd | grep -q "^ExecStart=.* manager run" || fail "manager service systemd"
"$OTT" manager service cron | grep -q "manager ensure" || fail "manager service cron"
"$OTT" manager status >/dev/null; [ $? = 3 ] || fail "manager status when stopped"
"$OTT" manager run-now news 2>&1 | grep -q "not running" || fail "run-now when stopped"
echo '{"rules": [], "quiet": null}' > "$OTT_DATA/manager/alerts.json"
OFF='{"enabled": false}'
cat > "$OTT_DATA/manager/manager.json" <<EOF3
{"jobs": {"gainers": $OFF, "crypto_movers": $OFF, "prices": $OFF, "news": $OFF, "positions": $OFF, "earnings": $OFF,
 "wash": $OFF, "scan_sip": $OFF, "scan_swing": $OFF, "scan_cip": $OFF, "halts": $OFF, "options_watch": $OFF, "data_jobs": $OFF, "feed": $OFF,
 "probe": {"args": ["tax", "wash", "--all", "--date", "2026-12-08"], "every_minutes": 60, "market": "any", "what": "the test job"}}}
EOF3
"$OTT" manager start | grep -q "started the manager" || fail "manager start"
"$OTT" manager start | grep -q "already running" || fail "manager start twice"
"$OTT" manager test urgent | grep -q "test: sent" || fail "manager test"
"$OTT" manager run-now nojob 2>&1 | grep -q "no job nojob" || fail "run-now unknown job"
"$OTT" manager pause probe | grep -q "sent" || fail "manager pause"
"$OTT" manager resume probe | grep -q "sent" || fail "manager resume"
n=0
while [ $n -lt 30 ]; do
  "$OTT" alerts list --all 2>/dev/null | grep -q "wash  *ABC: a buy before 2026-12-21" && "$OTT" alerts list | grep -q "test alert" &&
    "$OTT" manager status | grep -q "^probe  *idle" && break
  sleep 1; n=$((n + 1))
done
"$OTT" alerts list | grep -q "urgent  test  *test alert.*(no rule)" || fail "alerts list (the test event)"
"$OTT" alerts list --all | grep -q "low  *wash  *ABC: a buy before 2026-12-21" || fail "alerts list (the probe job's event)"
"$OTT" manager status | grep -q "^probe  *idle .*every 60 min" || { "$OTT" manager status; "$OTT" manager stop; fail "manager status"; }
"$OTT" manager status --json | grep -q '"running": true' || fail "manager status --json"
"$OTT" alerts mute ABC | grep -q "muted ABC" || fail "alerts mute"
"$OTT" alerts rules | grep -q '"ABC"' || fail "alerts rules"
"$OTT" alerts unmute ABC | grep -q "unmuted ABC" || fail "alerts unmute"
grep -q "job_probe\|=== " "$OTT_DATA/logs/job_probe.log" || fail "the job's log"
"$OTT" manager stop | grep -q "stopped the manager" || fail "manager stop"
"$OTT" manager status >/dev/null; [ $? = 3 ] || fail "manager status after the stop"
ok "process manager (watchers, start, test event, job events, status, mute, stop)"
# the rules editor (the manager stopped: nothing is sent)
rm -f "$OTT_DATA/manager/alerts.json"
"$OTT" alerts rule set "my names" --channels pushover,ntfy --min-priority high --kinds news,halt --symbols nvda,amd --cooldown 30 |
  grep -q "added the rule my names" || fail "alerts rule set (new)"
"$OTT" alerts rules --json | grep -q '"name": "desktop"' || fail "alerts rule set keeps the built-in rules"
"$OTT" alerts rules --json | grep -q '"NVDA"' || fail "alerts rule symbols in upper case"
"$OTT" alerts rule set "my names" --cooldown default --enabled no | grep -q "changed the rule my names" || fail "alerts rule set (change)"
grep -q '"cooldown_minutes"' "$OTT_DATA/manager/alerts.json" && fail "alerts rule --cooldown default"
"$OTT" alerts rule enable "my names" | grep -q "enabled the rule my names" || fail "alerts rule enable"
"$OTT" alerts rule disable phone | grep -q "disabled the rule phone" || fail "alerts rule disable"
"$OTT" alerts rule set x --channels email,sms 2>&1 | grep -q "is not a channel" || fail "alerts rule refuses an unknown channel"
"$OTT" alerts rule set x --min-priority loud --channels desktop 2>&1 | grep -q "low, normal, high or urgent" || fail "alerts rule refuses a priority"
"$OTT" alerts rule set x 2>&1 | grep -q "needs --channels" || fail "alerts rule set (new) needs channels"
"$OTT" alerts rule rm nosuch 2>&1 | grep -q "no rule named nosuch" || fail "alerts rule rm (unknown)"
"$OTT" alerts rule rm "my names" | grep -q "removed the rule my names" || fail "alerts rule rm"
"$OTT" alerts rules --json | grep -q '"schema": "ott_alert_rules/1"' || fail "alerts rules --json"
"$OTT" alerts rules --json | grep -q '"my names"' && fail "alerts rule rm left the rule"
ok "alert rules (set, change, enable, disable, rm, the checks)"
echo "all passed"
