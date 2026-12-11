#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# sip_run_gen.sh: the SIP run parity fixture (automate/tests/fixtures/sip_run.tsv) from osa_prod's own osa_sip_run
# (built here from its source with osa_prod's -ffp-contract=off) on the made-up inputs folder of sip_run_case.h.
# OSAdata points at an empty folder, so osa_sip_run uses its built-in early closes (no OSA settings are read).
#
#   automate/tests/parity/sip_run_gen.sh OSA_PROD_CPP SCRATCH > automate/tests/fixtures/sip_run.tsv
set -eu
O=$1
S=$2
R=$(cd "$(dirname "$0")/../../.." && pwd)
mkdir -p "$S"
rm -rf "$S/inputs" "$S/out" "$S/osa_empty"
mkdir -p "$S/osa_empty"
nice -n 10 g++ -std=c++17 -O2 -ffp-contract=off -I "$O/3plibs/third_party" -I "$R/automate/tests/parity" \
    "$R/automate/tests/parity/sip_run_gen.cpp" -o "$S/sip_run_gen"
# osa_prod's own build of DataReel (cpp/build/datareel/libdatareel.a: the bar store of the quick charts) and the
# flags and defines of osa_prod's osa_sip_run target (cpp/build/CMakeFiles/osa_sip_run.dir/flags.make)
DR="-DGNU -D_FILE_OFFSET_BITS=64 -D_LARGEFILE64_SOURCE -D_LARGE_FILES -D__64_BIT_DATABASE_ENGINE__ -D__CONSOLE__
    -D__ENABLE_64_BIT_INTEGERS__ -D__LINUX__ -D__NO_DEBUG_OPTIONS__ -D__POSIX__ -D__UNIX__ -D__USE_BINARY_SEARCH__
    -D__USE_BTREE_CACHE__ -D__USE_DATABASE_CACHE__ -D__USE_NATIVE_FLOAT_TYPES__ -D__USE_NATIVE_INT_TYPES__
    -D__USE_SINGLE_COMPARE__ -DNDEBUG -DWITH_GZFILEOP"
nice -n 10 g++ -std=gnu++17 -O3 -ffp-contract=off $DR -pthread -I "$O/osa_sip_run" -I "$O/osa_core_eval" -I "$O/osa_market" \
    -I "$O/osa_ingest" -I "$O/3plibs/datareel/include" -I "$O/3plibs/third_party" $(pkg-config --cflags cairo pangocairo) \
    "$O/osa_sip_run/osa_sip_run.cpp" -o "$S/osa_sip_run" "$O/build/datareel/libdatareel.a" \
    $(pkg-config --libs cairo pangocairo) -lpthread
"$S/sip_run_gen" write "$S/inputs"
OSAdata="$S/osa_empty" OSAetc="$S/osa_empty" OSAvar="$S/osa_empty" \
    "$S/osa_sip_run" --inputs "$S/inputs" --out "$S/out" --stage csv --no-charts --data "$S/out/data" 1>&2
"$S/sip_run_gen" collect "$S/out"
