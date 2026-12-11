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
// ott_trades: the round trips and what works (docs/windows.md; OSA's osa_trades, OCA's oca_trades). From
// `ott trades DAY --json` (ott_review/trades.h): each round trip (flat to flat) with its entry, exit, size, fees, net
// and minutes held; the cards (net, win rate, average win and loss, profit factor, the worst drawdown); the equity
// curve over the trips; and the net by day, symbol, instrument, direction, the hour it opened, or the tag, as bars.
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

// The equity curve (top) and the buckets' net as bars (bottom)
class TradesChart : public wxPanel {
public:
  explicit TradesChart(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(420, 300)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent &) { Paint(); });
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
      Refresh();
      e.Skip();
    });
  }
  void Set(std::vector<double> equity, std::vector<std::pair<std::string, double>> bars, const std::string &by) {
    equity_ = std::move(equity);
    bars_ = std::move(bars);
    by_ = by;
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
    // the equity curve
    Text(dc, "Equity over the closed round trips", 8, 6, pal.text, fb);
    if(equity_.size() > 1) {
      double lo = 0, hi = 0;
      for(double v : equity_) lo = std::min(lo, v), hi = std::max(hi, v);
      if(hi - lo < 1e-9) hi = lo + 1;
      const int x0 = 60, y0 = 28, w = W - x0 - 12, h = half - y0 - 14;
      auto py = [&](double v) { return y0 + h - (int)((v - lo) / (hi - lo) * h); };
      dc.SetPen(wxPen(pal.grid));
      dc.DrawLine(x0, py(0), x0 + w, py(0));
      Text(dc, Money(hi), 4, y0 - 6, pal.muted, f);
      Text(dc, Money(lo), 4, y0 + h - 8, pal.muted, f);
      for(std::size_t i = 1; i < equity_.size(); i++) {
        const int xa = x0 + (int)((i - 1) * (double)w / (equity_.size() - 1)), xb = x0 + (int)(i * (double)w / (equity_.size() - 1));
        dc.SetPen(wxPen(equity_[i] >= equity_[i - 1] ? pal.up : pal.down, 2));
        dc.DrawLine(xa, py(equity_[i - 1]), xb, py(equity_[i]));
      }
    } else
      Text(dc, "No closed round trips yet", 8, 30, pal.muted, f);
    // the buckets
    Text(dc, "Net by " + by_, 8, half + 4, pal.text, fb);
    if(bars_.empty()) return;
    double m = 1e-9;
    for(const auto &b : bars_) m = std::max(m, std::fabs(b.second));
    const int labelW = std::min(190, W / 3), x0 = 8 + labelW, span = std::max(20, (W - x0 - 90) / 2), mid = x0 + span;
    const int rows = (int)bars_.size(), top = half + 26, rh = std::max(12, std::min(24, (H - top - 6) / std::max(1, rows)));
    for(int i = 0; i < rows && top + (i + 1) * rh <= H; i++) {
      const auto &b = bars_[i];
      const int y = top + i * rh, len = (int)(std::fabs(b.second) / m * span);
      Text(dc, osamon::Fit(dc, b.first, labelW - 6, f), 8, y + 1, pal.text2, f);
      dc.SetPen(*wxTRANSPARENT_PEN);
      dc.SetBrush(wxBrush(b.second >= 0 ? pal.up : pal.down));
      dc.DrawRectangle(b.second >= 0 ? mid : mid - len, y + 2, std::max(1, len), rh - 5);
      const std::string t = Money(b.second, true);
      Text(dc, t, b.second >= 0 ? mid + len + 4 : mid + 4, y + 1, pal.text2, f);   // a loss's amount right of the line
    }
    dc.SetPen(wxPen(pal.border));
    dc.DrawLine(mid, top, mid, std::min(H - 2, top + rows * rh));
  }

  std::vector<double> equity_;
  std::vector<std::pair<std::string, double>> bars_;
  std::string by_;
};

const char *GROUPS[] = {"by_day", "by_symbol", "by_kind", "by_direction", "by_hour", "by_tag"};
const char *GROUP_NAMES[] = {"day", "symbol", "instrument", "direction", "hour opened (ET)", "tag"};

class TradesFrame : public OttFrame {
public:
  explicit TradesFrame(const WindowOptions &o) : OttFrame(o, "OTT Trades") {
    Label("Days");
    std::vector<std::string> days = {"all"};
    for(const auto &d : RecentDays(14)) days.push_back(d);
    day_ = Choice(days, 0, [this] { Load(); });
    Label("Net by");
    group_ = Choice({"day", "symbol", "instrument", "direction", "hour opened", "tag"}, 1, [this] { Groups(); });
    Button("Refresh", "Read the trades again", [this] { Load(); });
    Button("Journal", "Open the journal", [] { OpenWindow("ott_journal", {}); });
    Button("Chart", "Open the chart on the selected trip's symbol", [this] {
      long i = ListSelected(list_);
      if(i >= 0 && i < (long)syms_.size()) OpenWindow("ott_chart", {"--symbol=" + syms_[i]});
    });
    cards_ = new CardsPanel(Body(), 96);
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Opened", 130}, {"<Closed", 130}, {"<Symbol", 170}, {"<Kind", 90}, {"<Dir", 50}, {"Size", 70}, {"Entry", 90},
                        {"Exit", 90}, {"Fees", 70}, {"Net", 90}, {"Min", 60}, {"<Tag", 90}});
    chart_ = new TradesChart(Body());
    wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
    chart_->SetMinSize(wxSize(460, -1));
    row->Add(list_, 1, wxEXPAND | wxRIGHT, 8);
    row->Add(chart_, 0, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(row, 1, wxEXPAND);
    Finish(s, wxSize(1400, 760));
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    const std::string day = day_->GetString(day_->GetSelection()).ToStdString();
    Say("Reading the round trips...");
    cmd_.Run({"trades", day, "--json"}, [this, day](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      data_ = r.json;
      syms_.clear();
      std::vector<std::vector<std::string>> cells;
      for(const auto &t : JA(data_, "trips")) {
        const bool open = t.value("open", false);
        syms_.push_back(JS(t, "symbol"));
        cells.push_back({JS(t, "opened").substr(0, 16), open ? "open" : JS(t, "closed").substr(0, 16), JS(t, "symbol"), JS(t, "kind"),
                         JS(t, "direction"), Fmt("%.8g", JD(t, "size")), Num(JD(t, "entry")), open ? "-" : Num(JD(t, "exit")),
                         Money(JD(t, "fees")), open ? "-" : Money(JD(t, "net"), true), open ? "-" : Num(JD(t, "minutes"), 0), JS(t, "tag")});
      }
      list_->DeleteAllItems();
      ListFill(list_, cells);
      const auto trips = JA(data_, "trips");
      for(std::size_t i = 0; i < trips.size(); i++)
        list_->SetItemTextColour(i, trips[i].value("open", false) ? pal.text2 : JD(trips[i], "net") >= 0 ? pal.up : pal.down);
      const ojson &m = JV(data_, "summary");
      const double net = JD(m, "net");
      cards_->SetCards({{day == "all" ? "Every day" : day, Money(net, true), net >= 0 ? pal.up : pal.down,
                         {Num(JD(m, "trades"), 0) + " closed round trips, " + Num(JD(m, "open"), 0) + " open", "fees " + Money(JD(m, "fees"))}},
                        {"Win rate", Fmt("%.0f%%", JD(m, "win_rate")), pal.text,
                         {Num(JD(m, "wins"), 0) + " won, " + Num(JD(m, "losses"), 0) + " lost", "per trade " + Money(JD(m, "expectancy"), true)}},
                        {"Average win / loss", Money(JD(m, "avg_win")) + " / " + Money(JD(m, "avg_loss")), pal.text,
                         {"best " + Money(JD(m, "best"), true), "worst " + Money(JD(m, "worst"), true)}},
                        {"Profit factor", JD(m, "profit_factor") > 0 ? Fmt("%.2f", JD(m, "profit_factor")) : "-",
                         JD(m, "profit_factor") >= 1 ? pal.up : pal.text, {"won / lost", "worst drawdown " + Money(JD(m, "max_drawdown"))}}});
      Groups();
      Say(std::to_string(cells.size()) + " round trips (flat to flat; the net is after every fee). Virtual trading (phase 1).");
    });
  }

  void Groups() {
    std::vector<double> eq = {0};
    for(const auto &t : JA(data_, "trips"))
      if(!t.value("open", false)) eq.push_back(eq.back() + JD(t, "net"));
    const int g = group_->GetSelection();
    std::vector<std::pair<std::string, double>> bars;
    for(const auto &b : JA(data_, GROUPS[g]))
      bars.push_back({JS(b, "key") + "  (" + Num(JD(b, "trades"), 0) + ")", JD(b, "net")});
    chart_->Set(eq, bars, GROUP_NAMES[g]);
  }

  wxChoice *day_ = nullptr, *group_ = nullptr;
  wxListCtrl *list_ = nullptr;
  CardsPanel *cards_ = nullptr;
  TradesChart *chart_ = nullptr;
  ojson data_;
  std::vector<std::string> syms_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<TradesFrame>(argc, argv, "ott_trades", "OTT trades: the round trips, the equity curve, what works by day, symbol, hour and tag");
}
