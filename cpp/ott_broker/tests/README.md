# ott_broker/tests

The broker adapters' tests (ctest test_broker): recorded answers only, never a network request.

| | |
|---|---|
| Status | being built (phases 5 and 6) |
| Language | C++17 |
| Builds | `test_broker` -> cpp/build/tests/test_broker |
| Runs from | ctest |
| Reads | nothing (the answers and a throwaway test key are in the code) |
| Writes | a temporary folder for the switches and limits, removed at the end |
| Databases | none |

## Files

| File | What it is for |
|---|---|
| test_broker.cpp | SHA-256 / HMAC (FIPS and RFC 4231 vectors), base64; Webull signatures against the requests Webull's SDK signed (fake key, fixed time); ES256 sign and verify; Alpaca, Schwab, Webull and Coinbase reads and orders on recorded answers; live writes refused; the switches and the risk gate |
