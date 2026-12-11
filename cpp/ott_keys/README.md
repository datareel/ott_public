# ott_keys

The standalone API key database (`ott keys`): OTT's broker and data source keys in an Encrypted Password Database
(EPDB) file, opened only through EPDB's `epdb_auth_tool` (docs/PLAN.md sections 4.1 and 12). A shared node keeps
using drsecrets; this is for OTT on its own, or OTT reads a copy of drsecrets (docs/cli.md, "A copy of drsecrets").
Every key is encrypted (OTT ships no plain text keys file; docs/manual/11-keys.md says what to do if a person wants
one in their own copy).

| | |
|---|---|
| Status | being built (phase 1) |
| Language | C++17 |
| Builds | `ott_keys` (static library; no DataReel) |
| Runs from | `ott keys ...` |
| Reads | the keys database: `--keys-db`, `$OTT_KEYS_DB`, else `<data>/keys/ott_keys.ehd` |
| Writes | the keys database (through epdb_auth_tool); never inside osa_data, oca_data or ooa_data |
| Databases | an EPDB 2026.108 database (`.ehd` + `.ehx`), the folder mode 700 |

## Files

| File | What it is for |
|---|---|
| keystore.h | the key database: unlock methods, create, list, set, remove, get (in memory only), info |
| unlock.h | the optional password from a KMS, a vault or a command: providers aws, gcp, azure, vault, command; the settings file; store and fetch through the providers' own CLIs (never in their arguments) |
| unlock.cpp | the unlock code: the settings JSON, base64, each provider's tool run (platform::run_program) |
| keystore.cpp | the key database code: every call is one epdb_auth_tool run (platform::run_program) |
| drsecrets.h | a copy of the drsecrets database: the settings file, the map of OTT key names to drsecrets titles (view and data keys only), the refused trade / live / mail records |
| drsecrets.cpp | the drsecrets copy's code: the settings, the map and the lookups (no epdb_auth_tool run of its own) |

## Directories

| Directory | What it is for |
|---|---|
| tests/ | test_keys.cpp (it has its own README.md) |

## Build and test

    nice -n 10 cmake --build cpp/build -j4 --target test_keys && cpp/build/tests/test_keys

## Notes

No secret goes in a command line, a file, the environment or a log: the database password and the record's
fields reach epdb_auth_tool on its standard input, the values `get()` returns stay in the caller's memory and are
wiped with `platform::wipe()`, and `ott keys` never prints a value (`check` says only whether a field is set).
