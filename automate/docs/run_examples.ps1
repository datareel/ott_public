# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# run_examples.ps1 OTT_EXE [NAME...]: run the docs' PowerShell examples (docs\examples\*.ps1), each in its own scratch
# data folder under a temporary folder of this run (removed at the end). Exit 1 when any example fails.
param([Parameter(Mandatory = $true)][string]$Ott, [string[]]$Names)
$ErrorActionPreference = 'Stop'
$env:OTT = (Resolve-Path $Ott).Path
$ex = Join-Path $PSScriptRoot '..\..\docs\examples'
$t = Join-Path ([IO.Path]::GetTempPath()) ('ott_examples.' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $t | Out-Null
$oldTemp = $env:TEMP; $oldTmp = $env:TMP
$env:TEMP = $t; $env:TMP = $t
if (-not $Names) { $Names = Get-ChildItem -Path $ex -Filter '*.ps1' | Where-Object { $_.Name -match '^\d' } | Sort-Object Name | ForEach-Object { $_.BaseName } }
if (-not $Names) { Write-Output "no examples in $ex"; exit 1 }
$fail = 0
foreach ($n in $Names) {
  # an example's stderr lines (a warning, a refusal it shows) are output, not a failure: only the exit code counts
  $ErrorActionPreference = 'Continue'
  $out = & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $ex "$n.ps1") 2>&1 | ForEach-Object { "$_" }
  $ErrorActionPreference = 'Stop'
  if ($LASTEXITCODE -eq 0) { Write-Output "ok   $n ($(@($out).Count) lines)" }
  else { Write-Output "FAIL $n"; $out | Select-Object -Last 15 | ForEach-Object { Write-Output "  $_" }; $fail = 1 }
}
$env:TEMP = $oldTemp; $env:TMP = $oldTmp
Remove-Item -Recurse -Force $t -ErrorAction SilentlyContinue
if ($fail -eq 0) { Write-Output "all $(@($Names).Count) examples ran" }
exit $fail
