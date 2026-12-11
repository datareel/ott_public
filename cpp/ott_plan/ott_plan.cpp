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
// ott_plan: one symbol's full plan (docs/windows.md). A stock: OSA's day trade view (the SIP run on it: score,
// action, entry, stop, targets, reasons), its TAM swing plan (buy range, adds, stop, sell points with dates, the class
// cone), OOA's options plan (the flow read, the lean, defined risk ideas) and OSA's news ratings. A coin: OCA's
// coins in play row (score, direction, plan, reasons). The commands: `ott plan SYM --json`, `ott options SYM --json`,
// `ott news SYM --json`; a coin: `ott cip PAIR --json`.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/notebook.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

std::string N(const ojson &j, const char *k, int d = 2) {
  if(!j.is_object() || !j.contains(k) || !j[k].is_number()) return "-";
  return Num(j[k].get<double>(), d);
}

// An OCC symbol's right and strike (NVDA261218C00130000: C, 130)
bool Occ(const std::string &sym, bool &call, double &strike) {
  if(sym.size() < 15) return false;
  const std::string tail = sym.substr(sym.size() - 9);
  if(tail[0] != 'C' && tail[0] != 'P') return false;
  call = tail[0] == 'C';
  strike = std::atof(tail.substr(1).c_str()) / 1000.0;
  return true;
}

wxTextCtrl *TextPage(wxNotebook *nb, const char *title) {
  wxTextCtrl *t = new wxTextCtrl(nb, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
  t->SetFont(UiFont(9.5));
  nb->AddPage(t, title);
  return t;
}

class PlanFrame : public OttFrame {
public:
  explicit PlanFrame(const WindowOptions &o) : OttFrame(o, "OTT Plan") {
    SymbolBox(o.symbol.empty() ? "NVDA" : o.symbol, [this] { Load(); });
    Button("Refresh", "Read the plan again", [this] { Load(); });
    Button("Chart", "Open the chart with these levels", [this] { Open("ott_chart"); });
    Button("Ticket", "Open the order ticket on this symbol (virtual orders only)", [this] { Open("ott_ticket"); });
    Button("Options", "Open the option chain on this symbol", [this] { Open("ott_chain"); });
    cards_panel_ = new CardsPanel(Body(), 100);
    nb_ = new wxNotebook(Body(), wxID_ANY);
    day_ = TextPage(nb_, "Day trade (OSA SIP)");
    swing_ = TextPage(nb_, "Swing plan (OSA TAM)");
    wxPanel *op = new wxPanel(nb_);
    ideas_ = new wxListCtrl(op, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(ideas_, {{"<Idea", 200}, {"<Lean", 70}, {"<Net", 60}, {"Price", 70}, {"Max loss", 80}, {"Max gain", 80}, {"<Break-even", 120}, {"<Legs", 420}});
    payoff_ = new PayoffPanel(op);
    options_ = new wxTextCtrl(op, wxID_ANY, "", wxDefaultPosition, wxSize(-1, 120), wxTE_MULTILINE | wxTE_READONLY);
    options_->SetFont(UiFont(9.5));
    wxBoxSizer *os = new wxBoxSizer(wxVERTICAL), *orow = new wxBoxSizer(wxHORIZONTAL);
    os->Add(options_, 0, wxEXPAND | wxBOTTOM, 6);
    orow->Add(ideas_, 3, wxEXPAND | wxRIGHT, 6);
    orow->Add(payoff_, 2, wxEXPAND);
    os->Add(orow, 1, wxEXPAND);
    op->SetSizer(os);
    nb_->AddPage(op, "Options (OOA)");
    news_ = new wxListCtrl(nb_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(news_, {{"<Time", 130}, {"<Rating", 90}, {"<Rule", 160}, {"<Hot", 50}, {"<Headline", 640}, {"<Source", 110}});
    nb_->AddPage(news_, "News (OSA)");
    ideas_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { ShowIdea(); });
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_panel_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(nb_, 1, wxEXPAND);
    Finish(s, wxSize(1200, 760));
    CallAfter([this] { Load(); });
  }

private:
  bool Crypto(const std::string &s) const { return s.find('-') != std::string::npos; }

  void Load() {
    const std::string sym = Symbol();
    if(sym.empty()) return;
    cmd_.Cancel();
    ready_ = false;
    sym_ = sym;
    cards_.clear();
    for(wxTextCtrl *t : {day_, swing_, options_}) t->Clear();
    ideas_->DeleteAllItems();
    news_->DeleteAllItems();
    payoff_->Clear();
    SetTitle(wxString::FromUTF8(sym + " - OTT Plan"));
    if(Crypto(sym)) {
      Say("Reading OCA's coins in play row for " + sym + "...");
      cmd_.Run({"cip", sym, "--json"}, [this](const OttResult &r) { Coin(r); Ready(); });
      return;
    }
    Say("Running OSA's day trade view and swing plan on " + sym + "...");
    cmd_.Run({"plan", sym, "--json"}, [this](const OttResult &r) {
      Stock(r);
      Say("Reading OOA's options plan for " + sym_ + "...");
      cmd_.Run({"options", sym_, "--json"}, [this](const OttResult &o) {
        Options(o);
        Say("Reading the news for " + sym_ + "...");
        cmd_.Run({"news", sym_, "--hours", "48", "--json"}, [this](const OttResult &n) {
          News(n);
          Say(sym_ + ": the plan read at " + wxDateTime::Now().Format("%H:%M:%S").ToStdString() +
              ". Not financial advice: OSA's, OOA's and OCA's methods on public data; you decide every trade.");
          Ready();
        });
      }, 300);
    }, 300);
  }

  void Stock(const OttResult &r) {
    if(!r.ok) {
      day_->SetValue(wxString::FromUTF8("No plan: " + r.error));
      cards_.push_back({"Day trade (SIP)", "-", pal.muted, {r.error}});
      cards_panel();
      return;
    }
    // the SIP row of the symbol
    ojson row;
    const ojson &sip = JV(r.json, "sip");
    if(sip.is_object())
      for(const auto &x : JA(sip, "scored"))
        if(JS(x, "Ticker") == sym_) row = x;
    if(row.is_object()) {
      const std::string side = JS(row, "Side");
      cards_.push_back({"Day trade (OSA SIP) score " + N(row, "SIP_Score", 1), JS(row, "Action"),
                        JS(row, "Direction") == "UP" ? pal.up : JS(row, "Direction") == "DOWN" ? pal.down : pal.text,
                        {"entry " + N(row, "Entry") + "  stop " + N(row, "Stop"), "target 1 " + N(row, "Target_1") + "  target 2 " + N(row, "Target_2"),
                         side + ", close " + N(row, "Close") + ", RVOL " + N(row, "RVOL")}});
      std::string t = sym_ + "  " + JS(row, "Company") + "\n\n";
      for(const char *k : {"Action", "Direction", "Side", "SIP_Score", "Activity_Score", "Setup_Score", "Close", "Change", "Gap", "RVOL",
                           "ATR_14", "ATR_Pct", "RSI_14", "ADX_14", "VWAP_20", "EMA_9", "EMA_20", "High_20", "Low_20", "High_52W", "Low_52W",
                           "Entry", "Stop", "Target_1", "Target_2", "Risk_Per_Share", "Runup_P50", "Runup_P85", "Dip_P40", "Dip_P90",
                           "Float_Shares", "Short_Percent_Of_Float", "Days_To_Cover", "Market_Cap", "Sector", "Industry",
                           "News_Rating", "Latest_News", "Earnings_Timestamp", "Reasons"}) {
        if(!row.contains(k) || row[k].is_null()) continue;
        t += std::string(k) + ": " + (row[k].is_string() ? row[k].get<std::string>() : row[k].is_number_float() ? Num(row[k].get<double>(), 4) : row[k].dump()) + "\n";
      }
      for(const auto &sh : JA(sip, "shorts"))
        if(JS(sh, "Ticker") == sym_)
          t += "\nShort day trade: sell short " + N(sh, "Short_Entry") + ", add " + N(sh, "Short_Add") + ", stop " + N(sh, "Stop_Cover") +
               ", cover " + N(sh, "Cover_Target_1") + " / " + N(sh, "Cover_Target_2") + ", squeeze risk " + JS(sh, "Squeeze_Risk") + "\n";
      day_->SetValue(wxString::FromUTF8(t));
    } else {
      cards_.push_back({"Day trade (OSA SIP)", "not scored", pal.muted, {"OSA's pre-screen left it out"}});
      day_->SetValue(wxString::FromUTF8(sym_ + " was not scored by OSA's stocks in play run (its pre-screen: price, volume, move)."));
    }
    // the swing plan
    const ojson &sw = JV(r.json, "swing");
    ojson pick;
    if(sw.is_object())
      for(const auto &p : JA(sw, "picks"))
        if(JS(p, "ticker") == sym_) pick = p;
    const ojson &prow = JV(pick, "row"), &pl = JV(pick, "plan");
    if(pl.is_object()) {
      std::string sell1 = pl.contains("targets") && !pl["targets"].empty() ? N(pl["targets"][0], "price") : "-";
      cards_.push_back({"Swing (OSA TAM) score " + N(prow, "Score", 1), JS(prow, "Rating") + "  " + JS(pl, "status"), pal.up,
                        {"buy " + N(pl, "entry_low") + " - " + N(pl, "entry_high") + " by " + JS(pl, "entry_by"),
                         "stop " + N(pl, "stop") + "  sell 1 " + sell1, JS(pl, "time_stop_text")}});
      std::string t = sym_ + "  " + JS(prow, "Rating") + "  score " + N(prow, "Score", 1) + "  price " + N(prow, "Price") + "\n\n";
      t += "Plan: " + JS(pl, "status") + (JS(pl, "close_reason").empty() ? "" : ": " + JS(pl, "close_reason")) + "\n";
      t += "Buy " + N(pl, "entry_low") + " - " + N(pl, "entry_high") + " by " + JS(pl, "entry_by") + "\n";
      for(const auto &ad : JA(pl, "adds")) t += JS(ad, "label") + " " + N(ad, "price") + "\n";
      t += "Stop " + N(pl, "stop") + "  (" + JS(pl, "stop_text") + ")\n";
      for(const auto &x : JA(pl, "targets"))
        t += JS(x, "label") + " " + N(x, "price") + " (sell " + N(x, "part") + " of the position) by about " + JS(x, "eta") + "\n";
      if(!JS(pl, "time_stop_text").empty()) t += JS(pl, "time_stop_text") + "\n";
      const ojson &cone = JV(pick, "cone");
      const ojson hz = JV(cone, "horizons");
      for(auto it = hz.begin(); it != hz.end(); ++it)
          t += "Cone " + it.key() + " trading days, 80% of outcomes: " + N(it.value(), "q10") + " - " + N(it.value(), "q90") + "\n";
      for(const auto &w : JA(pick, "warnings")) t += "Warning " + JS(w, "level") + ": " + JS(w, "text") + "\n";
      t += "\nWhy: " + JS(prow, "Reasons") + "\n";
      swing_->SetValue(wxString::FromUTF8(t));
    } else {
      std::string why = JS(pick, "error");
      if(why.empty()) why = JS(prow, "No_Plan");
      cards_.push_back({"Swing (OSA TAM)", pick.is_object() ? JS(prow, "Rating") : "-", pal.muted, {"no swing plan", why}});
      swing_->SetValue(wxString::FromUTF8("No swing plan today" + (why.empty() ? std::string() : ": " + why) +
                                          (JS(prow, "Reasons").empty() ? "" : "\n\nWhy: " + JS(prow, "Reasons"))));
    }
    cards_panel();
  }

  void Options(const OttResult &r) {
    if(!r.ok) {
      options_->SetValue(wxString::FromUTF8("No options plan: " + r.error));
      cards_.push_back({"Options (OOA)", "-", pal.muted, {r.error}});
      cards_panel();
      return;
    }
    const ojson &p = r.json;
    const ojson &lean = JV(p, "lean"), &rd = JV(p, "read"), &fs = JV(p, "flow_side");
    std::string ls = JS(lean, "lean");
    cards_.push_back({"Options lean (OOA)", ls.empty() ? "-" : ls, ls == "bullish" ? pal.up : ls == "bearish" ? pal.down : pal.text,
                      {"calls / puts " + N(rd, "call_put_ratio") + " (" + JS(rd, "tag") + ")",
                       "calls bought " + N(fs, "calls_bought_pct", 0) + "%, puts bought " + N(fs, "puts_bought_pct", 0) + "%",
                       JV(p, "flow_signal").is_object() ? "OOA flow rule: " + JS(p["flow_signal"], "signal") : "no OOA flow signal"}});
    std::string t = "Lean " + ls + " (score " + JS(lean, "score") + ")\n";
    for(const auto &v : JA(lean, "votes")) t += "  " + JS(v, "vote") + "  " + JS(v, "why") + "\n";
    t += JS(p, "note");
    options_->SetValue(wxString::FromUTF8(t));
    ideas_json_ = JA(p, "ideas");
    spot_ = JD(p, "spot");
    std::vector<std::vector<std::string>> rows;
    for(const auto &i : ideas_json_) {
      std::string legs, be;
      for(const auto &l : JA(i, "legs")) legs += (legs.empty() ? "" : ", ") + JS(l, "intent") + " " + JS(l, "symbol") + " " + N(l, "price");
      for(const auto &b : JA(i, "breakevens")) be += (be.empty() ? "" : " / ") + (b.is_number() ? Num(b.get<double>()) : "");
      const ojson &mg = JV(i, "max_gain");
      rows.push_back({std::string(i.value("favored", false) ? "* " : "") + JS(i, "method"), JS(i, "lean"), JS(i, "net_kind"),
                      Num(std::fabs(JD(i, "net"))), N(i, "max_loss", 0), mg.is_string() ? mg.get<std::string>() : N(i, "max_gain", 0), be, legs});
    }
    ListFill(ideas_, rows);
    if(!rows.empty()) ideas_->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
    cards_panel();
  }

  // The payoff at expiry of the selected idea, from its legs (per contract: 100 shares)
  void ShowIdea() {
    long k = ListSelected(ideas_);
    if(k < 0 || k >= (long)ideas_json_.size()) return;
    const ojson &i = ideas_json_[k];
    std::vector<std::pair<double, double>> curve;
    double lo = 1e300, hi = 0;
    for(const auto &l : JA(i, "legs")) {
      bool call;
      double k2;
      if(!Occ(JS(l, "symbol"), call, k2)) return;
      lo = std::min(lo, k2);
      hi = std::max(hi, k2);
    }
    if(hi <= 0) return;
    double c = spot_ > 0 ? spot_ : (lo + hi) / 2, span = std::max(hi - lo, c * 0.1);
    lo = std::min(lo, c) - span;
    hi = std::max(hi, c) + span;
    for(int s = 0; s <= 200; s++) {
      double x = lo + (hi - lo) * s / 200, pl = 0;
      for(const auto &l : JA(i, "legs")) {
        bool call = true;
        double k2 = 0, px = JD(l, "price");
        Occ(JS(l, "symbol"), call, k2);
        double v = call ? std::max(0.0, x - k2) : std::max(0.0, k2 - x);
        bool buy = JS(l, "intent") == "BTO";
        pl += (buy ? v - px : px - v) * 100;
      }
      curve.push_back({x, pl});
    }
    payoff_->SetCurve(curve, spot_, JS(i, "method") + " at expiry (per contract)");
  }

  void News(const OttResult &r) {
    std::vector<std::vector<std::string>> rows;
    int hot = 0;
    std::string top;
    if(r.ok)
      for(const auto &s : JA(r.json, "symbols"))
        for(const auto &it : JA(s, "items")) {
          const ojson &fs = JV(it, "for_symbol"), &h = JV(it, "hot");
          bool is_hot = h.is_object() && h.value("hot", false);
          hot += is_hot;
          if(top.empty()) top = JS(fs, "rating");
          rows.push_back({JS(it, "time").substr(0, 16), JS(fs, "rating"), JS(fs, "rule"), is_hot ? "hot" : "", JS(it, "title"), JS(it, "publisher").empty() ? JS(it, "source") : JS(it, "publisher")});
        }
    ListFill(news_, rows);
    cards_.push_back({"News (OSA) 48 hours", std::to_string(rows.size()) + " items", rows.empty() ? pal.muted : pal.text,
                      {r.ok ? "newest rated " + (top.empty() ? std::string("-") : top) : r.error, std::to_string(hot) + " pass the hot list test"}});
    cards_panel();
  }

  void Coin(const OttResult &r) {
    if(!r.ok) {
      day_->SetValue(wxString::FromUTF8("No coins in play row: " + r.error));
      Say(sym_ + ": " + r.error, true);
      return;
    }
    const ojson &x = r.json;
    int d = JD(x, "Close") < 1 ? 6 : 2;
    cards_.push_back({"Coins in play (OCA) score " + N(x, "CIP_Score", 1), JS(x, "Action"),
                      JS(x, "Direction") == "UP" ? pal.up : JS(x, "Direction") == "DOWN" ? pal.down : pal.text,
                      {"entry " + N(x, "Entry", d) + "  stop " + N(x, "Stop", d), "target 1 " + N(x, "Target_1", d) + "  target 2 " + N(x, "Target_2", d),
                       JS(x, "Side") + ", close " + N(x, "Close", d)}});
    cards_.push_back({"Moves", N(x, "Change_24h", 4), pal.text, {"1h " + N(x, "Change_1h", 4) + "  4h " + N(x, "Change_4h", 4), "RVOL " + N(x, "RVOL")}});
    std::string t = sym_ + "  OCA coins in play\n\n";
    for(auto it = x.begin(); it != x.end(); ++it) {
      if(it.value().is_null()) continue;
      t += it.key() + ": " + (it.value().is_string() ? it.value().get<std::string>() : it.value().is_number_float() ? Num(it.value().get<double>(), d + 2) : it.value().dump()) + "\n";
    }
    day_->SetValue(wxString::FromUTF8(t));
    nb_->SetPageText(0, "Coins in play (OCA CIP)");
    cards_panel();
    Say(sym_ + ": OCA's coins in play. Not financial advice.");
  }

  void cards_panel() { cards_view()->SetCards(cards_); }
  CardsPanel *cards_view() { return cards_panel_; }

  void Open(const std::string &program) {
    std::string err;
    std::vector<std::string> args = {"--symbol=" + Symbol()};
    if(!opt_.data_dir.empty()) args.push_back("--data-dir=" + opt_.data_dir);
    if(!OpenWindow(program, args, &err)) Say(err, true);
  }

  std::string sym_;
  double spot_ = 0;
  ojson ideas_json_;
  std::vector<CardInfo> cards_;
  CardsPanel *cards_panel_ = nullptr;
  wxNotebook *nb_ = nullptr;
  wxTextCtrl *day_ = nullptr, *swing_ = nullptr, *options_ = nullptr;
  wxListCtrl *ideas_ = nullptr, *news_ = nullptr;
  PayoffPanel *payoff_ = nullptr;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<PlanFrame>(argc, argv, "ott_plan", "OTT plan: one symbol's day trade view, swing plan, options plan and news");
}
