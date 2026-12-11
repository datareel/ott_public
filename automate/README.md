# automate

Scripts that check and run OTT. Phase 1 has the README check and the command line test; the launcher and run scripts come with the
windows (phase 2).

| | |
|---|---|
| Status | being built (phase 1) |
| Language | bash |
| Runs from | by hand, before every merge to master |

## Files

| File | What it is for |
|---|---|
| count_lines.py | counts the lines of code by language (files, lines, blank, comment, code); leaves out cpp/3plibs and generated files unless --all; --by-dir, --json |
| package_linux.sh | builds the Linux packages from HEAD (tar.gz with linux_install.sh, and a binary RPM) into dist/, each with a .sha256sum; never publishes |
| readme_check.sh | every directory has a README.md whose Files / Directories tables name every file and subdirectory (copied from oca_prod) |

## Directories

| Directory | What it is for |
|---|---|
| docs/ | the documentation tools: build_docs.py (the bundled manual and the website pages), the examples' runners, check_docs.sh (it has its own README.md) |
| tests/ | test scripts: run_ott_cli_tests.sh, the command line end to end (it has its own README.md) |
| windows/ | the PowerShell twins of the shell tests, for a Windows build (it has its own README.md) |

## Build and test

    automate/readme_check.sh
    python3 automate/count_lines.py               # lines of code by language (--all, --by-dir, --json)
    nice -n 10 automate/package_linux.sh        # packages into dist/ (dist/ is not committed)
