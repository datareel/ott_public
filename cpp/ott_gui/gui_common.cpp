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
// See gui_common.h. PayoffPanel, the list helpers and the number helpers are ooa_prod's (cpp/src/gui/gui_common.cpp
// at a0f84dc); the options, the snapshot (ott_monitor's) and the command runner are OTT's.
// ----------------------------------------------------------- //
#include "gui_common.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <cctype>
#include <fstream>
#include <sstream>
#include <thread>

#include <wx/dcbuffer.h>

#if defined(__WXGTK__) && defined(OTT_HAVE_GTK3)
#include <gtk/gtk.h>   // the snapshot of the window's own pixels (a screen copy is black under Wayland)
#endif

#include "ott_icon.h"
#include "ott_notice.h"
#include "platform.h"
#include "view_common.h"

namespace ottgui {

using namespace osamon;

bool WindowOptions::Parse(int argc, char **argv, const char *program, const char *description, int &exit_code) {
  for(int i = 1; i < argc; i++) {
    std::string a = argv[i], v;
    std::size_t eq = a.find('=');
    if(eq != std::string::npos) {
      v = a.substr(eq + 1);
      a.erase(eq);
    } else if((a == "--data-dir" || a == "--symbol" || a == "--source" || a == "--answers" || a == "--legs" || a == "--day" || a == "--account" || a == "--page" || a == "--snapshot") && i + 1 < argc) {
      v = argv[++i];
    }
    if(a == "--data-dir") data_dir = v;
    else if(a == "--symbol") symbol = v;
    else if(a == "--source") source = v;
    else if(a == "--answers") answers = v;
    else if(a == "--legs") legs = v;
    else if(a == "--day") day = v;
    else if(a == "--account") account = v;
    else if(a == "--page") page = v;
    else if(a == "--snapshot") snapshot = v;
    else if(a == "--snapshot-delay") snapshot_delay_ms = std::atoi(v.c_str());
    else if(a == "--help" || a == "-h" || a == "-?" || a == "--version") {
      std::cout << description << "\nUsage: " << program
                << " [--data-dir=DIR] [--symbol=T] [--source=NAME] [--legs=LEGS] [--day=YYYY-MM-DD] [--account=A] [--page=NAME] [--snapshot=FILE.png]\n"
                   "  --data-dir=DIR    the OTT data folder (default $OTT_DATA, else ~/ott_data)\n"
                   "  --symbol=T        the symbol to show first\n"
                   "  --source=NAME     the data source to ask first (store: the quote store, offline)\n"
                   "  --legs=LEGS       an option combo to start with: BTO:OCC*1|STO:OCC*1 (the ticket, the chain)\n"
                   "  --day=YYYY-MM-DD  the day to show first (the replay, the journal)\n"
                   "  --account=A       the ticket's account: virtual, or BROKER:paper / BROKER:live (ott broker)\n"
                   "  --page=NAME       the page to show first (the alerts: feed, prices, rules; the scoreboard: compare)\n"
                   "  --answers=DIR     read the command line's answers from DIR/<command>.json (the tests)\n"
                   "  --snapshot=FILE   write the window to a PNG once it has its data, then exit\n"
                   "Not financial advice: for data analysis only (see NOTICE).\n";
      exit_code = 0;
      return false;
    } else {
      std::cerr << "ERROR - Unknown argument " << argv[i] << "\n";
      exit_code = 1;
      return false;
    }
  }
  return true;
}

void SetOttIcons(wxTopLevelWindow *win) { win->SetIcons(ott::icon::bundle()); }

void ArmSnapshot(wxFrame *frame, const std::string &file, int delay_ms, std::function<bool()> ready) {
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxInitAllImageHandlers();
  wxTimer *t = new wxTimer(frame);
  const wxLongLong started = wxGetLocalTimeMillis();
  frame->Bind(wxEVT_TIMER, [=](wxTimerEvent &ev) {
    if(ev.GetTimer().GetId() != t->GetId()) {
      ev.Skip();
      return;
    }
    const wxLongLong waited = wxGetLocalTimeMillis() - started;
    if(waited < delay_ms || (!ready() && waited < 60000)) return;
    t->Stop();
    frame->Raise();
    wxYield();
    bool ok = false;
#if defined(__WXGTK__) && defined(OTT_HAVE_GTK3)
    if(GdkWindow *gw = frame->GetHandle() ? gtk_widget_get_window(frame->GetHandle()) : nullptr) {
      if(GdkPixbuf *pb = gdk_pixbuf_get_from_window(gw, 0, 0, gdk_window_get_width(gw), gdk_window_get_height(gw))) {
        ok = gdk_pixbuf_save(pb, file.c_str(), "png", nullptr, nullptr) != 0;
        g_object_unref(pb);
      }
    }
#endif
    if(!ok) {
      wxRect r = frame->GetScreenRect();
      wxScreenDC sdc;
      wxBitmap bmp(r.width, r.height);
      {
        wxMemoryDC m(bmp);
        m.Blit(0, 0, r.width, r.height, &sdc, r.x, r.y);
      }
      ok = bmp.SaveFile(wxString::FromUTF8(file), wxBITMAP_TYPE_PNG);
    }
    std::fprintf(stderr, "%s %s\n", ok ? "snapshot written:" : "cannot write", file.c_str());
    std::fflush(nullptr);
    std::_Exit(ok ? 0 : 1);
  });
  t->Start(250);
}

std::string OttProgram() {
  namespace fs = std::filesystem;
  const std::string self = ott::platform::self_path();
  if(self.empty()) return ott::platform::find_program("ott");
  const fs::path dir = fs::u8path(self).parent_path();
  for(const char *n : {"ott", "ott.exe"}) {
    std::error_code ec;
    fs::path p = dir / n;
    if(fs::exists(p, ec)) return p.u8string();
  }
  return ott::platform::find_program("ott");
}

namespace {
std::string g_answers;   // --answers=DIR
}

void SetAnswersDir(const std::string &dir) { g_answers = dir; }

// The command's words: scan sip NVDA --json -> scan_sip; order buy SPY 5 --preview -> order_buy; positions -> positions
std::string AnswerKey(const std::vector<std::string> &args) {
  std::string key;
  for(std::size_t i = 0; i < args.size() && i < 2; i++) {
    const std::string &a = args[i];
    if(a.empty() || a[0] == '-') break;
    bool word = std::all_of(a.begin(), a.end(), [](unsigned char c) { return std::islower(c) || c == '-'; });
    if(!word) break;
    key += (key.empty() ? "" : "_") + a;
  }
  return key;
}

bool OpenWindow(const std::string &program, const std::vector<std::string> &args, std::string *error) {
  namespace fs = std::filesystem;
  const std::string self = ott::platform::self_path();
  fs::path dir = self.empty() ? fs::path(".") : fs::u8path(self).parent_path();
  std::error_code ec;
  fs::path exe = dir / program;
  if(!fs::exists(exe, ec)) exe = dir / (program + ".exe");
  if(!fs::exists(exe, ec)) {
    if(error) *error = program + " is not next to this window (" + dir.u8string() + ")";
    return false;
  }
  fs::path logs = fs::u8path(ott::platform::home_dir()) / ".cache" / "ott_launcher";
  fs::create_directories(logs, ec);
  std::vector<std::string> argv = {exe.u8string()};
  argv.insert(argv.end(), args.begin(), args.end());
  long pid = 0;
  return ott::platform::spawn_detached(argv, (logs / (program + ".log")).u8string(), &pid, error);
}

OttResult RunOtt(const std::vector<std::string> &args, const std::string &data_dir, int timeout_s) {
  OttResult r;
  if(!g_answers.empty()) {   // the tests: the answer from a file
    const std::string key = AnswerKey(args);
    std::ifstream f(std::filesystem::u8path(g_answers) / (key + ".json"), std::ios::binary);
    if(!f) {
      r.error = "no answer file " + key + ".json in " + g_answers;
      return r;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    r.out = ss.str();
    r.json = ojson::parse(r.out, nullptr, false);
    if(r.json.is_discarded()) {
      r.json = ojson();
      r.error = key + ".json is not JSON";
      return r;
    }
    r.ok = true;
    r.exit_code = 0;
    return r;
  }
  const std::string prog = OttProgram();
  if(prog.empty()) {
    r.error = "the ott program is not next to this window (cpp/bin) or on the PATH";
    return r;
  }
  std::vector<std::string> argv = {prog};
  if(!data_dir.empty()) {
    argv.push_back("--data-dir");
    argv.push_back(data_dir);
  }
  argv.insert(argv.end(), args.begin(), args.end());
  ott::platform::ProgramResult pr = ott::platform::run_program(argv, "", timeout_s);
  if(!pr.started) {
    r.error = pr.error.empty() ? "ott could not run" : pr.error;
    return r;
  }
  r.exit_code = pr.exit_code;
  r.out = pr.out;
  r.err = pr.err;
  if(pr.timed_out) r.error = "ott took longer than " + std::to_string(timeout_s) + " s";
  r.ok = pr.exit_code == 0 && !pr.timed_out;
  r.json = ojson::parse(pr.out, nullptr, false);
  if(r.json.is_discarded()) r.json = ojson();
  if(!r.ok && r.error.empty()) {
    std::string e = pr.err.empty() ? pr.out : pr.err;
    while(!e.empty() && (e.back() == '\n' || e.back() == '\r')) e.pop_back();
    r.error = e.empty() ? "ott ended with code " + std::to_string(pr.exit_code) : e;
  }
  return r;
}

void OttCommand::Run(const std::vector<std::string> &args, std::function<void(const OttResult &)> done, int timeout_s) {
  *busy_ = true;
  std::shared_ptr<bool> alive = alive_, busy = busy_;
  const std::string dir = data_dir_;
  std::thread([args, done, timeout_s, alive, busy, dir]() {
    OttResult r = RunOtt(args, dir, timeout_s);
    if(!wxTheApp) return;
    wxTheApp->CallAfter([r, done, alive, busy]() {
      *busy = false;
      if(*alive) done(r);
    });
  }).detach();
}

void OttCommand::Cancel() {
  *alive_ = false;
  alive_ = std::make_shared<bool>(true);   // a later Run starts fresh
  *busy_ = false;
  busy_ = std::make_shared<bool>(false);
}

// ---- the windows' frame ----

void InitWindowApp(const char *program, const WindowOptions &opt) {
  if(!opt.answers.empty()) SetAnswersDir(opt.answers);
  wxTheApp->SetAppName(program);   // its WM_CLASS / app id: the desktop entry <program>.desktop matches it
  pal.Load();
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxInitAllImageHandlers();
}

OttFrame::OttFrame(const WindowOptions &opt, const std::string &title)
    : wxFrame(nullptr, wxID_ANY, wxString::FromUTF8(title)), opt_(opt), cmd_(opt.data_dir) {
  SetOttIcons(this);
  root_ = new wxPanel(this);
  root_->SetBackgroundColour(pal.bg);
  bar_ = new wxBoxSizer(wxHORIZONTAL);
  body_ = new wxPanel(root_);
  body_->SetBackgroundColour(pal.bg);
  Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent &e) {
    if(e.GetKeyCode() == WXK_F1) About();
    else e.Skip();
  });
}

wxTextCtrl *OttFrame::SymbolBox(const std::string &initial, std::function<void()> on_enter, int width) {
  Label("Symbol");
  symbol_ = new wxTextCtrl(root_, wxID_ANY, wxString::FromUTF8(initial), wxDefaultPosition, wxSize(width, -1), wxTE_PROCESS_ENTER);
  symbol_->SetHint("NVDA, BTC-USD");
  symbol_->Bind(wxEVT_TEXT_ENTER, [on_enter](wxCommandEvent &) { on_enter(); });
  bar_->Add(symbol_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  return symbol_;
}

wxButton *OttFrame::Button(const char *label, const char *tip, std::function<void()> fn) {
  wxButton *b = new wxButton(root_, wxID_ANY, label);
  if(tip && *tip) b->SetToolTip(tip);
  b->Bind(wxEVT_BUTTON, [fn](wxCommandEvent &) { fn(); });
  bar_->Add(b, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
  return b;
}

wxChoice *OttFrame::Choice(const std::vector<std::string> &items, int selected, std::function<void()> on_change) {
  wxArrayString a;
  for(const auto &x : items) a.Add(wxString::FromUTF8(x));
  wxChoice *c = new wxChoice(root_, wxID_ANY, wxDefaultPosition, wxDefaultSize, a);
  c->SetSelection(selected);
  c->Bind(wxEVT_CHOICE, [on_change](wxCommandEvent &) { on_change(); });
  bar_->Add(c, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  return c;
}

wxCheckBox *OttFrame::Check(const char *label, bool on, std::function<void()> on_change) {
  wxCheckBox *c = new wxCheckBox(root_, wxID_ANY, label);
  c->SetValue(on);
  c->SetForegroundColour(pal.text);
  c->Bind(wxEVT_CHECKBOX, [on_change](wxCommandEvent &) { on_change(); });
  bar_->Add(c, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
  return c;
}

void OttFrame::Label(const char *text) {
  wxStaticText *t = new wxStaticText(root_, wxID_ANY, text);
  t->SetForegroundColour(pal.text2);
  bar_->Add(t, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 4);
}

void OttFrame::Finish(wxSizer *body_sizer, const wxSize &want) {
  wxButton *about = new wxButton(root_, wxID_ANY, "About");
  about->SetToolTip("The version, the license and the notices (F1)");
  about->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { About(); });
  bar_->AddStretchSpacer(1);
  bar_->Add(about, 0, wxALIGN_CENTER_VERTICAL);
  body_->SetSizer(body_sizer);
  status_ = new wxStaticText(root_, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxST_ELLIPSIZE_END);
  status_->SetForegroundColour(pal.text2);
  wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
  top->Add(bar_, 0, wxEXPAND | wxALL, 8);
  top->Add(body_, 1, wxEXPAND | wxLEFT | wxRIGHT, 8);
  top->Add(status_, 0, wxEXPAND | wxALL, 8);
  root_->SetSizer(top);
  wxBoxSizer *outer = new wxBoxSizer(wxVERTICAL);
  outer->Add(root_, 1, wxEXPAND);
  SetSizer(outer);
  OpenSize(this, want);
  if(!opt_.snapshot.empty())   // armed once the frame is shown (RunWindow shows it after the constructor)
    CallAfter([this] { ArmSnapshot(this, opt_.snapshot, opt_.snapshot_delay_ms, [this] { return ready_ && !cmd_.Busy(); }); });
}

void OttFrame::Say(const std::string &text, bool error) {
  if(!status_) return;
  status_->SetForegroundColour(error ? pal.down : pal.text2);
  status_->SetLabel(wxString::FromUTF8(text));
  status_->SetToolTip(wxString::FromUTF8(text));
}

std::string OttFrame::Symbol() const {
  if(!symbol_) return opt_.symbol;
  std::string s = symbol_->GetValue().ToStdString(wxConvUTF8), out;
  for(char c : s)
    if(!std::isspace(static_cast<unsigned char>(c))) out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return out;
}

void OttFrame::About() {
#ifndef OTT_VERSION
#define OTT_VERSION "dev"
#endif
  Tell(this, "About " + GetTitle(),
       wxString::FromUTF8(std::string(wxTheApp->GetAppName().ToStdString(wxConvUTF8)) + " " + OTT_VERSION +
                          " (Open Trading Tools)\n\nNot financial advice: for data analysis only. Every number in this "
                          "window comes from the ott command line (ott ... --json).\n\n" + OTT_NOTICE_TEXT));
}

CardsPanel::CardsPanel(wxWindow *parent, int height) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(-1, height)) {
  SetMinSize(wxSize(200, height));
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  Bind(wxEVT_PAINT, &CardsPanel::OnPaint, this);
  Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(); e.Skip(); });
}

void CardsPanel::SetCards(std::vector<CardInfo> cards) {
  cards_ = std::move(cards);
  Refresh();
}

void CardsPanel::OnPaint(wxPaintEvent &) {
  wxAutoBufferedPaintDC dc(this);
  const wxSize sz = GetClientSize();
  dc.SetBackground(wxBrush(GetParent()->GetBackgroundColour()));
  dc.Clear();
  if(cards_.empty()) return;
  const int gap = 8, n = (int)cards_.size();
  const int w = (sz.x - gap * (n - 1)) / n;
  for(int i = 0; i < n; i++) {
    const CardInfo &c = cards_[i];
    Card(dc, i * (w + gap), 0, w, sz.y - 1, c.label, c.value, c.colour.IsOk() ? c.colour : pal.text, c.lines, pal.border);
  }
}

// ---- ooa_prod's (cpp/src/gui/gui_common.cpp) ----

PayoffPanel::PayoffPanel(wxWindow *parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(360, 180)) {
  SetBackgroundStyle(wxBG_STYLE_PAINT);
  Bind(wxEVT_PAINT, &PayoffPanel::OnPaint, this);
}

void PayoffPanel::SetCurve(std::vector<std::pair<double, double>> curve, double spot, const std::string &title) {
  curve_ = std::move(curve);
  spot_ = spot;
  title_ = title;
  Refresh();
}

void PayoffPanel::OnPaint(wxPaintEvent &) {
  wxAutoBufferedPaintDC dc(this);
  wxSize sz = GetClientSize();
  dc.SetBackground(wxBrush(pal.surface));
  dc.Clear();
  wxFont f = UiFont(8.5), fb = UiFont(9, true);
  Text(dc, title_.empty() ? "Payoff at expiry" : title_, 8, 4, pal.text, fb);
  if(curve_.size() < 2) {
    Text(dc, "Preview an order (or hold positions) to see its payoff", 8, sz.y / 2, pal.muted, f);
    return;
  }
  const int L = 62, R = 10, T = 24, B = 22;
  double x0 = curve_.front().first, x1 = curve_.back().first, y0 = 0, y1 = 0;
  for(auto &p : curve_) {
    y0 = std::min(y0, p.second);
    y1 = std::max(y1, p.second);
  }
  if(y1 - y0 < 1e-9) y1 = y0 + 1;
  double pad = (y1 - y0) * 0.08;
  y0 -= pad;
  y1 += pad;
  auto X = [&](double v) { return L + (int)std::lround((v - x0) / (x1 - x0) * (sz.x - L - R)); };
  auto Y = [&](double v) { return T + (int)std::lround((y1 - v) / (y1 - y0) * (sz.y - T - B)); };
  dc.SetPen(wxPen(pal.grid, 1));
  dc.DrawLine(L, Y(0), sz.x - R, Y(0));
  Text(dc, "0", L - 14, Y(0) - 7, pal.muted, f);
  Text(dc, Money(y1 - pad), 2, T - 6, pal.muted, f);
  Text(dc, Money(y0 + pad), 2, sz.y - B - 8, pal.muted, f);
  Text(dc, Num(x0), L, sz.y - B + 4, pal.muted, f);
  std::string hi = Num(x1);
  Text(dc, hi, sz.x - R - TextWidth(dc, hi, f), sz.y - B + 4, pal.muted, f);
  if(spot_ > x0 && spot_ < x1) {
    dc.SetPen(wxPen(pal.accent, 1, wxPENSTYLE_SHORT_DASH));
    dc.DrawLine(X(spot_), T, X(spot_), sz.y - B);
    Text(dc, "spot " + Num(spot_), X(spot_) + 4, T, pal.accent, f);
  }
  for(std::size_t i = 1; i < curve_.size(); i++) {
    double a = curve_[i - 1].second, b = curve_[i].second;
    dc.SetPen(wxPen((a + b) / 2 >= 0 ? pal.up : pal.down, 2));
    dc.DrawLine(X(curve_[i - 1].first), Y(a), X(curve_[i].first), Y(b));
  }
}

void ListColumns(wxListCtrl *l, const std::vector<std::pair<std::string, int>> &cols) {
  for(std::size_t i = 0; i < cols.size(); i++) {
    // The first column and any named with a leading '<' are left aligned (text); the rest right aligned (numbers)
    bool left = i == 0 || (!cols[i].first.empty() && cols[i].first[0] == '<');
    std::string name = !cols[i].first.empty() && cols[i].first[0] == '<' ? cols[i].first.substr(1) : cols[i].first;
    l->InsertColumn(i, wxString::FromUTF8(name), left ? wxLIST_FORMAT_LEFT : wxLIST_FORMAT_RIGHT, cols[i].second);
  }
}

long ListSelected(wxListCtrl *l) { return l->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED); }

void ListFill(wxListCtrl *l, const std::vector<std::vector<std::string>> &rows) {
  long sel = ListSelected(l);
  wxString key = sel >= 0 ? l->GetItemText(sel) : wxString();
  l->Freeze();
  if((long)rows.size() != l->GetItemCount()) {
    l->DeleteAllItems();
    for(std::size_t i = 0; i < rows.size(); i++) l->InsertItem(i, "");
  }
  for(std::size_t i = 0; i < rows.size(); i++)
    for(std::size_t c = 0; c < rows[i].size() && (int)c < l->GetColumnCount(); c++)
      if(l->GetItemText(i, c) != wxString::FromUTF8(rows[i][c])) l->SetItem(i, c, wxString::FromUTF8(rows[i][c]));
  if(!key.empty())
    for(std::size_t i = 0; i < rows.size(); i++)
      if(!rows[i].empty() && wxString::FromUTF8(rows[i][0]) == key) {
        l->SetItemState(i, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
        break;
      }
  l->Thaw();
}

std::string Num(double v, int decimals) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%.*f", decimals, v);
  std::string s = buf, out;
  std::size_t dot = s.find('.');
  std::size_t end = dot == std::string::npos ? s.size() : dot;
  std::size_t start = (s[0] == '-') ? 1 : 0;
  for(std::size_t i = 0; i < s.size(); i++) {
    out += s[i];
    if(i >= start && i + 1 < end && (end - i - 1) % 3 == 0) out += ',';
  }
  return out;
}

double JD(const ojson &j, const char *k, double d) {
  return j.is_object() && j.contains(k) && j[k].is_number() ? j[k].get<double>() : d;
}

const ojson &JA(const ojson &j, const char *k) {
  static const ojson empty = ojson::array();
  if(j.is_object()) {
    auto it = j.find(k);
    if(it != j.end() && it->is_array()) return *it;
  }
  return empty;
}

const ojson &JV(const ojson &j, const char *k) {
  static const ojson none;
  if(j.is_object()) {
    auto it = j.find(k);
    if(it != j.end()) return *it;
  }
  return none;
}

double JN(const ojson &j, const char *k, double d) {
  if(!j.is_object() || !j.contains(k)) return d;
  const ojson &v = j[k];
  if(v.is_number()) return v.get<double>();
  if(v.is_string()) {
    const std::string t = v.get<std::string>();
    char *end = nullptr;
    double x = std::strtod(t.c_str(), &end);
    return end != t.c_str() ? x : d;
  }
  return d;
}

std::vector<std::string> RecentDays(int n) {
  std::vector<std::string> out;
  for(int i = 0; i < n; i++) out.push_back((wxDateTime::Today() - wxDateSpan::Days(i)).FormatISODate().ToStdString());
  return out;
}

std::string JS(const ojson &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return "";
  return j[k].is_string() ? j[k].get<std::string>() : j[k].dump();
}

std::string JMoney(const ojson &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || !j[k].is_number()) return "-";
  return Num(j[k].get<double>());
}

}  // namespace ottgui
