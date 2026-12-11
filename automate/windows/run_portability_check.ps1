# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# run_portability_check.ps1: the Windows twin of automate/tests/run_portability_check.sh. OTT's own C++ code makes
# no POSIX-only or Win32-only calls outside the platform layer (cpp/ott_common/platform; docs/PLAN.md section 12).
# Checks every .h / .cpp under cpp/ except the platform layer, cpp/build and the vendored 3plibs/. Exit 0 clean,
# 1 with every hit printed.
#
#   powershell -ExecutionPolicy Bypass -File automate\windows\run_portability_check.ps1 [REPO]
param([string]$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path)
$cpp = Join-Path $Repo 'cpp'
if (-not (Test-Path $cpp)) { Write-Output "no cpp folder in $Repo"; exit 2 }
$skip = @('3plibs', 'build', 'ott_common\platform') | ForEach-Object { (Join-Path $cpp $_) + '\' }
$files = Get-ChildItem -Path $cpp -Recurse -File -Include *.h, *.cpp | Where-Object {
  $f = $_.FullName; -not ($skip | Where-Object { $f.StartsWith($_, [StringComparison]::OrdinalIgnoreCase) })
} | Sort-Object FullName
$pattern = '#include *<(unistd|fcntl|pwd|grp|dirent|dlfcn|termios|poll|netdb|windows|winsock2|io|process|direct)\.h>' +
  '|#include *<sys/|#include *<arpa/|#include *<netinet/' +
  '|(^|[^_a-z])(getpid|isatty|flock|statvfs|fork|popen|pclose|usleep|gmtime_r|localtime_r|timegm|strptime|realpath|mkstemp) *\(' +
  '|"/tmp|getenv\("(HOME|USERPROFILE|TMPDIR|TEMP)"\)'
$hits = $files | Select-String -Pattern $pattern -CaseSensitive
if ($hits) {
  $hits | ForEach-Object { "{0}:{1}:{2}" -f $_.Path.Substring($cpp.Length + 1), $_.LineNumber, $_.Line }
  Write-Output 'FAIL platform calls outside cpp/ott_common/platform'
  exit 1
}
Write-Output ("ok   no platform calls outside cpp/ott_common/platform ({0} files)" -f @($files).Count)
exit 0
