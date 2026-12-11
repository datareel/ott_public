# env

The OTT environment the scripts source: the data paths (OTTdata, OTT_DATA, OTTlogs) and the folders they need.

| | |
|---|---|
| Status | being built (phase 1) |
| Language | bash |
| Runs from | sourced by the automate/ scripts; by hand |
| Writes | make_ott_dirs.sh: `$OTTdata` (`~/ott_data`) and its store/, virtual/, logs/ |

## Files

| File | What it is for |
|---|---|
| set_vars.sh | set the time zone, OTTdata / OTT_DATA (`~/ott_data`), OTT_REPO and the repo paths, OTTlogs |
| make_ott_dirs.sh | create the data folders (never inside osa_data, oca_data or ooa_data) |
