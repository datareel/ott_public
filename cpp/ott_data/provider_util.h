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
// What the provider files share (providers.cpp: the first sources; providers_more.cpp: the optional free and
// free-plan sources): the date and text helpers, the settings maker, the keyed base class. Inside ott_data only.
// ----------------------------------------------------------- //
#ifndef OTT_DATA_PROVIDER_UTIL_H
#define OTT_DATA_PROVIDER_UTIL_H

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "platform.h"
#include "sources.h"

namespace ott {
namespace data {
namespace detail {

// Calendar arithmetic (no C library time zone calls)
std::int64_t days_from_civil(int y, unsigned m, unsigned d);
void civil_from_days(std::int64_t z, int &y, unsigned &m, unsigned &d);
std::string ymd(std::int64_t t, bool dashes);     // UTC epoch seconds -> YYYY-MM-DD (or YYYYMMDD)
std::int64_t now_s();
bool parse_iso(const std::string &s, std::int64_t &t);   // 2026-12-08T14:30:00Z (fractions allowed)

std::vector<std::string> split(const std::string &s, char sep);
std::vector<std::string> lines(const std::string &s);      // non-empty lines, CR dropped
std::vector<std::string> csv_fields(const std::string &l); // one CSV line with "quoted, fields"
std::string xml_text(std::string v);                       // trimmed, CDATA unwrapped, entities decoded
std::string tag(const std::string &item, const char *name);   // the first <name>...</name>'s text

Status http_error(const HttpResponse &r);
SourceConfig cfg(const char *name, const char *title, const char *kind, std::vector<std::string> caps,
                 std::vector<std::string> assets, const char *base, int min_ms, const char *docs);
// A table of one column "json", one row: the answer as sent
Status raw_table(const HttpResponse &r, Table &out);
// ?a=1&b=2 (values %-encoded)
std::string query(const std::map<std::string, std::string> &args);

// The key's fields, in memory for one request, wiped after
struct Key {
  std::string id, secret;
  ~Key() {
    platform::wipe(id);
    platform::wipe(secret);
  }
};

class Keyed : public Provider {
public:
  using Provider::Provider;

protected:
  // false (unsupported) when there is no key reader or no key
  Status key(Key &k, bool need_id) {
    if(!keys_) return Status::no("needs the key " + cfg_.key + " (ott keys set " + cfg_.key + ")");
    if(!keys_(cfg_.key, "password", k.secret) || k.secret.empty())
      return Status::no("no key " + cfg_.key + " in ott keys (ott keys set " + cfg_.key + ")");
    if(need_id && (!keys_(cfg_.key, "username", k.id) || k.id.empty()))
      return Status::no("the key " + cfg_.key + " has no username (the API key id)");
    return Status::good();
  }
  // An optional key (a free source that allows more with one): empty when there is none
  void optional_key(Key &k) {
    if(keys_ && !cfg_.key.empty() && !keys_(cfg_.key, "password", k.secret)) k.secret.clear();
  }
  HttpResponse fetch_keyed(Http &http, const std::string &url, std::vector<std::pair<std::string, std::string>> h) {
    HttpResponse r = fetch(http, url, h);
    for(auto &x : h) platform::wipe(x.second);
    return r;
  }
};

// providers_more.cpp: the optional sources, added after the first ones (free first, keyed last)
void add_more_providers(std::vector<std::unique_ptr<Provider>> &v);
// Every built-in source's free plan limits and terms (by name), set by builtin_providers()
void set_limits_and_terms(SourceConfig &c);

}  // namespace detail
}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_PROVIDER_UTIL_H
