#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# hold_cone_gen.sh OSA_PROD SCRATCH: the TAM and FAM class cone fixtures, made by osa_prod's own
# python/osa_forecast_classes/hold_cone.py on hold_cone_case.h's made-up bars and top list rows.
#   OSA_PROD  an osa_prod checkout (read only)        SCRATCH  an empty scratch folder (the data folder goes there)
# Writes automate/tests/fixtures/hold_cone_tam.json and hold_cone_fam.json: {"model": the fitted model, "picks": the
# cones}, the fit date and the run stamp taken out. The Python runs with an empty environment (no Alpaca or Level 2
# keys: no option chain or book read) and only reads and writes inside SCRATCH.
set -e
O=$1
S=$2
[ -d "$O/python/osa_forecast_classes" ] && [ -d "$S" ] || { echo "usage: hold_cone_gen.sh OSA_PROD SCRATCH" >&2; exit 2; }
cd "$(dirname "$0")/../../.."
g++ -std=gnu++17 -O2 -ffp-contract=off -I cpp/ott_scans -I cpp/3plibs/third_party -I automate/tests/parity \
    automate/tests/parity/hold_cone_files.cpp -o "$S/hold_cone_files"
rm -rf "$S/data"
"$S/hold_cone_files" "$S/data"
for c in tam fam; do
  env -i PATH=/usr/bin:/bin HOME="$S" python3 -I "$O/python/osa_forecast_classes/hold_cone.py" --class $c --data "$S/data" \
      --refit --print > "$S/$c.out"
  python3 -I - "$S/data/var/osa_forecast/${c}_model.json" "$S/$c.out" automate/tests/fixtures/hold_cone_$c.json <<'PY'
import json, sys
model = json.load(open(sys.argv[1]))
model.pop('fit_date')
doc = json.load(open(sys.argv[2]))
open(sys.argv[3], 'w').write(json.dumps({'model': model, 'picks': doc['picks']}, indent=1, sort_keys=True) + '\n')
PY
done
