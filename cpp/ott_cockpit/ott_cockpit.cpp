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
// ott_cockpit: the trading day at a glance (docs/windows.md): every account (the virtual stock and option account and
// the virtual crypto account: equity, cash, buying power, P&L), the open positions, the working orders, today's fills
// and cancels, and the process manager's health (running, jobs failing, open problems, events today). Read every
// 30 seconds from `ott positions --json`, `ott order list --json`, `ott journal today --json` and
// `ott manager status --json`. It places nothing: Ticket opens the order ticket.
// ----------------------------------------------------------- //
#include <algorithm>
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

std::string Instrument(const std::string &s) {   // S:SPY -> SPY, O:SPY261218C00600000 -> SPY261218C00600000
  return s.size() > 2 && s[1] == ':' ? s.substr(2) : s;
}

class CockpitFrame : public OttFrame {
public:
  explicit CockpitFrame(const WindowOptions &o) : OttFrame(o, "OTT Cockpit") {
    Button("Refresh", "Read the accounts, orders, journal and manager again (every 30 seconds by itself)", [this] { Load(); });
    Button("Ticket", "Open the order ticket (virtual orders only)", [this] { Open("ott_ticket", Selected()); });
    Button("Chart", "Open the chart on the selected position", [this] { Open("ott_chart", Selected()); });
    Button("Positions", "Open the positions and P&L window", [this] { Open("ott_positions", ""); });
    Button("Monitor", "Open the process manager's window", [this] { Open("ott_monitor", ""); });
    cards_ = new CardsPanel(Body(), 100);
    wxNotebook *nb = new wxNotebook(Body(), wxID_ANY);
    positions_ = new wxListCtrl(nb, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(positions_, {{"<Symbol", 190}, {"<Account", 70}, {"<Kind", 70}, {"Qty", 90}, {"Avg price", 100}, {"Mark", 90},
                             {"Value", 110}, {"Unrealized", 100}, {"<Mark from", 80}});
    nb->AddPage(positions_, "Positions");
    orders_ = new wxListCtrl(nb, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(orders_, {{"<Order", 60}, {"<Symbol", 190}, {"<Intent", 70}, {"Qty", 80}, {"<Type", 80}, {"Limit", 80}, {"Stop", 70},
                          {"<TIF", 50}, {"<State", 90}, {"Filled", 80}, {"Avg", 90}, {"<Reason", 260}});
    nb->AddPage(orders_, "Orders");
    today_ = new wxListCtrl(nb, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(today_, {{"<Time", 140}, {"<Event", 130}, {"<Symbol", 190}, {"Qty", 80}, {"Price", 90}, {"Fee", 70}, {"Realized", 90}, {"<Details", 360}});
    nb->AddPage(today_, "Today");
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(nb, 1, wxEXPAND);
    Finish(s, wxSize(1200, 720));
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      if(!cmd_.Busy()) Load();
    });
    timer_.Start(30000);
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    cards_v_.assign(4, CardInfo());
    Say("Reading the accounts...");
    cmd_.Run({"positions", "--json"}, [this](const OttResult &r) {
      Accounts(r);
      cmd_.Run({"order", "list", "--json"}, [this](const OttResult &o) {
        Orders(o);
        cmd_.Run({"journal", "today", "--json"}, [this](const OttResult &j) {
          Today(j);
          cmd_.Run({"manager", "status", "--json"}, [this](const OttResult &m) {
            Manager(m);
            cards_->SetCards(cards_v_);
            Say("Read at " + wxDateTime::Now().Format("%H:%M:%S").ToStdString() +
                " (every 30 seconds). Virtual accounts: phase 1 trades virtual only.");
            Ready();
          });
        });
      });
    });
  }

  void Accounts(const OttResult &r) {
    std::vector<std::vector<std::string>> rows;
    syms_.clear();
    if(!r.ok) {
      cards_v_[0] = {"Stock and option account (virtual)", "no account yet", pal.muted, {r.error}};
      cards_v_[1] = {"Crypto account (virtual)", "-", pal.muted, {}};
      ListFill(positions_, rows);
      return;
    }
    const ojson &st = JV(r.json, "stock"), &cr = JV(r.json, "crypto");
    if(st.is_object()) {
      double u = JD(st, "unrealized"), rz = JD(st, "realized");
      cards_v_[0] = {"Stock and option account (" + JS(st, "type") + ", virtual)", Money(JD(st, "equity")), pal.text,
                     {"cash " + Money(JD(st, "cash")) + "  buying power " + Money(JD(st, "buying_power")),
                      "realized " + Money(rz, true) + "  unrealized " + Money(u, true), "fees " + Money(JD(st, "fees")) +
                      (st.value("margin_call", false) ? "  MARGIN CALL" : "")}};
      for(const auto &p : JA(st, "positions")) {
        const std::string sym = Instrument(JS(p, "instrument"));
        syms_.push_back(sym);
        const double units = JD(p, "qty") * std::max(1.0, JD(p, "multiplier", 1));
        rows.push_back({sym, "stock", JS(p, "instrument").rfind("O:", 0) == 0 ? "option" : "stock", JS(p, "qty"), Num(units ? JD(p, "basis") / units : 0),
                        Num(JD(p, "mark")), Num(JD(p, "market_value")), Num(JD(p, "unrealized")), JS(p, "mark_source")});
      }
    } else
      cards_v_[0] = {"Stock and option account (virtual)", "-", pal.muted, {"no orders yet"}};
    if(cr.is_object()) {
      cards_v_[1] = {"Crypto account (virtual)", Money(JD(cr, "equity")), pal.text,
                     {"cash " + Money(JD(cr, "cash")) + "  margin " + Money(JD(cr, "margin")),
                      "realized " + Money(JD(cr, "realized"), true) + "  unrealized " + Money(JD(cr, "unrealized"), true),
                      "fees " + Money(JD(cr, "fees")) + "  funding " + Money(JD(cr, "funding"))}};
      for(const auto &p : JA(cr, "positions")) {
        syms_.push_back(JS(p, "symbol"));
        rows.push_back({JS(p, "symbol"), "crypto", JS(p, "kind") + (JD(p, "leverage") > 1 ? " " + JS(p, "leverage") + "x" : ""),
                        Num(JD(p, "qty"), 8), Num(JD(p, "avg_price")), Num(JD(p, "mark")), Num(JD(p, "value")), Num(JD(p, "unrealized")), ""});
      }
    } else
      cards_v_[1] = {"Crypto account (virtual)", "-", pal.muted, {"no crypto orders yet"}};
    ListFill(positions_, rows);
  }

  void Orders(const OttResult &r) {
    std::vector<std::vector<std::string>> rows;
    int working = 0;
    if(r.ok)
      for(const auto &o : JA(r.json, "orders")) {
        const std::string st = JS(o, "state");
        bool open = st == "accepted" || st == "new" || st == "partially_filled" || st == "working";
        working += open;
        rows.push_back({JS(o, "id"), JS(o, "symbol"), JS(o, "intent"), JS(o, "quantity"), JS(o, "type"),
                        JD(o, "limit") ? Num(JD(o, "limit")) : "", JD(o, "stop") ? Num(JD(o, "stop")) : "", JS(o, "tif"), st,
                        JS(o, "filled"), JD(o, "avg_price") ? Num(JD(o, "avg_price")) : "", JS(o, "reason")});
      }
    std::reverse(rows.begin(), rows.end());   // newest first
    ListFill(orders_, rows);
    working_ = working;
  }

  void Today(const OttResult &r) {
    std::vector<std::vector<std::string>> rows;
    int fills = 0, cancels = 0;
    double realized = 0;
    if(r.ok)
      for(const auto &e : JA(r.json, "entries")) {
        const std::string ev = JS(e, "event");
        if(ev.find("fill") != std::string::npos) {
          fills++;
          realized += JD(e, "realized");
        }
        if(ev.find("cancel") != std::string::npos) cancels++;
        std::string details;
        for(const char *k : {"state", "reason", "kind", "action", "side", "type", "tif"})
          if(e.contains(k) && e[k].is_string() && !e[k].get<std::string>().empty()) details += std::string(k) + "=" + e[k].get<std::string>() + " ";
        rows.push_back({JS(e, "time"), ev, JS(e, "symbol"), JS(e, "qty"), e.contains("price") ? Num(JD(e, "price")) : "",
                        e.contains("fee") ? Num(JD(e, "fee")) : "", e.contains("realized") ? Num(JD(e, "realized")) : "", details});
      }
    std::reverse(rows.begin(), rows.end());
    ListFill(today_, rows);
    cards_v_[2] = {"Today", std::to_string(fills) + " fills", pal.text,
                   {std::to_string(working_) + " working orders, " + std::to_string(cancels) + " cancels",
                    "realized today " + Money(realized, true), r.ok ? "" : r.error}};
  }

  void Manager(const OttResult &r) {
    const ojson &s = r.json;
    bool running = s.value("running", false);
    int failing = 0;
    for(const auto &j : JA(s, "jobs"))
      if(!JS(j, "error").empty()) failing++;
    int open = s.contains("open_alerts") && s["open_alerts"].is_array() ? (int)s["open_alerts"].size() : 0;
    const ojson &m = JV(s, "market");
    cards_v_[3] = {"Process manager", !r.ok ? "unknown" : running ? "running" : "stopped",
                   !r.ok ? pal.muted : running ? (failing || open ? pal.warn : pal.up) : pal.down,
                   {r.ok ? std::to_string(failing) + " jobs failing, " + std::to_string(open) + " open problems" : r.error,
                    "events today " + std::to_string(s.value("events_today", 0)), m.is_object() ? JS(m, "session") + " " + JS(m, "time") + " ET" : ""}};
  }

  std::string Selected() const {
    long i = ListSelected(positions_);
    return i >= 0 && i < (long)syms_.size() ? syms_[i] : "";
  }

  void Open(const std::string &program, const std::string &sym) {
    std::string err;
    std::vector<std::string> args;
    if(!sym.empty()) args.push_back("--symbol=" + sym);
    if(!opt_.data_dir.empty()) args.push_back("--data-dir=" + opt_.data_dir);
    if(!OpenWindow(program, args, &err)) Say(err, true);
  }

  CardsPanel *cards_ = nullptr;
  std::vector<CardInfo> cards_v_;
  wxListCtrl *positions_ = nullptr, *orders_ = nullptr, *today_ = nullptr;
  std::vector<std::string> syms_;
  int working_ = 0;
  wxTimer timer_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<CockpitFrame>(argc, argv, "ott_cockpit",
                                 "OTT cockpit: every account, the positions, orders, today's fills and the manager's health");
}
