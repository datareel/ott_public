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
// The alert channels (channels.h).
// ----------------------------------------------------------- //
#include "channels.h"

#include <cctype>

#include "gxsmtp.h"

#include "platform.h"

namespace ott {
namespace mgr {

namespace {

data::Politeness push_polite() {
  data::Politeness p;
  p.min_interval_ms = 1000;
  p.retries = 1;
  p.backoff_ms = 2000;
  p.timeout_s = 20;
  return p;
}

}  // namespace

std::string event_body(const Event &e) {
  std::string b = e.text;
  if(!e.link.empty()) b += (b.empty() ? "" : "\n") + e.link;
  return b.empty() ? e.kind : b;
}

DesktopChannel::DesktopChannel(NotifyFn notify) : notify_(std::move(notify)) {}

bool DesktopChannel::ready(std::string &why) {
  if(notify_) return true;
  if(!checked_) {
    checked_ = true;
#ifdef _WIN32
    ok_ = !platform::find_program("powershell").empty();
    why_ = ok_ ? "" : "no powershell";
#else
    ok_ = !platform::find_program("notify-send").empty();
    why_ = ok_ ? "" : "no notify-send (install libnotify)";
#endif
  }
  why = why_;
  return ok_;
}

bool DesktopChannel::send(const Event &e, std::string &error) {
  const bool urgent = priority_rank(e.priority) >= 3;
  const std::string title = "OTT: " + e.title;
  if(notify_) return notify_(title, event_body(e), urgent, &error);
  return platform::desktop_notify(title, event_body(e), urgent, &error);
}

PushoverChannel::PushoverChannel(data::Http &http, data::KeyReader keys) : http_(http), keys_(std::move(keys)) {}

bool PushoverChannel::ready(std::string &why) {
  if(!tried_) {
    tried_ = true;
    if(keys_) {
      if(!keys_("pushover", "password", token_)) token_.clear();
      if(!keys_("pushover", "username", user_)) user_.clear();
    }
  }
  if(token_.empty() || user_.empty()) {
    why = "no Pushover key (the key database's pushover record: password = the app token, username = the user key)";
    return false;
  }
  return true;
}

bool PushoverChannel::send(const Event &e, std::string &error) {
  std::string why;
  if(!ready(why)) {
    error = why;
    return false;
  }
  // priority: low -1, normal 0, high and urgent 1 (2 is Pushover's emergency, which repeats until acknowledged)
  const int r = priority_rank(e.priority);
  const char *pri = r == 0 ? "-1" : r == 1 ? "0" : "1";
  std::string body = "token=" + data::url_encode(token_) + "&user=" + data::url_encode(user_) +
                     "&title=" + data::url_encode("OTT: " + e.title) + "&message=" + data::url_encode(event_body(e)) +
                     "&priority=" + pri;
  data::HttpResponse resp =
      http_.post("pushover", push_polite(), "https://api.pushover.net/1/messages.json", body, "application/x-www-form-urlencoded");
  platform::wipe(body);
  if(!resp.ok()) {
    error = resp.error.empty() ? "Pushover: HTTP " + std::to_string(resp.status) : resp.error;
    return false;
  }
  return true;
}

NtfyChannel::NtfyChannel(data::Http &http, std::string server, std::string topic)
    : http_(http), server_(std::move(server)), topic_(std::move(topic)) {}

bool NtfyChannel::ready(std::string &why) {
  if(topic_.empty()) {
    why = "no ntfy topic (alerts.json ntfy_topic)";
    return false;
  }
  return true;
}

bool NtfyChannel::send(const Event &e, std::string &error) {
  std::string why;
  if(!ready(why)) {
    error = why;
    return false;
  }
  const int r = priority_rank(e.priority);
  std::vector<std::pair<std::string, std::string>> h = {{"Title", "OTT: " + e.title},
                                                        {"Priority", r == 0 ? "2" : r == 1 ? "3" : r == 2 ? "4" : "5"},
                                                        {"Tags", e.kind}};
  std::string server = server_;
  while(!server.empty() && server.back() == '/') server.pop_back();
  data::HttpResponse resp = http_.post("ntfy", push_polite(), server + "/" + topic_, event_body(e), "text/plain", h);
  if(!resp.ok()) {
    error = resp.error.empty() ? "ntfy: HTTP " + std::to_string(resp.status) : resp.error;
    // the topic is the channel's password (anyone who knows it can read it): never in a log
    for(std::size_t p = error.find(topic_); !topic_.empty() && p != std::string::npos; p = error.find(topic_, p + 7))
      error.replace(p, topic_.size(), "<topic>");
    return false;
  }
  return true;
}

bool smtp_send(const AlertSettings &s, const std::string &user, const std::string &password, const std::vector<std::string> &to,
               const std::string &subject, const std::string &body, std::string *error) {
  gxsSMTPClient c;
  c.SetTimeout(20);
  c.SetClientName("ott");
  auto bad = [&](const char *step) {
    if(error) *error = std::string("SMTP ") + step + ": " + c.Error();   // DataReel's error: never the password
    c.Close();
    return false;
  };
  if(c.Connect(s.smtp_host, s.smtp_port, s.smtp_security == "tls" ? gxsMAIL_IMPLICIT_TLS : gxsMAIL_STARTTLS) != 0) return bad("connect");
  if(c.Login(user, password) != 0) return bad("login");
  if(c.SendMessage(s.email_from, to, subject, body) != 0) return bad("send");
  c.Quit();
  c.Close();
  return true;
}

SmtpChannel::SmtpChannel(bool text, const AlertSettings &s, data::KeyReader keys, SmtpSendFn send)
    : text_(text), s_(s), keys_(std::move(keys)), send_(send ? std::move(send) : SmtpSendFn(smtp_send)) {}

bool SmtpChannel::ready(std::string &why) {
  const auto &to = text_ ? s_.text_to : s_.email_to;
  if(s_.smtp_host.empty() || s_.email_from.empty() || to.empty()) {
    why = std::string("no ") + (text_ ? "text" : "e-mail") + " set up (alerts.json smtp: host, from, " + (text_ ? "text_to" : "email_to") + ")";
    return false;
  }
  if(!tried_) {
    tried_ = true;
    if(keys_) {
      if(!keys_("smtp", "username", user_)) user_.clear();
      if(!keys_("smtp", "password", password_)) password_.clear();
    }
  }
  if(user_.empty() || password_.empty()) {
    why = "no SMTP login (the key database's smtp record: username = the login, password = the password)";
    return false;
  }
  return true;
}

bool SmtpChannel::send(const Event &e, std::string &error) {
  std::string why;
  if(!ready(why)) {
    error = why;
    return false;
  }
  std::string subject, body;
  if(text_) body = event_text(e);
  else {
    subject = "OTT " + e.priority + ": " + e.title;
    for(char &c : subject)
      if(c == '\r' || c == '\n') c = ' ';
    body = event_body(e) + "\n\n-- OTT (Open Trading Tools). Not financial advice.\n";
  }
  return send_(s_, user_, password_, text_ ? s_.text_to : s_.email_to, subject, body, &error);
}

std::string event_text(const Event &e) {
  std::string p = e.priority;
  for(char &c : p) c = (char)std::toupper((unsigned char)c);
  std::string t = "OTT " + p + ": " + e.title + (e.symbol.empty() || e.title.find(e.symbol) != std::string::npos ? "" : " (" + e.symbol + ")");
  for(char &c : t)
    if(c == '\r' || c == '\n') c = ' ';
  if(t.size() > 150) t = t.substr(0, 147) + "...";
  return t;
}

}  // namespace mgr
}  // namespace ott
