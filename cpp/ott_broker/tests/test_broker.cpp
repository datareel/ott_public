// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
/*
Copyright (c) 2022-2026 DataReel Software Development

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version, with the additional terms in the
NOTICE file.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program. If not, see <https://www.gnu.org/licenses/>.

NOT FINANCIAL ADVICE: for data analysis only; see NOTICE.
*/
// ----------------------------------------------------------- //
// test_broker.cpp: the broker adapters with recorded answers only (never a network call): the hashes against
// published vectors, Webull's signature against the requests Webull's own Python SDK 3.0.4 signed (fake key,
// fixed time; osa_prod automate/tests/webull/sdk_capture.json), Coinbase's ES256 token with a throwaway test key,
// each broker's reads and orders, the refusals, the switches and the risk gate.
// ----------------------------------------------------------- //
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <string>

#include "broker.h"
#include "crypto.h"
#include "platform.h"
#include "risk.h"
#include "sign.h"

using namespace ott::broker;
using J = nlohmann::json;

static int g_fail = 0;
#define CHECK(c)                                               \
  do {                                                         \
    if(!(c)) {                                                 \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); \
      g_fail++;                                                \
    }                                                          \
  } while(0)
static bool Near(double a, double b) { return std::fabs(a - b) < 1e-6; }

// A throwaway P-256 key made when the test runs (no key text in the source: nothing for a secret scanner to find)
static std::string kTestPem;

static KeyReader Keys(std::map<std::string, std::string> m) {
  return [m](const std::string &rec, const std::string &field, std::string &v) {
    auto it = m.find(rec + "." + field);
    if(it == m.end()) return false;
    v = it->second;
    return true;
  };
}

static bool Load(RecordedTransport &t, const J &answers) {
  std::string err;
  bool ok = t.load_json({{"answers", answers}}, err);
  if(!ok) std::printf("load: %s\n", err.c_str());
  return ok;
}

static std::string Header(const Request &r, const std::string &k) {
  for(const auto &h : r.headers)
    if(h.first == k) return h.second;
  return "";
}

static void test_crypto() {
  CHECK(hex(sha256("abc")) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  CHECK(hex(sha256("")) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  std::string m(1000000, 'a');
  CHECK(hex(sha256(m)) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  // RFC 4231 test cases 1 and 2, and 6 (a key longer than the block)
  CHECK(hex(hmac_sha256(std::string(20, '\x0b'), "Hi There")) == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
  CHECK(hex(hmac_sha256("Jefe", "what do ya want for nothing?")) == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
  CHECK(hex(hmac_sha256(std::string(131, '\xaa'), "Test Using Larger Than Block-Size Key - Hash Key First")) ==
        "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
  CHECK(base64("foobar") == "Zm9vYmFy" && base64("fooba") == "Zm9vYmE=" && base64("foob") == "Zm9vYg==");
  CHECK(base64url(std::string("\xfb\xff", 2)) == "-_8");
  std::string d;
  CHECK(base64_decode("Zm9v\nYmE=", d) && d == "fooba");
  CHECK(!base64_decode("Zm9v*", d));
  CHECK(uuid4().size() == 36 && uuid4()[14] == '4' && uuid4() != uuid4());
  CHECK(random_bytes(16).size() == 16);
}

static void test_webull_signature() {
  // Webull's SDK 3.0.4, fake key APPKEY1234 / SECRET5678, 2026-11-20T09:00:00Z, nonce 1111...5555 (OSA's capture)
  using P = std::vector<std::pair<std::string, std::string>>;
  auto sig = [](const std::string &path, P extra, const std::string &body) {
    P s = {{"x-app-key", "APPKEY1234"}, {"x-timestamp", "2026-11-20T09:00:00Z"}, {"x-signature-version", "1.0"},
           {"x-signature-algorithm", "HMAC-SHA256"}, {"x-signature-nonce", "11111111-2222-3333-4444-555555555555"},
           {"host", "api.sandbox.webull.com"}};
    for(auto &e : extra) s.push_back(e);
    return webull_signature(path, s, body, "SECRET5678", nullptr);
  };
  CHECK(sig("/trading/accounts/list", {}, "") == "05n1LYE+ZKdN+apTBJXxPWXplLDE5DhwYgiC1JLA4sA=");
  CHECK(sig("/trading/assets/balances/get", {{"account_id", "ACC1"}}, "") == "kN/9DEWLyqevTS7PCs/Zlc7ekXJMPa0BOfvB9F63b9U=");
  CHECK(sig("/trading/orders/place", {},
            "{\"account_id\":\"ACC1\",\"new_orders\":[{\"combo_type\":\"NORMAL\",\"client_order_id\":\"osa1x\",\"symbol\":\"ABC\","
            "\"instrument_type\":\"EQUITY\",\"market\":\"US\",\"order_type\":\"LIMIT\",\"limit_price\":\"1.23\",\"quantity\":\"10\","
            "\"side\":\"BUY\",\"time_in_force\":\"DAY\",\"entrust_type\":\"QTY\",\"support_trading_session\":\"ALL\"}]}") ==
        "BDX9zsUKbXpm4uF0VoPdMfUPs1Ysd+76sJ4gbVzSLXU=");
  CHECK(sig("/trading/orders/cancel", {}, "{\"account_id\":\"ACC1\",\"client_order_id\":\"osa1x\"}") ==
        "9FVTYZbnqMV/QQk1OpWARnCvXqidgHxsqfvG7+zVfdo=");
  CHECK(webull_quote("a b/c~") == "a%20b%2Fc~");
}

static std::unique_ptr<Broker> Make(const std::string &name, const std::string &mode, Transport &t, KeyReader k) {
  std::string err;
  auto b = make_broker(name, mode, std::move(k), t, err);
  if(!b) std::printf("make_broker %s %s: %s\n", name.c_str(), mode.c_str(), err.c_str());
  return b;
}

static void test_alpaca() {
  RecordedTransport t;
  CHECK(Load(t, J::array({
                    {{"path", "/v2/account"}, {"body", {{"account_number", "PA123"}, {"status", "ACTIVE"}, {"cash", "1000.5"}, {"equity", "1500"},
                                                        {"buying_power", "3000"}, {"multiplier", "2"}, {"pattern_day_trader", false}, {"daytrade_count", 1}}}},
                    {{"path", "/v2/positions"}, {"body", J::array({{{"symbol", "SPY"}, {"qty", "-3"}, {"avg_entry_price", "600"}, {"asset_class", "us_equity"},
                                                                   {"market_value", "-1800"}, {"unrealized_pl", "12"}}})}},
                    {{"path", "/v2/orders"}, {"body", J::array({{{"id", "o1"}, {"client_order_id", "ott-1"}, {"symbol", "SPY"}, {"side", "buy"},
                                                                {"type", "limit"}, {"status", "new"}, {"qty", "2"}, {"limit_price", "590"}}})}},
                    {{"method", "POST"}, {"path", "/v2/orders"}, {"body", {{"id", "o2"}, {"client_order_id", "ott-2"}, {"status", "accepted"}, {"symbol", "SPY"}}}},
                    {{"method", "DELETE"}, {"path", "/v2/orders/o2"}, {"status", 204}, {"body", ""}},
                    {{"method", "DELETE"}, {"path", "/v2/orders/o9"}, {"status", 422}, {"body", {{"message", "order is not cancelable"}}}},
                })));
  auto b = Make("alpaca", "paper", t, Keys({{"alpaca_paper.username", "KEYID"}, {"alpaca_paper.password", "SECRET"}}));
  CHECK(b && b->writable());
  if(!b) return;
  Account a;
  CHECK(b->account(a).ok);
  CHECK(a.id == "PA123" && Near(a.cash, 1000.5) && Near(a.equity, 1500) && a.type == "margin" && a.day_trades == 1);
  std::vector<Position> ps;
  CHECK(b->positions(ps).ok && ps.size() == 1 && Near(ps[0].qty, -3) && ps[0].asset == "stock");
  std::vector<OrderState> os;
  CHECK(b->orders(os, true).ok && os.size() == 1 && os[0].id == "o1" && Near(os[0].limit, 590));
  CHECK(t.sent().size() == 3);
  CHECK(Header(t.sent()[0], "APCA-API-KEY-ID") == "<redacted>" && Header(t.sent()[0], "APCA-API-SECRET-KEY") == "<redacted>");
  CHECK(t.sent()[0].url == "https://paper-api.alpaca.markets/v2/account");
  Order o;
  o.client_id = "ott-2";
  o.symbol = "SPY";
  o.side = "buy";
  o.qty = 2;
  o.limit = 590;
  Request q;
  CHECK(b->place_request(o, q).ok);
  J body = J::parse(q.body);
  CHECK(body["limit_price"] == "590.00" && body["qty"] == "2" && body["side"] == "buy" && body["type"] == "limit");
  OrderState st;
  CHECK(b->place(o, st).ok && st.id == "o2");
  CHECK(b->cancel("o2").ok);
  Result r = b->cancel("o9");
  CHECK(!r.ok && r.code == "reject" && r.error.find("not cancelable") != std::string::npos);
  // a multi-leg option order
  Order m;
  m.asset = "option";
  m.qty = 1;
  m.limit = 1.25;
  m.legs = {{"SPY261218C00600000", "buy", "open", 1}, {"SPY261218C00610000", "sell", "open", 1}};
  CHECK(b->place_request(m, q).ok);
  body = J::parse(q.body);
  CHECK(body["order_class"] == "mleg" && body["legs"].size() == 2 && body["legs"][1]["position_intent"] == "sell_to_open");
  // checks before any request
  Order bad = o;
  bad.limit = 0;
  CHECK(!b->place_request(bad, q).ok);
  bad = o;
  bad.asset = "crypto_spot";
  CHECK(!b->place_request(bad, q).ok);
  // no key: no request
  RecordedTransport t2;
  auto nk = Make("alpaca", "paper", t2, Keys({}));
  r = nk->account(a);
  CHECK(!r.ok && r.error.find("alpaca_paper") != std::string::npos && t2.sent().empty());
}

static void test_live_refused() {
  // A live broker writes nothing until the caller's gate allows it; it never even builds a signed write
  RecordedTransport t;
  CHECK(Load(t, J::array({{{"method", "POST"}, {"path", "/v2/orders"}, {"body", {{"id", "x"}}}}})));
  auto b = Make("alpaca", "live", t, Keys({{"alpaca_live.username", "K"}, {"alpaca_live.password", "S"}}));
  CHECK(b && !b->writable());
  Order o;
  o.symbol = "SPY";
  o.side = "buy";
  o.qty = 1;
  o.limit = 1;
  OrderState st;
  Result r = b->place(o, st);
  CHECK(!r.ok && r.code == "refused");
  CHECK(!b->cancel("x").ok && !b->replace("x", 1, 1, 0, st).ok);
  CHECK(t.sent().empty() && b->requests() == 0);
  // make_broker: no paper account at Schwab or Coinbase; no such broker
  std::string err;
  CHECK(!make_broker("schwab", "paper", Keys({}), t, err) && !err.empty());
  CHECK(!make_broker("coinbase", "paper", Keys({}), t, err));
  CHECK(!make_broker("etrade", "paper", Keys({}), t, err));
  CHECK(!make_broker("alpaca", "demo", Keys({}), t, err));
  CHECK(brokers().size() == 4 && broker_info("webull") && !broker_info("x"));
}

static void test_schwab() {
  CHECK(schwab_symbol("AAPL260116C00200000") == "AAPL  260116C00200000");
  CHECK(schwab_symbol("SPY") == "SPY");
  RecordedTransport t;
  CHECK(Load(t, J::array({
                    {{"method", "POST"}, {"path", "/v1/oauth/token"}, {"body", {{"access_token", "AT"}, {"expires_in", 1800}}}},
                    {{"path", "/trader/v1/accounts/accountNumbers"}, {"body", J::array({{{"accountNumber", "123456789"}, {"hashValue", "HASH1"}}})}},
                    {{"path", "/trader/v1/accounts/HASH1"},
                     {"body", {{"securitiesAccount", {{"type", "MARGIN"}, {"accountNumber", "123456789"},
                                                      {"currentBalances", {{"cashBalance", 2000}, {"liquidationValue", 5000}, {"buyingPower", 9000}}},
                                                      {"positions", J::array({{{"shortQuantity", 0}, {"longQuantity", 5}, {"averagePrice", 10},
                                                                              {"marketValue", 60}, {"instrument", {{"symbol", "F"}, {"assetType", "EQUITY"}}}}})}}}}}},
                    {{"method", "POST"}, {"path", "/trader/v1/accounts/HASH1/orders"}, {"status", 201}, {"body", ""},
                     {"location", "https://api.schwabapi.com/trader/v1/accounts/HASH1/orders/777"}},
                })));
  auto b = Make("schwab", "live", t, Keys({{"schwab.username", "APP"}, {"schwab.password", "SEC"}, {"schwab.notes", "REFRESH"}}));
  if(!b) return;
  Account a;
  Result r = b->account(a);
  CHECK(r.ok);
  CHECK(Near(a.cash, 2000) && Near(a.equity, 5000) && a.type == "margin");
  CHECK(a.id.find("6789") != std::string::npos && a.id.find("12345") == std::string::npos);   // masked
  std::vector<Position> ps;
  CHECK(b->positions(ps).ok && ps.size() == 1 && ps[0].symbol == "F" && Near(ps[0].qty, 5));
  Order o;
  o.asset = "option";
  o.symbol = "AAPL260116C00200000";
  o.side = "buy";
  o.intent = "open";
  o.qty = 1;
  o.limit = 2.5;
  Request q;
  CHECK(b->place_request(o, q).ok);
  J body = J::parse(q.body);
  CHECK(body["orderLegCollection"][0]["instrument"]["symbol"] == "AAPL  260116C00200000");
  CHECK(body["orderLegCollection"][0]["instruction"] == "BUY_TO_OPEN");
  OrderState st;
  CHECK(!b->place(o, st).ok);   // live: refused before the gate
  b->allow_live_writes(true);   // as the CLI does after the gate passed (recorded answers only here)
  CHECK(b->place(o, st).ok && st.id == "777");
  for(const auto &s : t.sent()) CHECK(Header(s, "Authorization").empty() || Header(s, "Authorization") == "<redacted>");
}

static void test_webull() {
  RecordedTransport t;
  CHECK(Load(t, J::array({
                    {{"path", "/trading/accounts/list"}, {"body", J::array({{{"account_id", "ACC1"}, {"account_type", "MARGIN"}}})}},
                    {{"path", "/trading/assets/balances/get"},
                     {"body", {{"total_net_liquidation_value", "2500.5"}, {"account_currency_assets", J::array({{{"currency", "USD"}, {"cash_balance", "800"},
                                                                                                                {"buying_power", "1600"}}})}}}},
                    {{"path", "/trading/assets/positions/list"}, {"body", J::array({{{"symbol", "F"}, {"quantity", "7"}, {"cost_price", "11.5"},
                                                                                   {"instrument_type", "EQUITY"}}})}},
                    {{"path", "/trading/orders/open-orders/list"}, {"body", {{"orders", J::array({{{"client_order_id", "c1"}, {"symbol", "F"},
                                                                                                  {"side", "BUY"}, {"order_type", "LIMIT"}, {"quantity", "3"},
                                                                                                  {"limit_price", "11"}, {"status", "SUBMITTED"}}})}}}},
                    {{"method", "POST"}, {"path", "/trading/orders/place"}, {"body", {{"client_order_id", "c2"}, {"order_id", "W2"}}}},
                })));
  auto b = Make("webull", "paper", t, Keys({{"webull_paper.username", "APPKEY1234"}, {"webull_paper.password", "SECRET5678"}}));
  if(!b) return;
  Account a;
  CHECK(b->account(a).ok);
  CHECK(Near(a.equity, 2500.5) && Near(a.cash, 800) && Near(a.buying_power, 1600) && a.type == "margin");
  CHECK(a.id == "**C1" || a.id == "ACC1");
  std::vector<Position> ps;
  CHECK(b->positions(ps).ok && ps.size() == 1 && Near(ps[0].avg_price, 11.5));
  std::vector<OrderState> os;
  CHECK(b->orders(os, true).ok && os.size() == 1 && os[0].client_id == "c1" && os[0].side == "buy");
  CHECK(t.sent()[1].url == "https://api.sandbox.webull.com/trading/assets/balances/get?account_id=ACC1");
  CHECK(Header(t.sent()[1], "x-signature") == "<redacted>" && Header(t.sent()[1], "x-version") == "v3");
  CHECK(Header(t.sent()[3], "x-version") == "v2");
  Order o;
  o.client_id = "c2";
  o.symbol = "F";
  o.side = "sell";
  o.intent = "open";
  o.qty = 3;
  o.limit = 11.2;
  OrderState st;
  CHECK(b->place(o, st).ok && st.id == "W2" && st.client_id == "c2");
  const Request &pl = t.sent().back();
  J body = J::parse(pl.body);
  CHECK(body["new_orders"][0]["side"] == "SHORT" && body["new_orders"][0]["limit_price"] == "11.20" && body["account_id"] == "ACC1");
  CHECK(Header(pl, "category") == "US_EQUITY");
  o.qty = 1.5;
  Request q;
  CHECK(!b->place_request(o, q).ok);
}

static void test_coinbase() {
  std::string sig, alg, err;
  CHECK(ott::platform::sign_jwt(kTestPem, "header.claims", sig, alg, &err) && alg == "ES256" && sig.size() == 64);
  CHECK(ott::platform::verify_es256(kTestPem, "header.claims", sig, &err));
  CHECK(!ott::platform::verify_es256(kTestPem, "header.claimz", sig, &err));
  CHECK(!ott::platform::sign_jwt("not a key", "x", sig, alg, &err) && err.find("not") != std::string::npos);
  RecordedTransport t;
  CHECK(Load(t, J::array({
                    {{"path", "/api/v3/brokerage/accounts"},
                     {"body", {{"accounts", J::array({{{"currency", "USD"}, {"available_balance", {{"value", "120.5"}, {"currency", "USD"}}}},
                                                      {{"currency", "BTC"}, {"available_balance", {{"value", "0.01"}}}, {"hold", {{"value", "0"}}}}})}}}},
                    {{"path", "/api/v3/brokerage/cfm/balance_summary"}, {"status", 404}, {"body", {{"error", "NOT_FOUND"}}}},
                    {{"path", "/api/v3/brokerage/accounts"},
                     {"body", {{"accounts", J::array({{{"currency", "BTC"}, {"available_balance", {{"value", "0.01"}}}, {"hold", {{"value", "0"}}}}})}}}},
                    {{"path", "/api/v3/brokerage/cfm/positions"}, {"body", {{"positions", J::array({{{"product_id", "BIT-26DEC26-CDE"}, {"side", "SHORT"},
                                                                                                    {"number_of_contracts", "2"}, {"avg_entry_price", "91000"}}})}}}},
                })));
  auto b = Make("coinbase", "live", t, [](const std::string &rec, const std::string &f, std::string &v) {
    if(rec != "coinbase_trade") return false;
    v = f == "username" ? "organizations/test/apiKeys/test" : kTestPem;
    return true;
  });
  if(!b) return;
  Account a;
  CHECK(b->account(a).ok && Near(a.cash, 120.5));
  std::vector<Position> ps;
  CHECK(b->positions(ps).ok && ps.size() == 2 && ps[0].symbol == "BTC-USD" && Near(ps[1].qty, -2) && ps[1].asset == "crypto_future");
  CHECK(Header(t.sent()[0], "Authorization") == "<redacted>");
  Order o;
  o.asset = "crypto_spot";
  o.symbol = "BTC-USD";
  o.side = "buy";
  o.qty = 0.001;
  o.limit = 90000;
  o.tif = "gtc";
  Request q;
  CHECK(b->place_request(o, q).ok);
  J body = J::parse(q.body);
  CHECK(body["order_configuration"]["limit_limit_gtc"]["base_size"] == "0.001" && body["side"] == "BUY");
  o.side = "sell";
  o.intent = "open";
  CHECK(!b->place_request(o, q).ok);   // no spot shorts
  OrderState st;
  CHECK(!b->place(o, st).ok && t.sent().size() == 4);   // live: refused, nothing sent
}

static void test_switches_and_gate(const std::string &data) {
  Switches s;
  std::string err;
  CHECK(load_switches(data, s, err) && !s.any_on("alpaca", "paper") && !s.any_on("alpaca", "live"));
  CHECK(!set_switch(data, "alpaca", "live", "stock", true, "", err) && err.find("LIVE alpaca stock") != std::string::npos);
  CHECK(!set_switch(data, "alpaca", "live", "stock", true, "live alpaca stock", err));
  CHECK(!set_switch(data, "schwab", "paper", "stock", true, "", err));
  CHECK(!set_switch(data, "alpaca", "paper", "crypto_spot", true, "", err));
  CHECK(set_switch(data, "alpaca", "paper", "stock", true, "", err));
  CHECK(load_switches(data, s, err) && s.is_on("alpaca", "paper", "stock") && !s.is_on("alpaca", "live", "stock"));
  J saved = switches_json(s);
  CHECK(saved["brokers"]["alpaca"]["live"]["stock"] == false && saved["brokers"]["coinbase"].contains("live") && !saved["brokers"]["coinbase"].contains("paper"));
  RiskSettings r;
  CHECK(load_risk(data, r, err) && Near(r.live.max_loss_trade, default_risk().live.max_loss_trade));
  CHECK(set_limit(r.paper, "max_order_value", "5000", err) && !set_limit(r.paper, "max_order_value", "-1", err) &&
        !set_limit(r.paper, "nope", "1", err));
  // counts are whole numbers (0.5 would have been 0 = off) and a huge one in risk.json is clamped, never undefined
  CHECK(!set_limit(r.paper, "max_orders_minute", "0.5", err) && !set_limit(r.paper, "max_orders_day", "1e300", err) &&
        set_limit(r.paper, "max_orders_minute", "7", err) && r.paper.max_orders_minute == 7);
  CHECK(save_risk(data, r, err) && load_risk(data, r, err) && Near(r.paper.max_order_value, 5000));

  GateInput in;
  in.broker = "alpaca";
  in.mode = "paper";
  in.order.symbol = "SPY";
  in.order.side = "buy";
  in.order.qty = 5;
  in.order.limit = 600;
  in.risk_stop = 595;
  in.account.equity = 100000;
  in.account.buying_power = 200000;
  GateResult g = check_gate(in, s, r);
  CHECK(g.ok && Near(g.value, 3000) && Near(g.loss, 25));
  in.risk_stop = 0;
  CHECK(!check_gate(in, s, r).ok);   // no stop named
  in.risk_stop = 605;
  CHECK(!check_gate(in, s, r).ok);   // a stop above a buy
  in.risk_stop = 490;
  g = check_gate(in, s, r);
  CHECK(!g.ok && g.problems.size() == 1 && g.problems[0].find("max_loss_trade") != std::string::npos);
  in.risk_stop = 595;
  in.order.qty = 10;
  CHECK(!check_gate(in, s, r).ok);   // $6000 over max_order_value 5000
  in.order.qty = 5;
  in.day_loss = 2000;
  CHECK(!check_gate(in, s, r).ok);   // the day's loss limit
  in.order.intent = "close";
  g = check_gate(in, s, r);          // a "close" with nothing held opens a position: every limit holds it
  CHECK(!g.ok && !g.closing && g.problems.back().find("no position in SPY") != std::string::npos);
  Position held;
  held.symbol = "SPY";
  held.qty = 10;
  in.positions = {held};
  g = check_gate(in, s, r);
  CHECK(!g.ok && !g.closing && g.problems.back().find("adds to the position") != std::string::npos);   // a buy adds to a long
  in.order.side = "sell";
  g = check_gate(in, s, r);
  CHECK(g.ok && g.closing);          // a sell of 5 against 10 held: a close still goes
  in.order.qty = 12;
  g = check_gate(in, s, r);          // 12 would flip 10 long to 2 short
  CHECK(!g.ok && !g.closing && g.problems.back().find("more than the position") != std::string::npos);
  in.order.qty = 5;
  OrderState waiting;
  waiting.symbol = "SPY";
  waiting.side = "sell";
  waiting.qty = 8;
  waiting.filled_qty = 2;
  in.open_orders = {waiting};
  in.have_open_orders = true;
  CHECK(!check_gate(in, s, r).ok);   // 6 already closing: only 4 left to close
  in.order.qty = 4;
  CHECK(check_gate(in, s, r).ok);
  in.open_orders.clear();
  in.have_open_orders = false;
  in.order.qty = 5;
  held.symbol = "spy";
  held.qty = -10;
  in.positions = {held};
  in.order.side = "buy";
  in.risk_stop = 605;
  CHECK(check_gate(in, s, r).ok);    // a buy against a short closes it (the symbol's case does not matter)
  in.risk_stop = 595;
  // a combo close: every leg must close a held leg
  in.order.symbol.clear();
  in.order.qty = 1;
  in.order.legs = {{"SPY261218C00600000", "sell", "close", 1}, {"SPY261218C00610000", "buy", "close", 1}};
  Position l1, l2;
  l1.symbol = "SPY261218C00600000";
  l1.qty = 2;
  l2.symbol = "SPY261218C00610000";
  l2.qty = -2;
  in.positions = {l1, l2};
  CHECK(check_gate(in, s, r).ok && check_gate(in, s, r).closing);
  in.positions = {l1};
  CHECK(!check_gate(in, s, r).closing);   // the second leg is not held
  in.order.legs.clear();
  in.order.symbol = "SPY";
  held.symbol = "SPY";
  held.qty = -10;   // short 10: the buys below close it when they say so
  in.positions = {held};
  in.order.qty = 5;
  in.order.intent = "";
  in.day_loss = 0;
  // the throttles: every order per minute (closes too), opening orders per day
  in.orders_minute = r.paper.max_orders_minute;
  g = check_gate(in, s, r);
  CHECK(!g.ok && g.problems[0].find("max_orders_minute") != std::string::npos);
  in.order.intent = "close";
  CHECK(!check_gate(in, s, r).ok);   // a runaway loop of closes stops too
  in.orders_minute = 0;
  CHECK(check_gate(in, s, r).ok);
  in.orders_day = r.paper.max_orders_day;
  CHECK(check_gate(in, s, r).ok);    // a close still goes past the day's count
  in.order.intent = "";
  CHECK(!check_gate(in, s, r).ok);   // a new opening order does not
  // --override-limits: the owner's reason sends one order past both throttles, and nothing else
  in.orders_minute = r.paper.max_orders_minute;   // (the day's count is at its limit too)
  in.override_reason = "year-end sells";
  g = check_gate(in, s, r);
  CHECK(g.ok && g.throttle_overridden && gate_json(g).value("throttle_overridden", false));
  in.orders_minute = 0;
  in.orders_day = 0;
  g = check_gate(in, s, r);
  CHECK(g.ok && !g.throttle_overridden && !gate_json(g).contains("throttle_overridden"));   // no throttle hit: nothing to override
  in.orders_minute = r.paper.max_orders_minute;
  const double planned_stop = in.risk_stop;
  in.risk_stop = 0;
  CHECK(!check_gate(in, s, r).ok);   // the other limits still hold (the stop)
  in.risk_stop = planned_stop;
  in.override_reason.clear();
  in.orders_minute = 0;
  in.orders_day = 0;
  CHECK(default_risk().live.max_orders_minute == 5 && default_risk().live.max_orders_day == 20);
  in.mode = "live";
  g = check_gate(in, s, r);
  CHECK(!g.ok && g.problems[0].find("off") != std::string::npos);   // live is off
  in.order.intent = "close";
  CHECK(!check_gate(in, s, r).ok);   // even a close: the switch holds every write
  in.order.intent = "";
  in.positions.clear();
  CHECK(set_switch(data, "alpaca", "live", "stock", true, "LIVE alpaca stock", err) && load_switches(data, s, err));
  in.order.qty = 1;
  in.order.limit = 600;
  g = check_gate(in, s, r);
  CHECK(g.ok);   // $600, $5 to the stop: within the live limits
  in.order.qty = 2;
  CHECK(!check_gate(in, s, r).ok);   // $1200 over the live max_order_value
  in.order.qty = 1;
  in.positions.resize(3);
  CHECK(!check_gate(in, s, r).ok);   // 3 positions open
  CHECK(set_switch(data, "alpaca", "live", "stock", false, "", err) && load_switches(data, s, err) && !s.any_on("alpaca", "live"));
  CHECK(s.changed.count("alpaca/live/stock") == 1);
}

// bracket, oco and trailing stop orders: the checks, and the request each broker would send (place_request sends nothing)
static void test_order_classes() {
  Order o;
  o.symbol = "F";
  o.side = "buy";
  o.qty = 10;
  o.type = "limit";
  o.limit = 11;
  o.order_class = "bracket";
  o.take_profit = 12;
  o.stop_loss = 10.5;
  CHECK(check_order_class(o).ok);
  Order x = o;
  x.take_profit = 10;
  CHECK(!check_order_class(x).ok);   // the take profit under the stop loss on a long
  x = o;
  x.limit = 13;
  CHECK(!check_order_class(x).ok);   // the entry outside the pair
  x = o;
  x.stop_loss = 0;
  CHECK(!check_order_class(x).ok);
  x = o;
  x.order_class = "otoco";
  CHECK(!check_order_class(x).ok);
  x = o;
  x.order_class = "";
  CHECK(!check_order_class(x).ok);   // a take profit without a class
  Order oco;
  oco.symbol = "F";
  oco.side = "sell";
  oco.qty = 10;
  oco.type = "limit";
  oco.order_class = "oco";
  oco.take_profit = 12;
  oco.stop_loss = 10.5;
  CHECK(check_order_class(oco).ok);
  x = oco;
  x.intent = "open";
  CHECK(!check_order_class(x).ok);   // an oco is an exit
  x = oco;
  x.side = "buy";
  CHECK(!check_order_class(x).ok);   // a short's exit: the take profit sits under the stop
  x.take_profit = 9;
  x.stop_loss = 12;
  CHECK(check_order_class(x).ok);
  Order tr;
  tr.symbol = "F";
  tr.side = "sell";
  tr.qty = 10;
  tr.type = "trailing_stop";
  tr.trail_percent = 2;
  CHECK(check_order_class(tr).ok);
  x = tr;
  x.trail_price = 0.5;
  CHECK(!check_order_class(x).ok);   // one trail, not two
  x = tr;
  x.trail_percent = 0;
  CHECK(!check_order_class(x).ok);
  x = tr;
  x.type = "stop";
  x.stop = 10;
  CHECK(!check_order_class(x).ok);   // a trail on a plain stop

  RecordedTransport t;
  Request q;
  auto al = Make("alpaca", "paper", t, Keys({{"alpaca_paper.username", "K"}, {"alpaca_paper.password", "S"}}));
  if(!al) return;
  CHECK(al->place_request(o, q).ok);
  J b = J::parse(q.body);
  CHECK(b["order_class"] == "bracket" && b["type"] == "limit" && b["take_profit"]["limit_price"] == "12.00" &&
        b["stop_loss"]["stop_price"] == "10.50");
  CHECK(al->place_request(oco, q).ok);
  b = J::parse(q.body);
  CHECK(b["order_class"] == "oco" && b["type"] == "limit" && b["limit_price"] == "12.00" && b["stop_loss"]["stop_price"] == "10.50");
  CHECK(al->place_request(tr, q).ok);
  b = J::parse(q.body);
  CHECK(b["type"] == "trailing_stop" && b["trail_percent"] == "2" && !b.contains("order_class"));
  x = o;
  x.extended = true;
  CHECK(!al->place_request(x, q).ok);   // no brackets in extended hours

  auto sc = Make("schwab", "live", t, Keys({{"schwab.username", "APP"}, {"schwab.password", "SEC"}, {"schwab.notes", "REFRESH"}}));
  if(!sc) return;
  CHECK(sc->place_request(o, q).ok);
  b = J::parse(q.body);
  CHECK(b["orderStrategyType"] == "TRIGGER" && b["orderLegCollection"][0]["instruction"] == "BUY" &&
        b["childOrderStrategies"][0]["orderStrategyType"] == "OCO" && b["childOrderStrategies"][0]["childOrderStrategies"].size() == 2);
  CHECK(b["childOrderStrategies"][0]["childOrderStrategies"][0]["price"] == "12.00" &&
        b["childOrderStrategies"][0]["childOrderStrategies"][1]["stopPrice"] == "10.50" &&
        b["childOrderStrategies"][0]["childOrderStrategies"][1]["orderLegCollection"][0]["instruction"] == "SELL");
  CHECK(sc->place_request(oco, q).ok);
  b = J::parse(q.body);
  CHECK(b["orderStrategyType"] == "OCO" && b["childOrderStrategies"].size() == 2 && !b.contains("orderLegCollection"));
  CHECK(sc->place_request(tr, q).ok);
  b = J::parse(q.body);
  CHECK(b["orderType"] == "TRAILING_STOP" && b["stopPriceLinkType"] == "PERCENT" && Near(b["stopPriceOffset"].get<double>(), 2));

  auto wb = Make("webull", "paper", t, Keys({{"webull_paper.username", "APPKEY1234"}, {"webull_paper.password", "SECRET5678"}}));
  if(!wb) return;
  CHECK(wb->place_request(oco, q).ok);
  b = J::parse(q.body);
  CHECK(b["new_orders"].size() == 2 && b["new_orders"][0]["combo_type"] == "OCO" && b["new_orders"][0]["order_type"] == "LIMIT" &&
        b["new_orders"][1]["order_type"] == "STOP_LOSS" && b["new_orders"][1]["stop_price"] == "10.50" &&
        b.contains("client_combo_order_id") && b["new_orders"][0]["side"] == "SELL");
  CHECK(wb->place_request(o, q).ok);   // a bracket: the OTOCO
  b = J::parse(q.body);
  CHECK(b["new_orders"].size() == 3 && b["new_orders"][0]["combo_type"] == "MASTER" && b["new_orders"][1]["combo_type"] == "OTOCO" &&
        b["new_orders"][1]["side"] == "SELL" && b["new_orders"][2]["order_type"] == "STOP_LOSS" && b.contains("client_combo_order_id"));
  CHECK(wb->place_request(tr, q).ok);
  b = J::parse(q.body);
  CHECK(b["new_orders"][0]["order_type"] == "TRAILING_STOP_LOSS" && b["new_orders"][0]["trailing_type"] == "PERCENTAGE" &&
        b["new_orders"][0]["trailing_stop_step"] == "0.02" && !b.contains("client_combo_order_id"));
  x = tr;
  x.tif = "gtc";
  CHECK(!wb->place_request(x, q).ok);   // Webull: a trailing stop is a day order
  // options: one leg, and strategies
  Order op;
  op.asset = "option";
  op.symbol = "AAPL261218C00200000";
  op.side = "buy";
  op.intent = "open";
  op.qty = 1;
  op.type = "limit";
  op.limit = 11.25;
  CHECK(wb->place_request(op, q).ok);
  b = J::parse(q.body);
  CHECK(Header(q, "category") == "US_OPTION");
  J n = b["new_orders"][0];
  CHECK(n["option_strategy"] == "SINGLE" && n["symbol"] == "AAPL" && n["instrument_type"] == "OPTION" && n["position_intent"] == "BUY_TO_OPEN" &&
        n["limit_price"] == "11.25" && n["legs"].size() == 1 && n["legs"][0]["strike_price"] == "200.00" &&
        n["legs"][0]["option_expire_date"] == "2026-12-18" && n["legs"][0]["option_type"] == "CALL");
  Order sp = op;
  sp.symbol.clear();
  sp.legs = {{"AAPL261218C00180000", "buy", "open", 1}, {"AAPL261218C00190000", "sell", "open", 1}};
  sp.limit = 3.5;
  CHECK(wb->place_request(sp, q).ok);
  b = J::parse(q.body);
  CHECK(b["new_orders"][0]["option_strategy"] == "VERTICAL" && b["new_orders"][0]["legs"].size() == 2 && !b["new_orders"][0].contains("position_intent"));
  sp.legs = {{"AAPL261218P00155000", "buy", "open", 1}, {"AAPL261218P00165000", "sell", "open", 1},
             {"AAPL261218C00185000", "sell", "open", 1}, {"AAPL261218C00195000", "buy", "open", 1}};
  sp.side = "sell";
  sp.limit = 2;
  CHECK(wb->place_request(sp, q).ok && J::parse(q.body)["new_orders"][0]["option_strategy"] == "IRON_CONDOR");
  sp.legs[1].symbol = "AAPL261218P00175000";
  sp.legs[2].symbol = "AAPL261218C00175000";
  CHECK(wb->place_request(sp, q).ok && J::parse(q.body)["new_orders"][0]["option_strategy"] == "IRON_BUTTERFLY");
  sp.legs = {{"AAPL261218C00180000", "buy", "open", 1}, {"MSFT261218C00190000", "sell", "open", 1}};
  CHECK(!wb->place_request(sp, q).ok);   // two underlyings
  sp.legs = {{"AAPL261218C00180000", "buy", "open", 1}, {"AAPL261218P00180000", "buy", "open", 1}};
  CHECK(wb->place_request(sp, q).ok && J::parse(q.body)["new_orders"][0]["option_strategy"] == "STRADDLE");
  sp.legs = {{"AAPL261218C00180000", "buy", "open", 1}, {"AAPL270115C00180000", "sell", "open", 1}};
  CHECK(wb->place_request(sp, q).ok && J::parse(q.body)["new_orders"][0]["option_strategy"] == "CALENDAR");
  sp.legs = {{"AAPL261218C00180000", "buy", "open", 1}, {"AAPL261218P00170000", "sell", "open", 1}};
  CHECK(!wb->place_request(sp, q).ok);   // no Webull strategy for a risk reversal
  x = op;
  x.order_class = "oco";
  x.intent = "";
  x.side = "sell";
  x.take_profit = 15;
  x.stop_loss = 8;
  CHECK(!wb->place_request(x, q).ok);   // no oco for options
  WebullLeg w;
  CHECK(webull_option_leg("SPY261218P00600500", w) && w.underlying == "SPY" && w.strike == "600.50" && !w.call);
  CHECK(!webull_option_leg("SPY", w) && !webull_option_leg("SPY261218X00600000", w));

  auto cb = Make("coinbase", "live", t, [](const std::string &rec, const std::string &f, std::string &v) {
    if(rec != "coinbase_trade") return false;
    v = f == "username" ? "organizations/test/apiKeys/test" : kTestPem;
    return true;
  });
  if(!cb) return;
  Order c = o;
  c.asset = "crypto_spot";
  c.symbol = "BTC-USD";
  c.qty = 0.001;
  c.limit = 90000;
  c.take_profit = 95000;
  c.stop_loss = 88000;
  c.tif = "gtc";
  CHECK(cb->place_request(c, q).ok);
  b = J::parse(q.body);
  CHECK(b["order_configuration"].contains("limit_limit_gtc") &&
        b["attached_order_configuration"]["trigger_bracket_gtc"]["stop_trigger_price"] == "88000");
  Order co = c;
  co.order_class = "oco";
  co.side = "sell";
  CHECK(cb->place_request(co, q).ok);
  b = J::parse(q.body);
  CHECK(b["order_configuration"]["trigger_bracket_gtc"]["limit_price"] == "95000" && b["side"] == "SELL");
  Order ct = tr;
  ct.asset = "crypto_spot";
  ct.symbol = "BTC-USD";
  CHECK(!cb->place_request(ct, q).ok);   // Coinbase has no trailing stop
  CHECK(t.sent().empty());               // nothing went out

  // the gate: a bracket's stop loss is its planned stop; an oco or a trail is an exit
  Switches s;
  s.on["alpaca"]["paper"]["stock"] = true;
  RiskSettings r = default_risk();
  GateInput in;
  in.broker = "alpaca";
  in.mode = "paper";
  in.order = o;
  in.account.equity = 100000;
  in.account.buying_power = 200000;
  GateResult g = check_gate(in, s, r);
  CHECK(g.ok && Near(g.loss, 5));
  in.order = oco;
  in.price = 11;
  Position f;
  f.symbol = "F";
  f.qty = 10;
  in.positions = {f};
  g = check_gate(in, s, r);
  CHECK(g.ok && g.closing);
  in.order = tr;
  g = check_gate(in, s, r);
  CHECK(g.ok && g.closing);
  in.positions.clear();   // a trailing sell with nothing held would open a short: not a close
  CHECK(!check_gate(in, s, r).closing);
}

// The order history as fills (12/18/2026): a week a request, paged by pagination_key; single-leg options as OCC
// symbols; a multi-leg order is a note
static void test_webull_fills() {
  RecordedTransport t;
  J stock = {{"order_id", "O1"}, {"symbol", "NVDA"}, {"side", "BUY"}, {"status", "FILLED"}, {"instrument_type", "EQUITY"},
             {"filled_quantity", "10"}, {"filled_price", "120.5"}, {"filled_time_at", "2026-01-02T15:01:00.000Z"}};
  J opt = {{"order_id", "O2"}, {"symbol", "AAPL"}, {"side", "SELL"}, {"status", "PARTIAL_FILLED"}, {"instrument_type", "OPTION"},
           {"filled_quantity", "1"}, {"filled_price", "2.35"}, {"filled_time_at", "2026-01-03T01:30:00.000Z"},
           {"legs", J::array({{{"symbol", "AAPL"}, {"side", "SELL"}, {"option_type", "PUT"}, {"strike_price", "190.0"},
                               {"option_expire_date", "2026-01-16"}, {"option_contract_multiplier", "100"}}})}};
  J none = {{"order_id", "O3"}, {"symbol", "F"}, {"side", "BUY"}, {"status", "CANCELLED"}, {"filled_quantity", "0"}};
  J combo = {{"order_id", "O4"}, {"symbol", "SPY"}, {"side", "BUY"}, {"status", "FILLED"}, {"instrument_type", "OPTION"},
             {"filled_quantity", "1"}, {"filled_price", "1.10"}, {"filled_time_at", "2026-01-09T16:00:00.000Z"},
             {"legs", J::array({{{"symbol", "SPY"}, {"option_type", "CALL"}, {"strike_price", "600"}, {"option_expire_date", "2026-01-16"}},
                                {{"symbol", "SPY"}, {"option_type", "CALL"}, {"strike_price", "605"}, {"option_expire_date", "2026-01-16"}}})}};
  CHECK(Load(t, J::array({
                    {{"path", "/trading/accounts/list"}, {"body", J::array({{{"account_id", "ACC1"}, {"account_type", "CASH"}}})}},
                    {{"path", "/trading/orders/historical-orders/list"},
                     {"body", {{"data", J::array({{{"combo_type", "NORMAL"}, {"orders", J::array({stock, none})}}})}, {"pagination_key", "k1"}}}},
                    {{"path", "/trading/orders/historical-orders/list"},
                     {"body", {{"data", J::array({{{"orders", J::array({opt, stock})}}})}, {"pagination_key", "k2"}}}},
                    {{"path", "/trading/orders/historical-orders/list"}, {"body", {{"data", J::array()}, {"pagination_key", ""}}}},
                    {{"path", "/trading/orders/historical-orders/list"}, {"body", {{"data", J::array({{{"orders", J::array({combo})}}})}}}},
                })));
  auto b = Make("webull", "live", t, Keys({}));
  if(!b) return;
  b->recorded(true);
  std::vector<Fill> f;
  std::vector<std::string> notes;
  CHECK(b->fills("2026-01-01T00:00:00.000Z", "2026-01-11T00:00:00.000Z", f, notes).ok);
  CHECK(f.size() == 2 && notes.size() == 1);
  if(f.size() == 2) {
    CHECK(f[0].symbol == "NVDA" && f[0].side == "buy" && Near(f[0].qty, 10) && Near(f[0].price, 120.5) && f[0].asset == "stock");
    CHECK(f[1].symbol == "AAPL260116P00190000" && f[1].asset == "option" && f[1].underlying == "AAPL" && f[1].side == "sell" &&
          Near(f[1].multiplier, 100) && Near(f[1].price, 2.35));
  }
  CHECK(!notes.empty() && notes[0].find("2-leg") != std::string::npos);
  // the requests: the list, then the first week's 3 pages, then the second week (from 2026-01-08)
  CHECK(t.sent().size() == 5);
  if(t.sent().size() == 5) {
    CHECK(t.sent()[1].url.find("start_time=2026-01-01T00%3A00%3A00.000Z") != std::string::npos &&
          t.sent()[1].url.find("end_time=2026-01-08T00%3A00%3A00.000Z") != std::string::npos);
    CHECK(t.sent()[2].url.find("pagination_key=k1") != std::string::npos);
    CHECK(t.sent()[4].url.find("start_time=2026-01-08") != std::string::npos && t.sent()[4].url.find("end_time=2026-01-12") != std::string::npos);
  }
  // a broker without a fill history says so
  RecordedTransport t2;
  auto a = Make("alpaca", "paper", t2, Keys({}));
  if(a) CHECK(!a->fills("2026-01-01T00:00:00.000Z", "2026-01-02T00:00:00.000Z", f, notes).ok);
}

static void test_webull_watchlist() {
  RecordedTransport t;
  CHECK(Load(t, J::array({
                    {{"path", "/market-data/watchlists/list"}, {"body", J::array({{{"watchlist_id", "W1"}, {"name", "Other"}}})}},
                    {{"method", "POST"}, {"path", "/market-data/watchlists/create"}, {"body", {{"watchlist_id", "W2"}}}},
                    {{"method", "POST"}, {"path", "/market-data/watchlists/instruments/add"}, {"body", {{"success", true}}}},
                })));
  auto b = Make("webull", "live", t, Keys({}));
  if(!b) return;
  b->recorded(true);
  std::string id;
  bool made = false;
  CHECK(!b->watchlist("Wash List", {"WOLF", "MARA"}, id, made).ok);   // live and not allowed: refused, nothing sent
  CHECK(t.sent().empty());
  b->allow_live_writes(true);
  CHECK(b->watchlist("Wash List", {"WOLF", "MARA"}, id, made).ok);
  CHECK(id == "W2" && made);
  CHECK(t.sent().size() == 3);
  if(t.sent().size() == 3) {
    CHECK(t.sent()[1].body.find("\"name\":\"Wash List\"") != std::string::npos);
    CHECK(t.sent()[2].body.find("\"watchlist_id\":\"W2\"") != std::string::npos &&
          t.sent()[2].body.find("\"symbol\":\"MARA\"") != std::string::npos &&
          t.sent()[2].body.find("US_STOCK") != std::string::npos);
  }
}

// A read that fails once is signed again: a new nonce, not a resent copy (Webull refuses a repeated nonce)
struct FlakyTransport : Transport {
  std::vector<Request> seen;
  Response send(const Request &r) override {
    seen.push_back(r);
    Response x;
    if(seen.size() == 1) {
      x.status = 403;
      x.body = "{\"message\":\"A request with the same parameters has already been submitted.\"}";
    } else {
      x.status = 200;
      x.body = "[{\"account_id\":\"ACC1\",\"account_type\":\"CASH\"}]";
    }
    return x;
  }
};

static void test_read_retry_signs_again() {
  FlakyTransport t;
  auto b = Make("webull", "live", t, Keys({{"webull_live.username", "APP"}, {"webull_live.password", "SECRET"}}));
  if(!b) return;
  Account a;
  b->account(a);
  CHECK(t.seen.size() >= 2);
  if(t.seen.size() >= 2) {
    CHECK(!Header(t.seen[0], "x-signature-nonce").empty());
    CHECK(Header(t.seen[0], "x-signature-nonce") != Header(t.seen[1], "x-signature-nonce"));
  }
}

int main() {
  std::string kerr;
  if(!ott::platform::generate_es256_pem(kTestPem, &kerr)) {
    std::fprintf(stderr, "FAIL cannot make the test key: %s\n", kerr.c_str());
    return 1;
  }
  test_crypto();
  test_webull_signature();
  test_alpaca();
  test_live_refused();
  test_schwab();
  test_webull();
  test_webull_fills();
  test_read_retry_signs_again();
  test_webull_watchlist();
  test_coinbase();
  test_order_classes();
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / ("ott_test_broker_" + std::to_string(ott::platform::process_id()));
  fs::remove_all(dir);
  test_switches_and_gate(dir.u8string());
  fs::remove_all(dir);
  if(g_fail) {
    std::printf("test_broker: %d failed\n", g_fail);
    return 1;
  }
  std::printf("test_broker: all passed\n");
  return 0;
}
