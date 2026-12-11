@set "FAKE_ARGS=%*"
@powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0fake.ps1" gcloud
