# bin

The built ott_public programs. CMake writes them here on each node; they are never committed (`.gitignore`).

| | |
|---|---|
| Status | build output |
| Builds | every program of `cpp/CMakeLists.txt` (phase 1: ott) |

## Notes

A running program is replaced by building the new one under another name and renaming it over the old one, never by
copying over it.
