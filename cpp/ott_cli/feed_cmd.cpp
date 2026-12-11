// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// SPDX-License-Identifier: GPL-3.0-or-later
// `ott feed`: the real time feeds (feed_cmd.h). One thread a source (Coinbase's ticker, Alpaca's IEX stream, the
// option chain poll) keeps each symbol's latest quote; every --every seconds the changed ones go into the quote
// store as records (opened, written, closed: a reader never waits long) and <data>/feed/status.json says how each
// source is doing. A dropped connection comes back after 5 s, doubling to 5 minutes; a refusal (a bad key, Alpaca's
// one-connection limit) stops that source. Ctrl-C or --seconds ends it.
// ----------------------------------------------------------- //
#include "feed_cmd.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

#include <nlohmann/json.hpp>

#include "calendar.h"
#include "chain_store.h"
#include "contract.h"
#include "feeds.h"
#include "http.h"
#include "occ.h"
#include "platform.h"
#include "sources.h"
#include "websocket.h"

namespace ott {
namespace cli {

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

std::atomic<bool> g_feed_stop{false};
extern "C" void on_feed_signal(int) { g_feed_stop = true; }

const char *kUserAgent = "ott_public/1 (Open Trading Tools; read only)";

int fail(const std::string &why) {
  std::cerr << "ott: " << why << "\n";
  return 1;
}

std::int64_t now_ns() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

std::vector<std::string> csv_upper(const std::string &s) {
  std::vector<std::string> out;
  std::string w;
  for(char c : s + ",") {
    if(c == ',') {
      if(!w.empty() && std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
      w.clear();
    } else if(!std::isspace(static_cast<unsigned char>(c))) {
      w += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
  }
  return out;
}

bool crypto_pair(const std::string &s) {
  auto d = s.find('-');
  return d != std::string::npos && d > 0 && d + 1 < s.size();
}

std::vector<std::string> read_watchlist(const std::string &data) {
  std::vector<std::string> out;
  std::ifstream f(fs::u8path(platform::path_join(data, "watchlist.txt")));
  std::string l;
  while(std::getline(f, l)) {
    auto h = l.find('#');
    if(h != std::string::npos) l = l.substr(0, h);
    for(const auto &w : csv_upper(l))
      if(std::find(out.begin(), out.end(), w) == out.end()) out.push_back(w);
  }
  return out;
}

struct SourceState {
  std::string state = "starting";   // starting, connected, subscribed, waiting, stopped
  std::vector<std::string> symbols;
  std::int64_t messages = 0, quotes = 0, reconnects = 0;
  std::int64_t last_ns = 0;
  std::string error;
};

class Book {
public:
  void put(const std::vector<data::FeedQuote> &qs) {
    std::lock_guard<std::mutex> g(mu_);
    for(const auto &q : qs) {
      data::merge_quote(latest_[q.symbol], q);
      dirty_.insert(q.symbol);
    }
  }
  std::vector<data::FeedQuote> take() {
    std::lock_guard<std::mutex> g(mu_);
    std::vector<data::FeedQuote> out;
    for(const auto &s : dirty_) out.push_back(latest_[s]);
    dirty_.clear();
    return out;
  }
  void state(const std::string &src, const std::function<void(SourceState &)> &fn) {
    std::lock_guard<std::mutex> g(mu_);
    fn(states_[src]);
  }
  json status_json() {
    std::lock_guard<std::mutex> g(mu_);
    json s = json::object();
    for(const auto &kv : states_)
      s[kv.first] = {{"state", kv.second.state},
                     {"symbols", kv.second.symbols},
                     {"messages", kv.second.messages},
                     {"quotes", kv.second.quotes},
                     {"reconnects", kv.second.reconnects},
                     {"last_et", kv.second.last_ns ? ooa::eastern_iso(kv.second.last_ns) : ""},
                     {"error", kv.second.error}};
    return s;
  }
  std::size_t symbols() {
    std::lock_guard<std::mutex> g(mu_);
    return latest_.size();
  }

private:
  std::mutex mu_;
  std::map<std::string, data::FeedQuote> latest_;
  std::set<std::string> dirty_;
  std::map<std::string, SourceState> states_;
};

// Waits up to ms, waking early on a stop
void nap(int ms, const std::function<bool()> &stop) {
  for(int i = 0; i < ms / 100 && !stop(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(100));
}

// One WebSocket source: connect, (auth), subscribe, read; reconnect after a drop; stop on a refusal
struct WsSource {
  std::string name, url;
  std::vector<std::string> symbols;
  std::function<std::vector<std::string>()> first;   // the messages to send after the connect (auth, subscribe)
  std::function<bool(const std::string &, std::vector<data::FeedQuote> &, std::string &)> parse;
  std::function<bool(const std::string &)> fatal;    // a status that stops the source
};

void run_ws(const WsSource &src, Book &book, const std::function<bool()> &stop) {
  int backoff = 5000;
  book.state(src.name, [&](SourceState &s) { s.symbols = src.symbols; });
  while(!stop()) {
    data::WsClient ws(data::tls_stream());
    std::string err;
    book.state(src.name, [](SourceState &s) { s.state = "connecting"; });
    if(!ws.open(src.url, {}, kUserAgent, 5, err)) {
      book.state(src.name, [&](SourceState &s) {
        s.state = "waiting";
        s.error = err;
        s.reconnects++;
      });
      nap(backoff, stop);
      backoff = std::min(backoff * 2, 300000);
      continue;
    }
    book.state(src.name, [](SourceState &s) {
      s.state = "connected";
      s.error.clear();
    });
    std::vector<std::string> hello = src.first();
    bool sent = true;
    for(auto &m : hello) {
      sent = sent && ws.send_text(m);
      std::fill(m.begin(), m.end(), '\0');   // Alpaca's auth holds the key
    }
    hello.clear();
    bool refused = false;
    while(sent && !stop()) {
      std::string msg;
      int r = ws.receive(msg, err);
      if(r == 0) continue;
      if(r < 0) break;
      std::vector<data::FeedQuote> qs;
      std::string status;
      src.parse(msg, qs, status);
      if(!qs.empty()) book.put(qs);
      const std::int64_t t = now_ns();
      book.state(src.name, [&](SourceState &s) {
        s.messages++;
        s.quotes += static_cast<std::int64_t>(qs.size());
        if(!qs.empty()) s.last_ns = t;
        if(status == "subscribed") s.state = "subscribed";
        if(status.rfind("error", 0) == 0) s.error = status;
      });
      if(status == "subscribed") backoff = 5000;
      if(!status.empty() && src.fatal(status)) {
        refused = true;
        break;
      }
    }
    ws.close();
    if(refused) {
      book.state(src.name, [](SourceState &s) { s.state = "stopped"; });
      return;
    }
    if(stop()) break;
    book.state(src.name, [&](SourceState &s) {
      s.state = "waiting";
      if(!err.empty()) s.error = err;
      s.reconnects++;
    });
    nap(backoff, stop);
    backoff = std::min(backoff * 2, 300000);
  }
  book.state(src.name, [](SourceState &s) { s.state = "stopped"; });
}

void run_options(const std::vector<std::string> &unders, int every_s, const std::string &sources_dir, data::KeyReader keys,
                 const std::string &only, Book &book, const std::function<bool()> &stop) {
  const std::string name = "option_poll";
  book.state(name, [&](SourceState &s) { s.symbols = unders; });
  data::Sources src(sources_dir);
  std::string err;
  if(!src.load(err)) {
    book.state(name, [&](SourceState &s) {
      s.state = "stopped";
      s.error = err;
    });
    return;
  }
  src.set_keys(keys);
  data::TlsTransport net;
  data::Http http(net);
  data::Router rt(src, http);
  book.state(name, [](SourceState &s) { s.state = "subscribed"; });
  while(!stop()) {
    const auto start = std::chrono::steady_clock::now();
    for(const auto &u : unders) {
      if(stop()) break;
      data::Table chain;
      data::FetchNote note;
      data::Status st = rt.table("option_chain", {{"symbol", u}}, chain, note, only);
      const std::int64_t t = now_ns();
      std::vector<data::FeedQuote> qs;
      if(st.ok) qs = data::chain_quotes(chain, t);
      if(!qs.empty()) book.put(qs);
      book.state(name, [&](SourceState &s) {
        s.messages++;
        s.quotes += static_cast<std::int64_t>(qs.size());
        if(!qs.empty()) s.last_ns = t;
        s.error = st.ok ? "" : u + ": " + st.error;
      });
    }
    const int took = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count());
    nap(std::max(1000, every_s * 1000 - took), stop);
  }
  book.state(name, [](SourceState &s) { s.state = "stopped"; });
}

ooa::Price px(double d) { return static_cast<ooa::Price>(d * ooa::kPriceScale + (d >= 0 ? 0.5 : -0.5)); }
std::int64_t sz(double d) { return d < 0 ? -1 : static_cast<std::int64_t>(d + 0.5); }

bool to_record(const data::FeedQuote &q, ooa::MarketRecord &r) {
  r = ooa::MarketRecord();
  r.ts = q.t_ns ? q.t_ns : now_ns();
  if(q.option) {
    auto o = ooa::parse_occ(q.symbol);
    if(!o) return false;
    r.kind = ooa::MarketRecord::Kind::Option;
    r.contract = *o;
    r.underlying = ooa::default_contract(*o).underlying;
  } else {
    r.kind = ooa::MarketRecord::Kind::Underlying;
    r.underlying = q.symbol;
  }
  r.bid = px(q.bid);
  r.ask = px(q.ask);
  r.last = px(q.last);
  r.bid_size = sz(q.bid_size);
  r.ask_size = sz(q.ask_size);
  r.volume = sz(q.volume);
  r.open_interest = sz(q.open_interest);
  r.last_size = sz(q.last_size);
  r.aggressor = q.aggressor;
  return true;
}

bool write_json(const std::string &path, const json &j) {
  const std::string tmp = path + ".tmp";
  {
    std::ofstream f(fs::u8path(tmp), std::ios::binary);
    f << j.dump(1) << "\n";
    if(!f) return false;
  }
  return platform::replace_file(tmp, path, nullptr);
}

std::string fmt(double v) {
  std::ostringstream o;
  o.setf(std::ios::fixed);
  o.precision(v >= 100 ? 2 : 4);
  o << v;
  return o.str();
}

}  // namespace

int feed_command(const CmdArgs &a, const std::string &data, const std::string &sources_dir, const std::string &store_dir,
                 data::KeyReader keys) {
  const std::string sub = a.pos.empty() ? "" : a.pos[0];
  const std::string dir = platform::path_join(data, "feed");
  const std::string status_path = platform::path_join(dir, "status.json");
  if(sub == "status") {
    std::ifstream f(fs::u8path(status_path));
    json j = f ? json::parse(f, nullptr, false) : json();
    if(j.is_discarded() || !j.is_object()) return fail("no feed status yet (" + status_path + "; ott feed run)");
    if(a.has("json")) {
      std::cout << j.dump(1) << "\n";
      return 0;
    }
    std::cout << "feed " << (j.value("running", false) ? "running" : "stopped") << ", updated " << j.value("updated_et", "")
              << " ET, " << j.value("records", 0) << " records written, " << j.value("symbols", 0) << " symbols\n";
    if(j.contains("sources"))
      for(auto it = j["sources"].begin(); it != j["sources"].end(); ++it) {
        const json &s = it.value();
        std::cout << "  " << it.key() << "  " << s.value("state", "") << "  " << s.value("quotes", 0) << " quotes, last "
                  << (s.value("last_et", "").empty() ? std::string("-") : s.value("last_et", "")) << " ET"
                  << (s.value("error", "").empty() ? "" : "  (" + s.value("error", "") + ")") << "\n";
      }
    return 0;
  }
  if(sub != "run")
    return fail("feed run [--pairs P1,P2] [--stocks S1,S2] [--options U1,U2] [--option-every S] [--option-source NAME] "
                "[--every S] [--seconds N] [--print] [--no-store] | status [--json]");
  std::vector<std::string> crypto = csv_upper(a.get("pairs")), stocks = csv_upper(a.get("stocks")),
                           unders = csv_upper(a.get("options"));
  if(!a.has("pairs") && !a.has("stocks") && !a.has("options")) {   // the watch list
    for(const auto &s : read_watchlist(data)) (crypto_pair(s) ? crypto : stocks).push_back(s);
  }
  for(const auto &s : crypto)
    if(!crypto_pair(s)) return fail("--pairs: " + s + " is not a pair (BTC-USD)");
  for(const auto &s : stocks)
    if(crypto_pair(s)) return fail("--stocks: " + s + " is a crypto pair (--pairs)");
  if(crypto.empty() && stocks.empty() && unders.empty())
    return fail("nothing to follow: --pairs, --stocks, --options, or symbols in " + platform::path_join(data, "watchlist.txt"));
  const int every = std::max(1, std::atoi(a.get("every", "5").c_str()));
  const int opt_every = std::max(15, std::atoi(a.get("option-every", "60").c_str()));
  const long seconds = std::atol(a.get("seconds", "0").c_str());
  const bool store = !a.has("no-store"), print = a.has("print");
  std::string err;
  std::error_code ec;
  fs::create_directories(fs::u8path(dir), ec);
  if(store) {   // the store opens before any connection: a store that cannot be written stops here
    ooa::ChainStore st;
    if(!st.open(store_dir, true, &err)) return fail(err);
  }
  // Alpaca's key: read here, once (the key reader is not shared between threads), kept only for the auth message
  std::string key_id, secret;
  if(!stocks.empty()) {
    if(!keys || !keys("alpaca_paper", "username", key_id) || !keys("alpaca_paper", "password", secret) || key_id.empty() ||
       secret.empty()) {
      std::cerr << "ott: stocks: no alpaca_paper key (ott keys set alpaca_paper --fields password,username): stocks not followed\n";
      stocks.clear();
      platform::wipe(key_id);
      platform::wipe(secret);
      if(crypto.empty() && unders.empty()) return 1;
    }
  }
  g_feed_stop = false;
  std::signal(SIGINT, on_feed_signal);
  std::signal(SIGTERM, on_feed_signal);
  const auto started = std::chrono::steady_clock::now();
  auto stop = [&]() {
    if(g_feed_stop) return true;
    if(seconds > 0 &&
       std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count() >= seconds)
      return true;
    return false;
  };
  Book book;
  std::vector<std::thread> threads;
  if(!crypto.empty()) {
    WsSource s;
    s.name = "coinbase_ws";
    s.url = "wss://ws-feed.exchange.coinbase.com";
    s.symbols = crypto;
    s.first = [crypto] { return std::vector<std::string>{data::coinbase_subscribe(crypto)}; };
    s.parse = data::parse_coinbase_message;
    s.fatal = [](const std::string &st) { return st.rfind("error", 0) == 0; };
    threads.emplace_back([s, &book, stop] { run_ws(s, book, stop); });
  }
  if(!stocks.empty()) {
    WsSource s;
    s.name = "alpaca_ws";
    s.url = a.get("alpaca-url", "wss://stream.data.alpaca.markets/v2/iex");
    s.symbols = stocks;
    auto cred = std::make_shared<std::pair<std::string, std::string>>(key_id, secret);
    platform::wipe(key_id);
    platform::wipe(secret);
    s.first = [cred, stocks] { return std::vector<std::string>{data::alpaca_auth(cred->first, cred->second), data::alpaca_subscribe(stocks)}; };
    s.parse = data::parse_alpaca_message;
    // 402 auth failed, 404 auth timeout, 405 symbol limit, 406 connection limit (another program has the one stream),
    // 409 insufficient subscription: none of them gets better by trying again
    s.fatal = [](const std::string &st) { return st.rfind("error", 0) == 0; };
    threads.emplace_back([s, &book, stop, cred] {
      run_ws(s, book, stop);
      platform::wipe(cred->first);
      platform::wipe(cred->second);
    });
  }
  if(!unders.empty())
    threads.emplace_back([&, unders] { run_options(unders, opt_every, sources_dir, keys, a.get("option-source"), book, stop); });
  std::cout << "feed: " << (crypto.empty() ? "" : std::to_string(crypto.size()) + " crypto (Coinbase)  ")
            << (stocks.empty() ? "" : std::to_string(stocks.size()) + " stocks (Alpaca IEX)  ")
            << (unders.empty() ? "" : std::to_string(unders.size()) + " option chains (every " + std::to_string(opt_every) + " s)  ")
            << (store ? "-> " + store_dir : "(not stored)") << (seconds > 0 ? ", for " + std::to_string(seconds) + " s" : ", Ctrl-C ends")
            << "\n" << std::flush;
  std::int64_t records = 0;
  const std::string started_et = ooa::eastern_iso(now_ns());
  auto flush = [&](bool running) {
    std::vector<data::FeedQuote> qs = book.take();
    if(!qs.empty() && store) {
      ooa::ChainStore st;
      if(st.open(store_dir, true, &err)) {
        for(const auto &q : qs) {
          ooa::MarketRecord r;
          if(to_record(q, r) && st.put(r)) records++;
        }
        st.close();
      } else {
        std::cerr << "ott: feed: " << err << "\n";
      }
    }
    if(print)
      for(const auto &q : qs)
        if(!q.option || qs.size() <= 40)
          std::cout << ooa::eastern_iso(q.t_ns ? q.t_ns : now_ns()).substr(11, 8) << "  " << q.symbol << "  bid " << fmt(q.bid)
                    << "  ask " << fmt(q.ask) << "  last " << fmt(q.last)
                    << (q.aggressor ? std::string("  ") + q.aggressor : std::string()) << "\n";
    if(print) std::cout << std::flush;
    json j = {{"schema", "ott_feed_status/1"}, {"running", running}, {"started_et", started_et},
              {"updated_et", ooa::eastern_iso(now_ns())}, {"records", records}, {"symbols", book.symbols()},
              {"store", store ? store_dir : ""}, {"sources", book.status_json()}};
    write_json(status_path, j);
  };
  while(!stop()) {
    nap(every * 1000, stop);
    flush(true);
  }
  for(auto &t : threads) t.join();
  flush(false);
  std::cout << "feed: stopped, " << records << " records written (ott feed status)\n";
  return 0;
}

}  // namespace cli
}  // namespace ott
