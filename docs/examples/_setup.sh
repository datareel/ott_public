# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Sourced by every example: a scratch data folder (never ~/ott_data), and `ott` from $OTT or the PATH.
# The examples are offline (synthetic quotes, recorded answers) and every broker step is virtual or a preview.
set -e
if [ -z "${OTT_DATA:-}" ] || [ "${OTT_EXAMPLE_KEEP:-0}" != 1 ]; then
    OTT_DATA=$(mktemp -d "${TMPDIR:-/tmp}/ott_example.XXXXXX")
    export OTT_DATA
    trap 'rm -rf "$OTT_DATA"' EXIT
fi
OTT=${OTT:-ott}
ott() { "$OTT" "$@"; }
