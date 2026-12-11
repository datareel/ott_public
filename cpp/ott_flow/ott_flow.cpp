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
// ott_flow: the trader flow (docs/windows.md; OSA's and OCA's trader_flow). One lane per symbol over a day, from
// `ott journal DAY --json`: each order (a ring), fill (a triangle: up for a buy, down for a sell), refusal (a red
// cross) and cancel or expiry (a grey cross) at its time, and a band while a position is held with its size. The
// replay slider (or Play) walks the day: the lanes and the event log show only what had happened by then.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/listctrl.h>
#include <wx/slider.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

struct Ev {
  double min = 0;            // minutes after midnight (Eastern)
  std::string time, kind;    // kind: order, fill, rejected, cancelled, expired, other
  std::string symbol, text;
  bool buy = true;
  double position = NAN;     // after a fill
};

double Minutes(const std::string &t) {
  if(t.size() < 16) return 0;
  return std::atoi(t.substr(11, 2).c_str()) * 60 + std::atoi(t.substr(14, 2).c_str()) + (t.size() >= 19 ? std::atoi(t.substr(17, 2).c_str()) / 60.0 : 0);
}

std::string Clock(double m) {
  int h = (int)(m / 60), mm = (int)std::fmod(m, 60);
  return Fmt("%02.0f", (double)h) + ":" + Fmt("%02.0f", (double)mm);
}

class LanesPanel : public wxPanel {
public:
  explicit LanesPanel(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(800, 300)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent &) { Paint(); });
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
      Refresh();
      e.Skip();
    });
  }
  void Set(const std::vector<std::string> &lanes, const std::vector<Ev> *events, double t0, double t1) {
    lanes_ = lanes;
    ev_ = events;
    t0_ = t0;
    t1_ = t1;
    Refresh();
  }
  void Cursor(double t) {
    cursor_ = t;
    Refresh();
  }

private:
  void Paint() {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    const wxSize sz = GetClientSize();
    const wxFont f = UiFont(8.5), fb = UiFont(9, true);
    if(lanes_.empty() || !ev_) {
      Text(dc, "No journal entries on this day", 12, 12, pal.muted, f);
      return;
    }
    const int labelW = 170, x0 = labelW + 8, w = sz.x - x0 - 16, top = 24;
    const int lh = std::max(26, std::min(54, (sz.y - top - 8) / (int)lanes_.size()));
    auto px = [&](double m) { return x0 + (int)((m - t0_) / std::max(1.0, t1_ - t0_) * w); };
    // the hours
    dc.SetPen(wxPen(pal.grid));
    for(int h = (int)std::ceil(t0_ / 60); h * 60 <= t1_; h++) {
      const int x = px(h * 60.0);
      dc.DrawLine(x, top - 4, x, top + lh * (int)lanes_.size());
      Text(dc, Fmt("%02.0f", (double)h) + ":00", x - 14, 4, pal.muted, f);
    }
    if(t0_ <= 570 && t1_ >= 960) {   // the regular session
      dc.SetPen(wxPen(pal.border, 1, wxPENSTYLE_SHORT_DASH));
      for(double m : {570.0, 960.0}) dc.DrawLine(px(m), top - 4, px(m), top + lh * (int)lanes_.size());
    }
    std::map<std::string, int> row;
    for(std::size_t i = 0; i < lanes_.size(); i++) {
      row[lanes_[i]] = (int)i;
      const int y = top + (int)i * lh;
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(i % 2 ? pal.surface : pal.surface2));
      dc.DrawRectangle(0, y, sz.x, lh);
      Text(dc, osamon::Fit(dc, lanes_[i], labelW - 8, fb), 8, y + lh / 2 - 8, pal.text, fb);
    }
    // the held bands: from each fill to the next fill of the symbol (or the cursor)
    std::map<std::string, std::pair<double, double>> held;   // symbol -> (since, position)
    auto band = [&](const std::string &sym, double a, double b, double pos) {
      if(std::fabs(pos) < 1e-12 || b <= a) return;
      const int y = top + row[sym] * lh;
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(pos > 0 ? wxColour(pal.up.Red(), pal.up.Green(), pal.up.Blue(), 50) : wxColour(pal.down.Red(), pal.down.Green(), pal.down.Blue(), 50)));
      dc.DrawRectangle(px(a), y + 4, std::max(2, px(b) - px(a)), lh - 8);
      if(px(b) - px(a) > 50) Text(dc, Fmt("%.8g", pos), px(a) + 4, y + 5, pal.text2, f);
    };
    for(const Ev &e : *ev_) {
      if(e.min > cursor_) break;
      if(e.kind == "fill" && !std::isnan(e.position)) {
        auto it = held.find(e.symbol);
        if(it != held.end()) band(e.symbol, it->second.first, e.min, it->second.second);
        held[e.symbol] = {e.min, e.position};
      }
    }
    for(const auto &kv : held) band(kv.first, kv.second.first, std::min(cursor_, t1_), kv.second.second);
    // the events
    for(const Ev &e : *ev_) {
      if(e.min > cursor_) break;
      const int x = px(e.min), y = top + row[e.symbol] * lh + lh / 2;
      if(e.kind == "fill") {
        dc.SetPen(wxPen(pal.surface));
        dc.SetBrush(wxBrush(e.buy ? pal.up : pal.down));
        wxPoint up[3] = {wxPoint(x, y - 8), wxPoint(x - 7, y + 6), wxPoint(x + 7, y + 6)};
        wxPoint dn[3] = {wxPoint(x, y + 8), wxPoint(x - 7, y - 6), wxPoint(x + 7, y - 6)};
        dc.DrawPolygon(3, e.buy ? up : dn);
      } else if(e.kind == "order") {
        dc.SetPen(wxPen(pal.accent, 2));
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawCircle(x, y, 6);
      } else if(e.kind == "rejected" || e.kind == "cancelled" || e.kind == "expired") {
        dc.SetPen(wxPen(e.kind == "rejected" ? pal.down : pal.muted, 2));
        dc.DrawLine(x - 5, y - 5, x + 5, y + 5);
        dc.DrawLine(x - 5, y + 5, x + 5, y - 5);
      }
    }
    if(cursor_ < t1_) {
      dc.SetPen(wxPen(pal.warn, 2));
      dc.DrawLine(px(cursor_), top - 6, px(cursor_), top + lh * (int)lanes_.size());
      Text(dc, Clock(cursor_), px(cursor_) + 4, top + lh * (int)lanes_.size() + 2, pal.warn, fb);
    }
  }

  std::vector<std::string> lanes_;
  const std::vector<Ev> *ev_ = nullptr;
  double t0_ = 570, t1_ = 960, cursor_ = 1e9;
};

class FlowFrame : public OttFrame {
public:
  explicit FlowFrame(const WindowOptions &o) : OttFrame(o, "OTT Trader Flow") {
    Label("Day");
    day_ = Choice({"-"}, 0, [this] { Build(); });
    Button("Refresh", "Read the journal again", [this] { Load(); });
    play_ = Button("Play", "Replay the day from the start", [this] { Play(); });
    Label("Replay");
    slider_ = new wxSlider(root_, wxID_ANY, 1000, 0, 1000, wxDefaultPosition, wxSize(360, -1));
    slider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent &) { Moved(); });
    bar_->Add(slider_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    lanes_ = new LanesPanel(Body());
    log_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 200), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(log_, {{"<Time", 80}, {"<Symbol", 180}, {"<Event", 100}, {"<What", 760}});
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(lanes_, 3, wxEXPAND | wxBOTTOM, 8);
    s->Add(log_, 2, wxEXPAND);
    Finish(s, wxSize(1300, 760));
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      int v = slider_->GetValue() + 4;
      if(v >= 1000) {
        v = 1000;
        timer_.Stop();
        play_->SetLabel("Play");
      }
      slider_->SetValue(v);
      Moved();
    });
    CallAfter([this] { Load(); });
  }

private:
  // Every day's entries once; the day list is the days in the journal, the newest first
  void Load() {
    Say("Reading the journal...");
    cmd_.Run({"journal", "all", "--json"}, [this](const OttResult &r) {
      Ready();
      all_ = JA(r.json, "entries");
      if(!r.ok) Say(r.error, true);
      std::vector<std::string> days;
      for(const auto &e : all_) {
        const std::string d = JS(e, "time").substr(0, 10);
        if(d.size() == 10 && std::find(days.begin(), days.end(), d) == days.end()) days.push_back(d);
      }
      std::sort(days.rbegin(), days.rend());
      const std::string keep = day_->GetString(day_->GetSelection()).ToStdString();
      day_->Clear();
      for(const auto &d : days) day_->Append(d);
      if(days.empty()) day_->Append("-");
      int at = day_->FindString(keep);
      day_->SetSelection(at == wxNOT_FOUND ? 0 : at);
      Build();
    });
  }

  void Build() {
    const std::string day = day_->GetString(day_->GetSelection()).ToStdString();
    {
      ev_.clear();
      lanes.clear();
      std::map<std::string, std::string> sym_of;   // order id -> symbol (an accepted or cancelled entry has only the id)
      for(const auto &e : all_) {
        if(JS(e, "time").rfind(day, 0) != 0) continue;
        std::string k = JS(e, "event");
        const bool crypto = k.rfind("crypto_", 0) == 0;
        if(crypto) k = k.substr(7);
        if(k == "accepted") continue;
        const std::string id = (crypto ? "C" : "") + JS(e, "order_id");
        Ev x;
        x.time = JS(e, "time");
        x.min = Minutes(x.time);
        x.symbol = JS(e, "symbol").empty() ? sym_of[id] : JS(e, "symbol");
        if(x.symbol.empty()) continue;
        sym_of[id] = x.symbol;
        x.kind = k == "order" || k == "fill" || k == "rejected" || k == "cancelled" || k == "expired" ? k : "other";
        const std::string side = JS(e, "side").empty() ? JS(e, "action") : JS(e, "side");
        const std::string in = JS(e, "intent");
        x.buy = side == "buy" || side == "cover" || in == "BTO" || in == "BTC";
        if(k == "fill") x.position = JN(e, "position", NAN);
        if(k == "order")
          x.text = (side.empty() ? in : side) + " " + Fmt("%.8g", JN(e, "qty")) + " " + JS(e, "type") +
                   (JN(e, "limit") > 0 ? " " + Num(JN(e, "limit")) : "") + (JS(e, "tag").empty() ? "" : "  tag " + JS(e, "tag"));
        else if(k == "fill")
          x.text = (x.buy ? "bought " : "sold ") + Fmt("%.8g", JN(e, "qty")) + " at " + Num(JN(e, "price")) + ", fee " + Money(JN(e, "fee")) +
                   (JN(e, "realized") != 0 ? ", realized " + Money(JN(e, "realized"), true) : "") +
                   (std::isnan(x.position) ? "" : "; now holding " + Fmt("%.8g", x.position));
        else
          x.text = JS(e, "reason").empty() ? k : JS(e, "reason");
        x.text = "#" + id + "  " + x.text;
        ev_.push_back(x);
        if(std::find(lanes.begin(), lanes.end(), x.symbol) == lanes.end()) lanes.push_back(x.symbol);
      }
      std::stable_sort(ev_.begin(), ev_.end(), [](const Ev &a, const Ev &b) { return a.min < b.min; });
      t0_ = 570;
      t1_ = 960;
      for(const Ev &e : ev_) t0_ = std::min(t0_, std::floor(e.min / 60) * 60), t1_ = std::max(t1_, std::ceil(e.min / 60) * 60);
      lanes_->Set(lanes, &ev_, t0_, t1_);
      slider_->SetValue(1000);
      Moved();
      Say(day + ": " + std::to_string(ev_.size()) + " events on " + std::to_string(lanes.size()) +
          " symbols. Rings: orders; triangles: fills; crosses: refusals (red) and cancels.");
    }
  }

  void Moved() {
    const double t = t0_ + (t1_ - t0_) * slider_->GetValue() / 1000.0;
    lanes_->Cursor(slider_->GetValue() >= 1000 ? 1e9 : t);
    std::vector<std::vector<std::string>> cells;
    std::vector<wxColour> colours;
    for(auto it = ev_.rbegin(); it != ev_.rend(); ++it) {
      if(it->min > t && slider_->GetValue() < 1000) continue;
      cells.push_back({it->time.size() >= 19 ? it->time.substr(11, 8) : it->time, it->symbol, it->kind, it->text});
      colours.push_back(it->kind == "fill" ? (it->buy ? pal.up : pal.down) : it->kind == "rejected" ? pal.down : it->kind == "order" ? pal.text : pal.muted);
    }
    log_->DeleteAllItems();
    ListFill(log_, cells);
    for(std::size_t i = 0; i < colours.size(); i++) log_->SetItemTextColour(i, colours[i]);
  }

  void Play() {
    if(timer_.IsRunning()) {
      timer_.Stop();
      play_->SetLabel("Play");
      return;
    }
    if(slider_->GetValue() >= 1000) slider_->SetValue(0);
    play_->SetLabel("Pause");
    timer_.Start(80);
  }

  wxChoice *day_ = nullptr;
  wxButton *play_ = nullptr;
  wxSlider *slider_ = nullptr;
  LanesPanel *lanes_ = nullptr;
  wxListCtrl *log_ = nullptr;
  std::vector<Ev> ev_;
  ojson all_ = ojson::array();
  std::vector<std::string> lanes;
  double t0_ = 570, t1_ = 960;
  wxTimer timer_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<FlowFrame>(argc, argv, "ott_flow", "OTT trader flow: one lane per symbol over a day, a replay slider, the event log");
}
