# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
# package_windows.ps1: the Windows packages from a Release build (cpp\build, built and tested first):
#   ott-VERSION-windows_x64.zip          bin\ (ott.exe, ott-utils.exe, the windows) and share\ott\ (data, the Yahoo
#                                        helper, docs, licenses, the launcher's example config)
#   ott-VERSION-windows_x64-setup.exe    the Inno Setup installer (automate\windows\ott.iss; own AppId, Start menu
#                                        shortcuts; no Visual C++ runtime: the programs are built /MT), when
#                                        ISCC.exe is found
#   a .sha256sum for each
# Nothing is published: the packages are left in OUT for review.
#
#   powershell -ExecutionPolicy Bypass -File automate\windows\package_windows.ps1 [-Out DIR] [-CMake cmake.exe]
#       [-Iscc ISCC.exe] [-Dumpbin dumpbin.exe]
# Before packaging, every .exe in cpp\bin is checked with dumpbin /dependents: only Windows system DLLs (System32,
# no Visual C++ or universal CRT DLL), so the zip runs on a bare Windows 10 / 11.
param([string]$Out = '', [string]$CMake = 'cmake', [string]$Iscc = '', [string]$Dumpbin = '')
$ErrorActionPreference = 'Stop'
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ($Out -eq '') { $Out = Join-Path $Repo 'dist' }
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$Ver = (Get-Content (Join-Path $Repo 'version.txt') -Raw).Trim()
$Build = Join-Path $Repo 'cpp\build'
if (-not (Test-Path (Join-Path $Repo 'cpp\bin\ott_launcher.exe'))) { Write-Output 'build first (cpp\bin\ott_launcher.exe is missing)'; exit 2 }
# Every program needs only Windows system DLLs (dumpbin from Visual Studio)
if ($Dumpbin -eq '') {
  $vsw = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  $roots = @()
  if (Test-Path $vsw) { $roots = & $vsw -all -prerelease -products * -property installationPath }
  foreach ($r in $roots) {
    $d = Get-ChildItem -Path "$r\VC\Tools\MSVC" -Recurse -Filter dumpbin.exe -ErrorAction SilentlyContinue |
      Where-Object { $_.FullName -match 'Hostx64\\x64' } | Select-Object -First 1
    if ($d) { $Dumpbin = $d.FullName; break }
  }
}
if ($Dumpbin -eq '' -or -not (Test-Path $Dumpbin)) { Write-Output 'no dumpbin.exe (-Dumpbin): cannot check the DLLs'; exit 2 }
$bad = 0
foreach ($exe in Get-ChildItem (Join-Path $Repo 'cpp\bin') -Filter *.exe) {
  $deps = & $Dumpbin /nologo /dependents $exe.FullName | Where-Object { $_ -match '^\s+\S+\.dll\s*$' } | ForEach-Object { $_.Trim() }
  foreach ($d in $deps) {
    $crt = $d -match '^(vcruntime|msvcp|concrt|vccorlib|ucrtbase|api-ms-win-crt-)'
    if ($crt -or -not (Test-Path (Join-Path "$env:SystemRoot\System32" $d))) { Write-Output "NOT SYSTEM $($exe.Name): $d"; $bad++ }
  }
}
if ($bad -gt 0) { Write-Output "$bad non-system DLL references: build with the static runtime (-DOTT_STATIC_RUNTIME=ON, wx _mt)"; exit 1 }
Write-Output ("dlls: {0} programs, Windows system DLLs only" -f (Get-ChildItem (Join-Path $Repo 'cpp\bin') -Filter *.exe).Count)
# No build machine paths in the programs (the source, the user's folder, wxWidgets): CMake trims them from __FILE__
$paths = @($Repo, $env:USERPROFILE)
$wxLine = Select-String -Path (Join-Path $Build 'CMakeCache.txt') -Pattern '^wxWidgets_ROOT_DIR:[A-Z]+=(.+)$' | Select-Object -First 1
if ($wxLine) { $paths += $wxLine.Matches[0].Groups[1].Value.Trim() }
$probe = @()
foreach ($p in $paths) { if ($p) { $probe += $p.Replace('/', '\'); $probe += $p.Replace('\', '/') } }
$leak = 0
foreach ($exe in Get-ChildItem (Join-Path $Repo 'cpp\bin') -Filter *.exe) {
  $text = [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes($exe.FullName))
  foreach ($p in $probe) {
    if ($text.IndexOf($p, [StringComparison]::OrdinalIgnoreCase) -ge 0) { Write-Output "BUILD PATH in $($exe.Name): $p"; $leak++; break }
  }
}
if ($leak -gt 0) { Write-Output "$leak programs hold a build path (cpp\CMakeLists.txt ott_path_map)"; exit 1 }
Write-Output 'no build paths in the programs'
$Stage = Join-Path $env:TEMP "ott_stage_$Ver"
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }
& $CMake --install $Build --config Release --prefix $Stage | Out-Null
if ($LASTEXITCODE -ne 0) { Write-Output 'cmake --install failed'; exit 1 }
Write-Output ("staged {0} files" -f (Get-ChildItem -Recurse -File $Stage).Count)
if (-not (Test-Path (Join-Path $Stage 'share\ott\docs\html\index.html'))) { Write-Output 'no manual in the stage (docs\html\index.html)'; exit 1 }
if (-not (Test-Path (Join-Path $Stage 'share\ott\AGENTS.md'))) { Write-Output 'no AI agent files in the stage (AGENTS.md)'; exit 1 }

function Sum([string]$File) {
  $h = (Get-FileHash -Algorithm SHA256 $File).Hash.ToLower()
  [IO.File]::WriteAllText("$File.sha256sum", "$h  $(Split-Path -Leaf $File)`n")
}
$Zip = Join-Path $Out "ott-$Ver-windows_x64.zip"
if (Test-Path $Zip) { Remove-Item -Force $Zip }
$Top = Join-Path $env:TEMP "ott_zip_$Ver"
if (Test-Path $Top) { Remove-Item -Recurse -Force $Top }
New-Item -ItemType Directory -Force -Path "$Top\ott-$Ver" | Out-Null
Copy-Item -Recurse "$Stage\*" "$Top\ott-$Ver\"
Compress-Archive -Path "$Top\ott-$Ver" -DestinationPath $Zip
Sum $Zip
Write-Output "zip: $Zip"

if ($Iscc -eq '') {
  foreach ($c in @("${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe", "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe")) {
    if (Test-Path $c) { $Iscc = $c; break }
  }
}
if ($Iscc -eq '' -or -not (Test-Path $Iscc)) { Write-Output 'no Inno Setup (ISCC.exe): the installer is skipped, the zip is made'; exit 0 }
$Defs = @("/DAppVer=$Ver", "/DStage=$Stage", "/DRepo=$Repo", "/O$Out")
& $Iscc /Q @Defs (Join-Path $PSScriptRoot 'ott.iss')
if ($LASTEXITCODE -ne 0) { Write-Output 'ISCC failed'; exit 1 }
$Setup = Join-Path $Out "ott-$Ver-windows_x64-setup.exe"
Sum $Setup
Write-Output "installer: $Setup"
