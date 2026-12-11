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
// ----------------------------------------------------------- //
// sign.h: the one public-key signature OTT makes, ES256 (ECDSA P-256 with SHA-256) for a Coinbase CDP key's request
// token. OpenSSL on Linux (through DataReel's TLS); Windows CNG (BCrypt) on Windows. Ed25519 keys sign on Linux only.
// ----------------------------------------------------------- //
#ifndef OTT_COMMON_SIGN_H
#define OTT_COMMON_SIGN_H

#include <string>

namespace ott {
namespace platform {

// Sign input with the PEM private key (EC P-256: "EC PRIVATE KEY" or "PRIVATE KEY"; on Linux also Ed25519).
// out: the raw signature (r || s, 64 bytes, for ES256; 64 bytes for Ed25519); alg: "ES256" or "EdDSA".
// The key text is not kept; the error never holds it.
bool sign_jwt(const std::string &pem, const std::string &input, std::string &out, std::string &alg, std::string *error);

// Verify an ES256 signature (r || s) with the public half of the same PEM key (the tests)
bool verify_es256(const std::string &pem, const std::string &input, const std::string &sig, std::string *error);

// A new random EC P-256 key as SEC1 PEM ("EC PRIVATE KEY"), made in memory: the tests sign with one made at run time,
// so no key text is ever in the source
bool generate_es256_pem(std::string &pem, std::string *error);

}  // namespace platform
}  // namespace ott

#endif  // OTT_COMMON_SIGN_H
