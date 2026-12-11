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
// sign.cpp: sign_jwt / verify_es256 (sign.h): OpenSSL on Linux, CNG (BCrypt) on Windows
// ----------------------------------------------------------- //
#include "sign.h"

#include <cctype>
#include <cstring>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#else
#include <openssl/bio.h>
#include <openssl/bn.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#endif

namespace ott {
namespace platform {

namespace {

void set(std::string *e, const std::string &m) {
  if(e) *e = m;
}

#ifdef _WIN32
// The PEM body as DER bytes
bool pem_der(const std::string &pem, std::vector<unsigned char> &der) {
  auto a = pem.find("-----BEGIN");
  if(a == std::string::npos) return false;
  a = pem.find("-----", a + 10);
  if(a == std::string::npos) return false;
  auto b = pem.find("-----END", a + 5);
  if(b == std::string::npos) return false;
  std::string t;
  for(std::size_t i = a + 5; i < b; i++)
    if(!std::isspace((unsigned char)pem[i])) t += pem[i];
  static const std::string al = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  unsigned v = 0;
  int bits = 0;
  der.clear();
  for(char c : t) {
    if(c == '=') break;
    auto p = al.find(c);
    if(p == std::string::npos) return false;
    v = (v << 6) | (unsigned)p;
    bits += 6;
    if(bits >= 8) {
      bits -= 8;
      der.push_back((unsigned char)((v >> bits) & 0xff));
    }
  }
  return !der.empty();
}

// The P-256 private scalar d and public point X || Y out of a SEC1 or PKCS#8 key (both hold the SEC1 structure:
// INTEGER 1, OCTET STRING d, ..., [1] BIT STRING 00 04 X Y)
bool ec_parts(const std::vector<unsigned char> &der, unsigned char d[32], unsigned char xy[64]) {
  bool got_d = false, got_xy = false;
  for(std::size_t i = 0; i + 5 + 32 <= der.size() && !got_d; i++)
    if(der[i] == 0x02 && der[i + 1] == 0x01 && der[i + 2] == 0x01 && der[i + 3] == 0x04 && der[i + 4] == 0x20) {
      std::memcpy(d, &der[i + 5], 32);
      got_d = true;
    }
  for(std::size_t i = 0; i + 4 + 64 <= der.size() && !got_xy; i++)
    if(der[i] == 0x03 && der[i + 1] == 0x42 && der[i + 2] == 0x00 && der[i + 3] == 0x04) {
      std::memcpy(xy, &der[i + 4], 64);
      got_xy = true;
    }
  return got_d && got_xy;
}

bool sha256_cng(const std::string &in, unsigned char out[32]) {
  return BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, (PUCHAR)in.data(), (ULONG)in.size(), out, 32));
}

bool cng_key(const std::string &pem, bool priv, BCRYPT_KEY_HANDLE &key, std::string *error) {
  std::vector<unsigned char> der;
  unsigned char d[32], xy[64];
  if(!pem_der(pem, der) || !ec_parts(der, d, xy)) {
    SecureZeroMemory(der.data(), der.size());
    set(error, "the key is not a PEM EC P-256 private key (Ed25519 keys sign on Linux only)");
    return false;
  }
  std::vector<unsigned char> blob(sizeof(BCRYPT_ECCKEY_BLOB) + (priv ? 96 : 64));
  auto *h = (BCRYPT_ECCKEY_BLOB *)blob.data();
  h->dwMagic = priv ? BCRYPT_ECDSA_PRIVATE_P256_MAGIC : BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
  h->cbKey = 32;
  std::memcpy(blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), xy, 64);
  if(priv) std::memcpy(blob.data() + sizeof(BCRYPT_ECCKEY_BLOB) + 64, d, 32);
  BCRYPT_ALG_HANDLE alg = nullptr;
  bool ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0)) &&
            BCRYPT_SUCCESS(BCryptImportKeyPair(alg, nullptr, priv ? BCRYPT_ECCPRIVATE_BLOB : BCRYPT_ECCPUBLIC_BLOB, &key,
                                               blob.data(), (ULONG)blob.size(), 0));
  if(alg) BCryptCloseAlgorithmProvider(alg, 0);
  SecureZeroMemory(blob.data(), blob.size());
  SecureZeroMemory(der.data(), der.size());
  SecureZeroMemory(d, sizeof d);
  if(!ok) set(error, "Windows cannot load this EC key");
  return ok;
}
#else
EVP_PKEY *read_key(const std::string &pem, bool priv) {
  BIO *bio = BIO_new_mem_buf(pem.data(), (int)pem.size());
  if(!bio) return nullptr;
  EVP_PKEY *k = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
  BIO_free(bio);
  (void)priv;
  return k;
}
#endif

}  // namespace

bool sign_jwt(const std::string &pem, const std::string &input, std::string &out, std::string &alg, std::string *error) {
  out.clear();
#ifdef _WIN32
  BCRYPT_KEY_HANDLE key = nullptr;
  if(!cng_key(pem, true, key, error)) return false;
  unsigned char hash[32], sig[64];
  ULONG n = 0;
  bool ok = sha256_cng(input, hash) && BCRYPT_SUCCESS(BCryptSignHash(key, nullptr, hash, 32, sig, 64, &n, 0)) && n == 64;
  BCryptDestroyKey(key);
  if(!ok) {
    set(error, "Windows cannot sign with this key");
    return false;
  }
  out.assign((const char *)sig, 64);
  alg = "ES256";
  return true;
#else
  EVP_PKEY *k = read_key(pem, true);
  if(!k) {
    set(error, "the key is not a PEM private key");
    return false;
  }
  const int id = EVP_PKEY_get_base_id(k);
  const bool ed = id == EVP_PKEY_ED25519;
  if(!ed && id != EVP_PKEY_EC) {
    EVP_PKEY_free(k);
    set(error, "the key is neither EC P-256 nor Ed25519");
    return false;
  }
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  std::size_t n = 0;
  bool ok = ctx && EVP_DigestSignInit(ctx, nullptr, ed ? nullptr : EVP_sha256(), nullptr, k) == 1 &&
            EVP_DigestSign(ctx, nullptr, &n, (const unsigned char *)input.data(), input.size()) == 1;
  std::vector<unsigned char> buf(n);
  ok = ok && EVP_DigestSign(ctx, buf.data(), &n, (const unsigned char *)input.data(), input.size()) == 1;
  if(ctx) EVP_MD_CTX_free(ctx);
  EVP_PKEY_free(k);
  if(!ok) {
    set(error, "this key cannot sign");
    return false;
  }
  buf.resize(n);
  if(ed) {
    out.assign((const char *)buf.data(), buf.size());
    alg = "EdDSA";
    return true;
  }
  const unsigned char *p = buf.data();
  ECDSA_SIG *es = d2i_ECDSA_SIG(nullptr, &p, (long)buf.size());
  if(!es) {
    set(error, "a bad ECDSA signature");
    return false;
  }
  const BIGNUM *r, *s;
  ECDSA_SIG_get0(es, &r, &s);
  unsigned char rs[64];
  BN_bn2binpad(r, rs, 32);
  BN_bn2binpad(s, rs + 32, 32);
  ECDSA_SIG_free(es);
  out.assign((const char *)rs, 64);
  alg = "ES256";
  return true;
#endif
}

bool verify_es256(const std::string &pem, const std::string &input, const std::string &sig, std::string *error) {
  if(sig.size() != 64) {
    set(error, "an ES256 signature is 64 bytes");
    return false;
  }
#ifdef _WIN32
  BCRYPT_KEY_HANDLE key = nullptr;
  if(!cng_key(pem, false, key, error)) return false;
  unsigned char hash[32];
  bool ok = sha256_cng(input, hash) && BCRYPT_SUCCESS(BCryptVerifySignature(key, nullptr, hash, 32, (PUCHAR)sig.data(), 64, 0));
  BCryptDestroyKey(key);
  if(!ok) set(error, "the signature does not verify");
  return ok;
#else
  EVP_PKEY *k = read_key(pem, false);
  if(!k) {
    set(error, "the key is not a PEM private key");
    return false;
  }
  ECDSA_SIG *es = ECDSA_SIG_new();
  BIGNUM *r = BN_bin2bn((const unsigned char *)sig.data(), 32, nullptr);
  BIGNUM *s = BN_bin2bn((const unsigned char *)sig.data() + 32, 32, nullptr);
  ECDSA_SIG_set0(es, r, s);
  unsigned char *der = nullptr;
  int dn = i2d_ECDSA_SIG(es, &der);
  ECDSA_SIG_free(es);
  EVP_MD_CTX *ctx = EVP_MD_CTX_new();
  bool ok = dn > 0 && ctx && EVP_DigestVerifyInit(ctx, nullptr, EVP_sha256(), nullptr, k) == 1 &&
            EVP_DigestVerify(ctx, der, (std::size_t)dn, (const unsigned char *)input.data(), input.size()) == 1;
  if(ctx) EVP_MD_CTX_free(ctx);
  if(der) OPENSSL_free(der);
  EVP_PKEY_free(k);
  if(!ok) set(error, "the signature does not verify");
  return ok;
#endif
}

namespace {
// SEC1 DER of a P-256 key: SEQUENCE { INTEGER 1, OCTET STRING d, [0] OID prime256v1, [1] BIT STRING 04 X Y }, as PEM
std::string sec1_pem(const unsigned char d[32], const unsigned char xy[64]) {
  static const unsigned char pre[] = {0x30, 0x77, 0x02, 0x01, 0x01, 0x04, 0x20};
  static const unsigned char mid[] = {0xa0, 0x0a, 0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07,
                                      0xa1, 0x44, 0x03, 0x42, 0x00, 0x04};
  std::vector<unsigned char> der(pre, pre + sizeof pre);
  der.insert(der.end(), d, d + 32);
  der.insert(der.end(), mid, mid + sizeof mid);
  der.insert(der.end(), xy, xy + 64);
  static const char al[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string b;
  for(std::size_t i = 0; i < der.size(); i += 3) {
    unsigned v = der[i] << 16;
    if(i + 1 < der.size()) v |= der[i + 1] << 8;
    if(i + 2 < der.size()) v |= der[i + 2];
    b += al[(v >> 18) & 63];
    b += al[(v >> 12) & 63];
    b += i + 1 < der.size() ? al[(v >> 6) & 63] : '=';
    b += i + 2 < der.size() ? al[v & 63] : '=';
  }
  std::string pem = std::string("-----BEGIN EC ") + "PRIVATE KEY-----\n";
  for(std::size_t i = 0; i < b.size(); i += 64) pem += b.substr(i, 64) + "\n";
  pem += std::string("-----END EC ") + "PRIVATE KEY-----\n";
  std::fill(der.begin(), der.end(), 0);
  return pem;
}
}  // namespace

bool generate_es256_pem(std::string &pem, std::string *error) {
  pem.clear();
  unsigned char d[32] = {0}, xy[64] = {0};
  bool ok = false;
#ifdef _WIN32
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_KEY_HANDLE key = nullptr;
  std::vector<unsigned char> blob(sizeof(BCRYPT_ECCKEY_BLOB) + 96);
  ULONG n = 0;
  ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&alg, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0)) &&
       BCRYPT_SUCCESS(BCryptGenerateKeyPair(alg, &key, 256, 0)) && BCRYPT_SUCCESS(BCryptFinalizeKeyPair(key, 0)) &&
       BCRYPT_SUCCESS(BCryptExportKey(key, nullptr, BCRYPT_ECCPRIVATE_BLOB, blob.data(), (ULONG)blob.size(), &n, 0)) &&
       n == blob.size();
  if(ok) {
    std::memcpy(xy, blob.data() + sizeof(BCRYPT_ECCKEY_BLOB), 64);
    std::memcpy(d, blob.data() + sizeof(BCRYPT_ECCKEY_BLOB) + 64, 32);
  }
  if(key) BCryptDestroyKey(key);
  if(alg) BCryptCloseAlgorithmProvider(alg, 0);
  SecureZeroMemory(blob.data(), blob.size());
#else
  EVP_PKEY *k = EVP_EC_gen("P-256");
  BIGNUM *priv = nullptr;
  unsigned char pub[65];
  std::size_t pn = 0;
  ok = k && EVP_PKEY_get_bn_param(k, "priv", &priv) == 1 && BN_bn2binpad(priv, d, 32) == 32 &&
       EVP_PKEY_get_octet_string_param(k, "encoded-pub-key", pub, sizeof pub, &pn) == 1 && pn == 65 && pub[0] == 0x04;
  if(ok) std::memcpy(xy, pub + 1, 64);
  if(priv) BN_clear_free(priv);
  if(k) EVP_PKEY_free(k);
#endif
  if(ok) pem = sec1_pem(d, xy);
  std::memset(d, 0, sizeof d);
  if(!ok) set(error, "cannot make an EC P-256 key");
  return ok;
}

}  // namespace platform
}  // namespace ott
