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
// The data sources' HTTPS reads: GET only (every source is read only), on DataReel 7.5's gxsHTTPClient (TLS with
// the server certificate and host name checked; OpenSSL on Linux, OpenSSL or Schannel on Windows).
//
//   Transport     one request -> one response; TlsTransport is the network, the tests give a fake one
//   Http          the polite layer every source goes through: a minimum gap between two requests to the same
//                 source (min_interval_ms), retries with a doubling back-off on a network error, 429 or 5xx
//                 (Retry-After honored, at most 60 s), a timeout, the source's User-Agent
//
// Headers may carry a key (an Authorization header from `ott keys`): they are never logged or printed, and a
// response's error text holds the URL without its query string.
// ----------------------------------------------------------- //
#ifndef OTT_DATA_HTTP_H
#define OTT_DATA_HTTP_H

#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace ott {
namespace data {

struct HttpRequest {
  std::string url;
  std::vector<std::pair<std::string, std::string>> headers;
  std::string user_agent;
  int timeout_s = 30;
};

struct HttpResponse {
  int status = 0;              // 0: no response (error says why)
  std::string body;
  std::string retry_after;     // the Retry-After header
  std::string error;
  bool ok() const { return status >= 200 && status < 300; }
};

class Transport {
public:
  virtual ~Transport() = default;
  virtual HttpResponse get(const HttpRequest &req) = 0;
  // POST body (the alert channels: Pushover, ntfy). A transport without it says so.
  virtual HttpResponse post(const HttpRequest &req, const std::string &body, const std::string &content_type) {
    (void)body;
    (void)content_type;
    HttpResponse r;
    r.error = req.url + ": this transport cannot POST";
    return r;
  }
};

// The network: DataReel's gxsHTTPClient, one TLS connection a request
class TlsTransport : public Transport {
public:
  HttpResponse get(const HttpRequest &req) override;
  HttpResponse post(const HttpRequest &req, const std::string &body, const std::string &content_type) override;
};

// How politely a source is read
struct Politeness {
  int min_interval_ms = 1000;   // between two requests to this source
  int retries = 3;              // after the first try
  int backoff_ms = 1000;        // the first wait; doubles each retry
  int timeout_s = 30;
  std::string user_agent = "ott_public/1 (Open Trading Tools; read only)";
};

class Http {
public:
  explicit Http(Transport &t);
  // The sleep the waits use (the tests record the waits instead of sleeping)
  void set_sleeper(std::function<void(int ms)> s) { sleep_ = std::move(s); }
  // GET url with the source's rate limit and retries. source: the rate limit's key (the source name)
  HttpResponse get(const std::string &source, const Politeness &p, const std::string &url,
                   const std::vector<std::pair<std::string, std::string>> &headers = {});
  // POST with the same rate limit; tried again only when nothing came back or the server was busy (429 / 5xx)
  HttpResponse post(const std::string &source, const Politeness &p, const std::string &url, const std::string &body,
                    const std::string &content_type, const std::vector<std::pair<std::string, std::string>> &headers = {});
  // Requests sent (every try), for the reports and the tests
  int requests() const { return requests_; }

private:
  Transport &t_;
  std::function<void(int ms)> sleep_;
  std::map<std::string, std::chrono::steady_clock::time_point> last_;
  int requests_ = 0;
};

// The URL without its query string (for messages: a query may carry a key)
std::string url_for_messages(const std::string &url);
// %-encode a query value
std::string url_encode(const std::string &s);

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_HTTP_H
