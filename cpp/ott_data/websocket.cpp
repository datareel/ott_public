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
// The WebSocket client (websocket.h).
// ----------------------------------------------------------- //
#include "gxdlcode.h"

#include "websocket.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <random>

#include "gxs_b64.h"
#include "gxstls.h"

namespace ott {
namespace data {

namespace {

std::uint32_t rol(std::uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

const std::size_t kMaxMessage = 16u * 1024u * 1024u;

std::string lower(std::string s) {
  for(char &c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

std::string trim(const std::string &s) {
  std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

class TlsStream : public ByteStream {
public:
  bool connect(const std::string &host, int port, int timeout_s, std::string &error) override {
    c_.SetTimeout(timeout_s);
    if(c_.Connect(host, port, true) != 0) {
      error = host + ": " + (c_.Error().empty() ? "cannot connect" : c_.Error());
      return false;
    }
    return true;
  }
  bool send(const std::string &bytes) override { return c_.Send(bytes) >= 0; }
  int read(std::string &out, std::size_t max) override {
    out.resize(std::max<std::size_t>(1, max));
    int n = c_.ReadSome(&out[0], static_cast<int>(out.size()));
    if(n < 0 && c_.TLS().GetSSLError() == datareel::gxSSL_REQUEST_TIMEOUT) {   // nothing within the timeout
      c_.TLS().ResetSSLError();
      n = 0;
      out.clear();
      return 0;
    }
    if(n <= 0) {
      out.clear();
      return -1;
    }
    out.resize(static_cast<std::size_t>(n));
    return n;
  }
  void close() override { c_.Close(); }

private:
  datareel::gxsTLSConnection c_;
};

}  // namespace

std::string sha1(const std::string &data) {
  std::uint32_t h[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
  std::string m = data;
  const std::uint64_t bits = static_cast<std::uint64_t>(data.size()) * 8u;
  m += static_cast<char>(0x80);
  while(m.size() % 64 != 56) m += '\0';
  for(int i = 7; i >= 0; i--) m += static_cast<char>((bits >> (i * 8)) & 0xffu);
  for(std::size_t at = 0; at < m.size(); at += 64) {
    std::uint32_t w[80];
    for(int i = 0; i < 16; i++)
      w[i] = (static_cast<std::uint32_t>(static_cast<unsigned char>(m[at + i * 4])) << 24) |
             (static_cast<std::uint32_t>(static_cast<unsigned char>(m[at + i * 4 + 1])) << 16) |
             (static_cast<std::uint32_t>(static_cast<unsigned char>(m[at + i * 4 + 2])) << 8) |
             static_cast<std::uint32_t>(static_cast<unsigned char>(m[at + i * 4 + 3]));
    for(int i = 16; i < 80; i++) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for(int i = 0; i < 80; i++) {
      std::uint32_t f, k;
      if(i < 20) {
        f = (b & c) | (~b & d);
        k = 0x5A827999u;
      } else if(i < 40) {
        f = b ^ c ^ d;
        k = 0x6ED9EBA1u;
      } else if(i < 60) {
        f = (b & c) | (b & d) | (c & d);
        k = 0x8F1BBCDCu;
      } else {
        f = b ^ c ^ d;
        k = 0xCA62C1D6u;
      }
      std::uint32_t t = rol(a, 5) + f + e + k + w[i];
      e = d;
      d = c;
      c = rol(b, 30);
      b = a;
      a = t;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
  }
  std::string out;
  for(std::uint32_t x : h)
    for(int i = 3; i >= 0; i--) out += static_cast<char>((x >> (i * 8)) & 0xffu);
  return out;
}

std::string ws_accept(const std::string &key) {
  const std::string d = sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11");
  return datareel::gxsBase64Encode(d.data(), d.size());
}

std::string ws_frame(int opcode, const std::string &payload, const unsigned char mask[4]) {
  std::string f;
  f += static_cast<char>(0x80 | (opcode & 0x0f));
  const std::uint64_t n = payload.size();
  if(n < 126) {
    f += static_cast<char>(0x80 | n);
  } else if(n <= 0xffff) {
    f += static_cast<char>(0x80 | 126);
    f += static_cast<char>((n >> 8) & 0xff);
    f += static_cast<char>(n & 0xff);
  } else {
    f += static_cast<char>(0x80 | 127);
    for(int i = 7; i >= 0; i--) f += static_cast<char>((n >> (i * 8)) & 0xff);
  }
  f.append(reinterpret_cast<const char *>(mask), 4);
  for(std::size_t i = 0; i < payload.size(); i++) f += static_cast<char>(payload[i] ^ static_cast<char>(mask[i % 4]));
  return f;
}

bool WsParser::next(WsMessage &m, std::string &error) {
  for(;;) {
    if(buf_.size() < 2) return false;
    const unsigned char b0 = static_cast<unsigned char>(buf_[0]), b1 = static_cast<unsigned char>(buf_[1]);
    const bool fin = (b0 & 0x80) != 0, masked = (b1 & 0x80) != 0;
    const int op = b0 & 0x0f;
    if(b0 & 0x70) {
      error = "a frame with reserved bits set (no extension was agreed)";
      return false;
    }
    std::uint64_t n = b1 & 0x7f;
    std::size_t at = 2;
    if(n == 126) {
      if(buf_.size() < 4) return false;
      n = (static_cast<std::uint64_t>(static_cast<unsigned char>(buf_[2])) << 8) | static_cast<unsigned char>(buf_[3]);
      at = 4;
    } else if(n == 127) {
      if(buf_.size() < 10) return false;
      n = 0;
      for(int i = 0; i < 8; i++) n = (n << 8) | static_cast<unsigned char>(buf_[2 + i]);
      at = 10;
    }
    if(n > kMaxMessage) {
      error = "a frame larger than 16 MB";
      return false;
    }
    unsigned char mk[4] = {0, 0, 0, 0};
    if(masked) {   // a server must not mask; read it anyway
      if(buf_.size() < at + 4) return false;
      std::memcpy(mk, buf_.data() + at, 4);
      at += 4;
    }
    if(buf_.size() < at + n) return false;
    std::string data = buf_.substr(at, static_cast<std::size_t>(n));
    buf_.erase(0, at + static_cast<std::size_t>(n));
    if(masked)
      for(std::size_t i = 0; i < data.size(); i++) data[i] = static_cast<char>(data[i] ^ static_cast<char>(mk[i % 4]));
    if(op >= 8) {   // a control frame: whole, at most 125 bytes
      if(!fin || data.size() > 125) {
        error = "a bad control frame";
        return false;
      }
      m.opcode = op;
      m.payload = std::move(data);
      return true;
    }
    if(op == 0) {
      if(frag_op_ == 0) {
        error = "a continuation frame with nothing to continue";
        return false;
      }
      frag_ += data;
    } else {
      if(frag_op_ != 0) {
        error = "a new message inside a fragmented one";
        return false;
      }
      frag_op_ = op;
      frag_ = std::move(data);
    }
    if(frag_.size() > kMaxMessage) {
      error = "a message larger than 16 MB";
      return false;
    }
    if(fin) {
      m.opcode = frag_op_;
      m.payload.swap(frag_);
      frag_.clear();
      frag_op_ = 0;
      return true;
    }
  }
}

std::unique_ptr<ByteStream> tls_stream() { return std::unique_ptr<ByteStream>(new TlsStream()); }

bool parse_ws_url(const std::string &url, WsUrl &u) {
  const std::string p = "wss://";
  if(url.compare(0, p.size(), p) != 0) return false;
  std::string rest = url.substr(p.size());
  std::size_t slash = rest.find('/');
  std::string hp = rest.substr(0, slash);
  u.path = slash == std::string::npos ? "/" : rest.substr(slash);
  std::size_t colon = hp.find(':');
  u.host = hp.substr(0, colon);
  u.port = 443;
  if(colon != std::string::npos) u.port = std::atoi(hp.substr(colon + 1).c_str());
  return !u.host.empty() && u.port > 0 && u.port < 65536;
}

void WsClient::set_mask(const unsigned char m[4]) {
  std::memcpy(mask_, m, 4);
  fixed_mask_ = true;
}

void WsClient::next_mask(unsigned char m[4]) {
  if(fixed_mask_) {
    std::memcpy(m, mask_, 4);
    return;
  }
  static thread_local std::mt19937 rng{std::random_device{}()};
  for(int i = 0; i < 4; i++) m[i] = static_cast<unsigned char>(rng() & 0xff);
}

bool WsClient::open(const std::string &url, const std::vector<std::pair<std::string, std::string>> &headers,
                    const std::string &user_agent, int timeout_s, std::string &error) {
  WsUrl u;
  if(!parse_ws_url(url, u)) {
    error = "not a wss:// URL";
    return false;
  }
  host_ = u.host;
  if(!s_->connect(u.host, u.port, timeout_s, error)) return false;
  if(key_.empty()) {
    std::random_device rd;
    unsigned char k[16];
    for(unsigned char &x : k) x = static_cast<unsigned char>(rd() & 0xff);
    key_ = datareel::gxsBase64Encode(k, sizeof(k));
  }
  std::string req = "GET " + u.path + " HTTP/1.1\r\nHost: " + u.host + (u.port == 443 ? "" : ":" + std::to_string(u.port)) +
                    "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + key_ +
                    "\r\nSec-WebSocket-Version: 13\r\nUser-Agent: " + user_agent + "\r\n";
  for(const auto &h : headers) req += h.first + ": " + h.second + "\r\n";
  req += "\r\n";
  const bool sent = s_->send(req);
  std::fill(req.begin(), req.end(), '\0');
  if(!sent) {
    error = u.host + ": the handshake could not be sent";
    s_->close();
    return false;
  }
  // the response's head, up to the blank line; what follows it is the first frames
  std::string head, chunk;
  std::size_t end = std::string::npos;
  for(int waits = 0; end == std::string::npos; ) {
    int n = s_->read(chunk, 4096);
    if(n < 0 || head.size() > 65536 || (n == 0 && ++waits > 1)) {
      error = u.host + ": no WebSocket handshake answer";
      s_->close();
      return false;
    }
    head += chunk;
    end = head.find("\r\n\r\n");
  }
  p_.feed(head.substr(end + 4));
  head.erase(end);
  std::size_t eol = head.find("\r\n");
  const std::string status = head.substr(0, eol);
  if(status.compare(0, 9, "HTTP/1.1 ") != 0 || status.compare(9, 3, "101") != 0) {
    error = u.host + ": the server did not switch to WebSocket (" + status + ")";
    s_->close();
    return false;
  }
  std::string accept;
  bool upgrade = false;
  std::size_t at = eol == std::string::npos ? head.size() : eol + 2;
  while(at < head.size()) {
    std::size_t e = head.find("\r\n", at);
    std::string line = head.substr(at, e == std::string::npos ? std::string::npos : e - at);
    at = e == std::string::npos ? head.size() : e + 2;
    std::size_t c = line.find(':');
    if(c == std::string::npos) continue;
    const std::string k = lower(trim(line.substr(0, c))), v = trim(line.substr(c + 1));
    if(k == "sec-websocket-accept") accept = v;
    if(k == "upgrade" && lower(v) == "websocket") upgrade = true;
  }
  if(!upgrade || accept != ws_accept(key_)) {
    error = u.host + ": a bad WebSocket handshake answer (Upgrade or Sec-WebSocket-Accept)";
    s_->close();
    return false;
  }
  open_ = true;
  return true;
}

bool WsClient::send_text(const std::string &text) {
  if(!open_) return false;
  unsigned char m[4];
  next_mask(m);
  std::string f = ws_frame(1, text, m);
  const bool ok = s_->send(f);
  std::fill(f.begin(), f.end(), '\0');
  return ok;
}

int WsClient::receive(std::string &text, std::string &error) {
  if(!open_) {
    error = host_ + ": not open";
    return -1;
  }
  for(;;) {
    WsMessage m;
    std::string perr;
    if(p_.next(m, perr)) {
      if(m.opcode == 9) {   // ping -> pong with the same data
        unsigned char k[4];
        next_mask(k);
        s_->send(ws_frame(10, m.payload, k));
        continue;
      }
      if(m.opcode == 10) continue;
      if(m.opcode == 8) {   // close: answer and end
        unsigned char k[4];
        next_mask(k);
        s_->send(ws_frame(8, m.payload.substr(0, 2), k));
        s_->close();
        open_ = false;
        int code = m.payload.size() >= 2 ? (static_cast<unsigned char>(m.payload[0]) << 8) | static_cast<unsigned char>(m.payload[1]) : 1005;
        error = host_ + ": the server closed the connection (" + std::to_string(code) +
                (m.payload.size() > 2 ? " " + m.payload.substr(2, 120) : "") + ")";
        return -1;
      }
      text = std::move(m.payload);
      return 1;
    }
    if(!perr.empty()) {
      error = host_ + ": " + perr;
      close();
      return -1;
    }
    std::string chunk;
    int n = s_->read(chunk, 65536);
    if(n == 0) return 0;
    if(n < 0) {
      open_ = false;
      s_->close();
      error = host_ + ": the connection closed";
      return -1;
    }
    p_.feed(chunk);
  }
}

void WsClient::close() {
  if(open_) {
    unsigned char k[4];
    next_mask(k);
    s_->send(ws_frame(8, std::string("\x03\xe8", 2), k));   // 1000: normal
  }
  open_ = false;
  s_->close();
}

}  // namespace data
}  // namespace ott
