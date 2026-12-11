// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/09/2026
// Date Last Modified: 12/09/2026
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
// ott_brokers: the broker accounts (docs/brokers.md, docs/windows.md). The switches of every broker, mode and asset
// from `ott broker list --json` (all off at first), the risk limits, and the writes OTT sent or refused (`ott broker
// log`). Read account asks the chosen broker for its account, positions and open orders (`ott broker account |
// positions | orders`: a live broker is sent nothing while its live switches are off). Enable / Disable change the
// selected switch: turning live on asks for the typed confirmation "LIVE broker asset". HALT is the kill switch
// (`ott broker halt`: every switch off at once, nothing sent). Cancel order cancels the
// selected open order (asked first). Orders are sent from the command line (`ott broker order ... --preview`, then
// `--yes`), each through the switch and the risk gate.
// ----------------------------------------------------------- //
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

class BrokersFrame : public OttFrame {
public:
  explicit BrokersFrame(const WindowOptions &o) : OttFrame(o, "OTT Brokers") {
    Label("Broker");
    broker_ = Choice({"alpaca", "schwab", "webull", "coinbase"}, 0, [this] { Fill(); });
    Label("Mode");
    mode_ = Choice({"paper", "live"}, 0, [this] { Fill(); });
    Button("Read account", "Ask the broker for the account, positions and open orders (read only)", [this] { ReadAccount(); });
    Button("Enable", "Turn the selected switch on (live asks for the typed confirmation)", [this] { Switch(true); });
    Button("Disable", "Turn the selected switch off", [this] { Switch(false); });
    Button("Cancel order", "Cancel the selected open order at the broker (asked first)", [this] { CancelOrder(); });
    Button("HALT", "The kill switch: every switch of every broker off at once (ott broker halt; nothing is sent)", [this] { Halt(); });
    Button("Refresh", "Read the switches, limits and log again", [this] { Load(); });
    cards_ = new CardsPanel(Body(), 96);
    switches_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 170), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(switches_, {{"<Broker", 110}, {"<Mode", 70}, {"<Asset", 130}, {"<Switch", 80}, {"<Keys", 360}, {"<Paper account", 300}});
    account_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(account_, {{"<Kind", 90}, {"<Id", 150}, {"<Symbol", 190}, {"<Side / asset", 110}, {"Qty", 90}, {"Price", 100}, {"Value / filled", 110},
                           {"<Status", 220}});
    log_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxSize(-1, 150), wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(log_, {{"<Time", 160}, {"<Broker", 90}, {"<Mode", 60}, {"<Action", 70}, {"<Result", 80}, {"<Detail", 600}});
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(switches_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(account_, 1, wxEXPAND | wxBOTTOM, 8);
    s->Add(log_, 0, wxEXPAND);
    Finish(s, wxSize(1250, 780));
    CallAfter([this] { Load(); });
  }

private:
  std::string Broker() const { return broker_->GetString(broker_->GetSelection()).ToStdString(); }
  std::string Mode() const { return mode_->GetString(mode_->GetSelection()).ToStdString(); }

  // The switches, the limits (local files: no request), then the log
  void Load() {
    Say("Reading the switches...");
    cmd_.Run({"broker", "list", "--json"}, [this](const OttResult &r) {
      if(!r.ok) {
        Ready();
        Say(r.error.empty() ? r.err : r.error, true);
        return;
      }
      list_ = r.json;
      cmd_.Run({"broker", "log", "--json"}, [this](const OttResult &l) {
        Ready();
        log_rows_.clear();
        if(l.ok)
          for(const auto &e : JA(l.json, "entries")) log_rows_.push_back(e);
        Fill();
      });
    });
  }

  void Fill() {
    rows_.clear();
    std::vector<std::vector<std::string>> cells;
    int on_paper = 0, on_live = 0;
    for(const auto &b : JA(list_, "brokers")) {
      const std::string name = JS(b, "name");
      const ojson &sw = JV(JV(list_, "switches"), name.c_str());
      for(const char *m : {"paper", "live"}) {
        if(!sw.is_object() || !sw.contains(m)) {
          if(std::string(m) == "paper") cells.push_back({name, m, "-", "none", JS(b, "keys"), JS(b, "how")}), rows_.push_back({"", "", ""});
          continue;
        }
        for(auto it = sw[m].begin(); it != sw[m].end(); ++it) {
          const bool on = it.value().is_boolean() && it.value().get<bool>();
          (std::string(m) == "live" ? on_live : on_paper) += on;
          cells.push_back({name, m, it.key(), on ? "ON" : "off", JS(b, "keys"), std::string(m) == "paper" ? "the broker's paper account" : ""});
          rows_.push_back({name, m, it.key()});
        }
      }
    }
    switches_->DeleteAllItems();
    ListFill(switches_, cells);
    for(std::size_t i = 0; i < rows_.size(); i++) {
      if(cells[i][3] == "ON") switches_->SetItemTextColour(i, cells[i][1] == "live" ? pal.down : pal.up);
      else switches_->SetItemTextColour(i, pal.muted);
    }
    // the limits of the chosen mode
    const ojson &lim = JV(JV(list_, "risk"), Mode().c_str());
    std::vector<std::string> limits;
    if(lim.is_object())
      for(const char *k : {"max_order_value", "max_loss_trade", "max_loss_day"}) limits.push_back(std::string(k) + " " + Money(JN(lim, k)));
    std::vector<std::vector<std::string>> lc;
    for(const auto &e : log_rows_)
      lc.push_back({JS(e, "time"), JS(e, "broker"), JS(e, "mode"), JS(e, "action"), JS(e, "result"), JS(e, "detail")});
    log_->DeleteAllItems();
    ListFill(log_, lc);
    for(std::size_t i = 0; i < lc.size(); i++) log_->SetItemTextColour(i, lc[i][4] == "ok" ? pal.up : pal.down);
    std::vector<CardInfo> cards = {
        {"Live", on_live ? std::to_string(on_live) + " ON" : "off", on_live ? pal.down : pal.text,
         {on_live ? "live switches on: each order still passes the gate" : "every broker, every asset", "the owner's step to turn on"}},
        {"Paper", std::to_string(on_paper) + " on", on_paper ? pal.up : pal.text, {"the broker's paper accounts"}},
        {"Risk (" + Mode() + ")", JV(lim, "require_stop").is_boolean() && JV(lim, "require_stop").get<bool>() ? "stop required" : "limits", pal.text, limits},
        {"Writes", std::to_string(log_rows_.size()), pal.text, {"sent or refused (ott broker log)"}}};
    if(account_read_) cards.push_back(account_card_);
    cards_->SetCards(cards);
    if(JA(list_, "brokers").empty()) Say("No broker list.", true);
    else
      Say(std::string(JV(list_, "shared_keys").is_boolean() && JV(list_, "shared_keys").get<bool>()
                          ? "Keys: the drsecrets copy (OSA's accounts): reads only, every write refused. "
                          : "") +
          "Orders go from the command line: ott broker order ... --preview, then --yes (docs/brokers.md).");
  }

  void ReadAccount() {
    const std::string b = Broker(), m = Mode();
    Say("Asking " + b + " (" + m + ") for the account...");
    account_->DeleteAllItems();
    orders_.clear();
    cmd_.Run({"broker", "account", b, "--mode", m, "--json"}, [this, b, m](const OttResult &r) {
      if(!r.ok) {
        Say(r.err.empty() ? r.error : r.err, true);
        return;
      }
      const ojson &a = JV(r.json, "account");
      account_read_ = true;
      account_card_ = {b + " " + m, Money(JN(a, "equity")), pal.text,
                       {"cash " + Money(JN(a, "cash")), "buying power " + Money(JN(a, "buying_power")), JS(a, "type") + ", " + JS(a, "status")}};
      cmd_.Run({"broker", "positions", b, "--mode", m, "--json"}, [this, b, m](const OttResult &p) {
        std::vector<std::vector<std::string>> cells;
        for(const auto &x : JA(p.json, "positions"))
          cells.push_back({"position", "", JS(x, "symbol"), JS(x, "asset"), Num(JN(x, "qty"), 4), Num(JN(x, "avg_price")), Money(JN(x, "market_value")),
                           "P/L " + Money(JN(x, "unrealized"), true)});
        positions_ = cells.size();
        cmd_.Run({"broker", "orders", b, "--mode", m, "--json"}, [this, cells](const OttResult &o) mutable {
          for(const auto &x : JA(o.json, "orders")) {
            const std::string id = JS(x, "id").empty() ? JS(x, "client_id") : JS(x, "id");
            cells.push_back({"open order", id, JS(x, "symbol"), JS(x, "side") + " " + JS(x, "type"), Num(JN(x, "qty"), 4),
                             JN(x, "limit") > 0 ? Num(JN(x, "limit")) : "", Num(JN(x, "filled_qty"), 4), JS(x, "status")});
            orders_.push_back(id);
          }
          ListFill(account_, cells);
          Fill();
          Say(std::to_string(positions_) + " positions, " + std::to_string(orders_.size()) + " open orders.");
        });
      });
    });
  }

  void Switch(bool on) {
    long i = ListSelected(switches_);
    if(i < 0 || i >= (long)rows_.size() || rows_[i][0].empty()) {
      Say("Select a switch first.", true);
      return;
    }
    const auto row = rows_[i];
    std::vector<std::string> args = {"broker", on ? "enable" : "disable", row[0], "--mode", row[1], "--asset", row[2]};
    if(on && row[1] == "live") {
      const std::string phrase = "LIVE " + row[0] + " " + row[2];
      wxTextEntryDialog d(this, "Live trading sends real orders with real money.\nEvery order still passes the risk gate and needs --yes.\n\nType " +
                                    phrase + " to turn it on:",
                          "Turn live trading on");
      if(d.ShowModal() != wxID_OK) return;
      if(d.GetValue().ToStdString() != phrase) {
        Say("Not turned on: the confirmation did not match.", true);
        return;
      }
      args.insert(args.end(), {"--confirm", phrase});
    }
    cmd_.Run(args, [this](const OttResult &r) {
      if(!r.ok) Say(r.err.empty() ? r.error : r.err, true);
      Load();
    });
  }

  // The kill switch: no confirmation is needed to stop (ott broker halt)
  void Halt() {
    cmd_.Run({"broker", "halt"}, [this](const OttResult &r) {
      if(!r.ok) Say(r.err.empty() ? r.error : r.err, true);
      else Say("HALT: every switch is off. Orders already at a broker stay there: Read account, then Cancel order.");
      Load();
    });
  }

  void CancelOrder() {
    long i = ListSelected(account_);
    const long k = i - (long)positions_;
    if(i < 0 || k < 0 || k >= (long)orders_.size()) {
      Say("Select an open order first (Read account).", true);
      return;
    }
    const std::string id = orders_[k], b = Broker(), m = Mode();
    if(wxMessageBox("Cancel order " + id + " at " + b + " (" + m + ")?", "Cancel order", wxYES_NO | wxICON_QUESTION, this) != wxYES) return;
    cmd_.Run({"broker", "cancel", b, id, "--mode", m, "--yes"}, [this](const OttResult &r) {
      if(!r.ok) Say(r.err.empty() ? r.error : r.err, true);
      else Say(r.out);
      Load();
    });
  }

  wxChoice *broker_ = nullptr, *mode_ = nullptr;
  wxListCtrl *switches_ = nullptr, *account_ = nullptr, *log_ = nullptr;
  CardsPanel *cards_ = nullptr;
  ojson list_;
  std::vector<ojson> log_rows_;
  std::vector<std::vector<std::string>> rows_;   // broker, mode, asset of each switch row
  std::vector<std::string> orders_;              // the open orders' ids, after the positions in the account list
  std::size_t positions_ = 0;
  bool account_read_ = false;
  CardInfo account_card_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<BrokersFrame>(argc, argv, "ott_brokers", "OTT brokers: the broker accounts, the switches, the risk limits and the writes");
}
