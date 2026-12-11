#!/bin/bash
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
#
# set_vars.sh - the OTT environment (sourced): the time zone, the data folder and the repo paths. Each variable is
# set only when it is not set already. OTT never writes inside osa_data, oca_data or ooa_data (the ott program
# refuses them); OTTdata is a folder of its own.

# Set the timezone
if [ -z "${TZ}" ]; then
    export TZ="America/New_York"
fi

if [ -z "${OTTdata}" ]; then
    export OTTdata="${OTT_DATA:-${HOME}/ott_data}"
fi

# The ott program reads OTT_DATA
if [ -z "${OTT_DATA}" ]; then
    export OTT_DATA="${OTTdata}"
fi

if [ -z "${OTT_REPO}" ]; then
    export OTT_REPO=${HOME}/git/ott_public
fi

if [ -z "${OTT_BASH_HOME}" ]; then
    export OTT_BASH_HOME=${OTT_REPO}/bash
fi

if [ -z "${OTT_PYTHON_HOME}" ]; then
    export OTT_PYTHON_HOME=${OTT_REPO}/python
fi

if [ -z "${OTT_CPP_HOME}" ]; then
    export OTT_CPP_HOME=${OTT_REPO}/cpp
fi

if [ -z "${OTTlogs}" ]; then
    export OTTlogs=${OTTdata}/logs
fi
