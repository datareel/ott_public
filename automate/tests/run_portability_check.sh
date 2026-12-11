#!/bin/sh
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# run_portability_check.sh: OTT's own C++ code makes no POSIX-only or Win32-only calls outside the platform layer
# (cpp/ott_common/platform; docs/PLAN.md section 12). Checks every .h / .cpp under cpp/ except the platform layer and
# the vendored 3plibs/: no POSIX or Win32 headers, no getpid / isatty / flock / statvfs / fork / popen, no "/tmp",
# no HOME / USERPROFILE / TMPDIR lookups. Exit 0 clean, 1 with every hit printed.
#
#   automate/tests/run_portability_check.sh [REPO]
set -u
REPO=${1:-$(cd "$(dirname "$0")/../.." && pwd)}
cd "$REPO/cpp" || exit 2
FILES=$(find . -path ./3plibs -prune -o -path ./build -prune -o -path ./ott_common/platform -prune -o \
        \( -name '*.h' -o -name '*.cpp' \) -print | sort)
PATTERN='#include *<(unistd|fcntl|pwd|grp|dirent|dlfcn|termios|poll|netdb|windows|winsock2|io|process|direct)\.h>|#include *<sys/|#include *<arpa/|#include *<netinet/|(^|[^_a-z])(getpid|isatty|flock|statvfs|fork|popen|pclose|usleep|gmtime_r|localtime_r|timegm|strptime|realpath|mkstemp)[ ]*\(|"/tmp|getenv\("(HOME|USERPROFILE|TMPDIR|TEMP)"\)'
HITS=$(grep -nE "$PATTERN" $FILES 2>/dev/null)
if [ -n "$HITS" ]; then
    echo "$HITS"
    echo "FAIL platform calls outside cpp/ott_common/platform"
    exit 1
fi
echo "ok   no platform calls outside cpp/ott_common/platform ($(echo "$FILES" | wc -l) files)"
