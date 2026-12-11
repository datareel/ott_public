# automate/windows

The Windows twins of the shell tests (PowerShell 5.1 or 7): the same checks, step for step, on a Windows build.

| | |
|---|---|
| Status | being built (phase 2) |
| Language | PowerShell |
| Runs from | by hand on Windows, after a build (before every merge to master) |
| Reads | the repo; the ott binary named on the command line |
| Writes | a scratch folder under `%TEMP%` (removed at the end): never ott_data, osa_data, oca_data or ooa_data |

## Files

| File | What it is for |
|---|---|
| ott.iss | the Inno Setup script for the per-user Windows installer (Start menu, PATH, optional VC++ runtime) |
| package_windows.ps1 | installs the Release build to a stage folder, zips it, runs Inno Setup's ISCC when found, writes .sha256sum files |
| run_ott_cli_tests.ps1 | twin of tests/run_ott_cli_tests.sh: the ott command line end to end on synthetic data |
| run_portability_check.ps1 | twin of tests/run_portability_check.sh: no platform calls outside cpp/ott_common/platform |

## Build and test

The build (Visual Studio 2026, x64; DataReel uses Schannel on Windows, so no OpenSSL is needed):

    cmake -S cpp -B cpp\build -G "Visual Studio 18 2026" -A x64
    cmake --build cpp\build --config Release -- /m:4
    ctest --test-dir cpp\build -C Release --output-on-failure

Visual Studio 2022 works the same with `-G "Visual Studio 17 2022"`. Then:

    powershell -ExecutionPolicy Bypass -File automate\windows\run_portability_check.ps1
    powershell -ExecutionPolicy Bypass -File automate\windows\run_ott_cli_tests.ps1 cpp\bin\ott.exe

Packages (after the Release build):

    powershell -ExecutionPolicy Bypass -File automate\windows\package_windows.ps1

## Notes

The patterns are the shell script's, written as .NET regular expressions. The keys step runs only when
`epdb_auth_tool` is on the PATH, with a scratch database and made-up values. The OSA utilities parity test
(tests/utils_parity.js) needs Node.js, which these scripts do not.
