# SPDX-License-Identifier: GPL-3.0-or-later
# The Windows twin of the made-up cloud CLIs (aws, gcloud, az, vault, pwcmd) for the ott keys kms tests in
# automate/windows/run_ott_cli_tests.ps1: no network, no account. NAME.cmd puts its arguments in FAKE_ARGS and runs
# fake.ps1 NAME (PowerShell -File would read arguments like "-" or "--key" as its own parameters). Each call
# appends its arguments to $env:FAKE_LOG; values live in $env:FAKE_STORE.
$tool = $args[0]
$a = @(($env:FAKE_ARGS -replace '"', '') -split ' ' | Where-Object { $_ -ne '' })
Add-Content -Path $env:FAKE_LOG -Value ("$tool " + ($a -join ' '))
function ArgAfter([string]$n) { $i = [array]::IndexOf($a, $n); if ($i -ge 0) { return $a[$i + 1] } return '' }
$fake = [Text.Encoding]::ASCII.GetBytes('FAKE')
switch ($tool) {
  'aws' {
    $f = (($a | Where-Object { $_ -like 'fileb://*' }) -replace '^fileb://', '')
    $b = [IO.File]::ReadAllBytes($f)
    if ($a[1] -eq 'encrypt') { [Console]::Out.WriteLine([Convert]::ToBase64String($fake + $b)) }
    else { [Console]::Out.WriteLine([Convert]::ToBase64String($b[4..($b.Length - 1)])) }
  }
  'gcloud' {
    $cf = ArgAfter '--ciphertext-file'
    if ($a[1] -eq 'encrypt') { [IO.File]::WriteAllText($cf, 'FAKE' + [Console]::In.ReadToEnd()) }
    else { [Console]::Out.Write(([IO.File]::ReadAllText($cf)).Substring(4)) }
  }
  'az' {
    $k = Join-Path $env:FAKE_STORE ('az_' + (ArgAfter '--vault-name') + '_' + (ArgAfter '--name'))
    if ($a[2] -eq 'set') { Copy-Item -LiteralPath (ArgAfter '--file') -Destination $k }
    else { [Console]::Out.WriteLine([IO.File]::ReadAllText($k)) }
  }
  'vault' {
    if ($a[1] -eq 'put') {
      $k = Join-Path $env:FAKE_STORE ('vault_' + (($a[2] + '_' + $a[3].Split('=')[0]) -replace '/', '_'))
      [IO.File]::WriteAllText($k, [Console]::In.ReadToEnd())
    } else {
      $k = Join-Path $env:FAKE_STORE ('vault_' + (($a[3] + '_' + $a[2].Substring(7)) -replace '/', '_'))
      [Console]::Out.Write([IO.File]::ReadAllText($k))
    }
  }
  'pwcmd' { [Console]::Out.WriteLine(([IO.File]::ReadAllText((Join-Path $env:FAKE_STORE 'cmdpw'))).TrimEnd()) }
  default { exit 2 }
}
exit 0
