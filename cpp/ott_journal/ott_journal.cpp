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
// ott_journal: the journal (docs/windows.md). A day's (or every day's) journal from `ott journal DAY --json`: the
// stock, option and crypto orders, fills, refusals, cancels and expiries, in time order, with the fills' realized P&L
// and fees on the cards. Show picks the fills and refusals, the orders too, or everything (the account's snapshots
// and starts as well). The selected entry's every field is below. The notes (lessons, loss reviews, missed trades)
// are on every view; Add note keeps one (`ott journal note`).
// ----------------------------------------------------------- //
#include <algorithm>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/choicdlg.h>
#include <wx/listctrl.h>
#include <wx/textdlg.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

class JournalFrame : public OttFrame {
public:
  explicit JournalFrame(const WindowOptions &o) : OttFrame(o, "OTT Journal"), opt_day_(o.day) {
    Label("Day");
    day_ = Choice({"all"}, 0, [this] { Fill(); });
    Label("Show");
    show_ = Choice({"Fills and refusals", "Orders too", "Everything"}, 1, [this] { Load(); });
    filter_ = SymbolBox("", [this] { Fill(); });
    filter_->SetHint("symbol filter");
    Button("Refresh", "Read the journal again", [this] { Load(); });
    Button("Add note", "Keep a note, lesson, loss review or missed trade with the journal", [this] { AddNote(); });
    Button("Replay", "Replay this day (picks, fills, notes on a clock)", [this] {
      OpenWindow("ott_replay", Day() == "all" ? std::vector<std::string>{} : std::vector<std::string>{"--day=" + Day()});
    });
    Button("Trades", "Open the round trips", [] { OpenWindow("ott_trades", {}); });
    Button("Flow", "Open the trader flow for this day", [this] { OpenWindow("ott_flow", {}); });
    cards_ = new CardsPanel(Body(), 96);
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Time", 150}, {"<Event", 120}, {"#", 50}, {"<Symbol", 190}, {"<Side", 60}, {"Qty", 80}, {"Price", 100},
                        {"Realized", 100}, {"Fee", 80}, {"<State / reason", 300}});
    list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { Detail(); });
    detail_ = new wxTextCtrl(Body(), wxID_ANY, "", wxDefaultPosition, wxSize(-1, 110), wxTE_MULTILINE | wxTE_READONLY);
    detail_->SetFont(UiFont(9));
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(list_, 1, wxEXPAND | wxBOTTOM, 8);
    s->Add(detail_, 0, wxEXPAND);
    Finish(s, wxSize(1300, 720));
    CallAfter([this] { Load(); });
  }

private:
  // A note with the journal: its kind, its text, the symbol box's symbol (when there is one)
  void AddNote() {
    const wxString kinds[] = {"note", "lesson", "loss_review", "missed"};
    wxSingleChoiceDialog k(this, "What kind of note?", "Add note", 4, kinds);
    if(k.ShowModal() != wxID_OK) return;
    wxTextEntryDialog t(this, "The note (" + kinds[k.GetSelection()] + "):", "Add note", "", wxOK | wxCANCEL | wxTE_MULTILINE);
    if(t.ShowModal() != wxID_OK || t.GetValue().Trim().IsEmpty()) return;
    std::string text = t.GetValue().ToStdString(wxConvUTF8);
    std::replace(text.begin(), text.end(), '\n', ' ');
    std::vector<std::string> args = {"journal", "note", "--text", text, "--kind", kinds[k.GetSelection()].ToStdString()};
    const std::string sym = filter_->GetValue().Upper().Trim().ToStdString();
    if(!sym.empty()) args.insert(args.end(), {"--symbol", sym});
    cmd_.Run(args, [this](const OttResult &r) {
      if(!r.ok) Say(r.error.empty() ? r.err : r.error, true);
      else Load();
    });
  }

  std::string Day() const { return day_->GetString(day_->GetSelection()).ToStdString(); }

  void Load() {
    std::vector<std::string> args = {"journal", "all", "--json"};
    if(show_->GetSelection() == 2) args.insert(args.end(), {"--events", "all"});
    Say("Reading the journal...");
    cmd_.Run(args, [this](const OttResult &r) {
      Ready();
      entries_.clear();
      if(!r.ok) Say(r.error, true);
      else
        for(const auto &e : JA(r.json, "entries")) entries_.push_back(e);
      // the days in the journal, the newest first (the first read shows the newest)
      std::vector<std::string> days;
      for(const ojson &e : entries_) {
        const std::string d = JS(e, "time").substr(0, 10);
        if(d.size() == 10 && std::find(days.begin(), days.end(), d) == days.end()) days.push_back(d);
      }
      std::sort(days.rbegin(), days.rend());
      const std::string keep = first_ ? (!opt_day_.empty() ? opt_day_ : days.empty() ? "all" : days[0]) : Day();
      first_ = false;
      day_->Clear();
      for(const auto &d : days) day_->Append(d);
      day_->Append("all");
      int at = day_->FindString(keep);
      day_->SetSelection(at == wxNOT_FOUND ? 0 : at);
      Fill();
    });
  }

  void Fill() {
    const int show = show_->GetSelection();
    const std::string only = Symbol().empty() ? filter_->GetValue().Upper().ToStdString() : Symbol();
    shown_.clear();
    std::vector<std::vector<std::string>> cells;
    int fills = 0, refused = 0, cancels = 0, orders = 0;
    double realized = 0, fees = 0;
    const std::string day = Day();
    for(const ojson &e : entries_) {
      if(day != "all" && JS(e, "time").rfind(day, 0) != 0) continue;
      std::string ev = JS(e, "event");
      const std::string base = ev.rfind("crypto_", 0) == 0 ? ev.substr(7) : ev;
      if(show == 0 && base != "fill" && base != "rejected" && base != "liquidation" && base != "note") continue;
      if(show == 1 && base == "accepted") continue;
      const std::string sym = JS(e, "symbol");
      if(!only.empty() && sym.find(only) == std::string::npos) continue;
      const bool fill = base == "fill";
      fills += fill;
      orders += base == "order";
      refused += base == "rejected";
      cancels += base == "cancelled" || base == "expired";
      if(fill) realized += JN(e, "realized"), fees += JN(e, "fee");
      std::string side = JS(e, "side").empty() ? JS(e, "action") : JS(e, "side");
      if(side.empty()) side = JS(e, "intent");
      std::string state = JS(e, "reason").empty() ? JS(e, "state") : JS(e, "reason");
      if(base == "note") side = JS(e, "kind"), state = JS(e, "text");
      if(base == "fill" && JN(e, "remaining") > 0) state += " (" + Num(JN(e, "remaining"), 0) + " left)";
      cells.push_back({JS(e, "time"), ev, JS(e, "order_id"), sym, side, e.contains("qty") ? Fmt("%.8g", JN(e, "qty")) : "",
                       e.contains("price") ? Num(JN(e, "price")) : e.contains("limit") && JN(e, "limit") > 0 ? "lmt " + Num(JN(e, "limit")) : "",
                       fill ? Money(JN(e, "realized")) : "", fill ? Money(JN(e, "fee")) : "", state});
      shown_.push_back(e);
    }
    list_->DeleteAllItems();
    ListFill(list_, cells);
    for(std::size_t i = 0; i < shown_.size(); i++) {
      const std::string ev = JS(shown_[i], "event");
      if(ev.find("rejected") != std::string::npos || ev.find("liquidation") != std::string::npos) list_->SetItemTextColour(i, pal.down);
      else if(ev.find("fill") != std::string::npos) list_->SetItemTextColour(i, JN(shown_[i], "realized") < 0 ? pal.down : pal.up);
      else if(ev.find("cancel") != std::string::npos || ev.find("expired") != std::string::npos) list_->SetItemTextColour(i, pal.muted);
    }
    cards_->SetCards({{day == "all" ? "Every day" : day, std::to_string(fills) + " fills", pal.text, {std::to_string(orders) + " orders"}},
                      {"Realized", Money(realized, true), realized >= 0 ? pal.up : pal.down, {"on the fills shown, before fees"}},
                      {"Fees", Money(fees), pal.text, {"net " + Money(realized - fees, true)}},
                      {"Refused / cancelled", std::to_string(refused) + " / " + std::to_string(cancels), refused ? pal.down : pal.text,
                       {"a refusal says why on its row"}}});
    detail_->Clear();
    Say(std::to_string(shown_.size()) + " entries. Virtual trading (phase 1); the journal is rebuilt from the order log each read.");
  }

  void Detail() {
    long i = ListSelected(list_);
    if(i < 0 || i >= (long)shown_.size()) return;
    std::string t;
    for(auto it = shown_[i].begin(); it != shown_[i].end(); ++it)
      if(it.key() != "positions") t += it.key() + " = " + (it.value().is_string() ? it.value().get<std::string>() : it.value().dump()) + "   ";
    detail_->SetValue(wxString::FromUTF8(t));
  }

  wxChoice *day_ = nullptr, *show_ = nullptr;
  wxTextCtrl *filter_ = nullptr;
  wxListCtrl *list_ = nullptr;
  wxTextCtrl *detail_ = nullptr;
  CardsPanel *cards_ = nullptr;
  std::vector<ojson> entries_, shown_;
  bool first_ = true;
  std::string opt_day_;   // --day: the day to show first
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<JournalFrame>(argc, argv, "ott_journal", "OTT journal: the orders, fills, refusals and cancels of a day");
}
