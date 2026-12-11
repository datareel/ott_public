# Troubleshooting

Rules: [AGENTS.md](../../AGENTS.md) section 1. People's version: [../manual/92-troubleshooting.md](../manual/92-troubleshooting.md).

## 1. Read-only checks (no approval needed)

    ott version
    ott docs --path
    ott data span                     # what the quote store holds (first and last time)
    ott sources list
    ott keys list                     # names only; needs the database unlocked by the person
    ott feed status
    ott manager status
    ott alerts list
    ott broker list                   # the switches
    ott settings list
    tail -50 "$OTT_DATA/logs/manager.log"

None of these changes anything or sends a request, except `ott keys list`, which asks for the database password.

## 2. Problems by area

| Symptom | Likely cause | Fix (with the person's go where it changes something) |
|---|---|---|
| `no quote for X` | the store has no quote for X at that time | `ott data span`; import data or run a feed; check `--at` (a bare date is midnight Eastern) |
| a scan or chart says no bars | the source refused or is rate limited, or no network | `ott sources test NAME`; wait out the limit; `--source cache` to use what is cached |
| `epdb_auth_tool not found` | EPDB is not installed | install EPDB, or `--epdb-auth-tool PATH` |
| a keyed source is skipped | its key is missing | `ott keys check NAME`; the person runs `ott keys set NAME` |
| SEC requests refused | no User-Agent | the person sets `sec_edgar` |
| `ott order --mode paper` refused | `ott order` is the virtual account | broker orders go through `ott broker order` |
| a broker order refused, exit 3 | a switch is off or the risk gate said no | `--preview` shows why; switches and limits are the person's |
| the Alpaca stock stream drops at once | another program uses the account's one stream | stop one of them (the person decides which) |
| a window opens blank | `ott` is not next to it or the data folder is empty | run the same `ott ... --json` by hand; check `--data-dir` |
| Windows SmartScreen warns about the installer | the installer is not signed | check the `.sha256sum`, then "More info", "Run anyway" (the person's call) |
| desktop alerts missing from a service | the service has no desktop session bus | use the unit `ott manager service systemd` prints |

## 3. When to stop and ask

Stop and ask the person before: installing or removing packages; writing outside a scratch folder; storing, moving
or deleting a key; turning any switch on; any broker request beyond a read the person agreed to; adding a scheduled
job; sending a real notification or e-mail; deleting anything in the data folder. Never work around a refusal from
the risk gate, a switch, a source's limits or the key database.

## 4. Reporting a problem

The version, the OS, the exact command and output with key values, account numbers and e-mail addresses removed,
and the read-only checks above.
