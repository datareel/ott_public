#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# run_examples.sh OTT_BINARY [--write|--compare] [NAME...]: run the docs' examples (docs/examples/*.sh), each in its own scratch
# data folder. Each command line after the "# ----" line is shown as "$ command" and then run, so the output reads
# like a terminal. --write keeps the output in docs/examples/output/NAME.txt (what the docs show); --compare fails
# when the output differs from that file (the suite: the pages still show what the program prints); with neither
# the example only has to run. An example whose output holds a wall clock stamp names it on a
# "# compare-ignore: REGEX" line (extended regex) above its "# ----" line. Exit 1 when any example fails.
set -u
OTT=$(cd "$(dirname "${1:?usage: run_examples.sh OTT_BINARY [--write|--compare] [NAME...]}")" && pwd)/$(basename "$1")
shift
WRITE=0
COMPARE=0
[ "${1:-}" = --write ] && { WRITE=1; shift; }
[ "${1:-}" = --compare ] && { COMPARE=1; shift; }
EX=$(cd "$(dirname "$0")/../../docs/examples" && pwd)
T=$(mktemp -d "${TMPDIR:-/tmp}/ott_examples.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT
names="$*"
[ -n "$names" ] || names=$(cd "$EX" && ls [0-9]*.sh | sed 's/\.sh$//')
# The examples are offline: where the system allows it, each runs with no network at all (a user and network
# namespace), so one that reaches out fails here instead of printing today's market
NONET=""
unshare -rn true 2>/dev/null && NONET="unshare -rn"
[ -n "$NONET" ] || echo "(no unshare -rn here: the examples run with the network reachable)"
fail=0
n=0
for name in $names; do
    n=$((n + 1))
    src="$EX/$name.sh"
    [ -f "$src" ] || { echo "FAIL $name: no $src"; fail=1; continue; }
    # the runnable copy: the setup, then each command echoed before it runs
    {
        echo "cd \"$T\""
        echo ". \"$EX/_setup.sh\""
        echo "exec 2>&1"
        awk 'go && !/^[ \t]*#/ && NF { s = $0; gsub(/'"'"'/, "'"'"'\\'"'"''"'"'", s); print "printf '"'"'%s\\n'"'"' '"'"'$ " s "'"'"'"; print; next }
             go { print; next }
             /^# ----/ { go = 1 }' "$src"
    } >"$T/$name.run"
    if OTT="$OTT" TMPDIR="$T" $NONET sh "$T/$name.run" >"$T/$name.out" 2>&1; then
        sed -e "s|$T/ott_example\.[A-Za-z0-9]*|~/ott_data|g" -e "s|$T|/tmp|g" "$T/$name.out" >"$T/$name.txt"
        [ $WRITE = 1 ] && cp "$T/$name.txt" "$EX/output/$name.txt"
        # "# compare-ignore: REGEX" lines above "# ----": what changes run to run (a wall clock stamp) is masked
        # on both sides before the comparison
        mask=$(sed -n '/^# ----/q; s/^# compare-ignore: //p' "$src" | sed 's/^/-e s\x01/; s/$/\x01<varies>\x01g/')
        if [ $COMPARE = 1 ]; then
            if [ -n "$mask" ]; then
                printf '%s\n' "$mask" | sed 's/^-e //' >"$T/$name.sed"
                sed -E -f "$T/$name.sed" "$EX/output/$name.txt" >"$T/$name.want" 2>/dev/null || cp "$EX/output/$name.txt" "$T/$name.want"
                sed -E -f "$T/$name.sed" "$T/$name.txt" >"$T/$name.got"
            else
                cp "$EX/output/$name.txt" "$T/$name.want"
                cp "$T/$name.txt" "$T/$name.got"
            fi
        fi
        if [ $COMPARE = 1 ] && ! diff -u "$T/$name.want" "$T/$name.got" >"$T/$name.diff" 2>&1; then
            echo "FAIL $name: the output differs from docs/examples/output/$name.txt (run_examples.sh OTT --write $name)"
            head -20 "$T/$name.diff"
            fail=1
            continue
        fi
        echo "ok   $name ($(wc -l <"$T/$name.txt") lines)"
    else
        echo "FAIL $name"
        tail -15 "$T/$name.out"
        fail=1
    fi
done
[ $fail = 0 ] && echo "all $n examples ran"
exit $fail
