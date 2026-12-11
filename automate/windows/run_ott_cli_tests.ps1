# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# run_ott_cli_tests.ps1 OTT_BINARY: the Windows twin of automate/tests/run_ott_cli_tests.sh, step for step: the ott
# command line end to end on synthetic data (no market data, no keys).
#   data synth / import -> quote / chart / screen / chain / price -> order (preview, confirm, fill, cancel, refusals)
#   -> positions / journal -> alerts -> account init / reset -> shorts (borrow table, locate, SSR, borrow fee), option
#   combos, crypto futures, util, keys (scratch EPDB database), sources and jobs (offline), taxes, the process manager.
# Everything runs in a scratch data folder under $env:TEMP, removed at the end: never the user's ott_data, osa_data,
# oca_data or ooa_data. The patterns are the shell script's, written as .NET regular expressions.
#
#   powershell -ExecutionPolicy Bypass -File automate\windows\run_ott_cli_tests.ps1 cpp\bin\ott.exe
param([Parameter(Mandatory = $true)][string]$Ott)
$ErrorActionPreference = 'Continue'
# what PowerShell pipes to ott: UTF-8 with no byte order mark (under some hosts it is UTF-16, and a piped password
# would arrive as other bytes)
$OutputEncoding = New-Object System.Text.UTF8Encoding $false
$Ott = (Resolve-Path $Ott).Path
$T = Join-Path $env:TEMP ('ott_test_cli.' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $T | Out-Null
$env:OTT_DATA = Join-Path $T 'data'
$script:Code = 0

# a failed test leaves no manager running (the process manager section starts one)
function Fail([string]$m) {
  Write-Output "FAIL $m"
  & $Ott --data-dir $env:OTT_DATA manager stop --force 2>&1 | Out-Null
  Remove-Item -Recurse -Force $T -ErrorAction SilentlyContinue
  exit 1
}
function Ok([string]$m) { Write-Output "ok   $m" }
# Run ott with the arguments; $In = the standard input ("" = none). Returns stdout + stderr as one text; exit code in $script:Code
function Ott([string[]]$A, [string]$In = '') {
  if ($In -ne '') {
    # standard input from a file through cmd (PowerShell's pipe to a native program re-encodes the text, UTF-16 under
    # some hosts, so an 8 character password check would see other bytes)
    $f = Join-Path $T 'stdin.txt'
    [IO.File]::WriteAllText($f, $In + "`n")
    $line = ($A | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $o = cmd /c "`"`"$script:Ott`" $line < `"$f`" 2>&1`""
  } else { $o = @() | & $script:Ott @A 2>&1 }
  $script:Code = $LASTEXITCODE
  return (($o | ForEach-Object { "$_" }) -join "`n")
}
function Has([string]$Text, [string]$Re) { return [regex]::IsMatch($Text, $Re, [Text.RegularExpressions.RegexOptions]::Multiline) }
# ott ARGS must print a line matching RE, else fail MSG
function Must([string[]]$A, [string]$Re, [string]$Msg, [string]$In = '') {
  $out = Ott $A $In
  if (-not (Has $out $Re)) { Fail "$Msg (ott $($A -join ' ') said: $out)" }
}
# ott ARGS must succeed (exit 0), else fail MSG
function Runs([string[]]$A, [string]$Msg) { Ott $A | Out-Null; if ($script:Code -ne 0) { Fail $Msg } }
# ott ARGS must fail (exit not 0), else fail MSG
function Refused([string[]]$A, [string]$Msg) { Ott $A | Out-Null; if ($script:Code -eq 0) { Fail $Msg } }
# the same ott with another data folder
function WithData([string]$Dir, [scriptblock]$B) { $old = $env:OTT_DATA; $env:OTT_DATA = $Dir; try { & $B } finally { $env:OTT_DATA = $old } }
function WriteLf([string]$Path, [string[]]$Lines) { [IO.File]::WriteAllText($Path, (($Lines -join "`n") + "`n")) }
function SameText([string]$A, [string]$B) { return ($A -replace "`r", '') -eq ($B -replace "`r", '') }
function Hash([string]$P) { return (Get-FileHash -Algorithm SHA256 $P).Hash }

Must @('version') '^ott ' 'version'
Ok 'version'

# Data: synthetic SPY stock and options, and a few hand-made crypto prints
Runs @('data', 'synth', '--out', "$T\syn.csv", '--underlying', 'SPY', '--spot', '600', '--days', '3', '--seed', '1', '--strikes', '590,600,610') 'synth'
WriteLf "$T\crypto.csv" @('time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest',
  '2026-12-08T23:00:00,U,BTC-USD,89990,90010,90000,,,,', '2026-12-09T00:01:00,U,BTC-USD,90490,90510,90500,,,,',
  '2026-12-09T00:02:00,U,BTC-USD,91490,91510,91500,,,,')
Must @('data', 'import', '--csv', "$T\syn.csv") 'imported 507 records' 'import synthetic'
Must @('data', 'import', '--csv', "$T\crypto.csv") 'store now 510' 'import crypto'
Must @('data', 'span') '2026-12-07T09:30:00 ET \.\. 2026-12-09T16:00:00 ET \(510 records\)' 'span'
Ok 'data synth / import / span'

# The data folder guard: no writes inside the production data folders
Must @('--data-dir', "$T\x\ooa_data", 'data', 'import', '--csv', "$T\crypto.csv") 'inside ooa_data' 'guard ooa_data'
Must @('data', 'import', '--csv', "$T\crypto.csv", '--db', "$T\osa_data\store") 'inside osa_data' 'guard osa_data'
if ((Test-Path "$T\x") -or (Test-Path "$T\osa_data")) { Fail 'guard created a folder' }
Ok 'write guard'

# Market views
Must @('quote', 'SPY') 'SPY  last 586\.48' 'quote stock'
Must @('quote', 'btc-usd') 'BTC-USD  last 91500\.00  bid 91490\.00  ask 91510\.00' 'quote crypto'
Must @('quote', 'SPY261211C00600000') 'bid 1\.04 x 50  ask 1\.09 x 50' 'quote option'
Refused @('quote', 'NOPE') 'quote of an unknown symbol'
Must @('chart', 'SPY', '--30m', '--height', '6') 'SPY  30m bars: 39' 'chart stock'
Must @('chart', 'BTC-USD', '--1m') 'BTC-USD  1m bars: 3' 'chart crypto'
Refused @('chart', 'SPY', '--7m') 'chart took a bad interval'
Must @('screen', 'losers', '--at', '2026-12-09T16:00') 'SPY  *-1\.77%' 'screen losers'
Must @('screen', 'gainers', '--at', '2026-12-09T00:02') 'BTC-USD  *\+1\.67%' 'screen gainers'
Must @('chain', 'SPY', '--exp', '2026-12-11', '--at', '2026-12-09T16:00') '1\.04  *1\.09  *30\.0%  *\+0\.16 \|  *600\.00' 'chain'
Must @('price', 'SPY261218P00590000', '--at', '2026-12-09T16:00') 'Black-Scholes  *price  *12\.5800' 'price from the store'
Must @('price', 'AAPL270115C00200000', '--spot', '190', '--vol', '0.25', '--at', '2026-12-08') 'binomial \(American, LR\) price  *2\.7640' 'price given spot and vol'
Ok 'quote / chart / screen / chain / price'

# Orders: preview, confirmation, fills, refusals, cancel
$o0 = Ott @('order', 'buy', 'SPY', '10')
if ($script:Code -ne 3) { Fail 'an order placed without confirmation' }
if (-not (Has $o0 'not confirmed')) { Fail 'no confirmation message' }
if (Test-Path "$env:OTT_DATA\virtual\orders.csv") { Fail 'an unconfirmed order was written' }
Must @('order', 'buy', 'SPY', '10', '--yes') 'order #1 filled: filled 10 at 586\.7732' 'market stock order'
Must @('order', 'buy', 'SPY261218C00600000', '2', '--limit', '5', '--yes') 'order #2 accepted' 'limit option order'
Must @('order', 'buy', 'BTC-USD', '0.25', '--yes') 'order C1 filled: filled 0\.25 at 91510\.00, fee 137\.265' 'crypto order'
Must @('order', 'sell', 'BTC-USD', '0.1', '--yes') 'order C2 filled: filled 0\.1 at 91490\.00, fee 54\.894' 'crypto sell'
Must @('order', 'sell', 'SPY', '20', '--yes') 'more than the long position of 10' 'oversell refused'
Must @('order', 'buy', 'SPY', '1', '--mode', 'live', '--yes') 'ott order is virtual only' 'live mode refused'
Must @('order', 'buy', 'SPY', '1', '--mode', 'paper', '--yes') 'ott order is virtual only' 'paper mode refused'
Must @('order', 'buy', 'SPY', '1000', '--yes') 'order not entered' 'buying power check'
Must @('order', 'list') '#2 .*accepted' 'order list'
Must @('order', 'cancel', '2', '--yes') 'order #2 cancelled' 'cancel'
Must @('order', 'cancel', '1', '--yes') 'is not working' 'cancel of a filled order'
Must @('order', 'sell', 'SPY', '10', '--yes') 'order #3 filled' 'sell to close'
Ok 'order (confirm, stock, option, crypto, refusals, cancel, close)'

# --json (the windows read these) and --preview (the order ticket: nothing placed)
Must @('order', 'buy', 'SPY', '5', '--limit', '580', '--preview', '--json') '"schema": "ott_preview/1"' 'preview --json'
Must @('order', 'buy', 'BTC-USD', '0.01', '--preview', '--json') '"kind": "crypto"' 'crypto preview --json'
$ol = Ott @('order', 'list', '--json')
if (([regex]::Matches($ol, '"state": ')).Count -ne 5) { Fail 'previews placed an order (or the list is off)' }
Must @('positions', '--json') '"schema": "ott_positions/1"' 'positions --json'
Must @('journal', 'all', '--json') '"event": "crypto_fill"' 'journal --json'
Ok '--json (positions, orders, journal) and --preview'

$p1 = Ott @('positions')
if ($script:Code -ne 0) { Fail 'positions' }
if (-not (Has $p1 'BTC-USD  *spot  *0\.15 ')) { Fail 'crypto position' }
if (Has $p1 'S:SPY') { Fail 'closed position still shown' }
$p2 = Ott @('positions')
if ($p1 -ne $p2) { Fail 'positions differ between two replays' }
$j1 = Hash "$env:OTT_DATA\virtual\journal.jsonl"
$cj1 = Hash "$env:OTT_DATA\virtual\crypto_journal.jsonl"
Ott @('positions') | Out-Null
if ($j1 -ne (Hash "$env:OTT_DATA\virtual\journal.jsonl")) { Fail 'journal not byte-identical on a rebuild' }
if ($cj1 -ne (Hash "$env:OTT_DATA\virtual\crypto_journal.jsonl")) { Fail 'crypto journal not byte-identical on a rebuild' }
if (Select-String -Path "$env:OTT_DATA\virtual\journal.jsonl" -SimpleMatch '"event": "invariant_violation"' -Quiet) { Fail 'invariant violation' }
Ok 'positions (replay byte-identical, no violations)'

$jn = Ott @('journal', '2026-12-09')
if ($script:Code -ne 0) { Fail 'journal' }
if (-not (Has $jn 'fill order_id=1 symbol=SPY')) { Fail 'journal fill' }
if (-not (Has $jn 'cancelled order_id=2')) { Fail 'journal cancel' }
if (-not (Has $jn 'crypto_fill order_id=1 symbol=BTC-USD kind=spot action=buy qty=0\.25')) { Fail 'journal crypto fill' }
Must @('journal', '2026-12-01') 'no journal entries on 2026-12-01' 'journal empty day'
Must @('trades', 'all') 'closed \(.* won, .* lost\), .* open; net' 'trades'
Must @('trades', 'all', '--json') '"schema": "ott_trades/1"' 'trades --json'
Ok 'journal'

# Review and learning (docs/review.md): notes, CSV exports, picks, outcome labels on cached bars (no request), the
# scoreboard, replay
$FX = Join-Path $PSScriptRoot '..\tests\fixtures\windows'
Must @('journal', 'note', 'took the gap too early', '--kind', 'lesson', '--symbol', 'spy', '--at', '2026-12-09T10:40') 'noted \(lesson\) at 2026-12-09T10:40:00' 'journal note'
Must @('journal', 'note', '--kind', 'bogus', 'x') 'journal note TEXT' 'journal note bad kind'
Must @('journal', '2026-12-09') '2026-12-09T10:40:00  note kind=lesson symbol=SPY text=took the gap too early' 'journal shows the note'
Must @('journal', 'export', 'all', '--csv', "$T\journal.csv") 'wrote .* journal entries' 'journal export'
if (-not (Select-String -Path "$T\journal.csv" -Pattern ',note,SPY,.*,lesson,took the gap too early$' -Quiet)) { Fail 'journal csv note' }
Must @('trades', 'export', 'all', '--csv', "$T\trips.csv") 'wrote .* round trips' 'trades export'
Must @('review', 'record', "$FX\scan_sip.json", '--at', '2026-12-09T09:00') 'kept 3 picks' 'review record sip'
Must @('review', 'record', "$FX\scan_sip.json", '--at', '2026-12-09T09:00') '\(3 already kept\)' 'review record twice'
Must @('review', 'record', "$FX\scan_swing.json", '--at', '2026-12-09T18:00') 'swing  ECHO long  entry 121 stop 109\.8' 'review record swing'
Must @('review', 'record', "$FX\plan.json") 'not a scan answer' 'review record refuses a plan'
WriteLf "$T\alfa.json" @('{"schema":"ott_bars/1","symbol":"ALFA","interval":"5m","source":"test","bars":[[1796826600,24.2,24.3,24.0,24.1,1],[1796826900,24.0,24.1,23.8,24.0,1],[1796827200,24.0,25.3,23.95,25.0,1],[1796827500,25.0,26.5,24.9,26.2,1]]}')
WriteLf "$T\brvo.json" @('{"schema":"ott_bars/1","symbol":"BRVO","interval":"5m","source":"test","bars":[[1796826600,60.5,60.6,58.5,58.7,1]]}')
WriteLf "$T\chrl.json" @('{"schema":"ott_bars/1","symbol":"CHRL","interval":"5m","source":"test","bars":[[1796826600,8.5,8.55,8.45,8.5,1]]}')
foreach ($f in 'alfa', 'brvo', 'chrl') { Must @('review', 'import-bars', "$T\$f.json") '^imported' "review import-bars $f" }
$lab = Ott @('review', 'label', 'all', '--cache-only', '--now', '2026-12-10T12:00')
if (-not (Has $lab 'sip ALFA long: t2 \+3\.12R')) { Fail "label t2 ($lab)" }
if (-not (Has $lab 'sip BRVO long: stop -1\.00R')) { Fail 'label stop' }
if (-not (Has $lab 'sip CHRL short: no_fill')) { Fail 'label no fill' }
if (-not (Has $lab 'labelled 3, waiting 1, failed 0')) { Fail 'label counts' }
Must @('review', 'label', 'all', '--cache-only', '--now', '2026-12-10T12:00') 'labelled 0, waiting 1' 'labels kept once'
Must @('review', 'scoreboard') '^sip    all   all  *3  *2  *0  *0  *1  *1  *0  *50\.0  *1\.06' 'scoreboard sip'
Must @('review', 'scoreboard') '2026-12-09  sip ALFA long: t2 \+3\.12R' 'scoreboard missed win'
Must @('review', 'scoreboard', '--json') '"schema": "ott_scoreboard/1"' 'scoreboard --json'
Must @('replay', '2026-12-09') '09:30  sip BRVO long: stop -1\.00R' 'replay picks'
Must @('replay', '2026-12-09') '10:40:00  note symbol=SPY kind=lesson' 'replay note'
Must @('replay', '2026-12-09', '--json') '"schema": "ott_replay/1"' 'replay --json'
Must @('replay', '2026-99-01') 'replay DAY' 'replay bad day'
Must @('review', '--data-dir', "$T\x\osa_data", 'record', "$FX\scan_sip.json") 'inside osa_data' 'review guard'
Ok 'review (notes, exports, picks, labels, scoreboard, replay)'

# Compare: made-up OSA and OOA logs in a scratch folder (never the real data folders)
$C = Join-Path $T 'cmp'
New-Item -ItemType Directory -Force -Path "$C\osa\trading\webull\paper", "$C\ooa\cores\rules_x" | Out-Null
WriteLf "$C\osa\trading\webull\paper\2026-12-08.jsonl" @(
  '{"time": "2026-12-08T09:40:00", "event": "placed", "intent": {"ticker": "ABC", "side": "BUY", "quantity": 100, "client_order_id": "o1"}}',
  '{"time": "2026-12-08T09:41:00", "event": "status", "client_order_id": "o1", "status": "FILLED", "filled_qty": 100, "filled_price": 10}',
  '{"time": "2026-12-08T10:00:00", "event": "placed", "intent": {"ticker": "ABC", "side": "SELL", "quantity": 100, "client_order_id": "o2"}}',
  '{"time": "2026-12-08T10:01:00", "event": "status", "client_order_id": "o2", "status": "FILLED", "filled_qty": 100, "filled_price": 10.5}')
WriteLf "$C\ooa\cores\rules_x\journal.jsonl" @(
  '{"time": "2026-12-08T10:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "BTO", "qty": 1, "price": 1, "fee": 0.65, "decision": {"method": "puts"}}',
  '{"time": "2026-12-08T11:00:00", "event": "fill", "symbol": "ABC261218C00010000", "intent": "STC", "qty": 1, "price": 0.5, "fee": 0.65, "realized": -50, "decision": {"method": "puts"}}')
WriteLf "$C\ooa\cores\rules_x\core.json" @('{"public_name": "kestrel"}')
$CA = @('compare', 'all', '--osa-data', "$C\osa", '--oca-data', 'none', '--ooa-data', "$C\ooa")
Must ($CA + @('--period', 'week')) '^2026-12-07 osa/public paper  *sip  *1  *100\.0  *\$50\.00' 'compare osa paper'
Must ($CA + @('--period', 'week')) '^2026-12-07 ooa/kestrel virtual  *puts  *1  *0\.0  *-\$51\.30' 'compare ooa'
Must ($CA + @('--period', 'week')) '^total  *osa  *\(all\)  *1' 'compare totals'
Must ($CA + @('--json')) '"schema": "ott_compare/1"' 'compare --json'
if (Has (Ott ($CA + @('--platform', 'osa', '--json'))) '"platform": "ooa"') { Fail 'compare --platform' }
if (Has (Ott ($CA + @('--mode', 'virtual'))) 'osa/public') { Fail 'compare --mode' }
if (Has (Ott ($CA + @('--period', 'week'))) 'rules_x') { Fail 'compare: a core by its folder name' }
Must ($CA + @('--core', 'kestrel')) 'ooa/kestrel' 'compare --core by code name'
Must ($CA + @('--period', 'year')) 'period is day, week' 'compare bad period'
Must @('compare', 'all', '--osa-data', "$C\none", '--oca-data', 'none', '--ooa-data', 'none', '--platform', 'osa') 'note: osa: no folder' 'compare missing folder'
Ok 'compare (OSA paper, OOA virtual, periods, filters, read only)'

Must @('alert', 'add', 'spy', '--below', '590') 'alert #1: SPY below 590\.00' 'alert add'
Runs @('alert', 'add', 'NVDA', '--above', '200') 'alert add 2'
Refused @('alert', 'add', 'NVDA') 'alert add without a level'
Must @('alert', 'check', '--at', '2026-12-09T16:00') '1 alert\(s\) fired' 'alert check'
Must @('alert', 'check', '--at', '2026-12-09T16:00') '0 alert\(s\) fired' 'alert fired twice'
Must @('alert', 'rm', '2') 'removed alert #2' 'alert rm'
Must @('alert', 'list') '#1 .*fired' 'alert list'
Must @('alert', 'list', '--json') '"state": "fired"' 'alert list --json'
Ok 'alert add / check / rm / list'

Must @('watchlist', 'add', 'spy', 'btc-usd') 'default: 2 symbol' 'watchlist add'
Must @('watchlist', 'add', 'NVDA', 'AMD', '--list', 'tech') 'tech: 2 symbol' 'watchlist add --list'
Must @('watchlist', 'rm', 'SPY') 'default: 1 symbol' 'watchlist rm'
Must @('watchlist', 'lists', '--json') '"name": "tech"' 'watchlist lists --json'
Must @('watchlist', 'delete', '--list', 'tech') 'deleted the tech list' 'watchlist delete'
Runs @('watchlist', 'rm', 'BTC-USD') 'watchlist empty again'
Ok 'watchlist add / rm / lists / delete'

WriteLf "$T\al.json" @('{"cooldown_minutes": 30}')
Must @('settings', 'set', 'alerts', '--file', "$T\al.json") 'alerts: saved' 'settings set'
WriteLf "$T\al.json" @('{"cooldown_minutes": 31}')
Must @('settings', 'set', 'alerts', '--file', "$T\al.json") 'the version before is ' 'settings set twice'
$st = ((Ott @('settings', 'history', 'alerts')) -split "`n")[0].Trim()
Must @('settings', 'restore', 'alerts', $st) "restored $st" 'settings restore'
Remove-Item -Recurse -Force "$env:OTT_DATA\manager\alerts.json", "$env:OTT_DATA\settings_history" -ErrorAction SilentlyContinue
Must @('util', 'average_down', '--held', '100', '--avg', '20', '--add', '100', '--price', '14', '--json') '\$17\.00 / share' 'util --json'
Ok 'settings set / history / restore; util --json'

Must @('account', 'init', '--cash', '10000') 'has orders' 'account init over orders'
Must @('account', 'init', '--cash', '10000', '--reset') 'starting cash 10000\.00' 'account reset'
if (-not (Test-Path "$env:OTT_DATA\virtual\reset_*")) { Fail 'reset did not keep the old account' }
Must @('positions') 'cash 10000\.00' 'account after reset'
Ok 'account init / reset (old account moved aside)'

# Shorts: a margin account, the borrow table, locate, the borrow fee, SSR
Must @('account', 'init', '--type', 'margin', '--borrow-rate', '0.05', '--reset') 'borrow 5\.00% a year' 'margin account'
Must @('order', 'short', 'SPY', '1', '--at', '2026-12-08T10:00', '--yes') 'borrow: SPY \(easy to borrow\), fee 5\.00% a year' 'etb short'
Runs @('account', 'init', '--type', 'margin', '--reset') 'reset again'
Must @('borrow', 'set', 'SPY', 'htb', '--rate', '0.30') 'SPY: htb at 30\.00% a year' 'borrow set'
Must @('borrow', 'set', 'SPY', 'htb') 'needs its --rate' 'htb without a rate'
Must @('borrow') 'SPY  *htb  *30\.00%' 'borrow list'
Must @('order', 'short', 'SPY', '10', '--at', '2026-12-08T10:00', '--yes') 'add --locate' 'htb short without --locate'
Must @('order', 'short', 'SPY', '10', '--at', '2026-12-08T10:00', '--locate', '--yes') 'order #1 filled: filled 10 at 573\.0034' 'located short'
Must @('journal', 'all') 'borrow_fee symbol=SPY shares=10 price=597\.03 annual_rate=0\.3 days=1 fee=4\.9753' 'borrow fee'
Runs @('borrow', 'set', 'SPY', 'none') 'borrow none'
Must @('order', 'short', 'SPY', '5', '--locate', '--yes') 'no shares to borrow' 'short with no borrow'
Must @('borrow', 'rm', 'SPY') 'removed SPY' 'borrow rm'
WriteLf "$T\ssr.csv" @('time,kind,symbol,bid,ask,last,bid_size,ask_size,volume,open_interest',
  '2026-12-08T15:59:00,U,XYZ,,,100,,,,', '2026-12-09T10:00:00,U,XYZ,88.9,89.1,89,,,,')
Runs @('data', 'import', '--csv', "$T\ssr.csv") 'import ssr'
Must @('order', 'short', 'XYZ', '10', '--yes') 'SSR \(rule 201\) triggered 2026-12-09T10:00:00 ET: 89 is 11\.0% below the previous close 100:' 'SSR market short'
Must @('order', 'short', 'XYZ', '10', '--limit', '88.9', '--yes') 'must be above the bid 88\.9' 'SSR limit at the bid'
Must @('order', 'short', 'XYZ', '10', '--limit', '89.05', '--yes') 'order #2 ' 'SSR limit above the bid'
Ok 'shorts (margin, borrow table, locate, borrow fee, SSR)'

# Option combos and crypto futures
Must @('order', 'combo', 'BTO:SPY261218C00600000*1|STO:SPY261218C00610000*1', '1', '--limit', '3', '--yes') 'order #3 filled: filled 1 at 2\.73' 'combo'
Must @('order', 'combo', 'BTO:SPY261218C00600000', '1', '--yes') '2 to 4 legs' 'one-leg combo'
Must @('order', 'list') '#3 .*COMBO .*2-leg combo .*filled' 'combo in the order list'
Must @('order', 'short', 'BTC-PERP', '0.5', '--leverage', '5', '--yes') 'BTC-PERP -0\.5 at 91490\.00, 5x, margin 9149\.00, liquidation price 99807\.2727' 'perp short'
Must @('order', 'short', 'BTC-USD', '1', '--yes') 'cannot be sold short' 'spot short refused'
Must @('order', 'buy', 'BTC-PERP', '0.1', '--limit', '80000', '--yes') 'order C2 accepted' 'resting perp order'
Must @('order', 'cancel', 'C2', '--yes') 'order C2 cancelled' 'crypto cancel'
Must @('order', 'buy', 'BTC-USD', '0.000000001', '--yes') 'to 8 decimals' 'finer than 1e-8'
Must @('order', 'buy', 'BTC-USD', '1', '--leverage', '2', '--yes') 'leverage is for futures' 'spot leverage'
Must @('positions') 'BTC-PERP  *perpetual  *-0\.5 .*5x  *9149\.00  *99807\.2727' 'perp position'
Ok 'combos and crypto futures'

# Standalone utilities: ott util needs no data folder (OTT_DATA points nowhere for it)
WithData "$T\none" {
  Must @('util', '--list') 'average_down' 'util list'
  Must @('util', 'average_down', '--held', '100', '--avg', '20', '--add', '100', '--price', '14') 'New average cost  *\$17\.00 / share' 'util average_down'
  Must @('util', 'nope') 'no utility nope' 'util unknown'
  Must @('util', '-i') 'New average cost  *\$45\.00 / share' 'util interactive' "1`n100`n50`n100`n40`n`nq"
}
if (Test-Path "$T\none") { Fail 'ott util created a data folder' }
Ok 'util'

# The key database: a scratch EPDB database in the scratch data folder, made-up values (skipped without EPDB)
if (Get-Command epdb_auth_tool -ErrorAction SilentlyContinue) {
  $PW = 'scratch-password-1'
  Must @('keys', 'init') 'at least 8 characters' 'keys short password' 'short'
  Must @('keys', 'init') 'made the keys database .*ott_keys\.ehd' 'keys init' $PW
  Must @('keys', 'list') 'no keys' 'keys list empty' $PW
  $k1 = Ott @('keys', 'set', 'alpaca_paper') "$PW`nusername=MADE-UP-ID`npassword=MADE-UP-SECRET"
  if ($script:Code -ne 0) { Fail 'keys set' }
  if (-not (Has $k1 'saved alpaca_paper \(username, password\)')) { Fail 'keys set output' }
  if (Has $k1 'MADE-UP') { Fail 'keys set printed a value' }
  $k2 = Ott @('keys', 'check', 'alpaca_paper', 'finnhub') $PW
  if ($script:Code -ne 3) { Fail 'keys check exit code' }
  if (-not (Has $k2 'alpaca_paper  username set password set')) { Fail 'keys check' }
  if (-not (Has $k2 'finnhub  missing')) { Fail 'keys check missing' }
  Must @('keys', 'list') 'not correct' 'keys wrong password' 'wrong-password'
  Must @('keys', 'rm', 'alpaca_paper', '--yes') 'removed alpaca_paper' 'keys rm' $PW
  Must @('keys', '--keys-db', "$T\x\osa_data\k.ehd", 'list') 'inside osa_data' 'keys guard'
  $leak = Get-ChildItem -Path $env:OTT_DATA -Recurse -File | Where-Object { $_.FullName -notmatch '\\keys\\' } |
    Select-String -SimpleMatch 'MADE-UP' -List
  if ($leak) { Fail ('a key value in a file: ' + (($leak | ForEach-Object { $_.Path }) -join ', ')) }
  Ok 'keys (scratch EPDB database)'
} else {
  Write-Output 'skip keys (no epdb_auth_tool)'
}

# Every key is encrypted: no plain text keys file, no keys encrypt (no EPDB needed)
$saveData = $env:OTT_DATA
$env:OTT_DATA = "$T\pk"
Ott @('keys', 'init', '--plain', '--yes') | Out-Null
if (Get-ChildItem "$T\pk\keys" -Filter '*.json' -ErrorAction SilentlyContinue) { Fail 'a plain text keys file was made' }
Refused @('keys', 'encrypt') 'keys encrypt is gone'
$env:OTT_DATA = $saveData
Ok 'keys (encrypted only)'

# The keys database's password from a KMS, a vault or a command (ott keys kms): the made-up CLIs from
# automate\tests\fakes first on the PATH (.cmd wrappers around fake.ps1: no network, no account), a scratch EPDB database
if (Get-Command epdb_auth_tool -ErrorAction SilentlyContinue) {
  $fakes = (Resolve-Path (Join-Path $PSScriptRoot '..\tests\fakes')).Path
  $saveData = $env:OTT_DATA; $savePath = $env:PATH
  $env:OTT_DATA = "$T\kms"; $env:PATH = "$fakes;$env:PATH"
  $env:FAKE_LOG = "$T\fake.log"; $env:FAKE_STORE = "$T\fakestore"
  New-Item -ItemType Directory -Force -Path $env:FAKE_STORE | Out-Null
  Set-Content -Path $env:FAKE_LOG -Value ''
  $KPW = 'scratch-password-3'
  Must @('keys', 'init') 'made the keys database' 'kms: keys init' $KPW
  Must @('keys', 'kms', 'status') 'no KMS or vault unlock' 'kms status with none'
  Must @('keys', 'kms', 'setup', '--provider', 'vault', '--kv-path', 'secret/ott') 'nothing stored' 'kms setup with a wrong password' 'wrong-password-1'
  [IO.File]::WriteAllText("$env:FAKE_STORE\cmdpw", $KPW)
  $cases = @(
    @('aws', @('--key-id', 'alias/ott-test', '--region', 'us-east-1')),
    @('gcp', @('--key', 'projects/p/locations/global/keyRings/r/cryptoKeys/k')),
    @('azure', @('--vault', 'ott-test', '--secret', 'ott-keys')),
    @('vault', @('--kv-path', 'secret/ott/keys')),
    @('command', @('--unlock-command', 'pwcmd')))   # one word: the harness's cmd /c stdin path splits quoted spaces
  foreach ($c in $cases) {
    $p = $c[0]
    Must (@('keys', 'kms', 'setup', '--provider', $p) + $c[1]) "password now comes from $p" "kms setup $p" $KPW
    Must @('keys', 'kms', 'test') "$p unlocked" "kms test $p"
    Must @('keys', 'list') 'no keys' "kms: keys list through $p"
    if (Select-String -Path "$T\kms\keys\ott_keys_unlock.json" -SimpleMatch $KPW -Quiet) { Fail "kms: the password in the settings ($p)" }
    Must @('keys', 'kms', 'remove', '--yes') 'removed' "kms remove $p"
  }
  if (Select-String -Path $env:FAKE_LOG -SimpleMatch $KPW -Quiet) { Fail 'kms: the password in a tool''s arguments' }
  if (Get-ChildItem -Force "$T\kms\keys" -Filter '.ott_unlock_*') { Fail 'kms: a temporary file left' }
  Must @('keys', '--unlock-command', 'pwcmd --get ott', 'list') 'no keys' 'kms: --unlock-command'
  $env:OTT_DATA = $saveData; $env:PATH = $savePath
  Ok 'keys kms (aws, gcp, azure, vault, command; fake CLIs)'
} else {
  Write-Output 'skip keys kms and smart card (no epdb_auth_tool)'
}

# The data sources, offline (no request is sent: list, show, order; an unknown source or interval)
Must @('sources', 'list') '^coinbase  \[free\]' 'sources list'
Must @('sources', 'show', 'finra') '"min_interval_ms": 1000' 'sources show'
Must @('sources', 'order', 'bars_daily') '^bars_daily: coinbase, yfinance, alpaca, kraken, stooq \(off\), tiingo, twelvedata, massive, fmp, alphavantage$' 'sources order'
Must @('sources', 'order', 'bars_daily', '--set', 'yfinance,coinbase') 'yfinance, coinbase, alpaca, kraken, .*  \(order\.json\)' 'sources order set'
if (-not (Select-String -Path "$env:OTT_DATA\sources\order.json" -SimpleMatch '"yfinance"' -Quiet)) { Fail 'sources order.json' }
Must @('sources', 'order', 'bars_daily', '--set', 'finra') 'finra has no bars_daily' 'sources order refused'
Must @('sources', 'order', 'bars_daily', '--reset') '^bars_daily: coinbase, yfinance, alpaca, kraken, stooq \(off\), tiingo, twelvedata, massive, fmp, alphavantage$' 'sources order reset'
WriteLf "$env:OTT_DATA\sources\finra.json" @('{"name":"finra","enabled":false}')
Must @('sources', 'list') '^finra \(off\)' 'sources settings file'
WriteLf "$env:OTT_DATA\sources\finra.json" @('{"name":"finra","bogus":1}')
Must @('sources', 'list') 'unknown setting bogus' 'sources bad settings'
Remove-Item "$env:OTT_DATA\sources\finra.json"
Must @('fetch', 'bars', 'AAPL', '--source', 'nobody') 'no source nobody' 'fetch unknown source'
Must @('fetch', 'bars', 'AAPL', '--interval', '2m') 'interval' 'fetch bad interval'
Must @('fetch', 'earnings') 'no key finnhub' 'fetch keyed without keys'
Must @('fetch', 'bea', 'T10101') 'no key bea in ott keys' 'fetch bea without a key'
Must @('fetch', 'rss', '--feed', 'nope') 'no feed nope \(fed_press' 'fetch rss unknown feed'
Must @('fetch', 'chain', 'AAPL', '--source', 'cboe') 'cboe: turned off' 'fetch chain cboe off'
Must @('fetch', 'short-interest') 'short-interest SYMBOL' 'fetch short-interest usage'
Must @('sources', '--data-dir', "$T\x\osa_data", 'order', 'bars_daily', '--set', 'coinbase') 'inside osa_data' 'sources guard'
# the repo's data/sources/<name>.json are the built-in settings, written out (they must not drift)
$srcDir = Join-Path $PSScriptRoot '..\..\data\sources'
foreach ($f in Get-ChildItem -Path $srcDir -Filter *.json) {
  $n = $f.BaseName
  $shown = WithData "$T\none" { Ott @('sources', 'show', $n) }
  if (-not (SameText ($shown.TrimEnd("`n") + "`n") ([IO.File]::ReadAllText($f.FullName)))) { Fail "data/sources/$n.json differs from the built-in settings" }
}
Ok 'sources (offline)'

# The standalone data jobs: refused on a shared node; settings checked (no job is run here: they read the network)
$oldStand = $env:OTT_STANDALONE
$env:OTT_STANDALONE = ''
Must @('jobs', 'list') '^shared node: the jobs do not run' 'jobs list shared'
Must @('jobs', 'run', 'all') 'this is a shared node' 'jobs refused on a shared node'
$env:OTT_STANDALONE = '1'
Must @('jobs', 'list') '^bars_intraday  the watch list' 'jobs list'
WriteLf "$env:OTT_DATA\jobs.json" @('{"bars_intraday": {"every_minutes": 15}}')
Must @('jobs', 'list') 'every 15 min' 'jobs.json'
WriteLf "$env:OTT_DATA\jobs.json" @('{"nope": {}}')
Must @('jobs', 'list') 'no job nope' 'jobs.json unknown job'
Remove-Item "$env:OTT_DATA\jobs.json"
Must @('jobs', 'run', 'nope', '--data-dir', "$T\y\ooa_data") 'inside ooa_data' 'jobs guard'
$env:OTT_STANDALONE = $oldStand
Ok 'jobs (offline)'
Must @('technicals') 'technicals SYMBOL' 'technicals usage'
Must @('technicals', 'AAPL', '--interval', '2m') 'interval' 'technicals bad interval'
Must @('cip') 'cip PAIR' 'cip usage'
Must @('scan', 'sip', '--help') 'scan sip --inputs DIR' 'scan sip usage'
Must @('plan', '--help') 'plan SYMBOL' 'plan usage'
Must @('scan', 'swing', '--help') 'TAM swing trade model' 'scan swing usage'
Must @('scan', 'long', '--help') 'FAM long hold' 'scan long usage'
Must @('cone', '--help') 'SIP forecast cone' 'cone usage'
Must @('patterns', '--help') 'pattern detectors' 'patterns usage'
Must @('options', '--help') 'options plan' 'options usage'
Must @('news', '--help') 'news rating' 'news usage'
Must @('scan', 'sip', '--inputs', "$T\nope") 'sip: ' 'scan sip without inputs'
# Taxes (offline): import, wash sales (IRS Publication 550's example), the estimate, Form 8949, harvest, the guard
WriteLf "$T\trades.csv" @('date,account,symbol,action,qty,price,fees,kind', '2026-03-02,brk,XYZ,BUY,100,10,0,stock',
  '2026-04-01,brk,XYZ,SELL,100,7.5,0,stock', '2026-04-15,brk,XYZ,BUY,100,8,0,stock', '2026-01-15,brk,NVDA,BUY,100,120,0,stock',
  '2026-03-02,brk,NVDA,SELL,100,180,0,stock', '2026-06-01,brk,TSLA,BUY,40,300,0,stock', '2026-11-02,brk,ABC,BUY,10,50,0,stock',
  '2026-11-20,brk,ABC,SELL,10,40,0,stock')
Must @('tax', 'import', "$T\trades.csv") 'imported 8 trade' 'tax import'
Must @('tax', 'import', "$T\trades.csv") '8 already there' 'tax import twice'
Must @('tax', 'profile', '--status', 'single', '--other-income', '100000') '\(saved\)' 'tax profile'
Must @('tax', 'profile', '--status', 'bogus') 'single\|mfj\|mfs\|hoh' 'tax profile status'
Must @('tax', 'report') '250\.00 -> lot #' 'tax report wash sale'
Must @('tax', 'report') 'short term \(8949 part I\) .*5900\.00' 'tax report short term'
Must @('tax', 'estimate') "the trades' tax \`$1298\.00" 'tax estimate'
Must @('tax', 'report', '--json') '"disallowed": 250' 'tax report --json'
Must @('tax', 'estimate', '--json') '"trades_tax": 1298' 'tax estimate --json'
Must @('tax', '8949') '8949,I,A,100 sh XYZ,03/02/2026,04/01/2026,750\.00,1000\.00,W,250\.00,0\.00,brk' 'tax 8949'
Must @('tax', 'harvest', '--price', 'TSLA=240', '--date', '2026-12-08', '--mode', 'st') 'SELL 40 TSLA lot' 'tax harvest'
Must @('tax', 'wash', 'ABC', '--date', '2026-12-08') 'first safe day is 2026-12-21' 'tax wash guard'
Must @('tax', 'wash', 'ABC', '--date', '2026-12-21') '^OK' 'tax wash guard after the window'
Must @('tax', 'methods', 'TSLA', '10', '--price', '250', '--date', '2026-12-08') 'fifo: lot #' 'tax methods'
Ok 'tax (lots, wash sales, estimate, 8949, harvest, guard)'
# Brokers (docs/brokers.md): recorded answers only (--recorded: no network, no key); the switches, the risk gate and
# the refusals
$BA = Join-Path $PSScriptRoot '..\tests\fixtures\broker_alpaca.json'
Must @('broker', 'list') '^  live    stock off, short off, option off' 'broker list: everything starts off'
Ott @('broker', 'account', 'alpaca', '--mode', 'live') | Out-Null; if ($script:Code -ne 3) { Fail 'live is off: no request at all' }
Must @('broker', 'account', 'alpaca', '--recorded', $BA) 'equity        25000\.00' 'broker account (recorded)'
Must @('broker', 'positions', 'alpaca', '--recorded', $BA, '--json') '"schema": "ott_broker_positions/1"' 'broker positions --json'
Must @('broker', 'orders', 'alpaca', '--recorded', $BA) 'ord-1  *F  *buy' 'broker orders'
$bp = Ott @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--preview')
if ($script:Code -ne 3 -or -not (Has $bp 'paper stock trading on alpaca is off')) { Fail "the gate refuses while paper is off ($bp)" }
Refused @('broker', 'enable', 'alpaca', '--mode', 'live', '--asset', 'stock') 'live on without the typed confirmation'
Must @('broker', 'enable', 'alpaca', '--mode', 'paper', '--asset', 'stock') 'stock: ON' 'broker enable paper'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--recorded', $BA, '--preview') 'name the planned stop' 'the gate wants a risk stop'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--preview', '--json') '"url": "https://paper-api\.alpaca\.markets/v2/orders"' 'preview request'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'sell', '--intent', 'open', '--qty', '2', '--limit', '11.80', '--risk-stop', '12.20', '--recorded', $BA, '--preview') 'paper short trading on alpaca is off' 'a short has its own switch'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA) 'add --yes' 'an order needs --yes'
# bracket, oco and trailing stop orders (previews: nothing sent, nothing logged)
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--class', 'bracket', '--take-profit', '12.60', '--stop-loss', '11.40', '--recorded', $BA, '--preview', '--json') '"order_class": "bracket"' 'bracket preview'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'sell', '--qty', '2', '--class', 'oco', '--take-profit', '12.60', '--stop-loss', '11.40', '--price', '11.80', '--recorded', $BA, '--preview') 'gate: passes' 'oco preview (an exit)'
# a close must lower a held position (F: 10 long, an open buy of 5): anything else is an opening order to the gate
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'sell', '--intent', 'close', '--qty', '10', '--limit', '11.80', '--recorded', $BA, '--preview') 'gate: passes' 'a close of the position passes the limits'
$bp = Ott @('broker', 'order', 'alpaca', '--symbol', 'XYZ', '--side', 'sell', '--intent', 'close', '--qty', '2', '--limit', '11.80', '--recorded', $BA, '--preview')
if ($script:Code -ne 3 -or -not (Has $bp 'taken as an opening order: --intent close but no position in XYZ')) { Fail "a close with nothing held ($bp)" }
$bp = Ott @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'sell', '--intent', 'close', '--qty', '12', '--limit', '11.80', '--recorded', $BA, '--preview')
if ($script:Code -ne 3 -or -not (Has $bp '12 of F is more than the position \(10\)')) { Fail "a close bigger than the position ($bp)" }
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'sell', '--qty', '2', '--trail-percent', '1.5', '--price', '11.80', '--recorded', $BA, '--preview', '--json') '"trail_percent": "1\.5"' 'trailing stop preview'
$bp = Ott @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--class', 'bracket', '--take-profit', '11.00', '--stop-loss', '11.40', '--recorded', $BA, '--preview')
if ($script:Code -ne 2 -or -not (Has $bp 'take profit is above the stop loss')) { Fail "a bracket's prices on the wrong sides ($bp)" }
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--yes') 'order ord-2 accepted' 'order sent (recorded)'
[IO.File]::WriteAllText("$T\drs.json", '{"database": "' + ("$T\none.ehd" -replace '\\', '/') + '"}')   # a drsecrets copy (no database: no key, no request)
$env:OTT_DRSECRETS = "$T\drs.json"
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--yes') "drsecrets copy \(OSA's accounts\): OTT only reads them" 'no write with the drsecrets copy keys'
Remove-Item Env:OTT_DRSECRETS
Must @('broker', 'cancel', 'alpaca', 'ord-2', '--recorded', $BA, '--yes') 'cancel sent' 'cancel (recorded)'
Must @('broker', 'risk', 'set', 'max_order_value=10', '--mode', 'paper') 'max_order_value *10' 'risk set'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--yes') 'over max_order_value' "the gate's max_order_value"
Refused @('broker', 'risk', 'set', 'max_order_value=nope', '--mode', 'paper') 'a bad limit'
# the throttles (a runaway loop): one order was sent this minute and today
Must @('broker', 'risk', 'set', 'max_order_value=25000', 'max_orders_minute=1', '--mode', 'paper') 'max_orders_minute *1' 'risk set throttle'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--yes') 'orders sent in the last minute: max_orders_minute is 1' "the gate's max_orders_minute"
Must @('broker', 'replace', 'alpaca', 'ord-2', '--qty', '2', '--limit', '11.80', '--recorded', $BA, '--yes') 'orders and replaces in the last minute: max_orders_minute is 1' 'a replace is throttled too'
Must @('broker', 'replace', 'alpaca', 'ord-2', '--qty', '5000', '--limit', '11.80', '--recorded', $BA, '--yes') 'over max_order_value' 'a replace cannot grow past max_order_value'
Runs @('broker', 'risk', 'set', 'max_orders_minute=0', 'max_orders_day=1', '--mode', 'paper') 'risk set max_orders_day'
Must @('broker', 'order', 'alpaca', '--symbol', 'F', '--side', 'buy', '--qty', '2', '--limit', '11.80', '--risk-stop', '11.40', '--recorded', $BA, '--yes') '1 opening orders sent today: max_orders_day is 1' "the gate's max_orders_day"
Must @('broker', 'risk', '--mode', 'live') 'max_orders_minute *5' 'live throttle default'
$log = Ott @('broker', 'log')
if (([regex]::Matches($log, 'alpaca')).Count -ne 8) { Fail "broker log (2 sent, 6 refused) ($log)" }
Must @('broker', 'disable', 'alpaca', '--mode', 'paper', '--asset', 'stock') 'stock: off' 'broker disable'
# the kill switch: every switch off at once, no confirmation, nothing sent
Runs @('broker', 'enable', 'alpaca', '--mode', 'paper', '--asset', 'stock') 'enable stock'
Runs @('broker', 'enable', 'alpaca', '--mode', 'paper', '--asset', 'option') 'enable option'
Must @('broker', 'halt') 'HALT: 2 switch\(es\) turned off' 'broker halt'
if (Select-String -Path (Join-Path $env:OTT_DATA 'trading\brokers.json') -Pattern '"(stock|option)": true' -Quiet) { Fail 'halt left a switch on' }
Must @('broker', 'halt', 'alpaca', '--mode', 'live') 'HALT: 0 switch\(es\)' 'halt with nothing on'
Refused @('broker', 'halt', 'nobroker') 'halt of an unknown broker'
Must @('broker', 'log') 'halt' 'the halt is logged'
Set-Content -Path (Join-Path $env:OTT_DATA 'trading\risk.json') -Value 'not json'   # a damaged risk file never stops the kill switch
Must @('broker', 'halt') 'HALT' 'halt with a damaged risk.json'
Remove-Item (Join-Path $env:OTT_DATA 'trading\risk.json') -ErrorAction SilentlyContinue
if (Select-String -Path (Join-Path $env:OTT_DATA 'trading\broker_log.jsonl') -Pattern 'APCA-API-SECRET|PA00TEST' -Quiet) { Fail 'the log holds no key and no account' }
Ok 'brokers (recorded: list, reads, switches, risk gate, throttles, halt, preview, order, cancel, log)'
# The process manager (offline: no job reads the network, no channel sends): the watchers on the local files, the
# manager started in the background, a test event through the router to the event log, a job run, stopped
Must @('tax', 'wash', '--all', '--date', '2026-12-08', '--events', "$T\wash.ev") '^wash sale windows \(1 symbols.*1 event' 'tax wash --all'
if (-not (Has ([IO.File]::ReadAllText("$T\wash.ev")) '"key":"wash:ABC:2026-12-21"')) { Fail 'wash event' }
Must @('watch', 'positions', '--events', "$T\pos.ev") '^positions \(' 'watch positions'
Must @('watch', 'bogus') 'watch gainers' 'watch usage'
Must @('manager', 'jobs') '^scan_sip .*at 08:45 09:45' 'manager jobs'
Must @('manager', 'jobs') '^feed  *no  *any' 'manager jobs: the feed is off until turned on'
# the real time feeds: only the checks before a connection (the suite never connects)
Must @('feed', 'status') 'no feed status yet' 'feed status before a run'
Must @('feed', 'run', '--pairs', 'AAPL') 'is not a pair' 'feed run refuses a stock as a pair'
Must @('feed', 'run', '--stocks', 'BTC-USD') 'is a crypto pair' 'feed run refuses a pair as a stock'
Must @('feed', 'bogus') 'feed run \[--pairs' 'feed usage'
Must @('manager', 'init') 'wrote .*alerts\.json' 'manager init'
Must @('manager', 'service', 'windows') 'schtasks /Create .*manager ensure' 'manager service windows'
Ott @('manager', 'status') | Out-Null
if ($script:Code -ne 3) { Fail 'manager status when stopped' }
Must @('manager', 'run-now', 'news') 'not running' 'run-now when stopped'
WriteLf "$env:OTT_DATA\manager\alerts.json" @('{"rules": [], "quiet": null}')
$off = '{"enabled": false}'
WriteLf "$env:OTT_DATA\manager\manager.json" @("{""jobs"": {""gainers"": $off, ""crypto_movers"": $off, ""prices"": $off, ""news"": $off, ""positions"": $off, ""earnings"": $off,",
  " ""wash"": $off, ""scan_sip"": $off, ""scan_swing"": $off, ""scan_cip"": $off, ""halts"": $off, ""options_watch"": $off, ""data_jobs"": $off, ""feed"": $off,",
  ' "probe": {"args": ["tax", "wash", "--all", "--date", "2026-12-08"], "every_minutes": 60, "market": "any", "what": "the test job"}}}')
Must @('manager', 'start') 'started the manager' 'manager start'
Must @('manager', 'start') 'already running' 'manager start twice'
Must @('manager', 'test', 'urgent') 'test: sent' 'manager test'
Must @('manager', 'run-now', 'nojob') 'no job nojob' 'run-now unknown job'
Must @('manager', 'pause', 'probe') 'sent' 'manager pause'
Must @('manager', 'resume', 'probe') 'sent' 'manager resume'
for ($n = 0; $n -lt 30; $n++) {
  if ((Has (Ott @('alerts', 'list', '--all')) 'wash  *ABC: a buy before 2026-12-21') -and (Has (Ott @('alerts', 'list')) 'test alert') -and
      (Has (Ott @('manager', 'status')) '^probe  *idle')) { break }
  Start-Sleep -Seconds 1
}
Must @('alerts', 'list') 'urgent  test  *test alert.*\(no rule\)' 'alerts list (the test event)'
Must @('alerts', 'list', '--all') 'low  *wash  *ABC: a buy before 2026-12-21' "alerts list (the probe job's event)"
Must @('manager', 'status') '^probe  *idle .*every 60 min' 'manager status'
Must @('manager', 'status', '--json') '"running": true' 'manager status --json'
Must @('alerts', 'mute', 'ABC') 'muted ABC' 'alerts mute'
Must @('alerts', 'rules') '"ABC"' 'alerts rules'
Must @('alerts', 'unmute', 'ABC') 'unmuted ABC' 'alerts unmute'
if (-not (Has ([IO.File]::ReadAllText("$env:OTT_DATA\logs\job_probe.log")) '=== ')) { Fail "the job's log" }
Must @('manager', 'stop') 'stopped the manager' 'manager stop'
Ott @('manager', 'status') | Out-Null
if ($script:Code -ne 3) { Fail 'manager status after the stop' }
Ok 'process manager (watchers, start, test event, job events, status, mute, stop)'
# the rules editor (the manager stopped: nothing is sent)
Remove-Item -Force "$env:OTT_DATA\manager\alerts.json" -ErrorAction SilentlyContinue
Must @('alerts', 'rule', 'set', 'my names', '--channels', 'pushover,ntfy', '--min-priority', 'high', '--kinds', 'news,halt', '--symbols', 'nvda,amd', '--cooldown', '30') 'added the rule my names' 'alerts rule set (new)'
Must @('alerts', 'rules', '--json') '"name": "desktop"' 'alerts rule set keeps the built-in rules'
Must @('alerts', 'rules', '--json') '"NVDA"' 'alerts rule symbols in upper case'
Must @('alerts', 'rule', 'set', 'my names', '--cooldown', 'default', '--enabled', 'no') 'changed the rule my names' 'alerts rule set (change)'
if (Has ([IO.File]::ReadAllText("$env:OTT_DATA\manager\alerts.json")) '"cooldown_minutes"') { Fail 'alerts rule --cooldown default' }
Must @('alerts', 'rule', 'enable', 'my names') 'enabled the rule my names' 'alerts rule enable'
Must @('alerts', 'rule', 'disable', 'phone') 'disabled the rule phone' 'alerts rule disable'
Must @('alerts', 'rule', 'set', 'x', '--channels', 'email,sms') 'is not a channel' 'alerts rule refuses an unknown channel'
Must @('alerts', 'rule', 'set', 'x', '--min-priority', 'loud', '--channels', 'desktop') 'low, normal, high or urgent' 'alerts rule refuses a priority'
Must @('alerts', 'rule', 'set', 'x') 'needs --channels' 'alerts rule set (new) needs channels'
Must @('alerts', 'rule', 'rm', 'nosuch') 'no rule named nosuch' 'alerts rule rm (unknown)'
Must @('alerts', 'rule', 'rm', 'my names') 'removed the rule my names' 'alerts rule rm'
Must @('alerts', 'rules', '--json') '"schema": "ott_alert_rules/1"' 'alerts rules --json'
if (Has (Ott @('alerts', 'rules', '--json')) '"my names"') { Fail 'alerts rule rm left the rule' }
Ok 'alert rules (set, change, enable, disable, rm, the checks)'
Remove-Item -Recurse -Force $T -ErrorAction SilentlyContinue
Write-Output 'all passed'
exit 0
