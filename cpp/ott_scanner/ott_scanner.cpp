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
// ott_scanner: the scans in one window (docs/windows.md): OSA's day trades and short day trades (the SIP run),
// OSA's swing plans (TAM) and long holds (FAM), OCA's coins in play (CIP). Each scan is the command line's:
// `ott scan sip|swing|long|cip [SYMBOLS] --json`; the window lists the answer best first and shows the selected
// row's plan and reasons. Plan and Chart open those windows on the selected symbol (a double click: the plan).
// ----------------------------------------------------------- //
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/splitter.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

// A number cell: "" when missing, else the value with 2 decimals (a percent field x 100 with %)
std::string Cell(const ojson &j, const char *k, int decimals = 2) {
  if(!j.is_object() || !j.contains(k) || j[k].is_null()) return "";
  if(j[k].is_number()) return Num(j[k].get<double>(), decimals);
  return JS(j, k);
}
std::string Pct(const ojson &j, const char *k) {
  if(!j.is_object() || !j.contains(k) || !j[k].is_number()) return "";
  return Fmt("%+.1f%%", j[k].get<double>() * 100);
}

struct Mode {
  const char *name, *scan, *tip;
};
const Mode MODES[] = {
    {"Day trades (OSA SIP)", "sip", "OSA's stocks in play run: the day list and every scored stock, long and short"},
    {"Short day trades (OSA SIP)", "sip", "OSA's short day trade list: sell short at the entry, cover at the targets"},
    {"Swing (OSA TAM)", "swing", "OSA's TAM swing plans: buy range, adds, stop, sell points with dates"},
    {"Long holds (OSA FAM)", "long", "OSA's FAM long hold plans on the company fundamentals"},
    {"Crypto (OCA CIP)", "cip", "OCA's coins in play: the day trade top 10 and every coin, long and short"},
};

class ScannerFrame : public OttFrame {
public:
  explicit ScannerFrame(const WindowOptions &o) : OttFrame(o, "OTT Scanner") {
    Label("Scan");
    std::vector<std::string> names;
    for(const Mode &m : MODES) names.push_back(m.name);
    mode_ = Choice(names, 0, [this] { ShowAnswer(answer_); });
    Label("Symbols");
    tickers_ = new wxTextCtrl(root_, wxID_ANY, wxString::FromUTF8(o.symbol), wxDefaultPosition, wxSize(200, -1), wxTE_PROCESS_ENTER);
    tickers_->SetHint("blank: the whole screen");
    tickers_->SetToolTip("The symbols to scan (NVDA AMD; coins: BTC ETH); blank scans the screen as OSA and OCA do");
    tickers_->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { Scan(); });
    bar_->Add(tickers_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 8);
    Button("Scan", "Run the scan (a whole screen takes a minute or two)", [this] { Scan(); });
    Button("Plan", "Open the plan window on the selected symbol", [this] { Open("ott_plan"); });
    Button("Chart", "Open the chart window on the selected symbol", [this] { Open("ott_chart"); });
    wxSplitterWindow *split = new wxSplitterWindow(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxSP_LIVE_UPDATE | wxSP_3DSASH);
    list_ = new wxListCtrl(split, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    detail_ = new wxTextCtrl(split, wxID_ANY, "", wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
    detail_->SetFont(UiFont(9.5));
    split->SplitHorizontally(list_, detail_, -200);
    split->SetSashGravity(1.0);
    split->SetMinimumPaneSize(80);
    list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { Detail(); });
    list_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &) { Open("ott_plan"); });
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(split, 1, wxEXPAND);
    Finish(s, wxSize(1250, 720));
    Say("Pick a scan and press Scan. Not financial advice: OSA's and OCA's methods on public data; you decide every trade.");
    if(!opt_.answers.empty() || !o.symbol.empty()) CallAfter([this] { Scan(); });
    else Ready();
  }

private:
  const Mode &M() const { return MODES[std::max(0, mode_->GetSelection())]; }

  void Scan() {
    std::vector<std::string> args = {"scan", M().scan};
    std::istringstream in(tickers_->GetValue().ToStdString(wxConvUTF8));
    std::string t;
    while(in >> t) args.push_back(t);
    args.push_back("--json");
    if(!opt_.source.empty() && opt_.source != "store") args.insert(args.end(), {"--source", opt_.source});
    if(std::string(M().scan) == "cip") args.push_back("--no-book");
    cmd_.Cancel();
    ready_ = false;
    Say(std::string("Running ") + M().name + "...");
    const std::string scan = M().scan;
    cmd_.Run(args, [this, scan](const OttResult &r) {
      if(!r.ok) {
        Say(scan + ": " + r.error, true);
        Ready();
        return;
      }
      answer_ = r.json;
      answer_scan_ = scan;
      ShowAnswer(answer_);
      Ready();
    }, 600);
  }

  // The rows of the answer for the mode: list columns, rows of cells, the JSON row behind each
  void ShowAnswer(const ojson &a) {
    list_->ClearAll();
    rows_.clear();
    detail_->Clear();
    if(a.is_null() || answer_scan_ != M().scan) {
      if(!a.is_null()) Say("Press Scan for " + std::string(M().name));
      return;
    }
    std::vector<std::vector<std::string>> cells;
    const int mode = mode_->GetSelection();
    if(mode == 0) {
      ListColumns(list_, {{"Ticker", 70}, {"Day #", 52}, {"Score", 56}, {"<Action", 110}, {"<Dir", 70}, {"<Side", 52}, {"Close", 72},
                          {"Change", 66}, {"RVOL", 56}, {"Entry", 72}, {"Stop", 72}, {"Target 1", 72}, {"Target 2", 72}, {"<Reasons", 420}});
      std::map<std::string, std::string> rank;
      int k = 0;
      for(const auto &x : JA(a, "daytrade")) rank[JS(x, "Ticker")] = std::to_string(++k);
      for(const auto &x : JA(a, "scored")) {
        rows_.push_back(x);
        cells.push_back({JS(x, "Ticker"), rank.count(JS(x, "Ticker")) ? rank[JS(x, "Ticker")] : "", Cell(x, "SIP_Score", 1),
                         JS(x, "Action"), JS(x, "Direction"), JS(x, "Side"), Cell(x, "Close"), Pct(x, "Change"), Cell(x, "RVOL"),
                         Cell(x, "Entry"), Cell(x, "Stop"), Cell(x, "Target_1"), Cell(x, "Target_2"), JS(x, "Reasons")});
      }
      Say(JS(a, "session_day") + " " + JS(a, "label") + " (" + JS(a, "phase") + "): " + std::to_string(rank.size()) +
          " on the day list, " + std::to_string(rows_.size()) + " scored");
    } else if(mode == 1) {
      ListColumns(list_, {{"Ticker", 70}, {"#", 40}, {"Score", 56}, {"<Dir", 70}, {"<Squeeze", 72}, {"Short", 72}, {"Add", 72},
                          {"Stop", 72}, {"Cover 1", 72}, {"Cover 2", 72}, {"<Warnings", 420}});
      for(const auto &x : JA(a, "shorts")) {
        rows_.push_back(x);
        cells.push_back({JS(x, "Ticker"), JS(x, "ST_Rank"), Cell(x, "Short_Score", 1), JS(x, "Direction"), JS(x, "Squeeze_Risk"),
                         Cell(x, "Short_Entry"), Cell(x, "Short_Add"), Cell(x, "Stop_Cover"), Cell(x, "Cover_Target_1"),
                         Cell(x, "Cover_Target_2"), JS(x, "Short_Warnings")});
      }
      Say(std::to_string(rows_.size()) + " short day trades (" + JS(a, "session_day") + ")");
    } else if(mode == 2 || mode == 3) {
      ListColumns(list_, {{"Ticker", 70}, {"Score", 56}, {"<Rating", 90}, {"Price", 72}, {"<Plan", 80}, {"Buy low", 72}, {"Buy high", 72},
                          {"<Buy by", 90}, {"Stop", 72}, {"Sell 1", 72}, {"<Why / reasons", 480}});
      int plans = 0;
      for(const auto &p : JA(a, "picks")) {
        rows_.push_back(p);
        const ojson &row = p.contains("row") ? p["row"] : ojson(), &pl = p.contains("plan") ? p["plan"] : ojson();
        std::string sell1;
        if(pl.is_object() && pl.contains("targets") && !pl["targets"].empty()) sell1 = Cell(pl["targets"][0], "price");
        if(pl.is_object()) plans++;
        std::string why = JS(p, "error");
        if(why.empty()) why = JS(row, "No_Plan");
        if(why.empty()) why = JS(row, "Reasons");
        cells.push_back({JS(p, "ticker"), Cell(row, "Score", 1), JS(row, "Rating"), Cell(row, "Price"), JS(pl, "status"),
                         Cell(pl, "entry_low"), Cell(pl, "entry_high"), JS(pl, "entry_by"), Cell(pl, "stop"), sell1, why});
      }
      Say(std::to_string(plans) + " plans among " + std::to_string(rows_.size()) + " stocks");
    } else {
      ListColumns(list_, {{"Pair", 92}, {"Day #", 52}, {"Score", 56}, {"<Action", 110}, {"<Dir", 70}, {"<Side", 52}, {"Close", 86},
                          {"1h", 60}, {"4h", 60}, {"24h", 60}, {"Entry", 86}, {"Stop", 86}, {"Target 1", 86}, {"<Reasons", 400}});
      std::map<std::string, std::string> rank;
      for(const auto &x : JA(a, "daytrade")) rank[JS(x, "Product")] = JS(x, "DT_Rank");
      for(const auto &x : JA(a, "ranked")) {
        rows_.push_back(x);
        int d = JD(x, "Close") < 1 ? 6 : 2;
        cells.push_back({JS(x, "Product"), rank.count(JS(x, "Product")) ? rank[JS(x, "Product")] : "", Cell(x, "CIP_Score", 1),
                         JS(x, "Action"), JS(x, "Direction"), JS(x, "Side"), Cell(x, "Close", d), Pct(x, "Change_1h"),
                         Pct(x, "Change_4h"), Pct(x, "Change_24h"), Cell(x, "Entry", d), Cell(x, "Stop", d), Cell(x, "Target_1", d),
                         JS(x, "Reasons")});
      }
      Say(JS(a, "generated") + " ET: " + std::to_string(rank.size()) + " day trades, " + std::to_string(rows_.size()) +
          " coins; market peak hours " + JS(a, "market_peak"));
    }
    ListFill(list_, cells);
    if(!cells.empty()) list_->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
  }

  // The selected row: its plan, then every field
  void Detail() {
    long i = ListSelected(list_);
    detail_->Clear();
    if(i < 0 || i >= (long)rows_.size()) return;
    const ojson &x = rows_[i];
    std::string out;
    auto line = [&](const std::string &k, const std::string &v) {
      if(!v.empty()) out += k + ": " + v + "\n";
    };
    const int mode = mode_->GetSelection();
    if(mode == 2 || mode == 3) {
      const ojson &row = JV(x, "row"), &pl = JV(x, "plan");
      out += JS(x, "ticker") + "  " + JS(row, "Rating") + "  score " + Cell(row, "Score", 1) + "  price " + Cell(row, "Price") + "\n";
      if(pl.is_object()) {
        line("Plan", JS(pl, "status") + (JS(pl, "close_reason").empty() ? "" : ": " + JS(pl, "close_reason")));
        line("Buy", Cell(pl, "entry_low") + " - " + Cell(pl, "entry_high") + " by " + JS(pl, "entry_by"));
        for(const auto &ad : JA(pl, "adds")) line(JS(ad, "label"), Cell(ad, "price"));
        line("Stop", Cell(pl, "stop") + "  (" + JS(pl, "stop_text") + ")");
        for(const auto &t : JA(pl, "targets"))
          line(JS(t, "label"), Cell(t, "price") + " (sell " + Cell(t, "part") + " of the position) by about " + JS(t, "eta"));
        line("Time stop", JS(pl, "time_stop_text"));
      }
      const ojson &cone = JV(x, "cone");
      if(cone.is_object() && cone.contains("horizons"))
        for(auto it = cone["horizons"].begin(); it != cone["horizons"].end(); ++it)
          line("Cone " + it.key() + " days (80%)", Cell(it.value(), "q10") + " - " + Cell(it.value(), "q90"));
      for(const auto &w : JA(x, "warnings")) line("Warning " + JS(w, "level"), JS(w, "text"));
      line("Why", JS(row, "Reasons"));
      line("No plan because", JS(row, "No_Plan"));
      line("Error", JS(x, "error"));
    } else {
      for(auto it = x.begin(); it != x.end(); ++it) {
        if(it.value().is_null()) continue;
        std::string v = it.value().is_string() ? it.value().get<std::string>()
                        : it.value().is_number_float() ? Num(it.value().get<double>(), 4) : it.value().dump();
        line(it.key(), v);
      }
    }
    detail_->SetValue(wxString::FromUTF8(out));
  }

  std::string SelectedSymbol() const {
    long i = ListSelected(list_);
    if(i < 0 || i >= (long)rows_.size()) return "";
    const ojson &x = rows_[i];
    for(const char *k : {"Ticker", "ticker", "Product"})
      if(x.contains(k)) return JS(x, k);
    return "";
  }

  void Open(const std::string &program) {
    std::string sym = SelectedSymbol(), err;
    if(sym.empty()) {
      Say("Pick a row first", true);
      return;
    }
    std::vector<std::string> args = {"--symbol=" + sym};
    if(!opt_.data_dir.empty()) args.push_back("--data-dir=" + opt_.data_dir);
    if(!OpenWindow(program, args, &err)) Say(err, true);
    else Say("Opened " + program + " on " + sym);
  }

  wxChoice *mode_ = nullptr;
  wxTextCtrl *tickers_ = nullptr, *detail_ = nullptr;
  wxListCtrl *list_ = nullptr;
  ojson answer_;
  std::string answer_scan_;
  std::vector<ojson> rows_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<ScannerFrame>(argc, argv, "ott_scanner",
                                 "OTT scanner: OSA's day trades, shorts, swing plans and long holds; OCA's coins in play");
}
