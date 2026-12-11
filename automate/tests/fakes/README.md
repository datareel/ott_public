# automate/tests/fakes

Made-up stand-ins for the cloud command line tools, used only by the `ott keys kms` and smart card tests
(automate/tests/run_ott_cli_tests.sh and automate/windows/run_ott_cli_tests.ps1). They send nothing anywhere and
need no account: each one logs its arguments to `$FAKE_LOG` (the tests check the database password never shows
there) and keeps its "secrets" in the scratch folder `$FAKE_STORE`. They "encrypt" by putting `FAKE` in front.

| | |
|---|---|
| Status | test data |
| Language | bash, PowerShell, cmd |
| Runs from | the CLI tests put this folder first on the PATH |

## Files

| File | What it is for |
|---|---|
| aws | AWS CLI stand-in: `aws kms encrypt` / `decrypt` with `fileb://` files, base64 output |
| gcloud | Google Cloud CLI stand-in: `gcloud kms encrypt` (standard input) / `decrypt` (standard output) |
| az | Azure CLI stand-in: `az keyvault secret set --file` / `show --query value --output tsv` |
| vault | HashiCorp Vault CLI stand-in: `vault kv put PATH FIELD=-` (standard input) / `vault kv get -field=FIELD PATH` |
| pwcmd | a password manager stand-in for `--unlock-command`: prints `$FAKE_STORE/cmdpw` |
| fake_epdb | an `epdb_auth_tool` stand-in for the smart card wiring: logs its arguments and whether the PIN came on standard input |
| fake.ps1 | the Windows twin of aws, gcloud, az, vault and pwcmd |
| aws.cmd | runs fake.ps1 aws, its arguments in FAKE_ARGS (Windows) |
| gcloud.cmd | runs fake.ps1 gcloud (Windows) |
| az.cmd | runs fake.ps1 az (Windows) |
| vault.cmd | runs fake.ps1 vault (Windows) |
| pwcmd.cmd | runs fake.ps1 pwcmd (Windows) |
