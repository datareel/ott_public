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
// ott_utilities: the calculators (docs/windows.md; the OSA site's calculators and OTT's own, cpp/ott_utils). Pick one
// on the left, fill in its boxes (the defaults are filled in), and Calculate (or Enter) shows its answer rows, its
// table (price targets, payoff), its note and its formula, from `ott util NAME --input VALUE ... --json`.
// ----------------------------------------------------------- //
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/scrolwin.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

class UtilitiesFrame : public OttFrame {
public:
  explicit UtilitiesFrame(const WindowOptions &o) : OttFrame(o, "OTT Utilities"), first_(o.symbol) {
    Button("Calculate", "Work out the answer (Enter in a box does too)", [this] { Calculate(); });
    Button("Clear", "Put the boxes back to their defaults", [this] { Form(); });
    picker_ = new wxListBox(Body(), wxID_ANY, wxDefaultPosition, wxSize(260, -1));
    picker_->Bind(wxEVT_LISTBOX, [this](wxCommandEvent &) { Form(); });
    title_ = new wxStaticText(Body(), wxID_ANY, "");
    title_->SetFont(UiFont(12, true));
    title_->SetForegroundColour(pal.text);
    form_ = new wxScrolledWindow(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 210));
    form_->SetScrollRate(0, 12);
    rows_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 220), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(rows_, {{"<What", 260}, {"<Answer", 420}});
    table_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    note_ = new wxTextCtrl(Body(), wxID_ANY, "", wxDefaultPosition, wxSize(-1, 80), wxTE_MULTILINE | wxTE_READONLY);
    wxBoxSizer *right = new wxBoxSizer(wxVERTICAL);
    right->Add(title_, 0, wxBOTTOM, 6);
    right->Add(form_, 0, wxEXPAND | wxBOTTOM, 8);
    right->Add(rows_, 0, wxEXPAND | wxBOTTOM, 8);
    right->Add(table_, 1, wxEXPAND | wxBOTTOM, 8);
    right->Add(note_, 0, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxHORIZONTAL);
    s->Add(picker_, 0, wxEXPAND | wxRIGHT, 10);
    s->Add(right, 1, wxEXPAND);
    Finish(s, wxSize(1150, 760));
    CallAfter([this] { List(); });
  }

private:
  void List() {
    cmd_.Run({"util", "--list", "--json"}, [this](const OttResult &r) {
      if(!r.ok) {
        Ready();
        Say(r.error, true);
        return;
      }
      utils_ = JA(r.json, "utilities");
      picker_->Clear();
      int at = 0;
      for(std::size_t i = 0; i < utils_.size(); i++) {
        picker_->Append(wxString::FromUTF8(JS(utils_[i], "title")));
        if(JS(utils_[i], "name") == first_) at = (int)i;
      }
      if(!utils_.empty()) {
        picker_->SetSelection(at);
        Form();
        Ready();
      } else
        Ready();
    });
  }

  const ojson *Current() const {
    int i = picker_->GetSelection();
    return i >= 0 && i < (int)utils_.size() ? &utils_[i] : nullptr;
  }

  void Form() {
    const ojson *u = Current();
    if(!u) return;
    title_->SetLabel(wxString::FromUTF8(JS(*u, "title") + "   (" + JS(*u, "from") + ")"));
    form_->DestroyChildren();
    boxes_.clear();
    wxFlexGridSizer *g = new wxFlexGridSizer(3, 6, 10);
    for(const auto &in : JA(*u, "inputs")) {
      wxStaticText *l = new wxStaticText(form_, wxID_ANY, wxString::FromUTF8(JS(in, "name")));
      l->SetForegroundColour(pal.text);
      wxTextCtrl *t = new wxTextCtrl(form_, wxID_ANY, wxString::FromUTF8(JS(in, "default")), wxDefaultPosition, wxSize(150, -1), wxTE_PROCESS_ENTER);
      t->Bind(wxEVT_TEXT_ENTER, [this](wxCommandEvent &) { Calculate(); });
      wxStaticText *h = new wxStaticText(form_, wxID_ANY, wxString::FromUTF8(JS(in, "help")));
      h->SetForegroundColour(pal.text2);
      g->Add(l, 0, wxALIGN_CENTER_VERTICAL);
      g->Add(t, 0, wxALIGN_CENTER_VERTICAL);
      g->Add(h, 0, wxALIGN_CENTER_VERTICAL);
      boxes_.push_back({JS(in, "name"), t});
    }
    form_->SetSizer(g);
    form_->FitInside();
    form_->Layout();
    rows_->DeleteAllItems();
    table_->ClearAll();
    note_->Clear();
    Layout();
    Say("Fill in the boxes, then Calculate. Not financial advice: a calculator, not a recommendation.");
  }

  void Calculate() {
    const ojson *u = Current();
    if(!u) return;
    std::vector<std::string> args = {"util", JS(*u, "name")};
    for(const auto &b : boxes_) {
      std::string v = b.second->GetValue().ToStdString(wxConvUTF8);
      if(!v.empty()) args.insert(args.end(), {"--" + b.first, v});
    }
    args.push_back("--json");
    cmd_.Run(args, [this](const OttResult &r) {
      Ready();
      rows_->DeleteAllItems();
      table_->ClearAll();
      note_->Clear();
      if(!r.json.is_object()) {
        Say(r.error, true);
        return;
      }
      if(!r.json.value("ok", false)) {
        Say(JS(r.json, "error"), true);
        return;
      }
      std::vector<std::vector<std::string>> cells;
      for(const auto &kv : JA(r.json, "rows"))
        if(kv.is_array() && kv.size() == 2) cells.push_back({kv[0].get<std::string>(), kv[1].get<std::string>()});
      for(const auto &kv : JA(r.json, "extra"))
        if(kv.is_array() && kv.size() == 2) cells.push_back({kv[0].get<std::string>(), kv[1].get<std::string>()});
      ListFill(rows_, cells);
      const auto head = JA(r.json, "head");
      if(!head.empty()) {
        std::vector<std::pair<std::string, int>> cols;
        for(const auto &h : head) cols.push_back({h.get<std::string>(), 120});
        ListColumns(table_, cols);
        std::vector<std::vector<std::string>> t;
        for(const auto &row : JA(r.json, "table")) {
          std::vector<std::string> c;
          for(const auto &x : row) c.push_back(x.is_string() ? x.get<std::string>() : x.dump());
          t.push_back(c);
        }
        ListFill(table_, t);
      }
      std::string n = JS(r.json, "note");
      for(const auto &f : JA(r.json, "formula")) n += (n.empty() ? "" : "\n") + f.get<std::string>();
      note_->SetValue(wxString::FromUTF8(n));
      Say(JS(r.json, "title") + ": done");
    });
  }

  std::string first_;
  wxListBox *picker_ = nullptr;
  wxStaticText *title_ = nullptr;
  wxScrolledWindow *form_ = nullptr;
  wxListCtrl *rows_ = nullptr, *table_ = nullptr;
  wxTextCtrl *note_ = nullptr;
  ojson utils_ = ojson::array();
  std::vector<std::pair<std::string, wxTextCtrl *>> boxes_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<UtilitiesFrame>(argc, argv, "ott_utilities", "OTT utilities: the trading calculators (--symbol=NAME opens one, e.g. average_down)");
}
