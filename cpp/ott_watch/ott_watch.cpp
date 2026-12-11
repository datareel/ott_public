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
// ott_watch: the watch lists (docs/windows.md). Each list's symbols (stocks and coins) with the last daily close, the
// day's change, the volume and the last ten closes as a spark line, from `ott watchlist --list NAME --json`. Add and
// Remove edit the list (`ott watchlist add|rm`); "default" is the list the manager's watchers read. A double click
// opens the plan; Chart and Chain open those windows on the selected symbol. Every 2 minutes it reads again.
// ----------------------------------------------------------- //
#include <algorithm>
#include <sstream>
#include <cmath>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/textdlg.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

std::string Spark(const ojson &closes) {   // ten closes as block characters
  static const char *B[] = {"▁", "▂", "▃", "▄", "▅", "▆", "▇", "█"};
  double lo = 1e300, hi = -1e300;
  for(const auto &c : closes)
    if(c.is_number()) lo = std::min(lo, c.get<double>()), hi = std::max(hi, c.get<double>());
  std::string s;
  for(const auto &c : closes)
    if(c.is_number()) s += B[hi > lo ? std::min(7, (int)((c.get<double>() - lo) / (hi - lo) * 7.999)) : 3];
  return s;
}

class WatchFrame : public OttFrame {
public:
  explicit WatchFrame(const WindowOptions &o) : OttFrame(o, "OTT Watch Lists") {
    Label("List");
    list_choice_ = Choice({"default"}, 0, [this] { Load(); });
    Button("New list", "Start another watch list", [this] { NewList(); });
    SymbolBox(o.symbol, [this] { Edit("add"); }, 120);
    Button("Add", "Add the symbol box's symbols (space separated) to this list", [this] { Edit("add"); });
    Button("Remove", "Remove the selected symbol from this list", [this] { Edit("rm"); });
    Button("Plan", "Open the plan on the selected symbol", [this] { Open("ott_plan"); });
    Button("Chart", "Open the chart on the selected symbol", [this] { Open("ott_chart"); });
    Button("Chain", "Open the option chain on the selected symbol", [this] { Open("ott_chain"); });
    Button("Refresh", "Read the quotes again", [this] { Load(); });
    cards_ = new CardsPanel(Body(), 96);
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Symbol", 110}, {"Last", 100}, {"Change", 80}, {"Prev close", 100}, {"Volume", 120}, {"<Date", 100},
                        {"<10 days", 120}, {"<Source", 120}, {"<Note", 260}});
    list_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &) { Open("ott_plan"); });
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(list_, 1, wxEXPAND);
    Finish(s, wxSize(1150, 620));
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      if(!cmd_.Busy()) Load();
    });
    timer_.Start(120000);
    CallAfter([this] { Lists(); });
  }

private:
  std::string ListName() const {
    return list_choice_->GetCount() ? list_choice_->GetString(list_choice_->GetSelection()).ToStdString() : "default";
  }

  void Lists(const std::string &want = "") {
    cmd_.Run({"watchlist", "lists", "--json"}, [this, want](const OttResult &r) {
      const std::string keep = want.empty() ? ListName() : want;
      list_choice_->Clear();
      if(r.ok)
        for(const auto &l : JA(r.json, "lists")) list_choice_->Append(wxString::FromUTF8(JS(l, "name")));
      if(!list_choice_->GetCount()) list_choice_->Append("default");
      int at = list_choice_->FindString(wxString::FromUTF8(keep));
      if(at == wxNOT_FOUND) at = list_choice_->Append(wxString::FromUTF8(keep));
      list_choice_->SetSelection(at);
      Load();
    });
  }

  void Load() {
    const std::string name = ListName();
    Say("Reading the " + name + " list's quotes...");
    cmd_.Run({"watchlist", "--list", name, "--json"}, [this, name](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      rows_.clear();
      std::vector<std::vector<std::string>> cells;
      int up = 0, down = 0, errors = 0;
      double best = -1e9, worst = 1e9;
      std::string best_s, worst_s;
      for(const auto &x : JA(r.json, "symbols")) {
        rows_.push_back(JS(x, "symbol"));
        const bool has = x.contains("last");
        const bool chg = x.contains("change_pct") && x["change_pct"].is_number();
        double c = chg ? x["change_pct"].get<double>() : 0;
        if(chg) {
          (c >= 0 ? up : down)++;
          if(c > best) best = c, best_s = JS(x, "symbol");
          if(c < worst) worst = c, worst_s = JS(x, "symbol");
        }
        if(x.contains("error")) errors++;
        cells.push_back({JS(x, "symbol"), has ? Num(JD(x, "last")) : "-", chg ? Fmt("%+.2f%%", c) : "-",
                         x.contains("prev_close") ? Num(JD(x, "prev_close")) : "-", has ? Num(JD(x, "volume"), 0) : "-", JS(x, "time"),
                         Spark(JA(x, "closes")), JS(x, "source"), JS(x, "error")});
      }
      list_->DeleteAllItems();
      ListFill(list_, cells);
      for(std::size_t i = 0; i < cells.size(); i++) {
        const std::string &c = cells[i][2];
        if(c != "-") list_->SetItemTextColour(i, c[0] == '-' ? pal.down : pal.up);
      }
      cards_->SetCards({{"List", name, pal.text, {std::to_string(rows_.size()) + " symbols", name == "default" ? "the manager's watchers read this one" : ""}},
                        {"Up / down", std::to_string(up) + " / " + std::to_string(down), up >= down ? pal.up : pal.down,
                         {errors ? std::to_string(errors) + " without a quote" : "every symbol quoted"}},
                        {"Best", best_s.empty() ? "-" : best_s, pal.up, {best_s.empty() ? "" : Fmt("%+.2f%%", best)}},
                        {"Worst", worst_s.empty() ? "-" : worst_s, pal.down, {worst_s.empty() ? "" : Fmt("%+.2f%%", worst)}}});
      Say(name + ": " + std::to_string(rows_.size()) + " symbols (daily closes; the refresh is every 2 minutes). Not financial advice.");
    }, 300);
  }

  void Edit(const std::string &how) {
    std::vector<std::string> args = {"watchlist", how};
    if(how == "add") {
      std::string s = symbol_->GetValue().ToStdString(), w;
      for(char &ch : s)
        if(ch == ',') ch = ' ';
      std::istringstream in(s);
      while(in >> w) args.push_back(w);
      if(args.size() == 2) {
        Say("Type a symbol (or several) in the box first", true);
        return;
      }
    } else {
      long i = ListSelected(list_);
      if(i < 0 || i >= (long)rows_.size()) {
        Say("Select a symbol first", true);
        return;
      }
      args.push_back(rows_[i]);
    }
    args.insert(args.end(), {"--list", ListName()});
    cmd_.Run(args, [this](const OttResult &r) {
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      symbol_->Clear();
      Lists();
    });
  }

  void NewList() {
    wxTextEntryDialog d(this, "The new list's name (letters, digits, _ and -). Add a symbol to start it.", "New watch list");
    if(d.ShowModal() != wxID_OK) return;
    std::string n = d.GetValue().ToStdString();
    if(n.empty() || !std::all_of(n.begin(), n.end(), [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-'; })) {
      Say("A list name is letters, digits, _ and -", true);
      return;
    }
    list_choice_->SetSelection(list_choice_->Append(wxString::FromUTF8(n)));
    list_->DeleteAllItems();
    rows_.clear();
    Say("The " + n + " list starts with the first symbol you add");
  }

  void Open(const char *program) {
    long i = ListSelected(list_);
    if(i < 0 || i >= (long)rows_.size()) {
      Say("Select a symbol first", true);
      return;
    }
    OpenWindow(program, {"--symbol=" + rows_[i]});
  }

  wxChoice *list_choice_ = nullptr;
  wxListCtrl *list_ = nullptr;
  CardsPanel *cards_ = nullptr;
  std::vector<std::string> rows_;
  wxTimer timer_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<WatchFrame>(argc, argv, "ott_watch", "OTT watch lists: quotes, the day's change, spark lines; add and remove symbols");
}
