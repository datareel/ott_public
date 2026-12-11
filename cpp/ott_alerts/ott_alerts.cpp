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
// ott_alerts: the alerts (docs/windows.md). Two pages. Price alerts: the levels set with `ott alert add` (above or
// below a price), active or fired; Add and Remove edit them. The feed: what the process manager's watchers raised on a
// day (`ott alerts list --day D --all --json`: scans, gainers, moves, news, wash windows, price alerts), where each
// went (desktop, phone) and why a low one was not sent; Mute stops a symbol's alerts (`ott alerts mute SYM`). The
// feed reads again every 30 seconds. Rules: which events go to which channels (`ott alerts rules --json`); New, Edit,
// Enable / Disable and Remove change alerts.json through `ott alerts rule set|enable|disable|rm NAME` (the running
// manager reads it again).
// ----------------------------------------------------------- //
#include <algorithm>
#include <functional>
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

wxColour PriorityColour(const std::string &p) {
  if(p == "urgent" || p == "high") return pal.down;
  if(p == "low") return pal.muted;
  return pal.text;
}

// The rule dialog: a new rule (name empty) or one to change
class RuleDialog : public wxDialog {
public:
  RuleDialog(wxWindow *parent, const ojson &rule, const std::vector<std::string> &channels)
      : wxDialog(parent, wxID_ANY, JS(rule, "name").empty() ? wxString("New alert rule") : "Alert rule: " + wxString::FromUTF8(JS(rule, "name")),
                 wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {
    fresh_ = JS(rule, "name").empty();
    wxFlexGridSizer *g = new wxFlexGridSizer(2, 6, 10);
    g->AddGrowableCol(1);
    auto label = [&](const char *t) { g->Add(new wxStaticText(this, wxID_ANY, t), 0, wxALIGN_CENTER_VERTICAL); };
    label("Name");
    name_ = new wxTextCtrl(this, wxID_ANY, wxString::FromUTF8(JS(rule, "name")), wxDefaultPosition, wxSize(380, -1));
    name_->SetHint("my names");
    if(!fresh_) name_->Disable();   // the name is the rule's key
    g->Add(name_, 1, wxEXPAND);
    label("Priority");
    prio_ = new wxChoice(this, wxID_ANY);
    const std::vector<std::string> prios = {"low", "normal", "high", "urgent"};
    int at = 1;
    for(std::size_t i = 0; i < prios.size(); i++) {
      prio_->Append(prios[i] + " and above");
      if(JS(rule, "min_priority") == prios[i]) at = (int)i;
    }
    prio_->SetSelection(at);
    g->Add(prio_, 0);
    label("Channels");
    wxBoxSizer *cs = new wxBoxSizer(wxHORIZONTAL);
    for(const auto &c : channels) {
      bool on = false;
      for(const auto &x : JA(rule, "channels"))
        if(x.is_string() && x.get<std::string>() == c) on = true;
      wxCheckBox *b = new wxCheckBox(this, wxID_ANY, wxString::FromUTF8(c));
      b->SetValue(on);
      cs->Add(b, 0, wxRIGHT, 14);
      boxes_.push_back({c, b});
    }
    g->Add(cs, 0, wxALIGN_CENTER_VERTICAL);
    auto list = [&](const char *k) {
      std::string t;
      for(const auto &x : JA(rule, k))
        if(x.is_string()) t += (t.empty() ? "" : ", ") + x.get<std::string>();
      return wxString::FromUTF8(t);
    };
    label("Kinds");
    kinds_ = new wxTextCtrl(this, wxID_ANY, list("kinds"));
    kinds_->SetHint("empty: every kind (price, scan_hit, gainer, move, news, position, halt, iv, flow ...)");
    g->Add(kinds_, 1, wxEXPAND);
    label("Symbols");
    symbols_ = new wxTextCtrl(this, wxID_ANY, list("symbols"));
    symbols_->SetHint("empty: every symbol (NVDA, BTC-USD ...)");
    g->Add(symbols_, 1, wxEXPAND);
    label("Cooldown");
    cooldown_ = new wxTextCtrl(this, wxID_ANY, rule.contains("cooldown_minutes") ? wxString::Format("%d", (int)JD(rule, "cooldown_minutes")) : wxString(),
                               wxDefaultPosition, wxSize(120, -1));
    cooldown_->SetHint("minutes");
    wxBoxSizer *cd = new wxBoxSizer(wxHORIZONTAL);
    cd->Add(cooldown_, 0);
    cd->Add(new wxStaticText(this, wxID_ANY, "  empty: the settings' cooldown"), 0, wxALIGN_CENTER_VERTICAL);
    g->Add(cd, 0);
    label("");
    enabled_ = new wxCheckBox(this, wxID_ANY, "Enabled");
    enabled_->SetValue(fresh_ || rule.value("enabled", true));
    g->Add(enabled_, 0);
    wxBoxSizer *top = new wxBoxSizer(wxVERTICAL);
    top->Add(g, 1, wxEXPAND | wxALL, 14);
    top->Add(new wxStaticText(this, wxID_ANY, "Every event still goes to the event log; a rule only picks the channels it is sent to."), 0,
             wxLEFT | wxRIGHT, 14);
    top->Add(CreateStdDialogButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 12);
    SetSizerAndFit(top);
    Bind(wxEVT_BUTTON, [this](wxCommandEvent &e) {
      if(e.GetId() == wxID_OK && !Check()) return;
      e.Skip();
    });
  }
  // `ott alerts rule set NAME ...`
  std::vector<std::string> Args() const {
    std::string ch;
    for(const auto &b : boxes_)
      if(b.second->GetValue()) ch += (ch.empty() ? "" : ",") + b.first;
    static const char *prios[] = {"low", "normal", "high", "urgent"};
    const int at = prio_->GetSelection();
    const std::string cd = cooldown_->GetValue().Strip(wxString::both).ToStdString();
    return {"alerts", "rule", "set", Name(), "--channels=" + ch, std::string("--min-priority=") + prios[at < 0 ? 1 : at],
            "--kinds=" + kinds_->GetValue().ToStdString(wxConvUTF8), "--symbols=" + symbols_->GetValue().ToStdString(wxConvUTF8),
            "--cooldown=" + (cd.empty() ? std::string("default") : cd), std::string("--enabled=") + (enabled_->GetValue() ? "yes" : "no")};
  }
  std::string Name() const { return name_->GetValue().Strip(wxString::both).ToStdString(wxConvUTF8); }

private:
  bool Check() {
    std::string why;
    bool any = false;
    for(const auto &b : boxes_) any = any || b.second->GetValue();
    const std::string cd = cooldown_->GetValue().Strip(wxString::both).ToStdString();
    if(Name().empty()) why = "The rule needs a name";
    else if(!any) why = "Pick at least one channel";
    else if(!cd.empty() && cd.find_first_not_of("0123456789") != std::string::npos) why = "The cooldown is whole minutes (or empty)";
    if(why.empty()) return true;
    wxMessageBox(why, "Alert rule", wxOK | wxICON_WARNING, this);
    return false;
  }
  bool fresh_ = true;
  wxTextCtrl *name_ = nullptr, *kinds_ = nullptr, *symbols_ = nullptr, *cooldown_ = nullptr;
  wxChoice *prio_ = nullptr;
  wxCheckBox *enabled_ = nullptr;
  std::vector<std::pair<std::string, wxCheckBox *>> boxes_;
};

class AlertsFrame : public OttFrame {
public:
  explicit AlertsFrame(const WindowOptions &o) : OttFrame(o, "OTT Alerts") {
    SymbolBox(o.symbol, [this] { Add(); }, 110);
    op_ = Choice({"above", "below"}, 0, [] {});
    price_ = new wxTextCtrl(root_, wxID_ANY, "", wxDefaultPosition, wxSize(90, -1));
    price_->SetHint("price");
    bar_->Add(price_, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 6);
    Button("Add", "Add a price alert: the symbol above or below the price", [this] { Add(); });
    Button("Remove", "Remove the selected price alert", [this] { Remove(); });
    Button("Mute", "Mute the selected feed event's symbol (the manager stops alerting on it)", [this] { Mute("mute"); });
    Button("Unmute", "Unmute the selected feed event's symbol", [this] { Mute("unmute"); });
    Label("Day");
    std::vector<std::string> days;   // today and the 13 days before
    for(int i = 0; i < 14; i++) days.push_back((wxDateTime::Today() - wxDateSpan::Days(i)).FormatISODate().ToStdString());
    day_ = Choice(days, 0, [this] { Feed(); });
    Button("Refresh", "Read the alerts again", [this] { Load(); });
    cards_ = new CardsPanel(Body(), 96);
    nb_ = new wxNotebook(Body(), wxID_ANY);
    feed_ = new wxListCtrl(nb_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(feed_, {{"<Time", 80}, {"<Priority", 70}, {"<Kind", 80}, {"<Symbol", 80}, {"<Alert", 520}, {"<Sent to", 140}, {"<Detail", 380}});
    prices_ = new wxListCtrl(nb_, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(prices_, {{"#", 50}, {"<Symbol", 110}, {"<When", 70}, {"Level", 100}, {"<State", 70}, {"<Set", 170}, {"<Fired", 170}, {"At", 100}});
    wxPanel *rp = new wxPanel(nb_);
    wxBoxSizer *rbar = new wxBoxSizer(wxHORIZONTAL);
    auto rb = [&](const char *label, const char *tip, std::function<void()> fn) {
      wxButton *b = new wxButton(rp, wxID_ANY, label);
      b->SetToolTip(tip);
      b->Bind(wxEVT_BUTTON, [fn](wxCommandEvent &) { fn(); });
      rbar->Add(b, 0, wxRIGHT, 6);
    };
    rb("New rule", "A rule: which events (priority, kinds, symbols) go to which channels", [this] { EditRule(-1); });
    rb("Edit", "Change the selected rule", [this] { EditRule(ListSelected(rules_)); });
    rb("Enable / Disable", "Turn the selected rule on or off", [this] { ToggleRule(); });
    rb("Remove", "Remove the selected rule", [this] { RemoveRule(); });
    rules_note_ = new wxStaticText(rp, wxID_ANY, "");
    rules_note_->SetForegroundColour(pal.muted);
    rbar->Add(rules_note_, 1, wxALIGN_CENTER_VERTICAL | wxLEFT, 10);
    rules_ = new wxListCtrl(rp, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(rules_, {{"<Rule", 150}, {"<On", 50}, {"<Priority", 110}, {"<Channels", 200}, {"<Kinds", 220}, {"<Symbols", 220}, {"Cooldown", 90}});
    rules_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &e) { EditRule(e.GetIndex()); });
    wxBoxSizer *rs = new wxBoxSizer(wxVERTICAL);
    rs->Add(rbar, 0, wxEXPAND | wxALL, 6);
    rs->Add(rules_, 1, wxEXPAND);
    rp->SetSizer(rs);
    nb_->AddPage(feed_, "The manager's feed");
    nb_->AddPage(prices_, "Price alerts");
    nb_->AddPage(rp, "Rules");
    if(o.page == "prices") nb_->SetSelection(1);
    else if(o.page == "rules") nb_->SetSelection(2);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(nb_, 1, wxEXPAND);
    Finish(s, wxSize(1300, 700));
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      if(!cmd_.Busy()) Feed();
    });
    timer_.Start(30000);
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    cmd_.Run({"alert", "list", "--json"}, [this](const OttResult &r) {
      ids_.clear();
      std::vector<std::vector<std::string>> cells;
      active_ = fired_ = 0;
      if(r.ok)
        for(const auto &x : JA(r.json, "alerts")) {
          ids_.push_back((int)JD(x, "id"));
          const bool fired = JS(x, "state") == "fired";
          (fired ? fired_ : active_)++;
          cells.push_back({JS(x, "id"), JS(x, "symbol"), JS(x, "op"), Num(JD(x, "level")), JS(x, "state"), JS(x, "created").substr(0, 19),
                           fired ? JS(x, "fired_time").substr(0, 19) : "", fired ? Num(JD(x, "fired_price")) : ""});
        }
      prices_->DeleteAllItems();
      ListFill(prices_, cells);
      for(std::size_t i = 0; i < cells.size(); i++)
        if(cells[i][4] == "fired") prices_->SetItemTextColour(i, pal.warn);
      if(!r.ok) Say(r.error, true);
      Feed(true);
    });
  }

  void Feed(bool then_rules = false) {
    const std::string day = day_->GetString(day_->GetSelection()).ToStdString();
    cmd_.Run({"alerts", "list", "--day", day, "--all", "--json"}, [this, day, then_rules](const OttResult &r) {
      if(then_rules) CallAfter([this] { Rules(); });
      else Ready();
      events_.clear();
      std::vector<std::vector<std::string>> cells;
      int sent = 0, high = 0;
      if(r.ok) {
        const auto ev = JA(r.json, "events");
        for(auto it = ev.rbegin(); it != ev.rend(); ++it) {   // the newest first
          const ojson &e = *it;
          std::string to;
          if(e.contains("sent") && e["sent"].is_array())
            for(const auto &x : e["sent"])
              if(x.is_string()) to += (to.empty() ? "" : ", ") + x.get<std::string>();
          sent += !to.empty();
          const std::string pr = JS(e, "priority").empty() ? "normal" : JS(e, "priority");
          high += pr == "high" || pr == "urgent";
          std::string t = JS(e, "time_et");
          if(t.size() >= 16) t = t.substr(11, 5);
          std::string detail = JS(e, "text");
          if(to.empty() && !JS(e, "suppressed").empty()) detail = "not sent: " + JS(e, "suppressed") + (detail.empty() ? "" : "; " + detail);
          if(e.contains("failed") && e["failed"].is_object())
            for(auto f = e["failed"].begin(); f != e["failed"].end(); ++f) detail = f.key() + " failed; " + detail;
          cells.push_back({t, pr, JS(e, "kind"), JS(e, "symbol"), JS(e, "title"), to.empty() ? "-" : to, detail});
          events_.push_back(e);
        }
      }
      feed_->DeleteAllItems();
      ListFill(feed_, cells);
      for(std::size_t i = 0; i < cells.size(); i++) feed_->SetItemTextColour(i, PriorityColour(cells[i][1]));
      cards_->SetCards({{"Feed " + day, std::to_string(cells.size()), pal.text, {std::to_string(sent) + " sent to a channel"}},
                        {"High priority", std::to_string(high), high ? pal.down : pal.text, {"high and urgent"}},
                        {"Price alerts", std::to_string(active_) + " active", pal.text, {std::to_string(fired_) + " fired (they stay until removed)"}}});
      if(!r.ok) Say(r.error, true);
      else Say(std::to_string(cells.size()) + " events on " + day + " (the feed reads again every 30 seconds)");
    });
  }

  void Add() {
    const std::string sym = Symbol(), p = price_->GetValue().ToStdString();
    if(sym.empty() || p.empty()) {
      Say("A price alert needs the symbol and the price", true);
      return;
    }
    const std::string op = op_->GetString(op_->GetSelection()).ToStdString();
    cmd_.Run({"alert", "add", sym, "--" + op, p}, [this](const OttResult &r) {
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      price_->Clear();
      nb_->SetSelection(1);
      Load();
    });
  }

  void Remove() {
    long i = ListSelected(prices_);
    if(nb_->GetSelection() != 1 || i < 0 || i >= (long)ids_.size()) {
      Say("Select a price alert on the Price alerts page", true);
      return;
    }
    cmd_.Run({"alert", "rm", std::to_string(ids_[i])}, [this](const OttResult &r) {
      if(!r.ok) Say(r.error, true);
      Load();
    });
  }

  void Rules() {
    cmd_.Run({"alerts", "rules", "--json"}, [this](const OttResult &r) {
      Ready();
      rules_->DeleteAllItems();
      rule_list_.clear();
      if(!r.ok) {
        Say(r.error, true);
        return;
      }
      const ojson &st = JV(r.json, "settings");
      channels_.clear();
      for(const auto &c : JA(r.json, "channels"))
        if(c.is_string()) channels_.push_back(c.get<std::string>());
      const ojson &ready = JV(r.json, "status");
      std::string note;
      for(const auto &c : channels_) {
        std::string state = "?";
        if(ready.is_object() && ready.contains(c)) state = ready[c].value("ready", false) ? "ready" : "off";
        note += (note.empty() ? "" : "   ") + c + ": " + state;
      }
      const bool running = ready.is_object() && !ready.empty();
      rules_note_->SetLabel(wxString::FromUTF8((running ? "Channels (from the running manager): " + note
                                                        : std::string("The manager is not running (its channels' state shows when it is)")) +
                                               "   file: " + JS(r.json, "file")));
      std::vector<std::vector<std::string>> cells;
      auto list = [](const ojson &x, const char *k, const char *none) {
        std::string t;
        for(const auto &v : JA(x, k))
          if(v.is_string()) t += (t.empty() ? "" : ", ") + v.get<std::string>();
        return t.empty() ? std::string(none) : t;
      };
      for(const auto &x : JA(st, "rules")) {
        rule_list_.push_back(x);
        cells.push_back({JS(x, "name"), x.value("enabled", true) ? "yes" : "no", JS(x, "min_priority") + "+", list(x, "channels", "-"),
                         list(x, "kinds", "every kind"), list(x, "symbols", "every symbol"),
                         x.contains("cooldown_minutes") ? std::to_string((int)JD(x, "cooldown_minutes")) + " min"
                                                        : std::to_string((int)JD(st, "cooldown_minutes", 60)) + " min*"});
      }
      ListFill(rules_, cells);
      for(std::size_t i = 0; i < cells.size(); i++)
        if(cells[i][1] == "no") rules_->SetItemTextColour(i, pal.muted);
      if(nb_->GetSelection() == 2) Say(std::to_string(cells.size()) + " rules (* the settings' cooldown); double-click a rule to change it");
    });
  }

  void EditRule(long i) {
    if(i >= (long)rule_list_.size()) return;
    ojson rule = i >= 0 ? rule_list_[i] : ojson::object();
    if(i < 0 && nb_->GetSelection() != 2) nb_->SetSelection(2);
    RuleDialog d(this, rule, channels_.empty() ? std::vector<std::string>{"desktop", "pushover", "ntfy", "email", "text"} : channels_);
    if(d.ShowModal() != wxID_OK) return;
    RuleCommand(d.Args());
  }

  long SelectedRule() {
    long i = ListSelected(rules_);
    if(nb_->GetSelection() != 2 || i < 0 || i >= (long)rule_list_.size()) {
      Say("Select a rule on the Rules page", true);
      return -1;
    }
    return i;
  }

  void ToggleRule() {
    long i = SelectedRule();
    if(i < 0) return;
    const bool on = rule_list_[i].value("enabled", true);
    RuleCommand({"alerts", "rule", on ? "disable" : "enable", JS(rule_list_[i], "name")});
  }

  void RemoveRule() {
    long i = SelectedRule();
    if(i < 0) return;
    const std::string name = JS(rule_list_[i], "name");
    if(wxMessageBox(wxString::FromUTF8("Remove the rule " + name + "?"), "Alert rules", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
    RuleCommand({"alerts", "rule", "rm", name});
  }

  void RuleCommand(const std::vector<std::string> &args) {
    cmd_.Run(args, [this](const OttResult &r) {
      std::string out = r.out;
      while(!out.empty() && (out.back() == '\n' || out.back() == '\r')) out.pop_back();
      Say(r.ok ? out : r.error, !r.ok);
      if(r.ok) Rules();
    });
  }

  void Mute(const std::string &how) {
    long i = ListSelected(feed_);
    std::string what = i >= 0 && i < (long)events_.size() ? JS(events_[i], "symbol") : Symbol();
    if(what.empty()) {
      Say("Select a feed event (or type a symbol) first", true);
      return;
    }
    cmd_.Run({"alerts", how, what}, [this, how, what](const OttResult &r) {
      Say(r.ok ? how + "d " + what : r.error, !r.ok);
    });
  }

  wxChoice *op_ = nullptr;
  wxTextCtrl *price_ = nullptr;
  wxChoice *day_ = nullptr;
  wxNotebook *nb_ = nullptr;
  wxListCtrl *feed_ = nullptr, *prices_ = nullptr, *rules_ = nullptr;
  wxStaticText *rules_note_ = nullptr;
  std::vector<ojson> rule_list_;
  std::vector<std::string> channels_;
  CardsPanel *cards_ = nullptr;
  std::vector<int> ids_;
  std::vector<ojson> events_;
  int active_ = 0, fired_ = 0;
  wxTimer timer_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<AlertsFrame>(argc, argv, "ott_alerts", "OTT alerts: price alerts, the manager's feed of what its watchers raised, and the rules that send it");
}
