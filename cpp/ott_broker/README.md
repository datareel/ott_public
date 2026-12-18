# ott_broker

The broker accounts (PLAN sections 4 and 4.1; docs/brokers.md): one adapter per broker behind one interface
(`Broker`: account, positions, orders, place, cancel, replace), the transports (TLS through DataReel 7.5, or recorded
answers for the tests and `--recorded`), the switches (paper and live, per broker and asset, all off at first) and the
risk gate every write passes. The adapters follow osa_prod's C++ brokers (Alpaca, Schwab, Webull) and oca_prod's
Coinbase API, written again on DataReel's HTTP client so that they build on Linux and Windows.

| | |
|---|---|
| Status | being built (phases 5 and 6): reads and paper writes built and tested with recorded answers; live built but off |
| Language | C++17, nlohmann/json; DataReel 7.5 (gxsHTTPClient); the ES256 signer in ott_common/platform/sign.cpp |
| Builds | the static library `ott_broker` (linked into `ott`) |
| Runs from | `ott broker` (cpp/ott_cli/broker_cmd.cpp) |
| Reads | the keys through `ott keys` (EPDB / drsecrets) only when a request is signed; <data>/trading/brokers.json and risk.json |
| Writes | <data>/trading/brokers.json and risk.json (risk.h); the CLI appends trading/broker_log.jsonl |
| Databases | none (the keys database through ott_keys) |

## Files

| File | What it is for |
|---|---|
| broker.h | the interface: Request, Response, the transports (TLS, recorded), Order, OrderState, Fill (fills()), Account, Position, Result, BrokerInfo, Broker, make_broker, check_order_class (bracket, oco, trailing stop), the JSON forms |
| broker.cpp | the broker table, make_broker (paper refused where the broker has none), TlsTransport, RecordedTransport (key headers redacted), Broker::send (reads retried once), the JSON forms |
| alpaca.cpp | Alpaca Trading API v2: paper-api / api.alpaca.markets, APCA key headers; stocks, shorts, options and multi-leg (mleg) orders |
| schwab.cpp | Schwab Trader API: the OAuth refresh (the access token kept in memory), the account hash, orders (the new id from Location), replace by GET + PUT; schwab_symbol |
| webull.cpp | Webull OpenAPI (stocks, shorts): the HMAC-SHA256 request signature of Webull's SDK 3.0.4 (webull_signature), accounts, balances, positions, orders by client id, the filled order history (fills) |
| coinbase.cpp | Coinbase Advanced Trade: spot and CFM futures, an ES256 token a request (live only: no paper account) |
| crypto.h | sha256, hmac_sha256, hex, base64 / base64url, random bytes, uuid4 (portable, no OpenSSL) |
| crypto.cpp | the SHA-256 (FIPS 180-4) and HMAC (RFC 2104) bodies |
| risk.h | the switches (brokers.json), the limits (risk.json), the gate's input and result |
| risk.cpp | set_switch (live needs the typed "LIVE broker asset"), the default limits, check_gate |

## Directories

| Directory | What it holds |
|---|---|
| tests/ | test_broker.cpp: hashes, Webull's SDK signatures, Coinbase's ES256, each broker on recorded answers, refusals, switches and the gate |
