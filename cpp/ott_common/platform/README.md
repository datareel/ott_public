# ott_common/platform

The platform layer (docs/PLAN.md section 12): no POSIX-only or Win32-only call appears anywhere else in OTT's own
code (`automate/tests/run_portability_check.sh` checks it on every `ctest`). Each function has a Linux and a Windows
body in one file, chosen by `_WIN32`.

| | |
|---|---|
| Status | being built (phase 1); the Linux bodies are built and tested, the Windows bodies are written but not yet compiled |
| Language | C++17 (POSIX on Linux; Win32 with UTF-8 to UTF-16 conversion on Windows) |
| Builds | part of `ott_common` |

## Files

| File | What it is for |
|---|---|
| platform.h | the interface: os_name, env, home_dir, default_data_dir, temp_dir, path_join, process_id, stdin_is_terminal, init_console, wall_clock_ns, replace_file, make_private_dir, FileLock, find_program, run_program (no shell; input on stdin; both outputs captured), read_hidden (no echo), wipe |
| sign.h | sign_jwt (ES256, and Ed25519 on Linux) and verify_es256: the one public-key signature OTT makes (a Coinbase CDP key's request token) |
| sign.cpp | OpenSSL (through DataReel's TLS) on Linux; Windows CNG (BCryptImportKeyPair, BCryptSignHash) on Windows; built as `ott_sign` |
| platform.cpp | the Linux (getenv, getpid, isatty, rename, chmod 700, flock, fork/execv with pipes and poll, termios) and Windows (GetEnvironmentVariableW, _getpid, _isatty, MoveFileExW, LockFileEx, the UTF-8 console, CreateProcessW with pipes, SetConsoleMode, SecureZeroMemory) bodies |

## Notes

The data folder is `~/ott_data` on Linux (mode 700) and `%USERPROFILE%\ott_data` on Windows (the user profile's ACL).
