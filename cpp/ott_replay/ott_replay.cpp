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
// ott_replay: a past day again (docs/windows.md, docs/review.md; OOA's replay, OSA / OCA's trader flow). From
// `ott replay DAY --json`: the day's picks with what they did (picked, filled, out at a target, the stop or the
// day's end), the person's fills, orders and notes, on one lane a symbol over the day. The slider (or Play) moves the
// clock: what came later is dimmed, and the list shows the day up to then. Rerun SIP runs OSA's SIP run again on the
// day's saved inputs folders and says whether it picks the same stocks as were kept.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <cstdio>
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

// One thing that happened: when (minutes after the day's midnight, Eastern), on which lane, what
struct Event {
  int minute = 0;
  std::string time, lane, what, detail;
  int kind = 0;          // 0 pick, 1 fill (pick), 2 exit (pick), 3 your fill, 4 your order, 5 note, 6 other
  bool good = true;      // the colour: a gain / a buy (true) or a loss / a sell
  int link = -1;         // a pick's fill -> its exit (the line between them)
};

std::string HM(int minute) {
  char b[16];
  std::snprintf(b, sizeof b, "%02d:%02d", minute / 60, minute % 60);
  return b;
}

int MinuteOf(const std::string &t, const std::string &day) {
  if(t.size() < 16) return -1;
  const int m = std::atoi(t.substr(11, 2).c_str()) * 60 + std::atoi(t.substr(14, 2).c_str());
  if(t.compare(0, 10, day) == 0) return m;
  return t.compare(0, 10, day) < 0 ? 0 : 24 * 60 - 1;   // before or after the day: its edge
}

class Timeline : public wxPanel {
public:
  explicit Timeline(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(-1, 300)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent &) { Paint(); });
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
      Refresh();
      e.Skip();
    });
  }
  void Set(const std::vector<Event> *ev, std::vector<std::string> lanes, int from, int to) {
    ev_ = ev;
    lanes_ = std::move(lanes);
    from_ = from;
    to_ = std::max(from + 30, to);
    Refresh();
  }
  void Clock(int minute) {
    clock_ = minute;
    Refresh();
  }

private:
  void Paint() {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    const wxSize sz = GetClientSize();
    const wxFont f = UiFont(8.5), fb = UiFont(9, true);
    if(!ev_ || ev_->empty()) {
      Text(dc, "Nothing on this day: no picks kept, no orders, no notes", 10, 10, pal.muted, f);
      return;
    }
    const int labelW = 110, x0 = labelW, w = std::max(50, sz.x - x0 - 14), top = 26;
    const int n = std::max(1, (int)lanes_.size()), lh = std::max(18, std::min(40, (sz.y - top - 8) / n));
    auto px = [&](int m) { return x0 + (int)((double)(std::clamp(m, from_, to_) - from_) / (to_ - from_) * w); };
    // the hours
    dc.SetFont(f);
    for(int h = (from_ + 59) / 60; h * 60 <= to_; h++) {
      const int x = px(h * 60);
      dc.SetPen(wxPen(pal.grid));
      dc.DrawLine(x, top - 4, x, top + n * lh);
      Text(dc, HM(h * 60), x - 14, 6, pal.muted, f);
    }
    for(int i = 0; i < n; i++) {
      const int y = top + i * lh;
      Text(dc, osamon::Fit(dc, lanes_[i], labelW - 12, fb), 8, y + lh / 2 - 8, pal.text, fb);
      dc.SetPen(wxPen(pal.border));
      dc.DrawLine(x0, y + lh, x0 + w, y + lh);
    }
    auto lane_y = [&](const std::string &l) {
      auto it = std::find(lanes_.begin(), lanes_.end(), l);
      return top + (int)(it - lanes_.begin()) * lh + lh / 2;
    };
    // a pick's hold: the line from its fill to its exit
    for(const Event &e : *ev_) {
      if(e.kind != 1 || e.link < 0) continue;
      const Event &x = (*ev_)[e.link];
      const bool later = e.minute > clock_;
      dc.SetPen(wxPen(later ? pal.grid : (x.good ? pal.up : pal.down), 3));
      const int y = lane_y(e.lane);
      dc.DrawLine(px(e.minute), y, px(std::min(x.minute, std::max(clock_, e.minute))), y);
    }
    for(const Event &e : *ev_) {
      const bool later = e.minute > clock_;
      const int x = px(e.minute), y = lane_y(e.lane);
      const wxColour c = later ? pal.grid : e.good ? pal.up : pal.down;
      dc.SetPen(wxPen(later ? pal.grid : pal.text2));
      dc.SetBrush(wxBrush(c));
      if(e.kind == 0) {   // the pick: a diamond
        wxPoint d[4] = {{x, y - 7}, {x + 7, y}, {x, y + 7}, {x - 7, y}};
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.SetPen(wxPen(later ? pal.grid : pal.accent, 2));
        dc.DrawPolygon(4, d);
      } else if(e.kind == 1) {
        dc.DrawCircle(x, y, 5);
      } else if(e.kind == 2) {
        dc.DrawRectangle(x - 5, y - 5, 10, 10);
      } else if(e.kind == 3) {   // your fill: a triangle, up a buy, down a sell
        wxPoint t[3] = {{x - 6, e.good ? y + 9 : y - 9}, {x + 6, e.good ? y + 9 : y - 9}, {x, e.good ? y - 1 : y + 1}};
        dc.DrawPolygon(3, t);
      } else if(e.kind == 4) {
        dc.SetBrush(*wxTRANSPARENT_BRUSH);
        dc.DrawCircle(x, y, 4);
      } else if(e.kind == 5) {   // a note: a flag
        dc.SetPen(wxPen(later ? pal.grid : pal.accent, 2));
        dc.DrawLine(x, y + 8, x, y - 8);
        dc.SetBrush(wxBrush(later ? pal.grid : pal.accent));
        wxPoint fl[3] = {{x, y - 8}, {x + 9, y - 5}, {x, y - 2}};
        dc.DrawPolygon(3, fl);
      }
    }
    // the clock
    if(clock_ < to_) {
      const int x = px(clock_);
      dc.SetPen(wxPen(pal.accent, 1, wxPENSTYLE_SHORT_DASH));
      dc.DrawLine(x, top - 4, x, top + n * lh);
      Text(dc, HM(clock_), std::min(x + 3, sz.x - 40), top + n * lh - 16, pal.accent, fb);
    }
  }

  const std::vector<Event> *ev_ = nullptr;
  std::vector<std::string> lanes_;
  int from_ = 240, to_ = 1200, clock_ = 24 * 60;
};

class ReplayFrame : public OttFrame {
public:
  explicit ReplayFrame(const WindowOptions &o) : OttFrame(o, "OTT Replay") {
    Label("Day");
    std::vector<std::string> days = RecentDays(30);
    if(!o.day.empty() && std::find(days.begin(), days.end(), o.day) == days.end()) days.insert(days.begin(), o.day);
    int at = 0;
    for(std::size_t i = 0; i < days.size(); i++)
      if(days[i] == o.day) at = (int)i;
    day_ = Choice(days, at, [this] { Load(false); });
    Button("Play", "Run the day's clock forward", [this] { Play(); });
    Button("Rerun SIP", "Run OSA's SIP again on the day's saved inputs and compare its picks with the kept ones", [this] { Load(true); });
    Button("Scoreboard", "Open the scoreboard", [] { OpenWindow("ott_scoreboard", {}); });
    Button("Journal", "Open the journal on this day", [this] { OpenWindow("ott_journal", {"--day=" + Day()}); });
    cards_ = new CardsPanel(Body(), 96);
    timeline_ = new Timeline(Body());
    slider_ = new wxSlider(Body(), wxID_ANY, 1000, 0, 1000);
    slider_->Bind(wxEVT_SLIDER, [this](wxCommandEvent &) { Clock(); });
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Time", 70}, {"<Symbol", 140}, {"<What", 130}, {"<Detail", 700}});
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      int v = slider_->GetValue() + 10;
      if(v >= 1000) {
        v = 1000;
        timer_.Stop();
      }
      slider_->SetValue(v);
      Clock();
    });
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(timeline_, 1, wxEXPAND);
    s->Add(slider_, 0, wxEXPAND | wxTOP | wxBOTTOM, 4);
    s->Add(list_, 1, wxEXPAND);
    Finish(s, wxSize(1300, 820));
    CallAfter([this] { Load(false); });
  }

private:
  std::string Day() const { return day_->GetString(day_->GetSelection()).ToStdString(); }

  void Play() {
    if(timer_.IsRunning()) {
      timer_.Stop();
      return;
    }
    if(slider_->GetValue() >= 1000) slider_->SetValue(0);
    timer_.Start(120);
  }

  void Load(bool rerun) {
    const std::string day = Day();
    std::vector<std::string> args = {"replay", day, "--json"};
    if(rerun) args.push_back("--rerun");
    Say(rerun ? "Running OSA's SIP again on the day's saved inputs..." : "Reading " + day + "...");
    cmd_.Run(args, [this, day](const OttResult &r) {
      Ready();
      if(!r.ok && r.json.is_null()) {
        Say(r.error, true);
        return;
      }
      data_ = r.json;
      Build(day);
    }, 300);
  }

  void Build(const std::string &day) {
    ev_.clear();
    std::vector<std::string> lanes;
    auto lane = [&](const std::string &l) {
      if(std::find(lanes.begin(), lanes.end(), l) == lanes.end()) lanes.push_back(l);
    };
    int hit = 0, filled = 0;
    double sum_r = 0;
    for(const auto &p : JA(data_, "picks")) {
      const std::string sym = JS(p, "symbol"), side = JS(p, "side");
      lane(sym);
      Event e;
      e.time = JS(p, "at");
      e.minute = MinuteOf(e.time, day);
      e.lane = sym;
      e.kind = 0;
      e.what = JS(p, "method") + " pick";
      e.detail = side + " entry " + Num(JD(p, "entry"), 4) + ", stop " + Num(JD(p, "stop"), 4) + ", targets " + Num(JD(p, "target_1"), 4) +
                 (JD(p, "target_2") > 0 ? " / " + Num(JD(p, "target_2"), 4) : "") + (JS(p, "action").empty() ? "" : "  (" + JS(p, "action") + ")");
      ev_.push_back(e);
      const ojson &o = JV(p, "outcome");
      const std::string res = JS(o, "result");
      if(res.empty() || res == "no_fill") {
        if(res == "no_fill") {
          Event x = e;
          x.kind = 6;
          x.what = "never filled";
          x.detail = "the entry was not reached in the fill window";
          x.good = false;
          ev_.push_back(x);
        }
        continue;
      }
      filled++;
      const double rr = JD(o, "r");
      sum_r += rr;
      hit += res == "t1" || res == "t2";
      Event f;
      f.time = JS(o, "filled_at");
      f.minute = MinuteOf(f.time, day);
      f.lane = sym;
      f.kind = 1;
      f.what = "pick filled";
      f.detail = side + " at " + Num(JD(o, "fill"), 4);
      f.good = rr >= 0;
      f.link = (int)ev_.size() + 1;
      ev_.push_back(f);
      Event x;
      x.time = JS(o, "exit_at");
      x.minute = MinuteOf(x.time, day);
      x.lane = sym;
      x.kind = 2;
      x.what = res == "t2" ? "target 2" : res == "t1" ? "target 1" : res == "stop" ? "stopped" : "still open (marked)";
      x.detail = "out at " + Num(JD(o, "exit"), 4) + "  " + Fmt("%+.2fR", rr) + "  (MFE " + Fmt("%.2f", JD(o, "mfe")) + ", MAE " +
                 Fmt("%.2f", JD(o, "mae")) + ")";
      x.good = rr >= 0;
      ev_.push_back(x);
    }
    int notes = 0, fills = 0;
    for(const auto &j : JA(data_, "journal")) {
      std::string ev = JS(j, "event");
      const std::string base = ev.rfind("crypto_", 0) == 0 ? ev.substr(7) : ev;
      if(base != "fill" && base != "order" && base != "note" && base != "rejected" && base != "cancelled") continue;
      Event e;
      e.time = JS(j, "time");
      e.minute = MinuteOf(e.time, day);
      e.lane = !JS(j, "symbol").empty() ? JS(j, "symbol") : base == "note" ? "notes" : "account";
      lane(e.lane);
      std::string side = JS(j, "intent").empty() ? JS(j, "action") : JS(j, "intent");
      if(base == "note") {
        notes++;
        e.kind = 5;
        e.what = "note (" + JS(j, "kind") + ")";
        e.detail = JS(j, "text");
      } else if(base == "fill") {
        fills++;
        e.kind = 3;
        e.good = !side.empty() && (side[0] == 'B' || side[0] == 'b');
        e.what = "your fill";
        e.detail = side + " " + Fmt("%.8g", JN(j, "qty")) + " at " + Num(JN(j, "price"), 4) +
                   (JN(j, "realized") != 0 ? "  realized " + Money(JN(j, "realized"), true) : "");
      } else {
        e.kind = base == "order" ? 4 : 6;
        e.good = base == "order";
        e.what = "your " + base;
        e.detail = side + " " + Fmt("%.8g", JN(j, "qty")) + (JS(j, "reason").empty() ? "" : "  " + JS(j, "reason"));
      }
      ev_.push_back(e);
    }
    // the links survive the sort: sort an index, then remap
    std::vector<int> order(ev_.size());
    for(std::size_t i = 0; i < order.size(); i++) order[i] = (int)i;
    std::stable_sort(order.begin(), order.end(), [this](int a, int b) { return ev_[a].minute < ev_[b].minute; });
    std::vector<int> where(ev_.size());
    std::vector<Event> sorted;
    for(std::size_t i = 0; i < order.size(); i++) {
      where[order[i]] = (int)i;
      sorted.push_back(ev_[order[i]]);
    }
    for(Event &e : sorted)
      if(e.link >= 0) e.link = where[e.link];
    ev_ = std::move(sorted);
    if(lanes.size() > 14) lanes.resize(14);
    int lo = 9 * 60 + 30, hi = 16 * 60;
    for(const Event &e : ev_) lo = std::min(lo, e.minute), hi = std::max(hi, e.minute);
    from_ = lo / 60 * 60;
    to_ = std::min(24 * 60, (hi + 59) / 60 * 60);
    timeline_->Set(&ev_, lanes, from_, to_);
    const ojson &tm = JV(JV(data_, "trades"), "summary");
    const ojson &runs = JV(data_, "runs");
    std::string rerun;
    for(const auto &x : JA(data_, "rerun"))
      rerun += (rerun.empty() ? "" : "; ") + (x.contains("error") ? JS(x, "inputs") + ": " + JS(x, "error")
                                                                   : JS(x, "inputs") + " " + Num((double)JA(x, "same").size(), 0) + " as kept, " +
                                                                         Num((double)JA(x, "new").size(), 0) + " new");
    cards_->SetCards({{day, Num((double)JA(data_, "picks").size(), 0) + " picks", pal.text,
                       {Num(filled, 0) + " filled, " + Num(hit, 0) + " reached a target", "sum " + Fmt("%+.2fR", sum_r)}},
                      {"Your trades", Money(JD(tm, "net"), true), JD(tm, "net") >= 0 ? pal.up : pal.down,
                       {Num(JD(tm, "trades"), 0) + " closed, " + Num(fills, 0) + " fills", "fees " + Money(JD(tm, "fees"))}},
                      {"Notes", Num(notes, 0), pal.text, {"lessons, loss reviews,", "missed trades (ott journal note)"}},
                      {"Saved scan runs", Num((double)JA(runs, "sip").size() + JA(runs, "cip").size(), 0), pal.text,
                       {Num((double)JA(runs, "sip_inputs").size(), 0) + " SIP inputs folders", rerun.empty() ? "Rerun SIP to compare" : rerun}}});
    slider_->SetValue(1000);
    Clock();
    Say(Num((double)ev_.size(), 0) + " events on " + day + ". Drag the slider (or Play) to replay the day.");
  }

  void Clock() {
    const int m = from_ + (int)((double)slider_->GetValue() / 1000 * (to_ - from_));
    timeline_->Clock(slider_->GetValue() >= 1000 ? 24 * 60 : m);
    std::vector<std::vector<std::string>> cells;
    std::vector<bool> later;
    for(const Event &e : ev_) {
      cells.push_back({e.time.size() >= 16 ? e.time.substr(11, 5) : e.time, e.lane, e.what, e.detail});
      later.push_back(slider_->GetValue() < 1000 && e.minute > m);
    }
    list_->DeleteAllItems();
    ListFill(list_, cells);
    for(std::size_t i = 0; i < ev_.size(); i++)
      list_->SetItemTextColour(i, later[i] ? pal.grid : ev_[i].kind == 0 || ev_[i].kind == 5 ? pal.text : ev_[i].good ? pal.up : pal.down);
  }

  wxChoice *day_ = nullptr;
  CardsPanel *cards_ = nullptr;
  Timeline *timeline_ = nullptr;
  wxSlider *slider_ = nullptr;
  wxListCtrl *list_ = nullptr;
  wxTimer timer_;
  ojson data_;
  std::vector<Event> ev_;
  int from_ = 240, to_ = 1200;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<ReplayFrame>(argc, argv, "ott_replay",
                                "OTT replay: a past day again, its picks and what they did, your fills and notes, on a clock");
}
