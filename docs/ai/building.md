# Building OTT

Rules: [AGENTS.md](../../AGENTS.md) section 1. People's version: [../manual/01-install.md](../manual/01-install.md).

## 1. Tools

| | Linux (RHEL 9 / 10, Rocky, Alma, Fedora) | Windows 10 / 11 x64 |
|---|---|---|
| Compiler | GCC 11 or later | Visual Studio 2022 or 2026 (Desktop C++), x64 |
| Build | CMake 3.20+ | the CMake that comes with Visual Studio |
| TLS | OpenSSL 3 (`openssl-devel`) | none: DataReel uses Schannel |
| Windows (GUI) | wxWidgets 3.3 (GTK), static build found by `-DOTT_WX_CONFIG=` or the default 3plibs path | wxWidgets 3.3, static `_mt` libraries, `-DwxWidgets_ROOT_DIR=` |
| News rules | `pcre2-devel` | PCRE2 source: `-DOTT_PCRE2_SRC=` or the copy in `<wxWidgets>/3rdparty/pcre` |
| Packages | `rpm-build` | Inno Setup 6 (optional; the zip needs nothing) |
| Docs | Python 3 with `markdown` (`python3-markdown`) for the manual | PowerShell 5.1 or 7 |

DataReel 7.5 and nlohmann/json are in the source tree. Without wxWidgets the command line, `ott-utils` and the
manager still build; the windows are skipped.

Installing packages changes the computer: show the person the command first.

    sudo dnf install gcc-c++ cmake openssl-devel pcre2-devel rpm-build python3-markdown

## 2. The build

Linux:

    cmake -S cpp -B cpp/build -DCMAKE_BUILD_TYPE=Release
    nice -n 10 cmake --build cpp/build -j4

Windows (a Visual Studio developer PowerShell, x64):

    cmake -S cpp -B cpp\build -G "Visual Studio 18 2026" -A x64 -DwxWidgets_ROOT_DIR=C:\path\to\wxWidgets-3.3 -DOTT_STATIC_RUNTIME=ON
    cmake --build cpp\build --config Release -- /m:4

The programs land in `cpp/bin/` (`ott`, `ott-utils`, `ott_selftest`, `ott_monitor`, `ott_launcher` and the
windows). Windows builds are static (`OTT_STATIC_RUNTIME=ON`, the default): each `.exe` needs only Windows' own DLLs.

Check:

    cpp/bin/ott version
    cpp/bin/ott_selftest
    cpp/bin/ott docs --path        # the bundled manual next to the program

## 3. Tests

    ctest --test-dir cpp/build --output-on-failure            # Linux: unit tests, CLI, portability, windows, docs
    ctest --test-dir cpp\build -C Release --output-on-failure  # Windows

Every test uses a scratch folder and synthetic data; none needs a key or the network. Details and the PowerShell
twins: [testing-and-upgrades.md](testing-and-upgrades.md).

## 4. Packages

    nice -n 10 automate/package_linux.sh dist        # the RPM and the linux_x86_64 tar.gz, each with .sha256sum
    powershell -File automate\windows\package_windows.ps1 -Out dist   # the zip and the setup .exe (Windows)

Both build from the committed tree (git HEAD), never from working files, and publish nothing. Each package carries
the programs, `share/ott` (data, the manual in `docs/html`, these guides, the examples) and the menu entries
(OTT Apps, OTT Monitor, OTT Documentation).

## 5. Done when

`ott version` prints the version in `version.txt`, `ott_selftest` passes, and ctest reports 100% passed.
