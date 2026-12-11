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
// SPDX-License-Identifier: GPL-3.0-or-later
// crypto.cpp: SHA-256 (FIPS 180-4), HMAC (RFC 2104), base64 (RFC 4648), a version 4 UUID (crypto.h)
// ----------------------------------------------------------- //
#include "crypto.h"

#include <cstdint>
#include <cstdio>
#include <random>

namespace ott::broker {

namespace {

const std::uint32_t K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

void block(std::uint32_t h[8], const unsigned char *p) {
  std::uint32_t w[64];
  for(int i = 0; i < 16; i++)
    w[i] = (std::uint32_t)p[4 * i] << 24 | (std::uint32_t)p[4 * i + 1] << 16 | (std::uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
  for(int i = 16; i < 64; i++) {
    const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
    const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }
  std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
  for(int i = 0; i < 64; i++) {
    const std::uint32_t t1 = k + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
    const std::uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
    k = g;
    g = f;
    f = e;
    e = d + t1;
    d = c;
    c = b;
    b = a;
    a = t1 + t2;
  }
  h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += k;
}

const char *B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

}  // namespace

std::string sha256(const std::string &data) {
  std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
  std::string m = data;
  const std::uint64_t bits = (std::uint64_t)data.size() * 8;
  m += '\x80';
  while(m.size() % 64 != 56) m += '\0';
  for(int i = 7; i >= 0; i--) m += (char)((bits >> (8 * i)) & 0xff);
  for(std::size_t i = 0; i < m.size(); i += 64) block(h, reinterpret_cast<const unsigned char *>(m.data()) + i);
  std::string out;
  for(std::uint32_t x : h)
    for(int s = 24; s >= 0; s -= 8) out += (char)((x >> s) & 0xff);
  return out;
}

std::string hmac_sha256(const std::string &key, const std::string &data) {
  std::string k = key.size() > 64 ? sha256(key) : key;
  k.resize(64, '\0');
  std::string ipad(64, '\0'), opad(64, '\0');
  for(int i = 0; i < 64; i++) {
    ipad[i] = (char)(k[i] ^ 0x36);
    opad[i] = (char)(k[i] ^ 0x5c);
  }
  return sha256(opad + sha256(ipad + data));
}

std::string hex(const std::string &bytes, bool upper) {
  const char *d = upper ? "0123456789ABCDEF" : "0123456789abcdef";
  std::string o;
  for(unsigned char c : bytes) {
    o += d[c >> 4];
    o += d[c & 15];
  }
  return o;
}

std::string base64(const std::string &bytes) {
  std::string o;
  std::size_t i = 0;
  const unsigned char *p = reinterpret_cast<const unsigned char *>(bytes.data());
  for(; i + 2 < bytes.size(); i += 3) {
    const std::uint32_t v = (std::uint32_t)p[i] << 16 | (std::uint32_t)p[i + 1] << 8 | p[i + 2];
    o += B64[v >> 18], o += B64[(v >> 12) & 63], o += B64[(v >> 6) & 63], o += B64[v & 63];
  }
  if(i + 1 == bytes.size()) {
    const std::uint32_t v = (std::uint32_t)p[i] << 16;
    o += B64[v >> 18], o += B64[(v >> 12) & 63], o += "==";
  } else if(i + 2 == bytes.size()) {
    const std::uint32_t v = (std::uint32_t)p[i] << 16 | (std::uint32_t)p[i + 1] << 8;
    o += B64[v >> 18], o += B64[(v >> 12) & 63], o += B64[(v >> 6) & 63], o += '=';
  }
  return o;
}

std::string base64url(const std::string &bytes) {
  std::string o = base64(bytes);
  while(!o.empty() && o.back() == '=') o.pop_back();
  for(char &c : o) c = c == '+' ? '-' : c == '/' ? '_' : c;
  return o;
}

bool base64_decode(const std::string &text, std::string &out) {
  out.clear();
  std::uint32_t acc = 0;
  int n = 0;
  for(char ch : text) {
    if(ch == ' ' || ch == '\n' || ch == '\r' || ch == '\t') continue;
    if(ch == '=') break;
    int v = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52
          : ch == '+' || ch == '-' ? 62 : ch == '/' || ch == '_' ? 63 : -1;
    if(v < 0) return false;
    acc = acc << 6 | (std::uint32_t)v;
    if(++n == 4) {
      out += (char)((acc >> 16) & 0xff), out += (char)((acc >> 8) & 0xff), out += (char)(acc & 0xff);
      acc = 0;
      n = 0;
    }
  }
  if(n == 2) out += (char)((acc >> 4) & 0xff);
  else if(n == 3) out += (char)((acc >> 10) & 0xff), out += (char)((acc >> 2) & 0xff);
  else if(n == 1) return false;
  return true;
}

std::string random_bytes(std::size_t n) {
  std::random_device rd;
  std::string o;
  while(o.size() < n) {
    const unsigned int v = rd();
    for(int s = 0; s < 32 && o.size() < n; s += 8) o += (char)((v >> s) & 0xff);
  }
  return o;
}

std::string uuid4() {
  std::string r = random_bytes(16);
  r[6] = (char)((r[6] & 0x0f) | 0x40);
  r[8] = (char)((r[8] & 0x3f) | 0x80);
  const std::string h = hex(r);
  return h.substr(0, 8) + "-" + h.substr(8, 4) + "-" + h.substr(12, 4) + "-" + h.substr(16, 4) + "-" + h.substr(20);
}

}  // namespace ott::broker
