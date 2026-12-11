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
// The data sources' HTTPS reads (http.h).
// ----------------------------------------------------------- //
#include "gxdlcode.h"

#include "http.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <thread>

#include "gxshttpc.h"

namespace ott {
namespace data {

std::string url_for_messages(const std::string &url) { return url.substr(0, url.find('?')); }

std::string url_encode(const std::string &s) {
  std::string o;
  for(unsigned char c : s) {
    if(std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      o += static_cast<char>(c);
    } else {
      char b[4];
      std::snprintf(b, sizeof(b), "%%%02X", c);
      o += b;
    }
  }
  return o;
}

namespace {
HttpResponse tls_request(const HttpRequest &req, const std::string *body, const std::string &content_type) {
  HttpResponse r;
  datareel::gxsHTTPClient c;
  c.SetTimeout(req.timeout_s);
  c.SetUserAgent(req.user_agent);
  c.SetMaxBodySize(256u * 1024u * 1024u);
  for(const auto &h : req.headers) c.AddHeader(h.first, h.second);
  datareel::gxsHTTPMessage m;
  if((body ? c.Post(req.url, *body, content_type, m) : c.Get(req.url, m)) != 0) {
    // the client's message may hold the URL: drop its query string (a key may be in it)
    std::string e = c.Error();
    for(std::size_t at; !req.url.empty() && (at = e.find(req.url)) != std::string::npos;)
      e.replace(at, req.url.size(), url_for_messages(req.url));
    auto q = e.find('?');
    if(q != std::string::npos) e = e.substr(0, q);
    r.error = url_for_messages(req.url) + ": " + (e.empty() ? "no response" : e);
    return r;
  }
  r.status = m.status;
  r.retry_after = m.Header("Retry-After");
  r.body = std::move(m.body);
  if(!r.ok()) r.error = url_for_messages(req.url) + ": HTTP " + std::to_string(m.status) + " " + m.reason;
  return r;
}
}  // namespace

HttpResponse TlsTransport::get(const HttpRequest &req) { return tls_request(req, nullptr, ""); }

HttpResponse TlsTransport::post(const HttpRequest &req, const std::string &body, const std::string &content_type) {
  return tls_request(req, &body, content_type);
}

Http::Http(Transport &t) : t_(t) {
  sleep_ = [](int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); };
}

HttpResponse Http::post(const std::string &source, const Politeness &p, const std::string &url, const std::string &body,
                        const std::string &content_type, const std::vector<std::pair<std::string, std::string>> &headers) {
  HttpRequest req;
  req.url = url;
  req.headers = headers;
  req.user_agent = p.user_agent;
  req.timeout_s = p.timeout_s;
  HttpResponse r;
  int wait = std::max(0, p.backoff_ms);
  for(int attempt = 0;; attempt++) {
    auto it = last_.find(source);
    if(it != last_.end()) {
      auto gone = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - it->second);
      long long left = p.min_interval_ms - gone.count();
      if(left > 0) sleep_(static_cast<int>(left));
    }
    r = t_.post(req, body, content_type);
    last_[source] = std::chrono::steady_clock::now();
    requests_++;
    bool again = r.status == 0 || r.status == 429 || r.status >= 500;
    if(!again || attempt >= p.retries) break;
    sleep_(std::min(wait, 60000));
    wait *= 2;
  }
  return r;
}

HttpResponse Http::get(const std::string &source, const Politeness &p, const std::string &url,
                       const std::vector<std::pair<std::string, std::string>> &headers) {
  HttpRequest req;
  req.url = url;
  req.headers = headers;
  req.user_agent = p.user_agent;
  req.timeout_s = p.timeout_s;
  HttpResponse r;
  int wait = std::max(0, p.backoff_ms);
  for(int attempt = 0;; attempt++) {
    // the source's minimum gap between two requests
    auto it = last_.find(source);
    if(it != last_.end()) {
      auto gone = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - it->second);
      long long left = p.min_interval_ms - gone.count();
      if(left > 0) sleep_(static_cast<int>(left));
    }
    r = t_.get(req);
    last_[source] = std::chrono::steady_clock::now();
    requests_++;
    bool again = r.status == 0 || r.status == 429 || r.status >= 500;
    if(!again || attempt >= p.retries) break;
    int ms = wait;
    if(!r.retry_after.empty() && std::all_of(r.retry_after.begin(), r.retry_after.end(), [](unsigned char c) { return c >= '0' && c <= '9'; }) &&
       r.retry_after.size() < 6)
      ms = std::max(ms, std::stoi(r.retry_after) * 1000);
    sleep_(std::min(ms, 60000));
    wait *= 2;
  }
  return r;
}

}  // namespace data
}  // namespace ott
