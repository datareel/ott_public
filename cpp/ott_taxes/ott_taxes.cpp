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
// ott_taxes: the taxes (docs/windows.md, docs/tax.md). From `ott tax ... --json` on the tax records (<data>/tax:
// your real trades, imported from the broker's CSV): the year's realized gains (short, long, Section 1256) and the
// estimate (the trades' tax, the next dollar's rate, the 0% room), the open lots with their gains and the day each
// turns long term, the closed lots, the wash sales, the harvest list (what to sell to offset the gains, what waits
// for a wash window) and the wash sale check before a buy. Prices for the open lots: typed in (NVDA=150 TSLA=240) or
// Fetch (a read-only quote read). Planning estimates only, not tax advice.
// ----------------------------------------------------------- //
#include <sstream>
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

class TaxesFrame : public OttFrame {
public:
  explicit TaxesFrame(const WindowOptions &o) : OttFrame(o, "OTT Taxes") {
    Label("Prices");
    prices_ = new wxTextCtrl(root_, wxID_ANY, "", wxDefaultPosition, wxSize(200, -1), wxTE_PROCESS_ENTER);
    prices_->SetHint("NVDA=150 TSLA=240");
    prices_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { Load(); });
    bar_->Add(prices_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    fetch_ = Check("Fetch", false, [this] { Load(); });
    fetch_->SetToolTip("Read the open lots' prices from the data sources (read only)");
    Label("Harvest");
    mode_ = Choice({"st", "all"}, 1, [this] { Load(); });
    mode_->SetToolTip("st: offset the net short-term gain; all: every net gain plus the $3,000 loss limit");
    Button("Refresh", "Read the tax records again", [this] { Load(); });
    Button("Import...", "Import the broker's trades CSV (ott tax import)", [this] { Import(); });
    Label("Wash check");
    SymbolBox(o.symbol, [this] { Wash(); }, 90);
    Button("Check", "Would buying it now wash a recent loss?", [this] { Wash(); });
    cards_ = new CardsPanel(Body(), 104);
    nb_ = new wxNotebook(Body(), wxID_ANY);
    auto page = [this](const char *title, const std::vector<std::pair<std::string, int>> &cols) {
      wxListCtrl *l = new wxListCtrl(nb_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
      ListColumns(l, cols);
      nb_->AddPage(l, title);
      return l;
    };
    summary_ = page("Realized", {{"<", 260}, {"Proceeds", 130}, {"Cost", 130}, {"Wash adj", 110}, {"Gain", 130}});
    lots_ = page("Open lots", {{"Lot", 50}, {"<Account", 90}, {"<Symbol", 170}, {"<Side", 50}, {"Qty", 80}, {"<Opened", 100}, {"Basis", 110},
                               {"Value", 110}, {"Gain", 110}, {"<Term", 220}});
    closed_ = page("Closed lots", {{"Lot", 50}, {"<Account", 90}, {"<Symbol", 170}, {"Qty", 80}, {"<Acquired", 100}, {"<Sold", 100},
                                   {"Gain", 110}, {"<Term", 60}, {"<W", 30}});
    washes_ = page("Wash sales", {{"<Sold", 100}, {"<Symbol", 120}, {"Qty", 70}, {"Lot", 50}, {"Disallowed", 110}, {"<Into", 260}, {"<Note", 300}});
    harvest_ = page("Harvest", {{"<Do", 70}, {"<Symbol", 150}, {"Lot", 50}, {"<Account", 90}, {"Qty", 80}, {"Price", 100}, {"Loss", 110},
                                {"<Term", 80}, {"<Why / keep the exposure", 480}});
    wash_ = page("Wash check", {{"<", 80}, {"<What it says", 900}});
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(nb_, 1, wxEXPAND);
    Finish(s, wxSize(1350, 760));
    CallAfter([this] { Load(); });
  }

private:
  std::vector<std::string> PriceArgs() const {
    std::vector<std::string> a;
    std::istringstream in(prices_->GetValue().ToStdString());
    std::string w;
    while(in >> w)
      if(w.find('=') != std::string::npos) a.insert(a.end(), {"--price", w});
    if(fetch_->GetValue()) a.push_back("--fetch");
    return a;
  }

  void Load() {
    Say("Reading the tax records...");
    cmd_.Run({"tax", "report", "--json"}, [this](const OttResult &r) {
      report_ = r.ok ? r.json : ojson();
      if(!r.ok) Say(r.error, true);
      cmd_.Run({"tax", "estimate", "--json"}, [this](const OttResult &e) {
        estimate_ = e.ok ? e.json : ojson();
        std::vector<std::string> a = {"tax", "lots", "--json"};
        auto p = PriceArgs();
        a.insert(a.end(), p.begin(), p.end());
        cmd_.Run(a, [this](const OttResult &l) {
          lots_json_ = l.ok ? l.json : ojson();
          std::vector<std::string> h = {"tax", "harvest", "--mode", mode_->GetString(mode_->GetSelection()).ToStdString(), "--json"};
          auto p2 = PriceArgs();
          h.insert(h.end(), p2.begin(), p2.end());
          cmd_.Run(h, [this](const OttResult &hv) {
            harvest_json_ = hv.ok ? hv.json : ojson();
            Fill();
            Ready();
          }, 180);
        }, 180);
      });
    });
  }

  void Fill() {
    const ojson &g = report_, &e = estimate_;
    const ojson &st = JV(g, "short"), &lt = JV(g, "long");
    std::vector<std::vector<std::string>> rows = {
        {"Short term (8949 part I)", Money(JD(st, "proceeds")), Money(JD(st, "cost")), Money(JD(st, "wash_adj")), Money(JD(st, "gain"), true)},
        {"Long term (8949 part II)", Money(JD(lt, "proceeds")), Money(JD(lt, "cost")), Money(JD(lt, "wash_adj")), Money(JD(lt, "gain"), true)},
        {"Section 1256 (6781: 60% long, 40% short)", "", "", "", Money(JD(g, "sec1256"), true)},
        {"Net", "", "", "", Money(JD(g, "net"), true)}};
    if(g.contains("by_account") && g["by_account"].size() > 1)
      for(auto it = g["by_account"].begin(); it != g["by_account"].end(); ++it) rows.push_back({"  account " + it.key(), "", "", "", Money(it.value().get<double>(), true)});
    for(const auto &f : JA(g, "flags")) rows.push_back({"flag " + JS(f, "day") + " " + JS(f, "symbol"), "", "", "", JS(f, "text")});
    for(const auto &n : JA(g, "notes")) rows.push_back({"note", "", "", "", n.is_string() ? n.get<std::string>() : n.dump()});
    summary_->DeleteAllItems();
    ListFill(summary_, rows);
    // the open and closed lots
    rows.clear();
    for(const auto &l : JA(lots_json_, "lots")) {
      std::string term = l.value("sec1256", false) ? "1256 (60/40)" : JS(l, "side") == "short" ? "short sale"
                       : l.value("long_term", false) ? "long" : "short until " + JS(l, "long_term_on");
      if(JD(l, "wash_adj") > 0) term += ", wash +" + Money(JD(l, "wash_adj"));
      const bool priced = l.value("priced", false);
      rows.push_back({JS(l, "id"), JS(l, "account"), JS(l, "symbol"), JS(l, "side"), Fmt("%.8g", JD(l, "qty")), JS(l, "opened"), Money(JD(l, "basis")),
                      priced ? Money(JD(l, "value")) : "-", priced ? Money(JD(l, "gain"), true) : "-", term});
    }
    lots_->DeleteAllItems();
    ListFill(lots_, rows);
    rows.clear();
    for(const auto &c : JA(lots_json_, "closed"))
      rows.push_back({JS(c, "lot"), JS(c, "account"), JS(c, "symbol"), Fmt("%.8g", JD(c, "qty")), JS(c, "acquired"), JS(c, "sold"),
                      Money(JD(c, "gain"), true), JS(c, "term"), c.value("wash", false) ? "W" : ""});
    closed_->DeleteAllItems();
    ListFill(closed_, rows);
    rows.clear();
    for(const auto &w : JA(g, "washes"))
      rows.push_back({JS(w, "sold"), JS(w, "symbol"), Fmt("%.8g", JD(w, "qty")), JS(w, "lot"), Money(JD(w, "disallowed")),
                      "lot #" + JS(w, "replacement_lot") + " " + JS(w, "replacement_symbol") + " bought " + JS(w, "replacement_day") + " (" +
                          JS(w, "replacement_account") + ")",
                      w.value("permanent", false) ? "PERMANENTLY lost (an IRA buy)" : "added to the replacement's basis"});
    washes_->DeleteAllItems();
    ListFill(washes_, rows);
    rows.clear();
    const ojson &h = harvest_json_;
    for(const auto &pk : JA(h, "picks")) {
      const bool trim = JD(pk, "qty") < JD(pk, "lot_qty") - 1e-9;
      std::string why = JS(pk, "note");
      std::string repl;
      for(const auto &x : JA(pk, "replacements")) repl += (repl.empty() ? "" : " ") + x.get<std::string>();
      if(!repl.empty()) why += "; to keep the exposure: " + repl;
      rows.push_back({trim ? "TRIM" : pk.value("short", false) ? "COVER" : "SELL", JS(pk, "symbol"), JS(pk, "lot"), JS(pk, "account"),
                      Fmt("%.8g", JD(pk, "qty")), Money(JD(pk, "price")), Money(JD(pk, "loss"), true),
                      pk.value("long_term", false) ? "long" : "short", why});
    }
    for(const auto &b : JA(h, "blocked"))
      rows.push_back({"WAIT", JS(b, "symbol"), JS(b, "lot"), "", "", "", Money(JD(b, "loss"), true), "", JS(b, "why")});
    for(const auto &n : JA(h, "gain_notes")) rows.push_back({"gain", "", "", "", "", "", "", "", n.get<std::string>()});
    if(!h.value("priced", false)) rows.push_back({"", "", "", "", "", "", "", "", "No prices: type them in (NVDA=150) or tick Fetch"});
    harvest_->DeleteAllItems();
    ListFill(harvest_, rows);
    for(int i = 0; i < harvest_->GetItemCount(); i++) {
      const std::string d = harvest_->GetItemText(i, 0).ToStdString();
      harvest_->SetItemTextColour(i, d == "WAIT" ? pal.warn : d == "gain" || d.empty() ? pal.text2 : pal.text);
    }
    const double net = JD(g, "net");
    cards_->SetCards({{"Realized " + JS(g, "year"), Money(net, true), net >= 0 ? pal.up : pal.down,
                       {"short " + Money(JD(st, "gain"), true) + ", long " + Money(JD(lt, "gain"), true), Num(JD(g, "sales"), 0) + " closed lots"}},
                      {"The trades' tax (estimate)", Money(JD(e, "trades_tax")), pal.text,
                       {"total " + Money(JD(e, "total")) + " (" + JS(e, "status") + ")", "475(f) what-if total " + Money(JD(e, "trader_whatif_total"))}},
                      {"The next dollar", Fmt("%.1f%%", JD(e, "marginal_st") * 100) + " / " + Fmt("%.1f%%", JD(e, "marginal_lt") * 100), pal.text,
                       {"short term / long term", JD(e, "zero_room") > 1 ? "0% room for long-term gains " + Money(JD(e, "zero_room")) : ""}},
                      {"Wash sales", Money(JD(g, "wash_disallowed")), JD(g, "wash_disallowed") > 0 ? pal.warn : pal.text,
                       {"disallowed this year (in the replacements' basis)", Num((double)JA(g, "washes").size(), 0) + " wash sales"}},
                      {"Harvest", JA(h, "picks").empty() ? "-" : Money(JD(h, "total_loss"), true), pal.text,
                       {JD(h, "tax_before") > JD(h, "tax_after") ? "saves about " + Money(JD(h, "tax_before") - JD(h, "tax_after")) : "no saving found",
                        Num((double)JA(h, "blocked").size(), 0) + " waiting on a wash window"}}});
    Say("Planning estimates only, not tax advice: your 1099-B / 1099-DA and a tax professional have the final word.");
  }

  void Wash() {
    const std::string sym = Symbol();
    if(sym.empty()) {
      Say("Type a symbol to check first", true);
      return;
    }
    cmd_.Run({"tax", "wash", sym, "--json"}, [this, sym](const OttResult &r) {
      std::vector<std::vector<std::string>> rows;
      if(r.json.is_object()) {
        for(const auto &l : JA(r.json, "lines")) {
          const std::string k = JS(l, "kind");
          rows.push_back({k == "loss_sale" ? "WASH" : k == "open_loss" ? "NOTE" : "CHECK", JS(l, "text")});
        }
        if(rows.empty()) rows.push_back({"OK", "buying " + sym + " today washes no recent loss in OTT's records"});
        rows.push_back({"", "(any loss sale of " + sym + " in the next 30 days also washes against a buy today)"});
      } else
        rows.push_back({"", r.error});
      wash_->DeleteAllItems();
      ListFill(wash_, rows);
      if(!rows.empty()) wash_->SetItemTextColour(0, rows[0][0] == "WASH" ? pal.down : rows[0][0] == "OK" ? pal.up : pal.text);
      nb_->SetSelection(5);
    });
  }

  void Import() {
    wxFileDialog d(this, "The broker's trades CSV", "", "", "CSV files (*.csv)|*.csv|All files|*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if(d.ShowModal() != wxID_OK) return;
    cmd_.Run({"tax", "import", d.GetPath().ToStdString(wxConvUTF8)}, [this](const OttResult &r) {
      if(!r.ok) Tell(this, "Not imported", wxString::FromUTF8(r.err.empty() ? r.error : r.err), MsgKind::error);
      else Say(r.out.substr(0, r.out.find('\n')));
      Load();
    });
  }

  wxTextCtrl *prices_ = nullptr;
  wxCheckBox *fetch_ = nullptr;
  wxChoice *mode_ = nullptr;
  CardsPanel *cards_ = nullptr;
  wxNotebook *nb_ = nullptr;
  wxListCtrl *summary_ = nullptr, *lots_ = nullptr, *closed_ = nullptr, *washes_ = nullptr, *harvest_ = nullptr, *wash_ = nullptr;
  ojson report_, estimate_, lots_json_, harvest_json_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<TaxesFrame>(argc, argv, "ott_taxes", "OTT taxes: realized gains, the estimate, lots, wash sales, the harvest list (planning only, not tax advice)");
}
