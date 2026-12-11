# Tests, the docs check and upgrades

Rules: [AGENTS.md](../../AGENTS.md) section 1. Test folders: [../../automate/tests/README.md](../../automate/tests/README.md),
[../../automate/windows/README.md](../../automate/windows/README.md), [../../automate/docs/README.md](../../automate/docs/README.md).

## 1. The suite (what must pass before a merge)

Linux, after a build:

    ctest --test-dir cpp/build --output-on-failure      # unit tests + test_cli, test_portability, test_windows, test_docs
    automate/readme_check.sh                             # every folder's README lists its files

Windows, after a build:

    ctest --test-dir cpp\build -C Release --output-on-failure
    powershell -File automate\windows\run_portability_check.ps1
    powershell -File automate\windows\run_ott_cli_tests.ps1 cpp\bin\ott.exe
    powershell -File automate\docs\run_examples.ps1 cpp\bin\ott.exe

Every test makes its own scratch folder under the temp folder and removes it; none needs a key or the network.
`test_windows` starts each window under a headless compositor (never the person's desktop) and checks it drew.

## 2. The docs check (`test_docs`, `automate/docs/check_docs.sh cpp/bin/ott`)

It fails when:

- `ott docs --path` does not find the manual;
- `docs/html/` is older than `docs/manual/` or an example (`python3 automate/docs/build_docs.py` rebuilds it);
- a command in `ott --help`'s usage line has no `### ott NAME` in `docs/manual/90-commands.md`, or an option in
  `docs/cli.md` is missing there;
- an example in `docs/examples/` fails or prints something other than `docs/examples/output/NAME.txt`
  (`sh automate/docs/run_examples.sh cpp/bin/ott --write NAME` after an intended change; examples run with no
  network where the system allows);
- `llms-full.txt` is stale (`python3 automate/docs/build_llms.py`);
- trademark wording appears in the manual.

## 3. Updating an install

- RPM: `sudo dnf upgrade ./ott-NEW.rpm`. Tarball: unpack the new one and run its `linux_install.sh` (`sudo` for `/opt/ott`) with the same folder.
  Windows: run the new setup (it replaces the old one) or unzip over the folder.
- The data folder is never touched by an install or uninstall. Settings files keep a history
  (`ott settings history NAME`, `ott settings restore NAME STAMP`).
- After an update: `ott version`, `ott_selftest`, `ott positions` (the virtual books replay from the journal), and
  `ott manager status` if the manager runs (`ott manager stop` then `start` picks up the new program).

## 4. DataReel upgrades

DataReel is vendored in `cpp/3plibs/datareel` (its version in that folder's README). An upgrade replaces the folder
from a DataReel release, then the full suite on Linux and Windows. Databases are written with the same DataReel
settings on both systems, so a store copied between Linux and Windows opens on either; keep it that way.

## 5. Done when

ctest says 100% passed on each system the change touches, the README check is clean, and the docs check passes.
