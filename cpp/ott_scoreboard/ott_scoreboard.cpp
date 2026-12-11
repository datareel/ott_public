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
// ott_scoreboard: every method scored on what its picks did (docs/windows.md, docs/review.md; OSA's
// osa_core_scoreboard, OOA's scoreboard). From `ott review scoreboard --json` (ott_review/scoreboard.h): the hit rate,
// the average R, MFE and MAE by method, side and asset; the R of each labelled pick as bars, best first; the picks,
// the missed wins (a target reached, no trade that day) and the person's closed trades by tag. Label now runs
// `ott review label` (the bars of each finished pick) and reads the board again. The Compare page shows
// `ott compare --json` (ott_review/compare.h): the person's closed trades next to OSA's, OCA's and OOA's virtual and
// paper trades (their logs read only), by platform, core, mode, strategy and period (day, week, month or all).
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/listctrl.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

// Each method's average R (top) and how the labelled picks ended (bottom: t2, t1, open, stop, no fill)
class ScoreChart : public wxPanel {
public:
  explicit ScoreChart(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(420, 300)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent &) { Paint(); });
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
      Refresh();
      e.Skip();
    });
  }
  struct Row {
    std::string name;
    double avg_r = 0, hit = 0;
    int t2 = 0, t1 = 0, open = 0, stop = 0, no_fill = 0;
  };
  void Set(std::vector<Row> rows) {
    rows_ = std::move(rows);
    Refresh();
  }

private:
  void Paint() {
    wxAutoBufferedPaintDC dc(this);
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    const wxSize sz = GetClientSize();
    const wxFont f = UiFont(8.5), fb = UiFont(9, true);
    const int W = sz.x, H = sz.y, half = H / 2;
    Text(dc, "Average R by method (the move over the planned risk)", 8, 6, pal.text, fb);
    if(rows_.empty()) {
      Text(dc, "No picks yet: ott scan ... --record, then Label now", 8, 30, pal.muted, f);
      return;
    }
    double m = 0.5;
    for(const auto &r : rows_) m = std::max(m, std::fabs(r.avg_r));
    const int labelW = 90, x0 = 8 + labelW, span = std::max(20, (W - x0 - 110) / 2), mid = x0 + span;
    const int n = (int)rows_.size(), top = 30, rh = std::max(14, std::min(26, (half - top - 6) / std::max(1, n)));
    for(int i = 0; i < n; i++) {
      const Row &r = rows_[i];
      const int y = top + i * rh, len = (int)(std::fabs(r.avg_r) / m * span);
      Text(dc, r.name, 8, y + 1, pal.text2, f);
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(r.avg_r >= 0 ? pal.up : pal.down));
      dc.DrawRectangle(r.avg_r >= 0 ? mid : mid - len, y + 2, std::max(1, len), rh - 5);
      Text(dc, Fmt("%+.2fR", r.avg_r) + Fmt("  hit %.0f%%", r.hit), r.avg_r >= 0 ? mid + len + 4 : mid + 4, y + 1, pal.text2, f);
    }
    dc.SetPen(wxPen(pal.border));
    dc.DrawLine(mid, top, mid, top + n * rh);
    // how they ended: one stacked bar a method
    Text(dc, "How the picks ended", 8, half + 4, pal.text, fb);
    const char *names[] = {"target 2", "target 1", "open", "stop", "no fill"};
    const wxColour cols[] = {pal.up, wxColour(120, 190, 140), pal.muted, pal.down, pal.grid};
    int lx = 8;
    for(int k = 0; k < 5; k++) {
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(cols[k]));
      dc.DrawRectangle(lx, half + 26, 10, 10);
      Text(dc, names[k], lx + 14, half + 23, pal.text2, f);
      lx += 14 + dc.GetTextExtent(names[k]).x + 14;
    }
    const int top2 = half + 46, rh2 = std::max(14, std::min(26, (H - top2 - 6) / std::max(1, n))), bw = W - x0 - 12;
    for(int i = 0; i < n; i++) {
      const Row &r = rows_[i];
      const int y = top2 + i * rh2, total = r.t2 + r.t1 + r.open + r.stop + r.no_fill;
      Text(dc, r.name, 8, y + 1, pal.text2, f);
      if(!total) {
        Text(dc, "no labels yet", x0, y + 1, pal.muted, f);
        continue;
      }
      const int parts[] = {r.t2, r.t1, r.open, r.stop, r.no_fill};
      int x = x0;
      for(int k = 0; k < 5; k++) {
        const int w = (int)std::lround((double)parts[k] / total * bw);
        if(w <= 0) continue;
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(cols[k]));
        dc.DrawRectangle(x, y + 2, w, rh2 - 5);
        if(w > 18) Text(dc, std::to_string(parts[k]), x + 3, y + 1, *wxWHITE, f);
        x += w;
      }
    }
  }

  std::vector<Row> rows_;
};

class ScoreboardFrame : public OttFrame {
public:
  explicit ScoreboardFrame(const WindowOptions &o) : OttFrame(o, "OTT Scoreboard") {
    Label("Days");
    days_ = Choice({"all", "last 7", "last 30", "last 90"}, 0, [this] {
      compare_ = ojson();
      Load();
    });
    Label("Show");
    page_ = Choice({"Picks", "Missed wins", "Your trades by tag", "Waiting", "Compare"}, 0, [this] { Page(); });
    Label("Period");
    period_ = Choice({"day", "week", "month", "all"}, 1, [this] {
      compare_ = ojson();
      if(page_->GetSelection() == kCompare) Page();
    });
    Button("Label now", "Label each finished pick on its bars (ott review label), then read the board again", [this] { LabelNow(); });
    Button("Refresh", "Read the scoreboard again", [this] {
      compare_ = ojson();
      Load();
    });
    Button("Replay", "Replay the selected pick's day", [this] {
      const ojson *p = Selected();
      OpenWindow("ott_replay", p ? std::vector<std::string>{"--day=" + JS(*p, "day")} : std::vector<std::string>{});
    });
    Button("Chart", "Open the chart on the selected pick's symbol", [this] {
      const ojson *p = Selected();
      if(p && !JS(*p, "symbol").empty()) OpenWindow("ott_chart", {"--symbol=" + JS(*p, "symbol")});
    });
    cards_ = new CardsPanel(Body(), 96);
    table_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 190), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(table_, {{"<Method", 70}, {"<Side", 55}, {"<Asset", 60}, {"Picks", 55}, {"Filled", 55}, {"Wait", 50}, {"T1", 40},
                         {"T2", 40}, {"Stop", 45}, {"Open", 45}, {"No fill", 55}, {"Hit %", 60}, {"Avg R", 65}, {"Sum R", 65},
                         {"MFE R", 60}, {"MAE R", 60}});
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    chart_ = new ScoreChart(Body());
    chart_->SetMinSize(wxSize(460, -1));
    wxBoxSizer *left = new wxBoxSizer(wxVERTICAL);
    left->Add(table_, 0, wxEXPAND | wxBOTTOM, 8);
    left->Add(list_, 1, wxEXPAND);
    wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
    row->Add(left, 1, wxEXPAND | wxRIGHT, 8);
    row->Add(chart_, 0, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(row, 1, wxEXPAND);
    if(o.page == "compare") page_->SetSelection(kCompare);   // --page=compare
    Finish(s, wxSize(1400, 780));
    CallAfter([this] { Load(); });
  }

private:
  std::vector<std::string> Args() const {
    std::vector<std::string> a = {"review", "scoreboard", "--json"};
    const int d = days_->GetSelection();
    if(d > 0) a.insert(a.end(), {"--days", d == 1 ? "7" : d == 2 ? "30" : "90"});
    return a;
  }

  static constexpr int kCompare = 4;

  // The Compare page: the person's trades next to OSA's, OCA's and OOA's (read only), over the Days chosen
  void LoadCompare() {
    std::vector<std::string> a = {"compare", "--json", "--period", period_->GetStringSelection().ToStdString()};
    const int d = days_->GetSelection();
    if(d == 0) a.push_back("all");
    else a.insert(a.end(), {"--days", d == 1 ? "7" : d == 2 ? "30" : "90"});
    Say("Reading the trade logs of OSA, OCA and OOA (read only) and your journal...");
    cmd_.Run(a, [this](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      compare_ = r.json;
      if(compare_.is_null()) compare_ = ojson::object();
      Page();
      std::string notes;
      for(const auto &w : JA(compare_, "warnings")) notes += "  note: " + (w.is_string() ? w.get<std::string>() : std::string());
      Say(Num((double)JA(compare_, "rows").size(), 0) + " rows compared. Past trades, virtual or paper, are no promise of the next ones." + notes);
    }, 300);
  }

  void ShowCompare() {
    ListColumns(list_, {{"<Period", 90}, {"<Who", 210}, {"<Mode", 60}, {"<Strategy", 140}, {"Trades", 60}, {"Win %", 60},
                        {"Net", 95}, {"Avg win", 85}, {"Avg loss", 85}, {"PF", 55}, {"Expect", 80}, {"Max DD", 85}});
    std::vector<std::vector<std::string>> cells;
    std::vector<wxColour> colours;
    std::vector<bool> bold;
    auto add = [&](const ojson &x, bool total) {
      const std::string who = JS(x, "platform") + (JS(x, "core").empty() ? "" : "/" + JS(x, "core"));   // the code name
      cells.push_back({total ? "total" : JS(x, "period"), who, JS(x, "mode"), total && JS(x, "strategy").empty() ? "(all)" : JS(x, "strategy"),
                       Num(JD(x, "trades"), 0), Fmt("%.0f%%", JD(x, "win_rate")), Money(JD(x, "net"), true), Money(JD(x, "avg_win"), true),
                       Money(JD(x, "avg_loss"), true), JD(x, "profit_factor") > 0 ? Fmt("%.2f", JD(x, "profit_factor")) : "-",
                       Money(JD(x, "expectancy"), true), Money(-JD(x, "max_drawdown"), true)});
      colours.push_back(JD(x, "net") >= 0 ? pal.up : pal.down);
      bold.push_back(total);
      shown_.push_back(x);
    };
    for(const auto &x : JA(compare_, "totals")) add(x, true);
    for(const auto &x : JA(compare_, "rows")) add(x, false);
    ListFill(list_, cells);
    for(std::size_t i = 0; i < colours.size(); i++) {
      list_->SetItemTextColour(i, colours[i]);
      if(bold[i]) list_->SetItemFont(i, UiFont(9, true));
    }
  }

  void LabelNow() {
    Say("Labelling the finished picks (their bars from the cache, then the sources)...");
    cmd_.Run({"review", "label", "--json"}, [this](const OttResult &r) {
      if(!r.ok && r.json.is_null()) Say(r.error, true);
      Load();
    }, 600);
  }

  void Load() {
    Say("Reading the scoreboard...");
    cmd_.Run(Args(), [this](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      data_ = r.json;
      std::vector<std::vector<std::string>> cells;
      std::vector<ScoreChart::Row> chart;
      ojson all;
      for(const auto &x : JA(data_, "rows")) {
        const bool total = JS(x, "side") == "all";
        cells.push_back({JS(x, "method"), JS(x, "side"), JS(x, "asset"), Num(JD(x, "picks"), 0), Num(JD(x, "filled"), 0),
                         Num(JD(x, "pending"), 0), Num(JD(x, "t1"), 0), Num(JD(x, "t2"), 0), Num(JD(x, "stop"), 0),
                         Num(JD(x, "open"), 0), Num(JD(x, "no_fill"), 0), Fmt("%.1f", JD(x, "hit_rate")), Fmt("%+.2f", JD(x, "avg_r")),
                         Fmt("%+.2f", JD(x, "sum_r")), Fmt("%.2f", JD(x, "avg_mfe")), Fmt("%.2f", JD(x, "avg_mae"))});
        if(JS(x, "method") == "all") all = x;
        else if(total) {
          ScoreChart::Row c;
          c.name = JS(x, "method");
          c.avg_r = JD(x, "avg_r");
          c.hit = JD(x, "hit_rate");
          c.t1 = (int)JD(x, "t1");
          c.t2 = (int)JD(x, "t2");
          c.open = (int)JD(x, "open");
          c.stop = (int)JD(x, "stop");
          c.no_fill = (int)JD(x, "no_fill");
          chart.push_back(c);
        }
      }
      table_->DeleteAllItems();
      ListFill(table_, cells);
      const auto rows = JA(data_, "rows");
      for(std::size_t i = 0; i < rows.size(); i++) {
        if(JS(rows[i], "side") == "all") table_->SetItemFont(i, UiFont(9, true));
        if(JD(rows[i], "filled") > 0) table_->SetItemTextColour(i, JD(rows[i], "avg_r") >= 0 ? pal.up : pal.down);
      }
      chart_->Set(chart);
      const ojson &t = JV(data_, "trades");
      const double ar = JD(all, "avg_r");
      cards_->SetCards({{"Picks", Num(JD(all, "picks"), 0), pal.text,
                         {Num(JD(all, "labeled"), 0) + " labelled, " + Num(JD(all, "pending"), 0) + " waiting",
                          Num(JD(all, "filled"), 0) + " filled, " + Num(JD(all, "no_fill"), 0) + " never filled"}},
                        {"Hit rate", Fmt("%.0f%%", JD(all, "hit_rate")), JD(all, "hit_rate") >= 50 ? pal.up : pal.text,
                         {"a target before the stop", Num(JD(all, "t1") + JD(all, "t2"), 0) + " of " + Num(JD(all, "filled"), 0) + " filled"}},
                        {"Average R", Fmt("%+.2fR", ar), ar >= 0 ? pal.up : pal.down,
                         {"sum " + Fmt("%+.2fR", JD(all, "sum_r")), "MFE " + Fmt("%.2f", JD(all, "avg_mfe")) + "  MAE " + Fmt("%.2f", JD(all, "avg_mae"))}},
                        {"Missed wins", Num((double)JA(data_, "missed").size(), 0), JA(data_, "missed").empty() ? pal.text : pal.down,
                         {"a target reached,", "no trade that day"}},
                        {"Your trades", Money(JD(t, "net"), true), JD(t, "net") >= 0 ? pal.up : pal.down,
                         {Num(JD(t, "closed"), 0) + " closed, win rate " + Fmt("%.0f%%", JD(t, "win_rate")), "over the same days"}}});
      Page();
      Say(Num(JD(all, "picks"), 0) + " picks scored. What past picks did is no promise of what the next ones will do.");
    });
  }

  const ojson *Selected() const {
    long i = ListSelected(list_);
    if(i < 0 || i >= (long)shown_.size()) return nullptr;
    return &shown_[i];
  }

  void Page() {
    const int pg = page_->GetSelection();
    list_->ClearAll();
    shown_.clear();
    if(pg == kCompare) {
      if(compare_.is_null()) {
        LoadCompare();
        return;
      }
      ShowCompare();
      return;
    }
    std::vector<std::vector<std::string>> cells;
    std::vector<wxColour> colours;
    if(pg == 2) {
      ListColumns(list_, {{"<Tag", 160}, {"Trades", 70}, {"Won", 60}, {"Lost", 60}, {"Win rate", 80}, {"Net", 100}});
      for(const auto &b : JA(data_, "trades_by_tag")) {
        cells.push_back({JS(b, "tag"), Num(JD(b, "trades"), 0), Num(JD(b, "wins"), 0), Num(JD(b, "losses"), 0),
                         Fmt("%.0f%%", JD(b, "win_rate")), Money(JD(b, "net"), true)});
        colours.push_back(JD(b, "net") >= 0 ? pal.up : pal.down);
        shown_.push_back(b);
      }
    } else {
      ListColumns(list_, {{"<Picked", 140}, {"<Method", 60}, {"<Symbol", 100}, {"<Side", 50}, {"<Action", 110}, {"Score", 55},
                          {"Entry", 75}, {"Stop", 75}, {"Target 1", 75}, {"Target 2", 75}, {"<Result", 70}, {"R", 60},
                          {"<Filled", 75}, {"<Exit", 75}, {"Min", 55}});
      const char *key = pg == 1 ? "missed" : pg == 3 ? "pending" : "labeled";
      for(const auto &p : JA(data_, key)) {
        const ojson &o = JV(p, "outcome");
        const std::string res = JS(o, "result");
        const bool filled = !res.empty() && res != "no_fill";
        cells.push_back({JS(p, "at").substr(0, 16), JS(p, "method"), JS(p, "symbol"), JS(p, "side"), JS(p, "action"),
                         Fmt("%.1f", JD(p, "score")), Num(JD(p, "entry"), 4), Num(JD(p, "stop"), 4), Num(JD(p, "target_1"), 4),
                         JD(p, "target_2") > 0 ? Num(JD(p, "target_2"), 4) : "-", res.empty() ? "waiting" : res,
                         filled ? Fmt("%+.2f", JD(o, "r")) : "", JS(o, "filled_at").substr(11, 5), JS(o, "exit_at").substr(11, 5),
                         filled ? Num(JD(o, "minutes"), 0) : ""});
        colours.push_back(!filled ? pal.text2 : JD(o, "r") >= 0 ? pal.up : pal.down);
        shown_.push_back(p);
      }
    }
    ListFill(list_, cells);
    for(std::size_t i = 0; i < colours.size(); i++) list_->SetItemTextColour(i, colours[i]);
  }

  wxChoice *days_ = nullptr, *page_ = nullptr, *period_ = nullptr;
  wxListCtrl *table_ = nullptr, *list_ = nullptr;
  CardsPanel *cards_ = nullptr;
  ScoreChart *chart_ = nullptr;
  ojson data_, compare_;   // compare_: null until the Compare page reads it
  std::vector<ojson> shown_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<ScoreboardFrame>(argc, argv, "ott_scoreboard",
                                    "OTT scoreboard: each method's hit rate and average R from what its picks did");
}
