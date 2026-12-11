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
// Where alerts go (docs/PLAN.md section 5.1; docs/manager.md):
//   desktop    the desktop's notification area: notify-send on Linux, a toast on Windows (platform::desktop_notify)
//   pushover   Pushover's API (https://api.pushover.net/1/messages.json): the app token and user key from the key
//              database (OTT name "pushover": fields password = the app token, username = the user key; drsecrets'
//              alerts/pushover). Never in a file, an argument or a log.
//   ntfy       an ntfy server's topic (POST <server>/<topic>): the topic from alerts.json
//   email      SMTP over TLS (DataReel's gxsSMTPClient: STARTTLS on 587 or TLS on 465, the certificate checked, never
//              plain text): alerts.json's smtp host, from and email_to; the login from the key database (OTT name
//              "smtp": username = the login, password = the password or app password). Never in a file, an
//              argument or a log.
//   text       the same SMTP account to the carrier's e-mail to SMS addresses (alerts.json smtp.text_to): a short
//              message, no subject
// ----------------------------------------------------------- //
#ifndef OTT_MANAGER_CHANNELS_H
#define OTT_MANAGER_CHANNELS_H

#include <functional>
#include <string>

#include "alert_router.h"
#include "http.h"
#include "sources.h"

namespace ott {
namespace mgr {

class DesktopChannel : public Channel {
public:
  // notify: the call that shows it (the tests record instead); default platform::desktop_notify
  using NotifyFn = std::function<bool(const std::string &title, const std::string &body, bool urgent, std::string *error)>;
  explicit DesktopChannel(NotifyFn notify = nullptr);
  std::string name() const override { return "desktop"; }
  bool ready(std::string &why) override;
  bool send(const Event &e, std::string &error) override;

private:
  NotifyFn notify_;
  bool checked_ = false, ok_ = false;
  std::string why_;
};

class PushoverChannel : public Channel {
public:
  PushoverChannel(data::Http &http, data::KeyReader keys);
  std::string name() const override { return "pushover"; }
  bool ready(std::string &why) override;
  bool send(const Event &e, std::string &error) override;

private:
  data::Http &http_;
  data::KeyReader keys_;
  bool tried_ = false;
  std::string token_, user_;
};

class NtfyChannel : public Channel {
public:
  NtfyChannel(data::Http &http, std::string server, std::string topic);
  std::string name() const override { return "ntfy"; }
  bool ready(std::string &why) override;
  bool send(const Event &e, std::string &error) override;

private:
  data::Http &http_;
  std::string server_, topic_;
};

// One SMTP send: the server settings, the login, the recipients, the subject and the body
using SmtpSendFn = std::function<bool(const AlertSettings &s, const std::string &user, const std::string &password,
                                      const std::vector<std::string> &to, const std::string &subject, const std::string &body,
                                      std::string *error)>;
// The real send through gxsSMTPClient (the tests pass their own)
bool smtp_send(const AlertSettings &s, const std::string &user, const std::string &password, const std::vector<std::string> &to,
               const std::string &subject, const std::string &body, std::string *error);

class SmtpChannel : public Channel {
public:
  // text: the short SMS form to text_to; else e-mail to email_to
  SmtpChannel(bool text, const AlertSettings &s, data::KeyReader keys, SmtpSendFn send = nullptr);
  std::string name() const override { return text_ ? "text" : "email"; }
  bool ready(std::string &why) override;
  bool send(const Event &e, std::string &error) override;

private:
  bool text_;
  AlertSettings s_;
  data::KeyReader keys_;
  SmtpSendFn send_;
  bool tried_ = false;
  std::string user_, password_;
};

// The text form of an event: "OTT HIGH: title" and the symbol, at most 150 characters
std::string event_text(const Event &e);

// The body of a notification: the text and the command that opens the plan
std::string event_body(const Event &e);

}  // namespace mgr
}  // namespace ott

#endif  // OTT_MANAGER_CHANNELS_H
