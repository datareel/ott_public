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
// ott_positions: the positions and the P&L (docs/windows.md): every open position of the virtual accounts with its
// basis, mark, value and unrealized P&L in dollars and percent; the equity of each account over time (the journal's
// snapshots and day ends); every closing fill with its realized P&L. From `ott positions --json` and
// `ott journal all --events all --json`.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/dcbuffer.h>
#include <wx/listctrl.h>
#include <wx/splitter.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

// Equity lines over time: one per account
class EquityPanel : public wxPanel {
public:
  struct Line {
    std::string name;
    wxColour colour;
    std::vector<std::pair<long long, double>> pts;   // (journal ts in ns, equity)
  };
  explicit EquityPanel(wxWindow *parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(420, 240)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &EquityPanel::OnPaint, this);
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(); e.Skip(); });
  }
  void SetLines(std::vector<Line> l) {
    lines_ = std::move(l);
    Refresh();
  }

private:
  void OnPaint(wxPaintEvent &) {
    wxAutoBufferedPaintDC dc(this);
    const wxSize sz = GetClientSize();
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    wxFont f = UiFont(8.5), fb = UiFont(9, true);
    Text(dc, "Equity over time (the journal's snapshots and day ends)", 8, 4, pal.text, fb);
    long long t0 = 0, t1 = 0;
    double lo = 1e300, hi = -1e300;
    for(const Line &l : lines_)
      for(const auto &p : l.pts) {
        if(!t0 || p.first < t0) t0 = p.first;
        t1 = std::max(t1, p.first);
        lo = std::min(lo, p.second);
        hi = std::max(hi, p.second);
      }
    if(t1 <= t0 || hi < lo) {
      Text(dc, "Not enough history yet: the equity line starts after a day of trading", 8, sz.y / 2, pal.muted, f);
      return;
    }
    if(hi - lo < 1) {
      hi += 1;
      lo -= 1;
    }
    const int L = 78, R = 10, T = 24, B = 20;
    auto X = [&](long long t) { return L + (int)std::lround((double)(t - t0) / (t1 - t0) * (sz.x - L - R)); };
    auto Y = [&](double v) { return T + (int)std::lround((hi - v) / (hi - lo) * (sz.y - T - B)); };
    dc.SetPen(wxPen(pal.grid, 1));
    for(int k = 0; k <= 4; k++) {
      double v = lo + (hi - lo) * k / 4;
      dc.DrawLine(L, Y(v), sz.x - R, Y(v));
      Text(dc, Money(v), 4, Y(v) - 7, pal.muted, f);
    }
    int lx = L;
    for(const Line &l : lines_) {
      if(l.pts.size() < 1) continue;
      dc.SetPen(wxPen(l.colour, 2));
      for(std::size_t i = 1; i < l.pts.size(); i++)
        dc.DrawLine(X(l.pts[i - 1].first), Y(l.pts[i - 1].second), X(l.pts[i].first), Y(l.pts[i].second));
      Text(dc, l.name + " " + Money(l.pts.back().second), lx, sz.y - B + 3, l.colour, f);
      lx += TextWidth(dc, l.name + " " + Money(l.pts.back().second), f) + 20;
    }
  }
  std::vector<Line> lines_;
};

std::string Instrument(const std::string &s) { return s.size() > 2 && s[1] == ':' ? s.substr(2) : s; }

class PositionsFrame : public OttFrame {
public:
  explicit PositionsFrame(const WindowOptions &o) : OttFrame(o, "OTT Positions and P&L") {
    Button("Refresh", "Read the accounts and the journal again", [this] { Load(); });
    Button("Chart", "Open the chart on the selected position", [this] { Open("ott_chart"); });
    Button("Ticket", "Open the order ticket on the selected position (to close or add; virtual only)", [this] { Open("ott_ticket"); });
    cards_ = new CardsPanel(Body(), 100);
    wxSplitterWindow *split = new wxSplitterWindow(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
    positions_ = new wxListCtrl(split, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(positions_, {{"<Symbol", 190}, {"<Account", 70}, {"Qty", 90}, {"Avg price", 100}, {"Mark", 90}, {"Value", 110},
                             {"Unrealized", 100}, {"P&L %", 70}, {"<Mark from", 80}});
    wxPanel *bottom = new wxPanel(split);
    equity_ = new EquityPanel(bottom);
    closed_ = new wxListCtrl(bottom, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(closed_, {{"<Time", 130}, {"<Symbol", 170}, {"<Side", 60}, {"Qty", 70}, {"Price", 80}, {"Realized", 90}, {"Fee", 60}});
    wxBoxSizer *bs = new wxBoxSizer(wxHORIZONTAL);
    bs->Add(equity_, 1, wxEXPAND | wxRIGHT, 8);
    bs->Add(closed_, 1, wxEXPAND);
    bottom->SetSizer(bs);
    split->SplitHorizontally(positions_, bottom, -300);
    split->SetSashGravity(0.5);
    split->SetMinimumPaneSize(100);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(split, 1, wxEXPAND);
    Finish(s, wxSize(1200, 760));
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    Say("Reading the accounts...");
    cmd_.Run({"positions", "--json"}, [this](const OttResult &r) {
      Positions(r);
      cmd_.Run({"journal", "all", "--events", "all", "--json"}, [this](const OttResult &j) {
        Journal(j);
        cards_->SetCards(cards_v_);
        Say("Read at " + wxDateTime::Now().Format("%H:%M:%S").ToStdString() + ". Virtual accounts.");
        Ready();
      });
    });
  }

  void Positions(const OttResult &r) {
    cards_v_.clear();
    syms_.clear();
    std::vector<std::vector<std::string>> rows;
    if(!r.ok) {
      cards_v_.push_back({"Positions", "no account yet", pal.muted, {r.error}});
      ListFill(positions_, rows);
      return;
    }
    double value = 0, unreal = 0;
    auto pct = [](double u, double basis) { return std::fabs(basis) > 1e-9 ? Fmt("%+.2f%%", u / std::fabs(basis) * 100) : std::string(); };
    const ojson &st = JV(r.json, "stock"), &cr = JV(r.json, "crypto");
    if(st.is_object())
      for(const auto &p : JA(st, "positions")) {
        syms_.push_back(Instrument(JS(p, "instrument")));
        value += JD(p, "market_value");
        unreal += JD(p, "unrealized");
        const double units = JD(p, "qty") * std::max(1.0, JD(p, "multiplier", 1));
        rows.push_back({syms_.back(), "stock", JS(p, "qty"), Num(units ? JD(p, "basis") / units : 0), Num(JD(p, "mark")), Num(JD(p, "market_value")),
                        Num(JD(p, "unrealized")), pct(JD(p, "unrealized"), JD(p, "basis")), JS(p, "mark_source")});
      }
    if(cr.is_object())
      for(const auto &p : JA(cr, "positions")) {
        syms_.push_back(JS(p, "symbol"));
        value += JD(p, "value");
        unreal += JD(p, "unrealized");
        double basis = JD(p, "avg_price") * JD(p, "qty");
        rows.push_back({syms_.back(), "crypto", Num(JD(p, "qty"), 8), Num(JD(p, "avg_price")), Num(JD(p, "mark")), Num(JD(p, "value")),
                        Num(JD(p, "unrealized")), pct(JD(p, "unrealized"), basis), JS(p, "kind")});
      }
    ListFill(positions_, rows);
    double equity = (st.is_object() ? JD(st, "equity") : 0) + (cr.is_object() ? JD(cr, "equity") : 0);
    double realized = (st.is_object() ? JD(st, "realized") : 0) + (cr.is_object() ? JD(cr, "realized") : 0);
    double fees = (st.is_object() ? JD(st, "fees") : 0) + (cr.is_object() ? JD(cr, "fees") : 0);
    cards_v_.push_back({"Equity (both accounts)", Money(equity), pal.text, {std::to_string(rows.size()) + " open positions", "value " + Money(value)}});
    cards_v_.push_back({"Unrealized", Money(unreal, true), unreal >= 0 ? pal.up : pal.down, {"at the marks now"}});
    cards_v_.push_back({"Realized", Money(realized, true), realized >= 0 ? pal.up : pal.down, {"fees " + Money(fees)}});
  }

  void Journal(const OttResult &r) {
    std::vector<EquityPanel::Line> lines = {{"stock and options", pal.accent, {}}, {"crypto", pal.warn, {}}};
    std::vector<std::vector<std::string>> rows;
    int wins = 0, losses = 0;
    if(r.ok)
      for(const auto &e : JA(r.json, "entries")) {
        const std::string ev = JS(e, "event");
        long long ts = e.value("ts", 0LL);
        if((ev == "snapshot" || ev == "end_of_day") && e.contains("equity")) lines[0].pts.push_back({ts, JD(e, "equity")});
        if(ev == "crypto_snapshot" && e.contains("equity")) lines[1].pts.push_back({ts, JD(e, "equity")});
        if((ev == "fill" || ev == "crypto_fill") && std::fabs(JD(e, "realized")) > 1e-9) {
          double rz = JD(e, "realized");
          (rz > 0 ? wins : losses)++;
          rows.push_back({JS(e, "time"), JS(e, "symbol"), e.contains("intent") ? JS(e, "intent") : JS(e, "action"), JS(e, "qty"),
                          Num(JD(e, "price")), Num(rz), Num(JD(e, "fee"))});
        }
      }
    std::reverse(rows.begin(), rows.end());
    ListFill(closed_, rows);
    lines.erase(std::remove_if(lines.begin(), lines.end(), [](const EquityPanel::Line &l) { return l.pts.empty(); }), lines.end());
    equity_->SetLines(lines);
    cards_v_.push_back({"Closing fills", std::to_string(wins + losses), pal.text,
                        {std::to_string(wins) + " won, " + std::to_string(losses) + " lost",
                         wins + losses ? Fmt("%.0f%% won", 100.0 * wins / (wins + losses)) : std::string()}});
  }

  void Open(const std::string &program) {
    long i = ListSelected(positions_);
    std::string err;
    std::vector<std::string> args;
    if(i >= 0 && i < (long)syms_.size()) args.push_back("--symbol=" + syms_[i]);
    if(!opt_.data_dir.empty()) args.push_back("--data-dir=" + opt_.data_dir);
    if(!OpenWindow(program, args, &err)) Say(err, true);
  }

  CardsPanel *cards_ = nullptr;
  std::vector<CardInfo> cards_v_;
  wxListCtrl *positions_ = nullptr, *closed_ = nullptr;
  EquityPanel *equity_ = nullptr;
  std::vector<std::string> syms_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<PositionsFrame>(argc, argv, "ott_positions", "OTT positions and P&L: the open positions, equity over time, closed trades");
}
