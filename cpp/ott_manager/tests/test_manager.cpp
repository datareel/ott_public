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
// The process manager: the market clock (NYSE holidays, early closes, sessions), the alert router (rules,
// de-duplication, cooldowns, quiet hours, the daily cap, mutes), the channels (a fake transport and notifier: nothing
// is sent anywhere), the settings files, and the manager with fake jobs on a fake clock (schedules, events, failures,
// stale jobs, commands, the status file), the watchers on fixed data (movers, moves, volume, filings, headlines, the
// RSS reader, earnings, positions). Files only in the system's scratch folder.
// ----------------------------------------------------------- //
#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <string>

#include "channels.h"
#include "manager.h"
#include "market_clock.h"
#include "platform.h"
#include "sources.h"
#include "test_main.h"
#include "watchers.h"

using namespace ott::mgr;
using ott::data::HttpRequest;
using ott::data::HttpResponse;

namespace {

std::int64_t ET(int y, int m, int d, int h, int mi) { return eastern_utc(y, m, d, h * 60 + mi); }

std::string scratch() {
  std::mt19937_64 r(std::random_device{}());
  auto p = std::filesystem::temp_directory_path() / ("ott_manager_test_" + std::to_string(r() % 1000000000ULL));
  std::filesystem::create_directories(p);
  return p.string();
}

struct FakeChannel : Channel {
  std::string nm;
  bool ok = true;
  std::vector<Event> got;
  explicit FakeChannel(std::string n) : nm(std::move(n)) {}
  std::string name() const override { return nm; }
  bool ready(std::string &why) override {
    why = ok ? "" : "off";
    return ok;
  }
  bool send(const Event &e, std::string &) override {
    got.push_back(e);
    return true;
  }
};

struct FakeTransport : ott::data::Transport {
  std::vector<std::pair<HttpRequest, std::string>> posts;
  int status = 200;
  HttpResponse get(const HttpRequest &) override { return HttpResponse(); }
  HttpResponse post(const HttpRequest &req, const std::string &body, const std::string &) override {
    posts.push_back({req, body});
    HttpResponse r;
    r.status = status;
    if(status != 200) r.error = req.url + ": HTTP " + std::to_string(status);
    return r;
  }
};

Event ev(const char *kind, const char *key, const char *pri = "normal", const char *state = "event", std::int64_t t = 0) {
  Event e;
  e.kind = kind;
  e.key = key;
  e.symbol = "NVDA";
  e.priority = pri;
  e.title = std::string(kind) + " " + key;
  e.state = state;
  e.time = t;
  return e;
}

}  // namespace

TEST(market_clock) {
  // the 2026 NYSE holidays (July 4 is a Saturday: Friday the 3rd; Christmas a Friday)
  for(auto d : std::vector<std::array<int, 3>>{{2026, 1, 1}, {2026, 1, 19}, {2026, 2, 16}, {2026, 4, 3}, {2026, 5, 25},
                                               {2026, 6, 19}, {2026, 7, 3}, {2026, 9, 7}, {2026, 11, 26}, {2026, 12, 25}})
    CHECK(!nyse_holiday(d[0], d[1], d[2]).empty());
  CHECK(nyse_holiday(2026, 12, 8).empty());
  CHECK(nyse_holiday(2027, 12, 24) == "Christmas Day");   // Saturday Christmas: the Friday before
  CHECK(nyse_holiday(2021, 12, 31).empty());              // Saturday New Year's: no Friday holiday
  CHECK(nyse_holiday(2027, 3, 26) == "Good Friday");
  CHECK(nyse_holiday(2028, 6, 19) == "Juneteenth");
  CHECK_EQ(nyse_close_minute(2026, 11, 27), 780);
  CHECK_EQ(nyse_close_minute(2026, 12, 24), 780);
  CHECK_EQ(nyse_close_minute(2025, 7, 3), 780);
  CHECK_EQ(nyse_close_minute(2026, 7, 2), 960);
  CHECK_EQ(nyse_close_minute(2026, 12, 8), 960);
  CHECK(market_time(ET(2026, 12, 8, 9, 30)).session == Session::Regular);
  CHECK(market_time(ET(2026, 12, 8, 9, 29)).session == Session::Pre);
  CHECK(market_time(ET(2026, 12, 8, 3, 59)).session == Session::Closed);
  CHECK(market_time(ET(2026, 12, 8, 16, 0)).session == Session::After);
  CHECK(market_time(ET(2026, 12, 8, 20, 0)).session == Session::Closed);
  CHECK(market_time(ET(2026, 12, 24, 13, 0)).session == Session::After);
  CHECK(market_time(ET(2026, 12, 12, 11, 0)).session == Session::Closed);   // Saturday
  CHECK(market_time(ET(2026, 12, 25, 11, 0)).holiday == "Christmas Day");
  MarketTime t = market_time(ET(2026, 7, 6, 14, 5));   // summer time
  CHECK(t.day() == "2026-07-06" && t.hhmm() == "14:05");
  CHECK_EQ(parse_hhmm("09:45"), 585);
  CHECK_EQ(parse_hhmm("9:45"), -1);
}

TEST(router_dedup_rules_quiet_cap) {
  const std::string dir = scratch();
  AlertSettings s = default_alert_settings();
  s.cooldown_min = 30;
  s.daily_cap = 3;
  Router r(s, dir + "/state.json");
  auto desk = std::make_unique<FakeChannel>("desktop");
  auto push = std::make_unique<FakeChannel>("pushover");
  FakeChannel *d = desk.get(), *p = push.get();
  r.add_channel(std::move(desk));
  r.add_channel(std::move(push));
  const std::int64_t t0 = ET(2026, 12, 8, 10, 0);
  const MarketTime mt = market_time(t0);
  // normal: the desktop only; high: the desktop and the phone
  Outcome o = r.route(ev("scan_hit", "a", "normal", "event", t0), mt);
  CHECK(o.suppressed.empty() && o.sent.size() == 1 && d->got.size() == 1 && p->got.empty());
  o = r.route(ev("gainer", "b", "high", "event", t0), mt);
  CHECK_EQ(o.sent.size(), 2u);
  // low: no rule sends it (the log still has it)
  o = r.route(ev("news", "c", "low", "event", t0), mt);
  CHECK(o.sent.empty());
  // the same key inside the cooldown: held back; after it: sent
  o = r.route(ev("scan_hit", "a", "normal", "event", t0 + 600), market_time(t0 + 600));
  CHECK(o.suppressed == "cooldown");
  o = r.route(ev("scan_hit", "a", "normal", "event", t0 + 1800), market_time(t0 + 1800));
  CHECK(o.suppressed.empty());
  // open once, again is held back, clear is "recovered", clear again is held back
  o = r.route(ev("health", "h", "high", "open", t0), mt);
  CHECK(o.suppressed.empty());
  o = r.route(ev("health", "h", "high", "open", t0 + 3600), market_time(t0 + 3600));
  CHECK(o.suppressed == "already open");
  CHECK_EQ(r.open_keys().size(), 1u);
  o = r.route(ev("health", "h", "high", "clear", t0 + 3700), market_time(t0 + 3700));
  CHECK(o.recovered && !o.sent.empty());
  CHECK(p->got.back().title.find("recovered: ") == 0);   // the desktop is at its daily cap by now: the phone has it
  o = r.route(ev("health", "h", "high", "clear", t0 + 3800), market_time(t0 + 3800));
  CHECK(o.suppressed == "not open");
  // the daily cap (3 a channel): the desktop has had 4 -> capped; urgent passes
  o = r.route(ev("price", "x1", "normal", "event", t0), mt);
  CHECK(o.failed.count("desktop"));
  o = r.route(ev("price", "x2", "urgent", "event", t0), mt);
  CHECK(!o.failed.count("desktop"));
  // quiet hours (22:00 - 07:00): held back unless urgent
  const std::int64_t night = ET(2026, 12, 9, 23, 30);
  o = r.route(ev("price", "q1", "high", "event", night), market_time(night));
  CHECK(o.suppressed == "quiet hours");
  o = r.route(ev("price", "q2", "urgent", "event", night), market_time(night));
  CHECK(o.suppressed.empty());
  // a new day starts the cap over; mutes
  AlertSettings m = s;
  m.muted.insert("NVDA");
  r.set_settings(m);
  const std::int64_t day2 = ET(2026, 12, 10, 10, 0);
  o = r.route(ev("price", "m1", "high", "event", day2), market_time(day2));
  CHECK(o.suppressed == "muted");
  // the state survives a restart
  std::string err;
  CHECK(r.save(&err));
  Router r2(s, dir + "/state.json");
  o = r2.route(ev("scan_hit", "a", "normal", "event", t0 + 1900), market_time(t0 + 1900));
  CHECK(o.suppressed == "cooldown");
  std::filesystem::remove_all(dir);
}

TEST(channels_with_fakes) {
  FakeTransport t;
  ott::data::Http http(t);
  http.set_sleeper([](int) {});
  // Pushover: no key -> not ready; with a key: one form POST, the key never in an error
  PushoverChannel none(http, nullptr);
  std::string why;
  CHECK(!none.ready(why));
  CHECK(why.find("pushover") != std::string::npos);
  PushoverChannel po(http, [](const std::string &rec, const std::string &field, std::string &v) {
    if(rec != "pushover") return false;
    v = field == "password" ? "TOKEN123" : "USER456";
    return true;
  });
  CHECK(po.ready(why));
  Event e = ev("scan_hit", "k", "high");
  e.text = "buy 1 & 2";
  e.link = "ott plan NVDA";
  std::string err;
  CHECK(po.send(e, err));
  CHECK_EQ(t.posts.size(), 1u);
  CHECK(t.posts[0].first.url == "https://api.pushover.net/1/messages.json");
  CHECK(t.posts[0].second.find("token=TOKEN123") != std::string::npos);
  CHECK(t.posts[0].second.find("priority=1") != std::string::npos);
  CHECK(t.posts[0].second.find("buy%201%20%26%202") != std::string::npos || t.posts[0].second.find("buy+1+%26+2") != std::string::npos);
  t.status = 400;
  CHECK(!po.send(e, err));
  CHECK(err.find("TOKEN123") == std::string::npos);
  // ntfy
  t.status = 200;
  NtfyChannel off(http, "https://ntfy.sh", "");
  CHECK(!off.ready(why));
  NtfyChannel nt(http, "https://ntfy.sh/", "my-topic");
  CHECK(nt.send(e, err));
  CHECK(t.posts.back().first.url == "https://ntfy.sh/my-topic");
  t.status = 500;   // a failure's message never shows the topic (it is the channel's password)
  CHECK(!nt.send(e, err));
  CHECK(err.find("my-topic") == std::string::npos && err.find("<topic>") != std::string::npos);
  t.status = 200;
  bool title = false;
  for(const auto &h : t.posts.back().first.headers) title = title || (h.first == "Title" && h.second == "OTT: " + e.title);
  CHECK(title);
  // e-mail and text: SMTP through a recording send (no message leaves); the login only from the key database
  AlertSettings ms = default_alert_settings();
  SmtpChannel mail_off(false, ms, nullptr);
  CHECK(!mail_off.ready(why) && why.find("email_to") != std::string::npos);
  ms.smtp_host = "smtp.example.invalid";
  ms.email_from = "ott@example.invalid";
  ms.email_to = {"me@example.invalid"};
  ms.text_to = {"5550100@sms.example.invalid"};
  SmtpChannel mail_nokey(false, ms, nullptr);
  CHECK(!mail_nokey.ready(why) && why.find("smtp record") != std::string::npos);
  std::vector<std::string> mails;
  auto rec = [&](const AlertSettings &st, const std::string &u, const std::string &pw, const std::vector<std::string> &to,
                 const std::string &subject, const std::string &body, std::string *) {
    mails.push_back(st.smtp_host + "|" + std::to_string(st.smtp_port) + "|" + u + "|" + (pw == "PW789" ? "pw" : "?") + "|" + to[0] + "|" +
                    subject + "|" + body);
    return true;
  };
  auto smtp_keys = [](const std::string &r, const std::string &f, std::string &v) {
    if(r != "smtp") return false;
    v = f == "username" ? "me@example.invalid" : "PW789";
    return true;
  };
  SmtpChannel mail(false, ms, smtp_keys, rec), text(true, ms, smtp_keys, rec);
  CHECK(mail.name() == "email" && text.name() == "text" && mail.ready(why) && text.ready(why));
  Event me = ev("scan_hit", "k2", "high");
  me.title = "NVDA long setup\r\nBcc: x@y";
  me.symbol = "NVDA";
  CHECK(mail.send(me, err) && text.send(me, err));
  CHECK_EQ(mails.size(), 2u);
  CHECK(mails[0].find("smtp.example.invalid|587|me@example.invalid|pw|me@example.invalid|OTT high: NVDA long setup  Bcc: x@y|") == 0);
  CHECK(mails[0].find("Not financial advice") != std::string::npos);
  CHECK(mails[1].find("|5550100@sms.example.invalid||OTT HIGH: NVDA long setup  Bcc: x@y") != std::string::npos);
  me.title = std::string(300, 'x');
  CHECK(event_text(me).size() == 150);
  // the real send to a port nothing listens on: an error, never the password
  AlertSettings lo = ms;
  lo.smtp_host = "127.0.0.1";
  lo.smtp_port = 1;
  std::string serr;
  CHECK(!smtp_send(lo, "u", "PW789", {"me@example.invalid"}, "s", "b", &serr));
  CHECK(!serr.empty() && serr.find("PW789") == std::string::npos);
  // alerts.json's smtp block; plain text refused
  {
    const std::string f = (std::filesystem::temp_directory_path() / ("ott_alerts_smtp_" + std::to_string(::ott::platform::process_id()) + ".json")).u8string();
    std::ofstream(f) << R"({"smtp": {"host": "smtp.example.invalid", "port": 465, "security": "tls", "from": "a@b.invalid", "email_to": ["c@d.invalid"], "text_to": []}})";
    AlertSettings ls;
    std::string lerr;
    CHECK(load_alert_settings(f, ls, &lerr) && ls.smtp_port == 465 && ls.smtp_security == "tls" && ls.email_to.size() == 1);
    CHECK(alert_settings_json(ls)["smtp"]["host"] == "smtp.example.invalid");
    std::ofstream(f) << R"({"smtp": {"host": "h", "security": "none"}})";
    CHECK(!load_alert_settings(f, ls, &lerr) && lerr.find("never plain text") != std::string::npos);
    std::filesystem::remove(f);
  }
  // the desktop through a recording notifier
  std::vector<std::string> shown;
  DesktopChannel dk([&](const std::string &ti, const std::string &body, bool urgent, std::string *) {
    shown.push_back(ti + "|" + body + "|" + (urgent ? "u" : "n"));
    return true;
  });
  CHECK(dk.send(e, err));
  CHECK(shown.size() == 1 && shown[0] == "OTT: " + e.title + "|buy 1 & 2\nott plan NVDA|n");
}

TEST(settings_files) {
  const std::string dir = scratch();
  {
    std::ofstream f(dir + "/alerts.json");
    f << R"({"cooldown_minutes": 15, "quiet": null, "muted": ["GME"], "ntfy_topic": "t1",
             "rules": [{"name": "all to phone", "min_priority": "low", "channels": ["ntfy"], "kinds": ["news"]}]})";
  }
  AlertSettings s;
  std::string err;
  CHECK(load_alert_settings(dir + "/alerts.json", s, &err));
  CHECK(s.cooldown_min == 15 && s.quiet_start == -1 && s.muted.count("GME") && s.ntfy_topic == "t1");
  CHECK(s.rules.size() == 1 && s.rules[0].kinds.count("news"));
  CHECK(load_alert_settings(dir + "/none.json", s, &err) && s.rules.size() == 2);
  {
    std::ofstream f(dir + "/manager.json");
    f << R"({"max_parallel": 3, "jobs": {"news": {"every_minutes": 15, "start": "06:00"}, "scan_sip": {"times": ["09:00"]},
             "gainers": {"enabled": false}, "mine": {"args": ["watch", "prices"], "every_minutes": 1, "market": "crypto"}}})";
  }
  ManagerConfig c = default_config(false);
  CHECK(load_config(dir + "/manager.json", c, &err));
  CHECK_EQ(c.max_parallel, 3);
  auto find = [&](const char *n) -> const JobConfig & {
    for(const auto &j : c.jobs)
      if(j.name == n) return j;
    return c.jobs[0];
  };
  CHECK(find("news").every_min == 15 && find("news").start_min == 360);
  CHECK(find("scan_sip").times.size() == 1 && find("scan_sip").times[0] == 540);
  CHECK(!find("gainers").enabled);
  CHECK(find("mine").market == "crypto");
  CHECK(!find("data_jobs").enabled);
  {
    std::ofstream f(dir + "/bad.json");
    f << R"({"jobs": {"new_one": {"every_minutes": 5}}})";
  }
  ManagerConfig b = default_config(false);
  CHECK(!load_config(dir + "/bad.json", b, &err));
  CHECK(err.find("needs \"args\"") != std::string::npos);
  std::filesystem::remove_all(dir);
}

TEST(schedules) {
  JobConfig j;
  j.name = "g";
  j.market = "stocks";
  j.sessions = {Session::Regular};
  j.every_min = 5;
  JobState s;
  CHECK(!job_due(j, s, ET(2026, 12, 8, 9, 0)));     // premarket
  CHECK(job_due(j, s, ET(2026, 12, 8, 9, 31)));
  CHECK(!job_due(j, s, ET(2026, 12, 12, 10, 0)));   // Saturday
  s.last_start = ET(2026, 12, 8, 9, 31);
  CHECK(!job_due(j, s, ET(2026, 12, 8, 9, 35)));
  CHECK(job_due(j, s, ET(2026, 12, 8, 9, 36)));
  CHECK(next_run(j, s, ET(2026, 12, 8, 9, 33)) == ET(2026, 12, 8, 9, 36));
  // times: each once a day, at most an hour late
  JobConfig t;
  t.name = "t";
  t.market = "any";
  t.times = {9 * 60, 15 * 60};
  JobState ts;
  CHECK(!job_due(t, ts, ET(2026, 12, 8, 8, 59)));
  CHECK(job_due(t, ts, ET(2026, 12, 8, 9, 0)));
  ts.times_done.insert(540);
  CHECK(!job_due(t, ts, ET(2026, 12, 8, 9, 5)));
  CHECK(!job_due(t, ts, ET(2026, 12, 8, 16, 1)));   // 61 minutes late: skipped
  CHECK(job_due(t, ts, ET(2026, 12, 9, 9, 10)));    // the next day starts over
  // pause, run now
  ts.paused = true;
  CHECK(!job_due(t, ts, ET(2026, 12, 10, 9, 0)));
  ts.run_now = true;
  CHECK(job_due(t, ts, ET(2026, 12, 10, 3, 0)));
}

TEST(manager_jobs_events_health_commands) {
  const std::string dir = scratch();
  Paths p(dir);
  ManagerConfig c;
  JobConfig a;
  a.name = "a";
  a.market = "any";
  a.every_min = 5;
  a.args = {"watch", "prices"};
  JobConfig b = a;
  b.name = "b";
  b.args = {"watch", "news"};
  c.jobs = {a, b};
  c.max_parallel = 2;
  bool b_fails = true;
  std::vector<std::vector<std::string>> ran;
  RunFn fake = [&](const JobConfig &j, const std::vector<std::string> &argv, int) {
    ran.push_back(argv);
    RunResult r;
    r.started = true;
    if(j.name == "b" && b_fails) {
      r.rc = 1;
      r.err = "boom\n";
      return r;
    }
    r.rc = 0;
    r.out = "fine\n";
    Event e;
    e.kind = "price";
    e.key = "price:NVDA:" + std::to_string(ran.size());
    e.symbol = "NVDA";
    e.priority = "high";
    e.title = "NVDA above 200";
    std::string err;
    write_events(argv.back(), {e}, &err);   // the job's --events file is the last argument
    return r;
  };
  AlertSettings s = default_alert_settings();
  s.quiet_start = s.quiet_end = -1;
  Router r(s, p.alert_state());
  auto desk = std::make_unique<FakeChannel>("desktop");
  FakeChannel *d = desk.get();
  r.add_channel(std::move(desk));
  Manager m(p, c, r, "/opt/ott/bin/ott", fake);
  std::int64_t t = ET(2026, 12, 8, 10, 0);
  m.tick(t, false);
  CHECK_EQ(ran.size(), 2u);
  CHECK(ran[0][0] == "/opt/ott/bin/ott" && ran[0][1] == "--data-dir" && ran[0][2] == dir && ran[0][3] == "watch");
  CHECK(ran[0][ran[0].size() - 2] == "--events");
  CHECK_EQ(d->got.size(), 1u);   // a's event to the desktop
  CHECK(m.states().at("a").last_ok == t && m.states().at("b").consecutive_fails == 1);
  // the status file and the event log
  json st = read_status(p);
  CHECK(st["jobs"].size() == 2 && st["jobs"][1]["error"].get<std::string>().find("boom") != std::string::npos);
  CHECK(std::filesystem::exists(p.events_day("2026-12-08")));
  CHECK(std::filesystem::exists(p.job_log("a")));
  // not due a minute later; due five minutes later; b fails a third time -> a health alert (open)
  m.tick(t + 60, false);
  CHECK_EQ(ran.size(), 2u);
  m.tick(t + 300, false);
  m.tick(t + 600, false);
  CHECK_EQ(m.states().at("b").consecutive_fails, 3);
  bool health = false;
  for(const auto &e : d->got) health = health || (e.kind == "health" && e.key == "fail:b");
  CHECK(health);
  // b is stale after 3 x 5 + 5 minutes without a good run
  m.tick(t + 1260, false);
  bool stale = false;
  for(const auto &e : d->got) stale = stale || e.key == "stale:b";
  CHECK(stale);
  // b recovers: both clear ("recovered")
  b_fails = false;
  m.tick(t + 1560, false);
  // commands: pause a (no run), run b now, test, stop
  std::string err;
  CHECK(send_command(p, "pause", "a", &err));
  CHECK(send_command(p, "run", "b", &err));
  const std::size_t before = ran.size();
  m.tick(t + 1620, false);
  int recovered = 0;   // the failure at once, the stale check on the next pass
  for(const auto &e : d->got) recovered += e.title.find("recovered: ") == 0 ? 1 : 0;
  CHECK_EQ(recovered, 2);
  CHECK_EQ(ran.size(), before + 1);
  CHECK(ran.back()[3] == "watch" && ran.back()[4] == "news");
  CHECK(m.states().at("a").paused);
  CHECK(send_command(p, "test", "urgent", &err));
  m.tick(t + 1680, false);
  CHECK(d->got.back().kind == "test");
  CHECK(send_command(p, "stop", "", &err));
  m.tick(t + 1740, false);
  CHECK(m.stopping());
  CHECK(read_status(p)["stopping"].get<bool>());
  std::filesystem::remove_all(dir);
}

TEST(event_cooldown_override) {
  const std::string dir = scratch();
  AlertSettings s = default_alert_settings();
  s.cooldown_min = 30;
  Router r(s, dir + "/state.json");
  auto desk = std::make_unique<FakeChannel>("desktop");
  FakeChannel *d = desk.get();
  r.add_channel(std::move(desk));
  const std::int64_t t0 = ET(2026, 12, 8, 10, 0);
  Event e = ev("scan_hit", "sip:NVDA:day:2026-12-08", "normal", "event", t0);
  e.cooldown_min = 24 * 60;   // a scan hit: once a day, though the rules' cooldown is 30 minutes
  CHECK(r.route(e, market_time(t0)).sent.size() == 1);
  e.time = t0 + 2 * 3600;
  CHECK(r.route(e, market_time(e.time)).suppressed == "cooldown");
  CHECK_EQ(d->got.size(), 1u);
  // the field goes through the events file
  CHECK(write_events(dir + "/e.jsonl", {e}, nullptr));
  auto back = read_events(dir + "/e.jsonl");
  CHECK(back.size() == 1 && back[0].cooldown_min == 24 * 60);
  std::filesystem::remove_all(dir);
}

TEST(watchers_movers) {
  WatchSettings w;
  ott::data::Table screen;
  screen.columns = {"Ticker", "Company", "Price", "Change", "Volume", "Market_Cap", "Sector", "Industry"};
  screen.rows = {{"AAA", "Aaa Inc.", "12.5", "0.35", "2000000", "5e8", "", ""},
                 {"BBB", "Bbb Corp", "4", "0.12", "900000", "", "", ""},
                 {"CCC", "Ccc", "0.5", "0.80", "9000000", "", "", ""},      // under $1
                 {"DDD", "Ddd", "20", "0.15", "1000", "", "", ""},          // thin
                 {"EEE", "Eee Holdings", "30", "-0.22", "3000000", "", "", ""},
                 {"FFF", "Fff", "30", "0.05", "3000000", "", "", ""}};      // under 10%
  auto g = gainer_events(screen, w, "2026-12-08", {"BBB"});
  CHECK_EQ(g.size(), 3u);
  CHECK(g[0].symbol == "AAA" && g[0].kind == "gainer" && g[0].key == "gainer:AAA:2026-12-08:3" && g[0].priority == "normal");
  CHECK(g[1].symbol == "BBB" && g[1].priority == "high");   // watched: the phone too
  CHECK(g[2].symbol == "EEE" && g[2].kind == "loser" && g[2].cooldown_min == 24 * 60);
  CHECK(g[0].title.find("up 35.0%") != std::string::npos && g[0].link == "ott plan AAA");
  w.gainer_top = 1;
  CHECK_EQ(gainer_events(screen, w, "2026-12-08").size(), 2u);   // the top one up and the top one down
  const std::string products = R"({"products": [
    {"product_id": "SOL-USD", "quote_currency_id": "USD", "price": "200", "price_percentage_change_24h": "12.5", "volume_24h": "100000", "status": "online", "product_type": "SPOT"},
    {"product_id": "SOL-USDC", "quote_currency_id": "USDC", "price": "200", "price_percentage_change_24h": "12.5", "volume_24h": "100000"},
    {"product_id": "XYZ-USD", "quote_currency_id": "USD", "price": "1", "price_percentage_change_24h": "-30", "volume_24h": "100"},
    {"product_id": "DOG-USD", "quote_currency_id": "USD", "price": "0.1", "price_percentage_change_24h": "-9", "volume_24h": "90000000", "trading_disabled": false},
    {"product_id": "OFF-USD", "quote_currency_id": "USD", "price": "5", "price_percentage_change_24h": "50", "volume_24h": "9000000", "trading_disabled": true}]})";
  auto c = crypto_mover_events(products, WatchSettings(), "2026-12-08", {"DOG-USD"});
  CHECK_EQ(c.size(), 2u);
  CHECK(c[0].symbol == "SOL-USD" && c[0].priority == "normal" && c[0].link == "ott cip SOL-USD");
  CHECK(c[1].symbol == "DOG-USD" && c[1].priority == "high" && c[1].title.find("down 9.0%") != std::string::npos);
  CHECK(crypto_mover_events("not json", WatchSettings(), "d").empty());
}

TEST(watchers_bars) {
  WatchSettings w;   // 3% in 15 minutes; volume 3x
  const std::int64_t t0 = ET(2026, 12, 8, 10, 0);
  std::vector<ott::data::Bar> b;
  for(int i = 0; i < 24; i++) b.push_back({t0 + i * 300, 100, 100.2, 99.8, 100, 1000});
  const std::int64_t now = t0 + 24 * 300 + 10;   // every bar closed
  CHECK(bar_events("NVDA", b, w, now).empty());
  b[23].c = 103.5;   // +3.5% against the bar 15 minutes back
  auto e = bar_events("NVDA", b, w, now);
  CHECK(e.size() == 1 && e[0].kind == "move" && e[0].key == "move:NVDA:up" && e[0].priority == "normal" && e[0].cooldown_min == 60);
  b[23].c = 93;   // -7%: twice the threshold is high
  e = bar_events("NVDA", b, w, now);
  CHECK(e.size() == 1 && e[0].key == "move:NVDA:down" && e[0].priority == "high");
  b[23].c = 100;
  b[23].v = 5000;   // 5x the average
  e = bar_events("NVDA", b, w, now);
  CHECK(e.size() == 1 && e[0].kind == "volume" && e[0].title.find("5.0x") != std::string::npos);
  // a bar still open does not count; nothing recent: nothing
  CHECK(bar_events("NVDA", b, w, t0 + 23 * 300 + 10).empty());
  CHECK(bar_events("NVDA", b, w, now + 3600).empty());
}

TEST(watchers_filings_news) {
  ott::data::Table f;
  f.columns = {"filed", "form", "report_date", "accession", "url"};
  f.rows = {{"2026-12-08", "424B5", "", "0001-26-1", "https://sec/1"},
            {"2026-12-07", "10-Q", "2026-09-30", "0001-26-2", "https://sec/2"},
            {"2026-12-08", "4", "", "0001-26-3", "https://sec/3"},
            {"2026-12-01", "8-K", "", "0001-26-4", "https://sec/4"}};   // old
  auto e = filing_events("ABCD", f, "2026-12-08", previous_day("2026-12-08"));
  CHECK_EQ(e.size(), 3u);
  CHECK(e[0].priority == "high" && e[0].text.find("dilution") != std::string::npos && e[0].key == "filing:0001-26-1");
  CHECK(e[1].priority == "normal" && e[2].priority == "low");
  CHECK(filing_priority("8-K") == "high" && filing_priority("SC 13G") == "normal" && filing_priority("144") == "low");

  const std::int64_t now = ET(2026, 12, 8, 12, 0);
  WatchSettings w;
  w.news_per_symbol = 2;
  ott::data::Table n;
  n.columns = {"time", "symbol", "title", "link", "source"};
  auto row = [&](std::int64_t ago_min, const char *title, const char *link) {
    n.rows.push_back({std::to_string(now - ago_min * 60), "NVDA", title, link, "test"});
  };
  row(10, "Nvidia guidance raised for the next quarter", "l1");     // the company name, a hot word: high
  row(20, "Why NVDA stock moved today", "l2");                       // the ticker: normal
  row(30, "Stocks rise ahead of the Fed", "l3");                     // market news: low
  row(40, "NVDA's chips sell out", "l4");                            // the third naming one: over the limit, low
  row(500, "NVDA old news", "l5");                                   // too old
  row(15, "Why NVDA stock moved today", "l6");                       // the same headline again
  e = news_events(n, w, now, {{"NVDA", "NVIDIA"}});
  CHECK_EQ(e.size(), 4u);
  CHECK(e[0].key == "news:l1" && e[0].priority == "high");
  CHECK(e[1].key == "news:l6" && e[1].priority == "normal");
  CHECK(e[2].key == "news:l3" && e[2].priority == "low");
  CHECK(e[3].key == "news:l4" && e[3].priority == "low");
  CHECK(short_company_name("NVIDIA Corporation Common Stock") == "NVIDIA" && short_company_name("Apple Inc.") == "Apple" &&
        short_company_name("Tesla, Inc. Common Stock") == "Tesla" && short_company_name("AB") == "");

  // the RSS reader (Yahoo's headline feed's form)
  const std::string rss = R"(<?xml version="1.0"?><rss version="2.0"><channel><title>x</title>
    <item><description>d</description><link>https://finance.yahoo.com/a?b=1&amp;c=2</link>
      <pubDate>Tue, 08 Dec 2026 21:36:28 +0000</pubDate><title>Nvidia &amp; AMD: chips &#8220;rally&#8221;</title></item>
    <item><title><![CDATA[Second <b>one</b>]]></title><link>https://x/2</link><pubDate>Tue, 08 Dec 2026 16:36:28 -0500</pubDate></item>
    <item><title>no date</title><link>https://x/3</link></item></channel></rss>)";
  ott::data::Table t;
  CHECK(ott::data::parse_rss(rss, "NVDA", "Yahoo Finance", t).ok);
  CHECK_EQ(t.rows.size(), 2u);
  CHECK(t.rows[0][2] == "Nvidia & AMD: chips \xE2\x80\x9Crally\xE2\x80\x9D" && t.rows[0][3] == "https://finance.yahoo.com/a?b=1&c=2");
  CHECK(t.rows[0][0] == std::to_string(ET(2026, 12, 8, 16, 36) + 28) && t.rows[1][0] == t.rows[0][0]);
  CHECK(t.rows[1][2] == "Second <b>one</b>");
  CHECK(!ott::data::parse_rss("<html>no</html>", "NVDA", "x", t).ok);
  CHECK_EQ(ott::data::parse_rfc822("garbage"), 0);
}

TEST(watchers_halts_iv_flow) {
  ott::data::Table h;
  h.columns = {"halt_date", "halt_time", "symbol", "name", "market", "reason", "resume_date", "resume_quote_time", "resume_trade_time"};
  h.rows = {{"2026-12-09", "10:02:11", "ALFA", "Alfa Corp", "NASDAQ", "LUDP", "2026-12-09", "10:07:11", "10:07:11"},
            {"2026-12-09", "11:30:00", "BRVO", "Bravo Inc", "NASDAQ", "T1", "", "", ""},
            {"2026-12-08", "15:00:00", "CHRL", "Charlie", "NYSE", "T12", "", "", ""}};
  WatchSettings w;
  auto e = halt_events(h, {"BRVO"}, "2026-12-09");
  CHECK_EQ(e.size(), 3u);   // ALFA halt and resume, BRVO halt; yesterday's CHRL left out
  CHECK(e[0].kind == "halt" && e[0].title.find("volatility trading pause (LUDP)") != std::string::npos && e[0].priority == "normal");
  CHECK(e[1].title.find("ALFA resumed trading at 10:07:11") == 0 && e[1].key != e[0].key);
  CHECK(e[2].symbol == "BRVO" && e[2].priority == "high" && e[2].title.find("news pending (T1)") != std::string::npos);
  CHECK(halt_reason("ZZ") == "ZZ");

  ott::data::Table c;
  c.columns = {"option", "underlying", "expiry", "type", "strike", "bid", "ask", "last", "volume", "open_interest",
               "iv", "delta", "gamma", "theta", "vega", "underlying_price"};
  c.rows = {{"ALFA261211C00025000", "ALFA", "2026-12-11", "call", "25", "1.0", "1.1", "1.05", "100", "50", "0.80", "", "", "", "", "24.9"},
            {"ALFA261218C00025000", "ALFA", "2026-12-18", "call", "25", "1.5", "1.6", "1.55", "9000", "1200", "0.42", "", "", "", "", "24.9"},
            {"ALFA261218P00025000", "ALFA", "2026-12-18", "put", "25", "1.4", "1.5", "1.45", "300", "900", "0.38", "", "", "", "", "24.9"},
            {"ALFA261218C00030000", "ALFA", "2026-12-18", "call", "30", "0.2", "0.3", "0.25", "800", "100", "0.50", "", "", "", "", "24.9"}};
  std::string exp;
  const double iv = atm_iv(c, "2026-12-09", 7, &exp);
  CHECK(exp == "2026-12-18" && std::fabs(iv - 40) < 1e-9);   // the first expiry 7+ days out, strike 25: (42 + 38) / 2
  CHECK(atm_iv(c, "2026-12-09", 30) == 0);
  CHECK(iv_events("ALFA", 40, 38, w, "2026-12-09").empty());   // 2 points, 5%
  auto up = iv_events("ALFA", 46, 38, w, "2026-12-09", true);
  CHECK(up.size() == 1 && up[0].kind == "iv" && up[0].priority == "high" && up[0].key == "iv:ALFA:2026-12-09:up");
  CHECK(iv_events("ALFA", 30, 38, w, "2026-12-09").size() == 1);   // -8 points
  auto f = flow_events("ALFA", c, w, "2026-12-09");
  CHECK_EQ(f.size(), 1u);   // 9000 on 1200 open, $1.4M; the 30 call is $20k (under the premium floor)
  CHECK(f[0].kind == "flow" && f[0].key == "flow:ALFA261218C00025000:2026-12-09" && f[0].title.find("9000 contracts on 1200 open") != std::string::npos);
  w.flow_min_premium = 10000;
  CHECK_EQ(flow_events("ALFA", c, w, "2026-12-09").size(), 2u);
  w.flow_top = 1;
  CHECK_EQ(flow_events("ALFA", c, w, "2026-12-09").size(), 1u);
}

TEST(watchers_earnings_positions) {
  ott::data::Table t;
  t.columns = {"date", "symbol", "hour", "eps_estimate"};
  t.rows = {{"2026-12-09", "NVDA", "amc", "1.10"}, {"2026-12-10", "AAPL", "bmo", ""}, {"2026-12-30", "MSFT", "", ""},
            {"2026-12-08", "ZZZ", "", ""}};
  WatchSettings w;
  auto e = earnings_events(t, {"AAPL", "MSFT"}, {"NVDA"}, w, "2026-12-08");
  CHECK_EQ(e.size(), 2u);
  CHECK(e[0].symbol == "NVDA" && e[0].priority == "high" && e[0].title.find("tomorrow after the close") != std::string::npos);
  CHECK(e[1].symbol == "AAPL" && e[1].priority == "normal" && e[1].title.find("2026-12-10 before the open") != std::string::npos);
  CHECK_EQ(days_between("2026-12-31", "2027-01-02"), 2);
  CHECK(previous_day("2027-03-01") == "2027-02-28");

  std::vector<PositionInfo> pos(4);
  pos[0].symbol = "AAA";   // down 12% of its cost: the second step, high
  pos[0].kind = "stock";
  pos[0].qty = 100;
  pos[0].cost = 1000;
  pos[0].unrealized = -120;
  pos[0].mark = 8.8;
  pos[1].symbol = "AAA261211P00010000";   // a short put in the money expiring in 3 days (2 = the default window: none)
  pos[1].kind = "option";
  pos[1].qty = -1;
  pos[1].expiry = "2026-12-11";
  pos[1].short_option_itm = true;
  pos[2] = pos[1];
  pos[2].symbol = "AAA261209P00010000";   // tomorrow: assignment risk, high
  pos[2].expiry = "2026-12-09";
  pos[3].symbol = "BTC-PERP";   // 4% from its liquidation price: urgent, open
  pos[3].kind = "perpetual";
  pos[3].qty = 0.5;
  pos[3].mark = 50000;
  pos[3].liq_price = 48000;
  e = position_events(pos, w, "2026-12-08");
  CHECK_EQ(e.size(), 3u);
  CHECK(e[0].key == "position:loss:AAA:2" && e[0].priority == "high");
  CHECK(e[1].kind == "expiry" && e[1].symbol == "AAA261209P00010000" && e[1].priority == "high" &&
        e[1].text.find("assignment") != std::string::npos);
  CHECK(e[2].kind == "liquidation" && e[2].state == "open" && e[2].priority == "urgent");
  pos[3].mark = 60000;   // far again: the clear
  e = position_events({pos[3]}, w, "2026-12-08");
  CHECK(e.size() == 1 && e[0].state == "clear");
  // the settings file
  const std::string dir = scratch();
  {
    std::ofstream f(dir + "/watch.json");
    f << R"({"gainer_pct": 15, "news_per_symbol": 5, "move_minutes": 30})";
  }
  WatchSettings w2;
  std::string err;
  CHECK(load_watch_settings(dir + "/watch.json", w2, &err));
  CHECK(w2.gainer_pct == 15 && w2.news_per_symbol == 5 && w2.move_minutes == 30 && w2.crypto_pct == 8);
  {
    std::ofstream f(dir + "/watch.json");
    f << R"({"volume_x": 0.5})";
  }
  CHECK(!load_watch_settings(dir + "/watch.json", w2, &err) && !err.empty());
  CHECK(load_watch_settings(dir + "/none.json", w2, &err));
  std::filesystem::remove_all(dir);
}

int main() { return ooa_test::run_all(); }
