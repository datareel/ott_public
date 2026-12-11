# cpp/3plibs

Third party libraries, vendored so the build needs nothing outside the repo.

| | |
|---|---|
| Status | vendored |
| Source | copied from ooa_prod master a0f84dc `cpp/3plibs/` (2026-12-08), unchanged |

## Directories

| Directory | What it is for |
|---|---|
| datareel/ | DataReel 7.5, the release tag 7.5 (see datareel/VENDORED.txt); its own docs travel with it |
| third_party/ | header-only libraries: nlohmann/json 3.11.3 (it has its own README.md) |

## Notes

Update DataReel only to a newer release tag, never to a branch or beta (VENDORED.txt).
