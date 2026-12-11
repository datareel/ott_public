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
// ott_settings: the settings (docs/windows.md). Every settings file OTT reads (the virtual accounts, the manager, the
// alert rules, the watchers, the tax profile, the data sources' order, the watch list, the borrow table, the
// launcher), from `ott settings list --json`. Edit one and Save: `ott settings set` checks it with the loader that
// reads it and keeps the version before in the history first (a bad file is not saved, and says why). The history
// shows each older version against the current one, line by line; Restore puts one back (the current version joins
// the history, so a restore can be undone too).
// ----------------------------------------------------------- //
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/filename.h>
#include <wx/listctrl.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

class SettingsFrame : public OttFrame {
public:
  explicit SettingsFrame(const WindowOptions &o) : OttFrame(o, "OTT Settings"), first_(o.symbol) {
    Button("Save", "Check the file and save it (the version before goes to the history)", [this] { Save(); });
    Button("Reload", "Throw away the edits: read the file again", [this] { Show(); });
    Button("Restore", "Put the selected older version back", [this] { Restore(); });
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(330, -1), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Setting", 120}, {"<File", 70}, {"Older", 60}});
    list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { Show(); });
    about_ = new wxStaticText(Body(), wxID_ANY, "");
    about_->SetForegroundColour(pal.text2);
    edit_ = new wxTextCtrl(Body(), wxID_ANY, "", wxDefaultPosition, wxSize(-1, 300), wxTE_MULTILINE | wxTE_RICH2 | wxHSCROLL);
    edit_->SetFont(wxFont(wxFontInfo(10).Family(wxFONTFAMILY_TELETYPE)));
    edit_->Bind(wxEVT_TEXT, [this](wxCommandEvent &) {
      if(!loading_) Say("Edited: Save checks it first");
    });
    history_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(230, -1), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(history_, {{"<Older version (ET)", 150}, {"Bytes", 60}});
    history_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { Diff(); });
    diff_ = new wxTextCtrl(Body(), wxID_ANY, "", wxDefaultPosition, wxSize(-1, 200), wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2 | wxHSCROLL);
    diff_->SetFont(wxFont(wxFontInfo(9.5).Family(wxFONTFAMILY_TELETYPE)));
    wxBoxSizer *hist = new wxBoxSizer(wxHORIZONTAL);
    hist->Add(history_, 0, wxEXPAND | wxRIGHT, 8);
    hist->Add(diff_, 1, wxEXPAND);
    wxBoxSizer *right = new wxBoxSizer(wxVERTICAL);
    right->Add(about_, 0, wxEXPAND | wxBOTTOM, 6);
    right->Add(edit_, 3, wxEXPAND | wxBOTTOM, 8);
    right->Add(hist, 2, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxHORIZONTAL);
    s->Add(list_, 0, wxEXPAND | wxRIGHT, 10);
    s->Add(right, 1, wxEXPAND);
    Finish(s, wxSize(1250, 780));
    CallAfter([this] { List(); });
  }

private:
  std::string Name() const {
    long i = ListSelected(list_);
    return i >= 0 && i < (long)names_.size() ? names_[i] : "";
  }

  void List(const std::string &keep = "") {
    cmd_.Run({"settings", "list", "--json"}, [this, keep](const OttResult &r) {
      if(!r.ok) {
        Ready();
        Say(r.error, true);
        return;
      }
      const std::string want = !keep.empty() ? keep : !first_.empty() ? first_ : "alerts";
      names_.clear();
      std::vector<std::vector<std::string>> cells;
      settings_ = JA(r.json, "settings");
      long at = 0;
      for(const auto &s : settings_) {
        if(JS(s, "name") == want) at = (long)names_.size();
        names_.push_back(JS(s, "name"));
        cells.push_back({JS(s, "name"), s.value("exists", false) ? Num(JD(s, "bytes"), 0) + " B" : "defaults", Num(JD(s, "history"), 0)});
      }
      list_->DeleteAllItems();
      ListFill(list_, cells);
      for(std::size_t i = 0; i < settings_.size(); i++)
        if(!settings_[i].value("exists", false)) list_->SetItemTextColour(i, pal.muted);
      if(!names_.empty()) list_->SetItemState(at, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED, wxLIST_STATE_SELECTED | wxLIST_STATE_FOCUSED);
      else Ready();
    });
  }

  void Show() {
    const std::string n = Name();
    if(n.empty()) return;
    for(const auto &s : settings_)
      if(JS(s, "name") == n) about_->SetLabel(wxString::FromUTF8(JS(s, "title") + "\n" + JS(s, "file")));
    cmd_.Run({"settings", "show", n, "--json"}, [this, n](const OttResult &r) {
      loading_ = true;
      edit_->SetValue(r.ok ? wxString::FromUTF8(JS(r.json, "text")) : wxString());
      loading_ = false;
      if(!r.ok) Say(r.error, true);
      else Say(r.json.value("exists", false) ? n + ": as saved" : n + ": no file yet: the defaults apply (Save writes one)");
      History();
    });
  }

  void History() {
    const std::string n = Name();
    cmd_.Run({"settings", "history", n, "--json"}, [this](const OttResult &r) {
      stamps_.clear();
      std::vector<std::vector<std::string>> cells;
      for(const auto &v : JA(r.json, "versions")) {
        const std::string st = JS(v, "stamp");
        stamps_.push_back(st);
        std::string when = st.size() >= 15 ? st.substr(0, 4) + "-" + st.substr(4, 2) + "-" + st.substr(6, 2) + " " + st.substr(9, 2) + ":" +
                                                 st.substr(11, 2) + ":" + st.substr(13, 2) + st.substr(15)
                                           : st;
        cells.push_back({when, Num(JD(v, "bytes"), 0)});
      }
      history_->DeleteAllItems();
      ListFill(history_, cells);
      diff_->Clear();
      if(!stamps_.empty()) history_->SetItemState(0, wxLIST_STATE_SELECTED, wxLIST_STATE_SELECTED);
      else {
        diff_->SetValue("No older versions: each Save and Restore keeps the version before here.");
        Ready();
      }
    });
  }

  void Diff() {
    long i = ListSelected(history_);
    if(i < 0 || i >= (long)stamps_.size()) return;
    cmd_.Run({"settings", "diff", Name(), stamps_[i], "--json"}, [this](const OttResult &r) {
      Ready();
      diff_->Clear();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      diff_->AppendText(wxString::FromUTF8("The older version (-) against the current one (+): " + JS(r.json, "changed") + " lines differ\n"));
      for(const auto &l : JA(r.json, "lines")) {
        const std::string op = JS(l, "op");
        diff_->SetDefaultStyle(wxTextAttr(op == "-" ? pal.down : op == "+" ? pal.up : pal.text2));
        diff_->AppendText(wxString::FromUTF8(op + " " + JS(l, "text") + "\n"));
      }
      diff_->SetDefaultStyle(wxTextAttr(pal.text));
      diff_->ShowPosition(0);
    });
  }

  void Save() {
    const std::string n = Name();
    if(n.empty()) return;
    const wxString tmp = wxFileName::CreateTempFileName("ott_settings");
    if(tmp.empty() || !edit_->SaveFile(tmp)) {
      Say("Cannot write a scratch copy to check", true);
      return;
    }
    cmd_.Run({"settings", "set", n, "--file", tmp.ToStdString(wxConvUTF8)}, [this, n, tmp](const OttResult &r) {
      wxRemoveFile(tmp);
      if(!r.ok) {
        Tell(this, "Not saved", wxString::FromUTF8(r.err.empty() ? r.error : r.err), MsgKind::error);
        Say(n + ": not saved", true);
        return;
      }
      Say(r.out.empty() ? n + ": saved" : r.out.substr(0, r.out.find('\n')));
      List(n);
    });
  }

  void Restore() {
    long i = ListSelected(history_);
    const std::string n = Name();
    if(n.empty() || i < 0 || i >= (long)stamps_.size()) {
      Say("Select an older version first", true);
      return;
    }
    if(!Ask(this, "Restore", wxString::FromUTF8("Put " + n + "'s version " + stamps_[i] + " back?\nThe current version joins the history."),
            "Restore"))
      return;
    cmd_.Run({"settings", "restore", n, stamps_[i]}, [this, n](const OttResult &r) {
      if(!r.ok) {
        Tell(this, "Not restored", wxString::FromUTF8(r.err.empty() ? r.error : r.err), MsgKind::error);
        return;
      }
      Say(r.out.substr(0, r.out.find('\n')));
      List(n);
    });
  }

  std::string first_;
  wxListCtrl *list_ = nullptr, *history_ = nullptr;
  wxStaticText *about_ = nullptr;
  wxTextCtrl *edit_ = nullptr, *diff_ = nullptr;
  ojson settings_ = ojson::array();
  std::vector<std::string> names_, stamps_;
  bool loading_ = false;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<SettingsFrame>(argc, argv, "ott_settings", "OTT settings: every settings file, checked before it is saved, with its history and restore (--symbol=NAME opens one)");
}
