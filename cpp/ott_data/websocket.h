// ----------------------------------------------------------- //
// C++ Header File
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
// A WebSocket client (RFC 6455) for the real time feeds (feeds.h): wss:// only, on DataReel 7.5's gxsTLSConnection
// (the server certificate and host name checked). Read only in use: the feeds send a subscribe message (and Alpaca's
// auth message) and then only read.
//   ByteStream   the connection: TlsStream is the network, the tests give a fake one that replays a server
//   WsClient     the opening handshake (101 and Sec-WebSocket-Accept checked), text messages in and out, pings
//                answered, a close answered; frames from the server are never masked, frames to it always are
//   WsParser     server bytes -> messages (fragments joined, at most 16 MB a message)
// A header or message may carry a key (Alpaca's auth): it is never logged or printed, and errors name the host only.
// ----------------------------------------------------------- //
#ifndef OTT_DATA_WEBSOCKET_H
#define OTT_DATA_WEBSOCKET_H

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace ott {
namespace data {

// SHA-1 (20 raw bytes): the handshake's Sec-WebSocket-Accept only
std::string sha1(const std::string &data);
// base64(sha1(key + the RFC's GUID))
std::string ws_accept(const std::string &key);
// One client frame (FIN set, masked with mask): opcode 1 text, 8 close, 9 ping, 10 pong
std::string ws_frame(int opcode, const std::string &payload, const unsigned char mask[4]);

struct WsMessage {
  int opcode = 0;          // 1 text, 2 binary, 8 close, 9 ping, 10 pong
  std::string payload;
};

class WsParser {
public:
  void feed(const std::string &bytes) { buf_ += bytes; }
  // The next whole message (control frames come as they arrive, between fragments too); false: need more bytes.
  // error: a protocol error (the connection should close)
  bool next(WsMessage &m, std::string &error);

private:
  std::string buf_;
  std::string frag_;
  int frag_op_ = 0;
};

class ByteStream {
public:
  virtual ~ByteStream() = default;
  virtual bool connect(const std::string &host, int port, int timeout_s, std::string &error) = 0;
  virtual bool send(const std::string &bytes) = 0;
  // Up to max bytes; 0: nothing within the timeout; -1: closed or failed
  virtual int read(std::string &out, std::size_t max) = 0;
  virtual void close() = 0;
};

// The network: TLS on DataReel (the timeout is each read's wait)
std::unique_ptr<ByteStream> tls_stream();

struct WsUrl {
  std::string host, path = "/";
  int port = 443;
};
// wss://host[:port]/path only (false: another scheme)
bool parse_ws_url(const std::string &url, WsUrl &u);

class WsClient {
public:
  explicit WsClient(std::unique_ptr<ByteStream> s) : s_(std::move(s)) {}
  // The opening handshake. headers: extra request headers (never logged)
  bool open(const std::string &url, const std::vector<std::pair<std::string, std::string>> &headers,
            const std::string &user_agent, int timeout_s, std::string &error);
  bool send_text(const std::string &text);
  // The next text (or binary) message; pings are answered here. 1: a message, 0: nothing yet (the read timed
  // out), -1: closed (error says why)
  int receive(std::string &text, std::string &error);
  void close();
  bool is_open() const { return open_; }
  // The handshake's key (the tests fix it; otherwise random)
  void set_key(const std::string &k) { key_ = k; }
  void set_mask(const unsigned char m[4]);

private:
  std::unique_ptr<ByteStream> s_;
  WsParser p_;
  bool open_ = false;
  std::string key_;
  bool fixed_mask_ = false;
  unsigned char mask_[4] = {0, 0, 0, 0};
  std::string host_;
  void next_mask(unsigned char m[4]);
};

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_WEBSOCKET_H
