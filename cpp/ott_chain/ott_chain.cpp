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
// ott_chain: the option chain with payoff and Greeks (docs/windows.md). The near-the-money chain of the first expiries
// from `ott options SYM --chain --json` (OOA's reads on the public chain: bid, ask, open interest, volume, IV and delta
// by Black-Scholes on the mid), calls on the left, puts on the right of each strike. A double click on a call or a put
// adds it to the position builder (a second double click on the same side sells it); the builder shows the legs, the
// net debit or credit at the bid / ask, the position's delta, and its payoff at expiry. OOA's flow read and lean are on
// top. Nothing is ordered here: the ticket places virtual orders.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

struct Quote {
  std::string symbol, expiry, right;
  int days = 0;
  double strike = 0, bid = 0, ask = 0, iv = NAN, delta = NAN;
  long long oi = -1, volume = -1;
};

struct BLeg {
  Quote q;
  int qty = 1;   // > 0 bought, < 0 sold
};

std::string Opt(double v, const char *f) { return std::isnan(v) ? std::string("-") : Fmt(f, v); }
std::string Cnt(long long v) { return v < 0 ? std::string("-") : Num((double)v, 0); }

class ChainFrame : public OttFrame {
public:
  explicit ChainFrame(const WindowOptions &o) : OttFrame(o, "OTT Option Chain"), first_legs_(o.legs) {
    SymbolBox(o.symbol.empty() ? "SPY" : o.symbol, [this] { Load(); });
    Label("Expiry");
    expiry_ = Choice({"-"}, 0, [this] { Fill(); });
    Label("Strikes each side");
    strikes_ = Choice({"6", "10", "15", "25"}, 1, [this] { Load(); });
    Button("Refresh", "Read the chain again", [this] { Load(); });
    Button("Clear legs", "Empty the position builder", [this] { legs_.clear(); Builder(); });
    Button("Ticket", "Open the order ticket with the builder's legs (a preview first; virtual orders)", [this] {
      if(legs_.empty()) {
        Say("Double click a call or a put first", true);
        return;
      }
      OpenWindow("ott_ticket", {"--legs=" + TicketLegs()});
    });
    cards_ = new CardsPanel(Body(), 100);
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"C delta", 62}, {"C IV", 58}, {"C OI", 70}, {"C vol", 64}, {"C bid", 64}, {"C ask", 64}, {"Strike", 80},
                        {"P bid", 64}, {"P ask", 64}, {"P vol", 64}, {"P OI", 70}, {"P IV", 58}, {"P delta", 62}});
    list_->SetToolTip("Double click the left half for the call, the right half for the put: it joins the builder");
    list_->Bind(wxEVT_LEFT_DCLICK, [this](wxMouseEvent &e) { Pick(e.GetPosition()); });
    legs_view_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 130), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(legs_view_, {{"<Leg", 60}, {"<Contract", 190}, {"Qty", 50}, {"Price", 70}, {"Delta", 70}, {"IV", 60}});
    legs_view_->SetToolTip("Delete removes the selected leg");
    legs_view_->Bind(wxEVT_KEY_DOWN, [this](wxKeyEvent &e) {
      long i = ListSelected(legs_view_);
      if((e.GetKeyCode() == WXK_DELETE || e.GetKeyCode() == WXK_BACK) && i >= 0 && i < (long)legs_.size()) {
        legs_.erase(legs_.begin() + i);
        Builder();
      } else
        e.Skip();
    });
    builder_ = new wxStaticText(Body(), wxID_ANY, "Double click a call (left half) or a put (right half) to build a position");
    builder_->SetForegroundColour(pal.text2);
    payoff_ = new PayoffPanel(Body());
    wxBoxSizer *right = new wxBoxSizer(wxVERTICAL);
    right->Add(legs_view_, 0, wxEXPAND | wxBOTTOM, 6);
    right->Add(builder_, 0, wxEXPAND | wxBOTTOM, 6);
    right->Add(payoff_, 1, wxEXPAND);
    wxBoxSizer *row = new wxBoxSizer(wxHORIZONTAL);
    row->Add(list_, 3, wxEXPAND | wxRIGHT, 8);
    row->Add(right, 2, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(row, 1, wxEXPAND);
    Finish(s, wxSize(1350, 760));
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    const std::string sym = Symbol();
    if(sym.empty()) return;
    const std::string n = strikes_->GetString(strikes_->GetSelection()).ToStdString();
    Say("Reading " + sym + "'s option chain...");
    SetTitle(wxString::FromUTF8(sym + " - OTT Option Chain"));
    cmd_.Run({"options", sym, "--chain", "--expiries", "4", "--strikes", n, "--json"}, [this, sym](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(sym + ": " + r.error, true);
        return;
      }
      quotes_.clear();
      legs_.clear();
      spot_ = JD(r.json, "spot");
      std::set<std::string> exps;
      for(const auto &c : JA(r.json, "chain")) {
        Quote q;
        q.symbol = JS(c, "symbol");
        q.expiry = JS(c, "expiry");
        q.right = JS(c, "right");
        q.days = (int)JD(c, "days");
        q.strike = JD(c, "strike");
        q.bid = JD(c, "bid");
        q.ask = JD(c, "ask");
        if(c.contains("iv") && c["iv"].is_number()) q.iv = c["iv"].get<double>();
        if(c.contains("delta") && c["delta"].is_number()) q.delta = c["delta"].get<double>();
        q.oi = (long long)JD(c, "open_interest", -1);
        q.volume = (long long)JD(c, "volume", -1);
        quotes_.push_back(q);
        exps.insert(q.expiry);
      }
      for(const std::string &leg : Split(first_legs_)) {   // --legs: the builder to start with
        std::size_t colon = leg.find(':'), star = leg.find('*');
        if(colon == std::string::npos) continue;
        std::string occ = leg.substr(colon + 1, star == std::string::npos ? std::string::npos : star - colon - 1);
        int n = star == std::string::npos ? 1 : std::max(1, std::atoi(leg.c_str() + star + 1));
        for(const Quote &q : quotes_)
          if(q.symbol == occ && legs_.size() < 4) legs_.push_back({q, leg[0] == 'S' ? -n : n});
      }
      first_legs_.clear();
      expiry_->Clear();
      for(const auto &e : exps) expiry_->Append(wxString::FromUTF8(e));
      if(!exps.empty()) expiry_->SetSelection(0);
      const ojson &p = r.json;
      const ojson &rd = JV(p, "read"), &fs = JV(p, "flow_side"), &ln = JV(p, "lean");
      std::vector<CardInfo> cards = {
          {sym + " price", Num(spot_), pal.text, {"chain from " + JS(p, "chain_source"), JS(p, "time").substr(0, 16) + " ET"}},
          {"Flow (OOA)", JS(rd, "tag").empty() ? "-" : JS(rd, "tag"), pal.text,
           {"calls " + Num(JD(rd, "call_volume"), 0) + "  puts " + Num(JD(rd, "put_volume"), 0), "calls / puts " + Num(JD(rd, "call_put_ratio")),
            "calls bought " + Num(JD(fs, "calls_bought_pct"), 0) + "%, puts bought " + Num(JD(fs, "puts_bought_pct"), 0) + "%"}},
          {"Lean (OOA)", JS(ln, "lean").empty() ? "-" : JS(ln, "lean"), JS(ln, "lean") == "bullish" ? pal.up : JS(ln, "lean") == "bearish" ? pal.down : pal.text,
           {"score " + JS(ln, "score"), JV(p, "flow_signal").is_object() ? "flow rule: " + JS(p["flow_signal"], "signal") : "no flow rule signal"}}};
      cards_->SetCards(cards);
      Fill();
      Builder();
      Say(sym + ": " + std::to_string(quotes_.size()) + " options, " + std::to_string(exps.size()) +
          " expiries. Not financial advice; the ticket places virtual orders.");
    }, 300);
  }

  void Fill() {
    const std::string e = expiry_->GetCount() ? expiry_->GetString(expiry_->GetSelection()).ToStdString() : "";
    std::map<double, std::pair<const Quote *, const Quote *>> rows;
    for(const Quote &q : quotes_)
      if(q.expiry == e) (q.right == "C" ? rows[q.strike].first : rows[q.strike].second) = &q;
    rows_.clear();
    std::vector<std::vector<std::string>> cells;
    for(const auto &kv : rows) {
      const Quote *c = kv.second.first, *p = kv.second.second;
      rows_.push_back(kv.second);
      cells.push_back({c ? Opt(c->delta, "%+.2f") : "", c ? Opt(c->iv * 100, "%.0f%%") : "", c ? Cnt(c->oi) : "", c ? Cnt(c->volume) : "",
                       c ? Num(c->bid) : "", c ? Num(c->ask) : "", Num(kv.first) + (std::fabs(kv.first - spot_) < 1e-9 ? "" : ""),
                       p ? Num(p->bid) : "", p ? Num(p->ask) : "", p ? Cnt(p->volume) : "", p ? Cnt(p->oi) : "",
                       p ? Opt(p->iv * 100, "%.0f%%") : "", p ? Opt(p->delta, "%+.2f") : ""});
    }
    list_->DeleteAllItems();
    ListFill(list_, cells);
    // the strikes in the money shaded, the one nearest the price marked
    for(std::size_t i = 0; i < rows_.size(); i++) {
      double k = rows_[i].first ? rows_[i].first->strike : rows_[i].second->strike;
      list_->SetItemBackgroundColour(i, k < spot_ ? pal.surface2 : pal.surface);
    }
  }

  void Pick(const wxPoint &pt) {
    int flags = 0;
    long i = list_->HitTest(pt, flags);
    if(i < 0 || i >= (long)rows_.size()) return;
    int half = 0;
    for(int c = 0; c < 6; c++) half += list_->GetColumnWidth(c);
    half += list_->GetColumnWidth(6) / 2;
    const Quote *q = pt.x < half ? rows_[i].first : rows_[i].second;
    if(!q) return;
    for(BLeg &l : legs_)
      if(l.q.symbol == q->symbol) {   // again: one more sold
        l.qty -= 1;
        if(l.qty == 0) legs_.erase(std::find_if(legs_.begin(), legs_.end(), [&](const BLeg &x) { return x.q.symbol == q->symbol; }));
        Builder();
        return;
      }
    if(legs_.size() >= 4) {
      Say("The builder holds 4 legs (the ticket's combo limit)", true);
      return;
    }
    legs_.push_back({*q, 1});
    Builder();
  }

  // The legs, the net at the bid / ask (buy at the ask, sell at the bid), the delta, the payoff at expiry
  void Builder() {
    std::vector<std::vector<std::string>> cells;
    double net = 0, delta = 0, lo = 1e300, hi = 0;
    for(const BLeg &l : legs_) {
      double px = l.qty > 0 ? l.q.ask : l.q.bid;
      net += px * l.qty * 100;
      if(!std::isnan(l.q.delta)) delta += l.q.delta * l.qty * 100;
      lo = std::min(lo, l.q.strike);
      hi = std::max(hi, l.q.strike);
      cells.push_back({l.qty > 0 ? "buy" : "sell", l.q.symbol, std::to_string(std::abs(l.qty)), Num(px), Opt(l.q.delta, "%+.2f"),
                       Opt(l.q.iv * 100, "%.0f%%")});
    }
    legs_view_->DeleteAllItems();
    ListFill(legs_view_, cells);
    if(legs_.empty()) {
      builder_->SetLabel("Double click a call (left half) or a put (right half) to build a position");
      payoff_->Clear();
      return;
    }
    builder_->SetLabel(wxString::FromUTF8((net >= 0 ? "net debit " : "net credit ") + Money(std::fabs(net)) + "   position delta " +
                                          Fmt("%+.0f", delta) + " shares\nticket legs: " + TicketLegs()));
    const double c = spot_ > 0 ? spot_ : (lo + hi) / 2, span = std::max(hi - lo, c * 0.1);
    std::vector<std::pair<double, double>> curve;
    const double a = std::min(lo, c) - span, b = std::max(hi, c) + span;
    for(int s = 0; s <= 240; s++) {
      double x = a + (b - a) * s / 240, pl = -net;
      for(const BLeg &l : legs_) pl += (l.q.right == "C" ? std::max(0.0, x - l.q.strike) : std::max(0.0, l.q.strike - x)) * l.qty * 100;
      curve.push_back({x, pl});
    }
    payoff_->SetCurve(curve, spot_, "The builder's payoff at expiry");
  }

  std::string TicketLegs() const {
    std::string occ;
    for(const BLeg &l : legs_)
      occ += (occ.empty() ? "" : "|") + std::string(l.qty > 0 ? "BTO" : "STO") + ":" + l.q.symbol + "*" + std::to_string(std::abs(l.qty));
    return occ;
  }

  static std::vector<std::string> Split(const std::string &s) {
    std::vector<std::string> out;
    std::size_t at = 0;
    while(at < s.size()) {
      std::size_t bar = s.find('|', at);
      out.push_back(s.substr(at, bar == std::string::npos ? std::string::npos : bar - at));
      at = bar == std::string::npos ? s.size() : bar + 1;
    }
    return out;
  }

  std::string first_legs_;
  wxChoice *expiry_ = nullptr, *strikes_ = nullptr;
  wxListCtrl *list_ = nullptr, *legs_view_ = nullptr;
  wxStaticText *builder_ = nullptr;
  CardsPanel *cards_ = nullptr;
  PayoffPanel *payoff_ = nullptr;
  std::vector<Quote> quotes_;
  std::vector<std::pair<const Quote *, const Quote *>> rows_;
  std::vector<BLeg> legs_;
  double spot_ = 0;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<ChainFrame>(argc, argv, "ott_chain", "OTT option chain: OOA's chain reads, a position builder with its payoff and delta");
}
