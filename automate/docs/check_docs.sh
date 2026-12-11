#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# check_docs.sh OTT_BINARY: the documentation check (the suite; PLAN.md phase 8).
#   0. `ott docs --path` finds docs/html/index.html next to the program
#   1. docs/html/ is built from the current docs/manual/ and examples (build_docs.py --check)
#   2. the command reference covers the program: every command in `ott --help`'s usage line has a "### ott NAME"
#      heading in docs/manual/90-commands.md, and every --option in docs/cli.md is on that page
#   3. every example runs, and prints what its page shows (run_examples.sh --compare)
#   4. llms-full.txt is current and the agent files' links resolve (build_llms.py --check)
#   5. no trademark claims in the manual or the built pages
# Exit 1 when any part fails.
set -u
OTT=${1:?usage: check_docs.sh OTT_BINARY}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
fail=0
echo "== 0. ott docs finds the manual"
p=$("$OTT" docs --path 2>&1) && [ -f "$p" ] && echo "  $p" || { echo "  ott docs --path: $p"; fail=1; }
echo "== 1. bundled HTML up to date"
if python3 -c "import markdown" 2>/dev/null; then
    python3 "$HERE/build_docs.py" --check || fail=1
else
    echo "  skipped: no Python markdown module (dnf install python3-markdown)"
fi
echo "== 2. command reference coverage"
"$OTT" --help 2>&1 | python3 -c '
import re, sys
helptext = sys.stdin.read()
ref = open(sys.argv[1], encoding="utf-8").read()
cli = open(sys.argv[2], encoding="utf-8").read()
m = re.search(r"usage: ott (\S+)", helptext)
if not m:
    sys.exit("no usage line in ott --help")
cmds = m.group(1).split("|")
heads = set(re.findall(r"^### ott ([\w-]+)", ref, re.M))
miss = [c for c in cmds if c not in heads]
opts = sorted(set(re.findall(r"(?<![\w-])(--[a-z][a-z0-9-]*)", cli)))
missing_opts = [o for o in opts if not re.search(re.escape(o) + r"(?![a-z0-9-])", ref)]
for c in miss:
    print("  no ### ott %s heading in 90-commands.md" % c)
for o in missing_opts:
    print("  %s (docs/cli.md) is not in 90-commands.md" % o)
print("  %d commands, %d options checked" % (len(cmds), len(opts)))
sys.exit(1 if miss or missing_opts else 0)
' "$REPO/docs/manual/90-commands.md" "$REPO/docs/cli.md" || fail=1
echo "== 3. examples"
sh "$HERE/run_examples.sh" "$OTT" --compare || fail=1
echo "== 4. the AI agent files"
python3 "$HERE/build_llms.py" --check || fail=1
echo "== 5. no trademark claims"
if grep -rlniE '™|®|trademark|registered' "$REPO/docs/manual" "$REPO/docs/html" --include='*.md' --include='*.html' --include='*.js'; then
    echo "  trademark wording found (OTT, OCACORE and DataReel claim no trademarks)"
    fail=1
fi
[ $fail = 0 ] && echo "docs check: all passed"
exit $fail
