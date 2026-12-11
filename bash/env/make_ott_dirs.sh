#!/bin/bash
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
#
# make_ott_dirs.sh - create the OTT data folders (set_vars.sh paths). Safe to run again: it only creates what is
# missing and never removes anything.
#
#   bash/env/make_ott_dirs.sh

source "$(cd "$(dirname "$0")" && pwd)/set_vars.sh"
case "/${OTTdata}/" in
    */osa_data/*|*/oca_data/*|*/ooa_data/*)
        echo "make_ott_dirs.sh: ${OTTdata} is inside osa_data, oca_data or ooa_data; OTT keeps a folder of its own" >&2
        exit 1 ;;
esac
for d in "${OTTdata}" "${OTTdata}/store" "${OTTdata}/virtual" "${OTTlogs}"; do
    [ -d "${d}" ] || mkdir -p "${d}" || exit 1
done
echo "OTT data folders ready in ${OTTdata}"
