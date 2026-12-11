# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Dot-sourced by every example: a scratch data folder (never ~\ott_data), and `ott` from $env:OTT or the PATH.
# The examples are offline (synthetic quotes, recorded answers) and every broker step is virtual or a preview.
$ErrorActionPreference = 'Stop'
$env:OTT_DATA = Join-Path ([IO.Path]::GetTempPath()) ('ott_example.' + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $env:OTT_DATA | Out-Null
$script:OttExe = if ($env:OTT) { $env:OTT } else { 'ott' }
# PowerShell hands a function `590,600,610` as an array; ott.exe typed at the prompt gets "590,600,610", so join it back
function ott {
  $a = @(foreach ($x in $args) { if ($x -is [array]) { $x -join ',' } else { "$x" } })
  & $script:OttExe @a
  if ($LASTEXITCODE -ne 0) { throw "ott $($a -join ' ') failed ($LASTEXITCODE)" }
}
function Remove-OttScratch { Remove-Item -Recurse -Force $env:OTT_DATA -ErrorAction SilentlyContinue }
