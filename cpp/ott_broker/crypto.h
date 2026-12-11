// ----------------------------------------------------------- //
// C++ Header File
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
// crypto.h: the hashes and encodings the brokers' request signing needs, in portable C++ (no OpenSSL, no Win32): SHA-256,
// HMAC-SHA256, base64 and base64url, hex, a random UUID. Checked against the FIPS 180-4 and RFC 4231 test vectors
// (tests/test_broker.cpp). The ES256 signature (Coinbase's JWT) is the platform layer's (platform::es256_sign).
// ----------------------------------------------------------- //
#ifndef OTT_BROKER_CRYPTO_H
#define OTT_BROKER_CRYPTO_H

#include <string>

namespace ott::broker {

std::string sha256(const std::string &data);                        // the 32 byte digest
std::string hmac_sha256(const std::string &key, const std::string &data);
std::string hex(const std::string &bytes, bool upper = false);
std::string base64(const std::string &bytes);
std::string base64url(const std::string &bytes);                    // no padding (JWT)
bool base64_decode(const std::string &text, std::string &out);      // skips white space; false on a bad character
std::string random_bytes(std::size_t n);                            // std::random_device
std::string uuid4();

}  // namespace ott::broker

#endif  // OTT_BROKER_CRYPTO_H
