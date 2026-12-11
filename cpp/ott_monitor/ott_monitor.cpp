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
// ott_monitor: the process manager's window (docs/manager.md; docs/PLAN.md section 5.2). It reads what the manager
// writes (<data>/manager/status.json every few seconds, the event log events/DAY.jsonl) and sends it commands through
// the control folder, so it never blocks the manager and the manager never needs it:
//
//   the manager   running or not, its pid, the market session, the channels (desktop, Pushover, ntfy) and why one
//                 is off; Start, Stop, Reload, Test alert
//   the jobs      each job's state, schedule, last good run, next run, runs, failures, events, last error;
//                 Run now, Pause, Resume on the selected job; a double click shows the job's log
//   the alerts    every event as it comes (newest first): time, priority, kind, title, text, where it went (or why
//                 not); a double click shows it with its command (copied to the clipboard)
//   the tray      the OTT icon with a status dot (green: running, red: a problem open, gray: stopped) with Show,
//                 Start / Stop, Quit; the window has the OTT icon (cpp/ott_icon)
//   About         the version and the legal notices (NOTICE, built in; GPL v3 or later)
//
// Usage: ott_monitor [--data-dir DIR] [--snapshot=FILE.png] [--icons=DIR]   (the data folder: else $OTT_DATA, else
// ~/ott_data; --snapshot: write the window to a PNG once it has read its files, then exit; --icons: write the window
// and tray icons as PNGs, then exit)
// ----------------------------------------------------------- //
#include <wx/wx.h>
#include <wx/clipbrd.h>
#include <wx/listctrl.h>
#include <wx/splitter.h>
#include <wx/taskbar.h>
#include <wx/textdlg.h>
#if defined(__WXGTK__) && defined(OTT_HAVE_GTK3)
#include <gtk/gtk.h>   // the --snapshot of the window's own pixels (a screen copy is black under Wayland)
#endif

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "manager.h"
#include "market_clock.h"
#include "ott_icon.h"
#include "ott_notice.h"
#include "platform.h"
#include "workspace.h"

namespace fs = std::filesystem;
using ott::mgr::json;

namespace {

wxString W(const std::string &s) { return wxString::FromUTF8(s.c_str()); }
std::string U(const wxString &s) { return std::string(s.utf8_str()); }

std::int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// A channel's reason in a few words (the full one: ott manager status)
std::string short_why(const std::string &w) {
  std::string s = w.substr(0, w.find(" ("));
  return s.size() > 40 ? s.substr(0, 37) + "..." : s;
}

// The ott program next to this one, else ott on the PATH
std::string ott_program() {
  std::string self = ott::platform::self_path();
  if(!self.empty()) {
    fs::path p = fs::u8path(self).parent_path() / fs::u8path(
#ifdef _WIN32
                                                       "ott.exe"
#else
                                                       "ott"
#endif
                                                   );
    std::error_code ec;
    if(fs::exists(p, ec)) return p.u8string();
  }
  return "ott";
}

class MonitorFrame;

class Tray : public wxTaskBarIcon {
public:
  explicit Tray(MonitorFrame *f) : frame_(f) {}
  wxMenu *CreatePopupMenu() override;

private:
  MonitorFrame *frame_;
};

enum {
  ID_START = wxID_HIGHEST + 1,
  ID_STOP,
  ID_RELOAD,
  ID_TEST,
  ID_RUN,
  ID_PAUSE,
  ID_RESUME,
  ID_SHOW,
  ID_QUIT,
  ID_ABOUT,
  ID_TIMER,
  ID_LOW
};

class MonitorFrame : public wxFrame {
public:
  explicit MonitorFrame(const std::string &data)
      : wxFrame(nullptr, wxID_ANY, "OTT Monitor", wxDefaultPosition, wxSize(1180, 760)), paths_(data), timer_(this, ID_TIMER) {
    auto *root = new wxPanel(this);
    auto *top = new wxBoxSizer(wxVERTICAL);

    // the manager line and its buttons
    auto *bar = new wxBoxSizer(wxHORIZONTAL);
    state_ = new wxStaticText(root, wxID_ANY, "reading...");
    wxFont bold = state_->GetFont();
    bold.SetWeight(wxFONTWEIGHT_BOLD);
    state_->SetFont(bold);
    bar->Add(state_, 1, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    bar->Add(new wxButton(root, ID_START, "Start"), 0, wxRIGHT, 4);
    bar->Add(new wxButton(root, ID_STOP, "Stop"), 0, wxRIGHT, 4);
    bar->Add(new wxButton(root, ID_RELOAD, "Reload settings"), 0, wxRIGHT, 4);
    bar->Add(new wxButton(root, ID_TEST, "Test alert"), 0, wxRIGHT, 4);
    bar->Add(new wxButton(root, ID_ABOUT, "About"), 0);
    top->Add(bar, 0, wxEXPAND | wxALL, 8);
    market_ = new wxStaticText(root, wxID_ANY, "");
    top->Add(market_, 0, wxLEFT | wxRIGHT, 8);
    channels_ = new wxStaticText(root, wxID_ANY, "");
    top->Add(channels_, 0, wxLEFT | wxRIGHT | wxTOP, 8);

    auto *split = new wxSplitterWindow(root, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
    // the jobs
    auto *jp = new wxPanel(split);
    auto *js = new wxBoxSizer(wxVERTICAL);
    jobs_ = new wxListCtrl(jp, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    const char *jc[] = {"job", "state", "schedule", "last good run", "next run", "runs", "fails", "events", "last error", "what"};
    const int jw[] = {110, 70, 230, 150, 150, 50, 50, 55, 260, 400};
    for(int i = 0; i < 10; i++) jobs_->AppendColumn(jc[i], wxLIST_FORMAT_LEFT, FromDIP(jw[i]));
    js->Add(jobs_, 1, wxEXPAND);
    auto *jb = new wxBoxSizer(wxHORIZONTAL);
    jb->Add(new wxButton(jp, ID_RUN, "Run now"), 0, wxRIGHT, 4);
    jb->Add(new wxButton(jp, ID_PAUSE, "Pause"), 0, wxRIGHT, 4);
    jb->Add(new wxButton(jp, ID_RESUME, "Resume"), 0, wxRIGHT, 12);
    jb->Add(new wxStaticText(jp, wxID_ANY, "double click a job for its log"), 0, wxALIGN_CENTER_VERTICAL);
    js->Add(jb, 0, wxTOP, 6);
    jp->SetSizer(js);
    // the alerts
    auto *ap = new wxPanel(split);
    auto *as = new wxBoxSizer(wxVERTICAL);
    auto *ah = new wxBoxSizer(wxHORIZONTAL);
    ah->Add(new wxStaticText(ap, wxID_ANY, "Alerts and events, newest first (double click: the details and its command)"), 1,
            wxALIGN_CENTER_VERTICAL);
    show_low_ = new wxCheckBox(ap, ID_LOW, "show low");
    ah->Add(show_low_, 0);
    as->Add(ah, 0, wxEXPAND | wxBOTTOM, 4);
    feed_ = new wxListCtrl(ap, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    const char *fc[] = {"time", "priority", "kind", "title", "text", "went to"};
    const int fw[] = {70, 65, 95, 380, 380, 160};
    for(int i = 0; i < 6; i++) feed_->AppendColumn(fc[i], wxLIST_FORMAT_LEFT, FromDIP(fw[i]));
    as->Add(feed_, 1, wxEXPAND);
    ap->SetSizer(as);
    split->SplitHorizontally(jp, ap, FromDIP(330));
    split->SetMinimumPaneSize(FromDIP(120));
    top->Add(split, 1, wxEXPAND | wxALL, 8);
    root->SetSizer(top);

    CreateStatusBar();
    SetStatusText(W("data folder " + data));
    SetIcons(ott::icon::bundle());

    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { start(); }, ID_START);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { command("stop", ""); }, ID_STOP);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { command("reload", ""); }, ID_RELOAD);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { show_about(); }, ID_ABOUT);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { command("test", "high"); }, ID_TEST);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { job_command("run"); }, ID_RUN);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { job_command("pause"); }, ID_PAUSE);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { job_command("resume"); }, ID_RESUME);
    Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { refill_feed(); }, ID_LOW);
    Bind(wxEVT_TIMER, [this](wxTimerEvent &) { refresh(); }, ID_TIMER);
    jobs_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &e) { show_job_log(U(jobs_->GetItemText(e.GetIndex()))); });
    feed_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &e) { show_event(static_cast<std::size_t>(feed_->GetItemData(e.GetIndex()))); });
    Bind(wxEVT_CLOSE_WINDOW, [this](wxCloseEvent &e) {
      if(tray_ && e.CanVeto() && !quitting_) {   // to the tray; Quit from its menu ends it
        Hide();
        e.Veto();
        return;
      }
      timer_.Stop();
      if(tray_) {
        tray_->RemoveIcon();
        tray_->Destroy();
        tray_ = nullptr;
      }
      e.Skip();
    });
    if(wxTaskBarIcon::IsAvailable()) {
      tray_ = new Tray(this);
      tray_->Bind(wxEVT_TASKBAR_LEFT_DCLICK, [this](wxTaskBarIconEvent &) { show_window(); });
      tray_->Bind(wxEVT_MENU, [this](wxCommandEvent &) { show_window(); }, ID_SHOW);
      tray_->Bind(wxEVT_MENU, [this](wxCommandEvent &) { start(); }, ID_START);
      tray_->Bind(wxEVT_MENU, [this](wxCommandEvent &) { command("stop", ""); }, ID_STOP);
      tray_->Bind(wxEVT_MENU, [this](wxCommandEvent &) { quit(); }, ID_QUIT);
      tray_->Bind(wxEVT_MENU, [this](wxCommandEvent &) { show_about(); }, ID_ABOUT);
      tray_->SetIcon(ott::icon::tray(wxColour(150, 150, 150)), "OTT Monitor");
    }
    refresh();
    timer_.Start(2000);
  }

  bool running() const { return running_; }
  void show_window() {
    Show();
    Raise();
    Iconize(false);
  }
  // About / Legal notices: the version and NOTICE (GPL v3 or later with its section 7 terms; LICENSE has the text)
  void show_about() {
    wxDialog dlg(this, wxID_ANY, "About OTT Monitor", wxDefaultPosition, FromDIP(wxSize(640, 520)), wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto *sz = new wxBoxSizer(wxVERTICAL);
    sz->Add(new wxStaticText(&dlg, wxID_ANY, W(std::string("OTT Monitor ") + OTT_VERSION + ": Open Trading Tools, the process manager's window.\n"
                                                "Free software under the GNU GPL version 3 or later (the LICENSE file), with the terms below.")),
            0, wxALL, 8);
    auto *tc = new wxTextCtrl(&dlg, wxID_ANY, W(OTT_NOTICE_TEXT), wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY);
    tc->SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE)));
    sz->Add(tc, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);
    sz->Add(dlg.CreateButtonSizer(wxOK), 0, wxEXPAND | wxALL, 8);
    dlg.SetSizer(sz);
    dlg.ShowModal();
  }
  void quit() {
    quitting_ = true;
    Close(true);
  }
  void start() {
    if(ott::mgr::manager_running(paths_)) {
      SetStatusText("the manager is already running");
      return;
    }
    const std::string ott = ott_program();
    std::vector<wxString> args = {W(ott), "--data-dir", W(paths_.data), "manager", "start"};
    std::vector<const wchar_t *> argv;
    for(const auto &x : args) argv.push_back(x.wc_str());
    argv.push_back(nullptr);
    long pid = wxExecute(const_cast<wchar_t **>(argv.data()), wxEXEC_ASYNC | wxEXEC_HIDE_CONSOLE);
    SetStatusText(pid ? W("starting the manager (" + ott + " manager start)...") : W("could not run " + ott));
  }
  void command(const std::string &cmd, const std::string &arg) {
    if(!ott::mgr::manager_running(paths_)) {
      SetStatusText("the manager is not running (Start starts it)");
      return;
    }
    std::string err;
    if(!ott::mgr::send_command(paths_, cmd, arg, &err)) SetStatusText(W(err));
    else SetStatusText(W("sent " + cmd + (arg.empty() ? "" : " " + arg)));
  }

private:
  ott::mgr::Paths paths_;
  wxTimer timer_;
  Tray *tray_ = nullptr;
  bool quitting_ = false, running_ = false;
  wxStaticText *state_ = nullptr, *market_ = nullptr, *channels_ = nullptr;
  wxListCtrl *jobs_ = nullptr, *feed_ = nullptr;
  wxCheckBox *show_low_ = nullptr;
  std::vector<json> events_;   // today's events, oldest first (the feed shows them newest first)
  std::string day_;
  std::streamoff offset_ = 0;
  int tray_state_ = -1;

  void job_command(const std::string &cmd) {
    long i = jobs_->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if(i < 0) {
      SetStatusText("select a job first");
      return;
    }
    command(cmd, U(jobs_->GetItemText(i)));
  }

  void refresh() {
    running_ = ott::mgr::manager_running(paths_);
    json s = ott::mgr::read_status(paths_);
    const bool stale = s.contains("updated_utc") && now_s() - s.value("updated_utc", 0LL) > 30;
    std::string head = running_ ? "Manager running (pid " + std::to_string(s.value("pid", 0L)) + ", since " + s.value("started", "?") + " ET)"
                                : "Manager stopped" + (s.contains("updated") ? " (last status " + s.value("updated", "") + " ET)" : std::string());
    if(running_ && stale) head += "  -- the status is over 30 s old";
    int open = s.contains("open_alerts") && s["open_alerts"].is_array() ? static_cast<int>(s["open_alerts"].size()) : 0;
    if(open) head += "  -- " + std::to_string(open) + " problem(s) open";
    state_->SetLabel(W(head));
    if(s.contains("market") && s["market"].is_object()) {
      const json &m = s["market"];
      market_->SetLabel(W("Market " + m.value("day", "") + " " + m.value("time", "") + " ET: " + m.value("session", "") +
                          (m.value("trading_day", false) ? ", a trading day, close " + m.value("close", "") : ", not a trading day") +
                          (m.value("holiday", "").empty() ? "" : " (" + m.value("holiday", "") + ")") + "    events today " +
                          std::to_string(s.value("events_today", 0))));
    } else {
      ott::mgr::MarketTime mt = ott::mgr::market_time(now_s());
      market_->SetLabel(W("Market " + mt.day() + " " + mt.hhmm() + " ET: " + ott::mgr::session_name(mt.session)));
    }
    std::string ch = "Channels:";
    if(s.contains("channels") && s["channels"].is_object())
      for(auto it = s["channels"].begin(); it != s["channels"].end(); ++it)
        ch += "   " + it.key() + " " + (it.value().value("ready", false) ? "ready (" + std::to_string(it.value().value("sent_today", 0)) + " today)"
                                                                       : "off (" + short_why(it.value().value("why", "")) + ")");
    channels_->SetLabel(W(ch));
    fill_jobs(s);
    read_events();
    const int want = !running_ ? 0 : open ? 2 : 1;
    if(want != tray_state_) {
      tray_state_ = want;
      const wxColour dot = want == 0 ? wxColour(150, 150, 150) : want == 2 ? wxColour(210, 50, 40) : wxColour(40, 170, 70);
      if(tray_) tray_->SetIcon(ott::icon::tray(dot), want == 0 ? "OTT Monitor: the manager is stopped" : want == 2 ? "OTT Monitor: a problem is open" : "OTT Monitor: running");
    }
  }

  void fill_jobs(const json &s) {
    long sel = jobs_->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    std::string sel_name = sel >= 0 ? U(jobs_->GetItemText(sel)) : "";
    const json jobs = s.contains("jobs") && s["jobs"].is_array() ? s["jobs"] : json::array();
    if(jobs_->GetItemCount() != static_cast<int>(jobs.size())) jobs_->DeleteAllItems();
    long row = 0;
    for(const auto &j : jobs) {
      std::string state = !j.value("enabled", true) ? "off" : j.value("paused", false) ? "paused" : j.value("running", false) ? "RUNNING" : "idle";
      if(j.value("consecutive_fails", 0) >= 3) state = "FAILING";
      std::vector<std::string> v = {j.value("name", ""), state, j.value("schedule", ""), j.value("last_ok", ""),
                                    j.value("next_run", ""), std::to_string(j.value("runs", 0)), std::to_string(j.value("fails", 0)),
                                    std::to_string(j.value("events", 0)), j.value("error", ""), j.value("what", "")};
      if(row >= jobs_->GetItemCount()) jobs_->InsertItem(row, W(v[0]));
      for(int c = 0; c < 10; c++)
        if(U(jobs_->GetItemText(row, c)) != v[c]) jobs_->SetItem(row, c, W(v[c]));
      jobs_->SetItemTextColour(row, state == "FAILING" ? wxColour(200, 30, 30) : state == "off" || state == "paused" ? wxColour(130, 130, 130)
                                                                                                                      : GetForegroundColour());
      if(v[0] == sel_name) jobs_->SetItemState(row, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
      row++;
    }
  }

  bool visible(const json &e) const {
    if(show_low_->GetValue()) return true;
    const bool sent = e.contains("sent") && e["sent"].is_array() && !e["sent"].empty();
    return sent || ott::mgr::priority_rank(e.value("priority", "normal")) >= 1;
  }

  void add_row(std::size_t idx) {
    const json &e = events_[idx];
    std::string t = e.value("time_et", "");
    if(t.size() >= 19) t = t.substr(11, 8);
    std::string went;
    if(e.contains("sent") && e["sent"].is_array())
      for(const auto &c : e["sent"]) went += (went.empty() ? "" : ", ") + c.get<std::string>();
    if(went.empty()) went = e.value("suppressed", "log only");
    if(e.contains("failed") && e["failed"].is_object() && !e["failed"].empty()) went += " (a channel failed)";
    long r = feed_->InsertItem(0, W(t));
    feed_->SetItem(r, 1, W(e.value("priority", "")));
    feed_->SetItem(r, 2, W(e.value("kind", "")));
    feed_->SetItem(r, 3, W((e.value("recovered", false) ? "recovered: " : "") + e.value("title", "")));
    feed_->SetItem(r, 4, W(e.value("text", "")));
    feed_->SetItem(r, 5, W(went));
    feed_->SetItemData(r, static_cast<long>(idx));
    const int pr = ott::mgr::priority_rank(e.value("priority", "normal"));
    feed_->SetItemTextColour(r, pr >= 3 ? wxColour(200, 30, 30) : pr == 2 ? wxColour(200, 110, 0) : pr == 0 ? wxColour(130, 130, 130)
                                                                                                         : GetForegroundColour());
  }

  void refill_feed() {
    feed_->Freeze();
    feed_->DeleteAllItems();
    for(std::size_t i = 0; i < events_.size(); i++)
      if(visible(events_[i])) add_row(i);
    feed_->Thaw();
  }

  void read_events() {
    const std::string day = ott::mgr::market_time(now_s()).day();
    if(day != day_) {
      day_ = day;
      offset_ = 0;
      events_.clear();
      feed_->DeleteAllItems();
    }
    std::ifstream f(fs::u8path(paths_.events_day(day_)), std::ios::binary);
    if(!f) return;
    f.seekg(offset_);
    std::string line;
    bool added = false;
    while(std::getline(f, line)) {
      if(f.eof()) break;   // a line still being written
      offset_ = f.tellg();
      json j = json::parse(line, nullptr, false);
      if(j.is_discarded() || !j.is_object()) continue;
      events_.push_back(j);
      if(visible(j)) {
        if(!added) feed_->Freeze();
        added = true;
        add_row(events_.size() - 1);
      }
    }
    if(added) feed_->Thaw();
    while(feed_->GetItemCount() > 1000) feed_->DeleteItem(feed_->GetItemCount() - 1);
  }

  void show_event(std::size_t idx) {
    if(idx >= events_.size()) return;
    const json &e = events_[idx];
    std::string link = e.value("link", "");
    std::string body = e.value("title", "") + "\n\n" + e.value("text", "") + "\n\nkind " + e.value("kind", "") + ", priority " +
                       e.value("priority", "") + ", " + e.value("time_et", "") + " ET, from the job " + e.value("job", "") +
                       "\nkey " + e.value("key", "") + "\n" + (link.empty() ? "" : "\ncommand / link: " + link + "\n") +
                       "\nwhere it went: " + (e.contains("sent") ? e["sent"].dump() : "[]") +
                       (e.contains("suppressed") ? "  (held back: " + e.value("suppressed", "") + ")" : "") +
                       (e.contains("failed") ? "\nfailed: " + e["failed"].dump() : "");
    if(!link.empty() && wxTheClipboard->Open()) {
      wxTheClipboard->SetData(new wxTextDataObject(W(link)));
      wxTheClipboard->Close();
      body += "\n\n(the command / link is on the clipboard)";
    }
    wxMessageBox(W(body), "OTT event", wxOK | wxICON_INFORMATION, this);
  }

  void show_job_log(const std::string &job) {
    std::ifstream f(fs::u8path(paths_.job_log(job)), std::ios::binary);
    std::string text;
    if(f) {
      f.seekg(0, std::ios::end);
      std::streamoff size = f.tellg();
      std::streamoff from = size > 30000 ? size - 30000 : 0;
      f.seekg(from);
      text.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
      if(from > 0) text = "...\n" + text;
    } else {
      text = "no log yet (" + paths_.job_log(job) + ")";
    }
    wxDialog dlg(this, wxID_ANY, W("Job log: " + job), wxDefaultPosition, FromDIP(wxSize(900, 600)),
                 wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER);
    auto *sz = new wxBoxSizer(wxVERTICAL);
    auto *tc = new wxTextCtrl(&dlg, wxID_ANY, W(text), wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxTE_DONTWRAP);
    tc->SetFont(wxFont(wxFontInfo(9).Family(wxFONTFAMILY_TELETYPE)));
    tc->ShowPosition(tc->GetLastPosition());
    sz->Add(tc, 1, wxEXPAND | wxALL, 8);
    sz->Add(dlg.CreateButtonSizer(wxOK), 0, wxEXPAND | wxALL, 8);
    dlg.SetSizer(sz);
    dlg.ShowModal();
  }
};

wxMenu *Tray::CreatePopupMenu() {
  auto *m = new wxMenu;
  m->Append(ID_SHOW, "Show the monitor");
  if(frame_->running()) m->Append(ID_STOP, "Stop the manager");
  else m->Append(ID_START, "Start the manager");
  m->AppendSeparator();
  m->Append(ID_ABOUT, "About / Legal notices");
  m->Append(ID_QUIT, "Quit the monitor (the manager keeps running)");
  return m;
}

// --icons=DIR (the tests): the window's icons and the tray's three states as PNGs, then exit
bool write_icons(const std::string &dir) {
  bool ok = true;
  for(int n : {16, 20, 22, 24, 32, 40, 48, 64, 96, 128, 256})
    ok = ott::icon::image(n).SaveFile(W(dir + "/window-" + std::to_string(n) + ".png"), wxBITMAP_TYPE_PNG) && ok;
  const struct {
    const char *name;
    wxColour c;
  } st[] = {{"stopped", wxColour(150, 150, 150)}, {"running", wxColour(40, 170, 70)}, {"problem", wxColour(210, 50, 40)}};
  for(const auto &s : st)
    for(int n : {16, 22, 24, 32, 48})
      ok = ott::icon::badged(n, s.c).SaveFile(W(dir + "/tray-" + s.name + "-" + std::to_string(n) + ".png"), wxBITMAP_TYPE_PNG) && ok;
  std::fprintf(stderr, "%s %s\n", ok ? "icons written:" : "cannot write the icons to", dir.c_str());
  std::fflush(nullptr);
  std::_Exit(ok ? 0 : 1);
}

class MonitorApp : public wxApp {
public:
  bool OnInit() override {
    std::string dir, snapshot;
    for(int i = 1; i < argc; i++) {
      std::string a = U(argv[i]);
      if(a == "--data-dir" && i + 1 < argc) dir = U(argv[++i]);
      else if(a.rfind("--data-dir=", 0) == 0) dir = a.substr(11);
      else if(a.rfind("--snapshot=", 0) == 0) snapshot = a.substr(11);
      else if(a.rfind("--icons=", 0) == 0) return write_icons(a.substr(8));
      else if(a == "--help" || a == "-h") {
        wxMessageBox("ott_monitor [--data-dir DIR]: the OTT process manager's window (docs/manager.md)", "OTT Monitor");
        return false;
      }
    }
    const std::string data = ott::resolve_data_dir(dir);
    auto *f = new MonitorFrame(data);
    f->Show();
    if(!snapshot.empty()) {   // the tests and the docs: the window as a PNG after it has read its files, then exit
      wxInitAllImageHandlers();
      auto *t = new wxTimer(f);
      f->Bind(wxEVT_TIMER, [f, t, snapshot = snapshot](wxTimerEvent &ev) {
        if(ev.GetTimer().GetId() != t->GetId()) {
          ev.Skip();
          return;
        }
        t->Stop();
        f->Raise();
        wxYield();
        bool ok = false;
#if defined(__WXGTK__) && defined(OTT_HAVE_GTK3)
        if(GdkWindow *gw = f->GetHandle() ? gtk_widget_get_window(f->GetHandle()) : nullptr) {
          const wxSize cs = f->GetSize();
          if(GdkPixbuf *pb = gdk_pixbuf_get_from_window(gw, 0, 0, cs.x, cs.y)) {
            ok = gdk_pixbuf_save(pb, snapshot.c_str(), "png", nullptr, nullptr) != 0;
            g_object_unref(pb);
          }
        }
#endif
        if(!ok) {
          wxRect r = f->GetScreenRect();
          wxScreenDC sdc;
          wxBitmap bmp(r.width, r.height);
          {
            wxMemoryDC m(bmp);
            m.Blit(0, 0, r.width, r.height, &sdc, r.x, r.y);
          }
          ok = bmp.SaveFile(W(snapshot), wxBITMAP_TYPE_PNG);
        }
        std::fprintf(stderr, "%s %s\n", ok ? "snapshot written:" : "cannot write", snapshot.c_str());
        std::fflush(nullptr);
        std::_Exit(ok ? 0 : 1);
      });
      t->StartOnce(3000);
    }
    return true;
  }
};

}  // namespace

wxIMPLEMENT_APP(MonitorApp);
