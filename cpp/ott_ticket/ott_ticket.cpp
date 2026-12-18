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
// ott_ticket: the order ticket (docs/windows.md). The account is OTT's virtual account, or a broker's paper or live
// account (`ott broker order`, behind its switch and the risk gate: docs/brokers.md). One
// symbol (a stock, an option by its OCC symbol, a coin or a crypto future) or a multi-leg option combo (2 to 4 legs).
// Virtual: preview runs `ott order ... --preview --json` (nothing is placed): the estimated price, fees, cash and buying power
// before and after, the Greeks before and after, and an option or combo's payoff at expiry. Place asks first, then runs
// the same order with --yes and shows what the account did. A broker account: preview runs `ott broker order ...
// --preview --json` (the exact request and the gate's answer, nothing sent); Place is open only when the gate passes,
// asks first (a live account asks twice) and sends it with --yes. Bracket, OCO and trailing stop orders go to brokers.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cctype>
#include <functional>
#include <string>
#include <vector>

#include <wx/wx.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

const std::vector<std::string> ACTIONS = {"buy", "sell", "short", "cover"};
const std::vector<std::string> TYPES = {"market", "limit", "stop", "stop limit"};
const std::vector<std::string> TIFS = {"DAY", "GTC", "IOC"};
const std::vector<std::string> INTENTS = {"BTO", "STO", "BTC", "STC"};
const std::vector<std::string> CLASSES = {"simple", "bracket", "oco", "trailing stop"};

// The broker order's asset from the symbol: an OCC option, a crypto future, a coin, or a stock
std::string AssetOf(const std::string &s) {
  if(s.find("-PERP") != std::string::npos || (s.size() > 9 && s.find('-') != std::string::npos && isdigit((unsigned char)s.back())))
    return "crypto_future";
  if(s.find('-') != std::string::npos) return "crypto_spot";
  if(s.size() > 15 && isdigit((unsigned char)s.back())) return "option";
  return "stock";
}

class TicketFrame : public OttFrame {
public:
  explicit TicketFrame(const WindowOptions &o) : OttFrame(o, "OTT Order Ticket"), start_account_(o.account) {
    SymbolBox(o.symbol, [this] { Preview(); }, 190);
    symbol_->SetHint("SPY, SPY261218C00600000, BTC-USD");
    symbol_->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { Changed(); });
    Button("Preview", "What the order would do; nothing is placed", [this] { Preview(); });
    place_ = Button("Place...", "Place the order (after a question)", [this] { Place(); });
    place_->Disable();

    wxPanel *b = Body();
    wxFlexGridSizer *g = new wxFlexGridSizer(2, 8, 10);
    auto label = [&](const char *t) {
      wxStaticText *s = new wxStaticText(b, wxID_ANY, t);
      s->SetForegroundColour(pal.text2);
      g->Add(s, 0, wxALIGN_CENTER_VERTICAL);
    };
    auto choice = [&](const std::vector<std::string> &items) {
      wxArrayString a;
      for(const auto &x : items) a.Add(x);
      wxChoice *c = new wxChoice(b, wxID_ANY, wxDefaultPosition, wxDefaultSize, a);
      c->SetSelection(0);
      c->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { Changed(); });
      return c;
    };
    auto text = [&](const char *v, const char *hint) {
      wxTextCtrl *t = new wxTextCtrl(b, wxID_ANY, v, wxDefaultPosition, wxSize(140, -1));
      t->SetHint(hint);
      t->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { Changed(); });
      return t;
    };
    label("Account");
    account_ = choice({"virtual"});
    account_->SetToolTip("OTT's virtual account, or a broker's paper or live account (ott broker list)");
    g->Add(account_);
    label("Action");
    action_ = choice(ACTIONS);
    g->Add(action_);
    label("Quantity");
    qty_ = text("1", "shares, contracts, coins");
    g->Add(qty_);
    label("Type");
    type_ = choice(TYPES);
    g->Add(type_);
    label("Limit");
    limit_ = text("", "price (a combo: net, debit > 0)");
    g->Add(limit_);
    label("Stop");
    stop_ = text("", "trigger price");
    g->Add(stop_);
    label("Time in force");
    tif_ = choice(TIFS);
    g->Add(tif_);
    label("Leverage");
    leverage_ = text("", "crypto futures: 1-20");
    g->Add(leverage_);
    label("Tag");
    tag_ = text("", "your note (optional)");
    g->Add(tag_);
    label("Risk stop");
    risk_stop_ = text("", "broker: the planned stop");
    g->Add(risk_stop_);
    label("Order class");
    class_ = choice(CLASSES);
    g->Add(class_);
    label("Take profit");
    take_profit_ = text("", "bracket / oco: the limit");
    g->Add(take_profit_);
    label("Stop loss");
    stop_loss_ = text("", "bracket / oco: the stop");
    g->Add(stop_loss_);
    label("Trail");
    trail_ = text("", "2% or 0.50");
    g->Add(trail_);
    label("Quote");
    quote_ = text("", "broker: the price for the gate");
    g->Add(quote_);

    combo_ = new wxCheckBox(b, wxID_ANY, "Multi-leg option combo (2 to 4 legs; the quantity is the number of combos)");
    combo_->SetForegroundColour(pal.text);
    combo_->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent &) { Changed(); });
    wxFlexGridSizer *legs = new wxFlexGridSizer(3, 6, 8);
    for(int i = 0; i < 4; i++) {
      wxArrayString a;
      for(const auto &x : INTENTS) a.Add(x);
      Leg l;
      l.intent = new wxChoice(b, wxID_ANY, wxDefaultPosition, wxDefaultSize, a);
      l.intent->SetSelection(i % 2 ? 1 : 0);
      l.occ = new wxTextCtrl(b, wxID_ANY, "", wxDefaultPosition, wxSize(220, -1));
      l.occ->SetHint("leg " + std::to_string(i + 1) + ": OCC symbol");
      l.ratio = new wxTextCtrl(b, wxID_ANY, "1", wxDefaultPosition, wxSize(50, -1));
      for(wxWindow *w : {(wxWindow *)l.occ, (wxWindow *)l.ratio}) w->Bind(wxEVT_TEXT, [this](wxCommandEvent &) { Changed(); });
      l.intent->Bind(wxEVT_CHOICE, [this](wxCommandEvent &) { Changed(); });
      legs->Add(l.intent);
      legs->Add(l.occ);
      legs->Add(l.ratio);
      legs_.push_back(l);
    }
    wxBoxSizer *left = new wxBoxSizer(wxVERTICAL);
    left->Add(g, 0, wxBOTTOM, 12);
    left->Add(combo_, 0, wxBOTTOM, 6);
    left->Add(legs, 0, wxBOTTOM, 12);
    note_ = new wxStaticText(b, wxID_ANY, "");
    note_->SetForegroundColour(pal.muted);
    left->Add(note_);
    preview_ = new wxTextCtrl(b, wxID_ANY, "", wxDefaultPosition, wxSize(460, 220), wxTE_MULTILINE | wxTE_READONLY);
    preview_->SetFont(UiFont(9.5));
    payoff_ = new PayoffPanel(b);
    wxBoxSizer *right = new wxBoxSizer(wxVERTICAL);
    right->Add(preview_, 1, wxEXPAND | wxBOTTOM, 8);
    right->Add(payoff_, 1, wxEXPAND);
    wxBoxSizer *s = new wxBoxSizer(wxHORIZONTAL);
    s->Add(left, 0, wxRIGHT, 16);
    s->Add(right, 1, wxEXPAND);
    Finish(s, wxSize(1100, 620));
    if(!o.legs.empty()) {   // BTO:OCC*1|STO:OCC*1 (from the option chain)
      combo_->SetValue(true);
      std::size_t i = 0, at = 0;
      while(at <= o.legs.size() && i < legs_.size()) {
        std::size_t bar = o.legs.find('|', at);
        std::string leg = o.legs.substr(at, bar == std::string::npos ? std::string::npos : bar - at), ratio = "1";
        at = bar == std::string::npos ? o.legs.size() + 1 : bar + 1;
        std::size_t colon = leg.find(':'), star = leg.find('*');
        if(colon == std::string::npos) continue;
        if(star != std::string::npos) {
          ratio = leg.substr(star + 1);
          leg.erase(star);
        }
        auto it = std::find(INTENTS.begin(), INTENTS.end(), leg.substr(0, colon));
        if(it != INTENTS.end()) legs_[i].intent->SetSelection((int)(it - INTENTS.begin()));
        legs_[i].occ->ChangeValue(wxString::FromUTF8(leg.substr(colon + 1)));
        legs_[i].ratio->ChangeValue(wxString::FromUTF8(ratio));
        i++;
      }
    }
    Changed();
    LoadAccounts([this, o] {
      if(!o.symbol.empty() || !o.legs.empty()) Preview();
      else Ready();
    });
  }

private:
  struct Leg {
    wxChoice *intent;
    wxTextCtrl *occ, *ratio;
  };

  std::string V(wxTextCtrl *t) const {
    std::string s = t->GetValue().ToStdString(wxConvUTF8), out;
    for(char c : s)
      if(c != ' ' && c != ',' && c != '$') out += c;
    return out;
  }

  // The broker accounts from `ott broker list --json` (each broker's paper and live), then the start account
  void LoadAccounts(std::function<void()> then) {
    cmd_.Run({"broker", "list", "--json"}, [this, then](const OttResult &r) {
      if(r.ok)
        for(const auto &b : JA(r.json, "brokers")) {
          const std::string name = JS(b, "name");
          const ojson &sw = JV(JV(r.json, "switches"), name.c_str());
          for(const char *m : {"paper", "live"})
            if(sw.is_object() && sw.contains(m)) accounts_.push_back(name + ":" + m);
        }
      for(const auto &a : accounts_) account_->Append(wxString::FromUTF8(a + (a.find(":live") != std::string::npos ? "  (LIVE)" : "")));
      auto it = std::find(accounts_.begin(), accounts_.end(), start_account_);
      if(it != accounts_.end()) account_->SetSelection(1 + (int)(it - accounts_.begin()));
      Changed();
      then();
    });
  }

  // "" = virtual, else BROKER:MODE
  std::string Account() const {
    const int i = account_ ? account_->GetSelection() : 0;
    return i <= 0 || i > (int)accounts_.size() ? "" : accounts_[i - 1];
  }
  bool Live() const { return Account().find(":live") != std::string::npos; }

  void Changed() {
    previewed_.clear();
    if(place_) place_->Disable();
    const bool broker = !Account().empty();
    const int cls = class_ ? class_->GetSelection() : 0;
    for(wxWindow *w : {(wxWindow *)risk_stop_, (wxWindow *)class_, (wxWindow *)quote_})
      if(w) w->Enable(broker);
    if(take_profit_) take_profit_->Enable(broker && (cls == 1 || cls == 2));
    if(stop_loss_) stop_loss_->Enable(broker && (cls == 1 || cls == 2));
    if(trail_) trail_->Enable(broker && cls == 3);
    if(tag_) tag_->Enable(!broker);
    if(note_) {
      note_->SetLabel(!broker ? "Virtual account: OTT fills the order against the quote store.\nNot financial advice: you decide and place every trade."
                      : Live() ? "LIVE account: real money. Sent only when its live switch is on and the risk gate passes.\nNot financial advice: you decide and place every trade."
                               : "Broker paper account: sent only when its paper switch is on and the risk gate passes.\nNot financial advice: you decide and place every trade.");
      note_->SetForegroundColour(Live() ? pal.down : pal.muted);
    }
    if(place_) place_->SetLabel(Live() ? "Place LIVE..." : "Place...");
    SetTitle(broker ? wxString::FromUTF8("OTT Order Ticket (" + Account() + ")") : wxString("OTT Order Ticket (virtual)"));
    const bool combo = combo_ && combo_->GetValue();
    for(const Leg &l : legs_) {
      l.intent->Enable(combo);
      l.occ->Enable(combo);
      l.ratio->Enable(combo);
    }
    if(action_) action_->Enable(!combo);
    if(symbol_) symbol_->Enable(!combo);
    const int t = type_ ? type_->GetSelection() : 0;
    if(limit_) limit_->Enable(t == 1 || t == 3 || combo);
    if(stop_) stop_->Enable((t == 2 || t == 3) && !combo);
  }

  // The broker order's words: ott broker order BROKER --mode M ... (without --preview / --yes)
  std::vector<std::string> BrokerArgs(std::string &why) const {
    const std::string acct = Account(), broker = acct.substr(0, acct.find(':')), mode = acct.substr(acct.find(':') + 1);
    std::vector<std::string> a = {"broker", "order", broker, "--mode", mode};
    const std::string qty = V(qty_);
    if(qty.empty()) {
      why = "the quantity is empty";
      return {};
    }
    a.insert(a.end(), {"--qty", qty});
    if(combo_->GetValue()) {
      std::string legs, under;
      int n = 0;
      for(const Leg &l : legs_) {
        std::string occ = V(l.occ);
        if(occ.empty()) continue;
        n++;
        const std::string in = INTENTS[l.intent->GetSelection()];
        legs += (legs.empty() ? "" : ",") + occ + ":" + (in[0] == 'B' ? "buy" : "sell") + ":" + (in[2] == 'O' ? "open" : "close");
        if(V(l.ratio) != "" && V(l.ratio) != "1") {
          why = "a broker combo's legs are 1 each";
          return {};
        }
      }
      if(n < 2) {
        why = "a combo needs 2 to 4 legs";
        return {};
      }
      a.insert(a.end(), {"--asset", "option", "--legs", legs, "--side", "buy"});
    } else {
      const std::string sym = Symbol();
      if(sym.empty()) {
        why = "type a symbol";
        return {};
      }
      const std::string act = ACTIONS[action_->GetSelection()];
      a.insert(a.end(), {"--symbol", sym, "--asset", AssetOf(sym), "--side", act == "buy" || act == "cover" ? "buy" : "sell", "--intent",
                         act == "buy" || act == "short" ? "open" : "close"});
    }
    const int t = type_->GetSelection(), cls = class_->GetSelection();
    if(cls == 3) {   // a trailing stop: 2% or 0.50
      std::string tr = V(trail_);
      if(tr.empty()) {
        why = "a trailing stop needs its trail (2% or 0.50)";
        return {};
      }
      if(tr.back() == '%') a.insert(a.end(), {"--trail-percent", tr.substr(0, tr.size() - 1)});
      else a.insert(a.end(), {"--trail-price", tr});
    } else {
      static const char *types[] = {"market", "limit", "stop", "stop_limit"};
      a.insert(a.end(), {"--type", types[t]});
      if((t == 1 || t == 3 || combo_->GetValue()) && !V(limit_).empty()) a.insert(a.end(), {"--limit", V(limit_)});
      else if(t == 1 || t == 3) {
        why = "a limit order needs its limit price";
        return {};
      }
      if(t == 2 || t == 3) {
        if(V(stop_).empty()) {
          why = "a stop order needs its stop price";
          return {};
        }
        a.insert(a.end(), {"--stop", V(stop_)});
      }
    }
    if(cls == 1 || cls == 2) {
      if(V(take_profit_).empty() || V(stop_loss_).empty()) {
        why = "a bracket or oco needs its take profit and stop loss";
        return {};
      }
      a.insert(a.end(), {"--class", CLASSES[cls], "--take-profit", V(take_profit_), "--stop-loss", V(stop_loss_)});
    }
    std::string tif = TIFS[tif_->GetSelection()];
    for(char &c : tif) c = (char)tolower((unsigned char)c);
    a.insert(a.end(), {"--tif", tif});
    if(!V(risk_stop_).empty()) a.insert(a.end(), {"--risk-stop", V(risk_stop_)});
    if(!V(quote_).empty()) a.insert(a.end(), {"--price", V(quote_)});
    if(!V(leverage_).empty()) a.insert(a.end(), {"--leverage", V(leverage_)});
    return a;
  }

  // The order's command line words (without --preview / --yes); "" with why when the ticket is not complete
  std::vector<std::string> Args(std::string &why) const {
    if(!Account().empty()) return BrokerArgs(why);
    if(class_ && class_->GetSelection() != 0) {
      why = "bracket, oco and trailing stop orders go to a broker account";
      return {};
    }
    std::vector<std::string> a = {"order"};
    const std::string qty = V(qty_);
    if(qty.empty()) {
      why = "the quantity is empty";
      return {};
    }
    if(combo_->GetValue()) {
      std::string legs;
      int n = 0;
      for(const Leg &l : legs_) {
        std::string occ = l.occ->GetValue().ToStdString(wxConvUTF8);
        if(occ.empty()) continue;
        n++;
        legs += (legs.empty() ? "" : "|") + INTENTS[l.intent->GetSelection()] + ":" + occ + "*" + (V(l.ratio).empty() ? "1" : V(l.ratio));
      }
      if(n < 2) {
        why = "a combo needs 2 to 4 legs";
        return {};
      }
      a.insert(a.end(), {"combo", legs, qty});
    } else {
      const std::string sym = Symbol();
      if(sym.empty()) {
        why = "type a symbol";
        return {};
      }
      a.insert(a.end(), {ACTIONS[action_->GetSelection()], sym, qty});
    }
    const int t = type_->GetSelection();
    if((t == 1 || t == 3 || combo_->GetValue()) && !V(limit_).empty()) a.insert(a.end(), {"--limit", V(limit_)});
    else if(t == 1 || t == 3) {
      why = "a limit order needs its limit price";
      return {};
    }
    if((t == 2 || t == 3) && !combo_->GetValue()) {
      if(V(stop_).empty()) {
        why = "a stop order needs its stop price";
        return {};
      }
      a.insert(a.end(), {"--stop", V(stop_)});
    }
    const std::string tif = TIFS[tif_->GetSelection()];
    const bool crypto = !combo_->GetValue() && Symbol().find('-') != std::string::npos;
    if(crypto || tif != "DAY") a.insert(a.end(), {"--tif", crypto && tif == "DAY" ? "GTC" : tif});
    if(!V(leverage_).empty()) a.insert(a.end(), {"--leverage", V(leverage_)});
    if(!V(tag_).empty()) a.insert(a.end(), {"--tag", tag_->GetValue().ToStdString(wxConvUTF8)});
    return a;
  }

  void Preview() {
    std::string why;
    std::vector<std::string> a = Args(why);
    if(a.empty()) {
      Say(why, true);
      Ready();
      return;
    }
    a.insert(a.end(), {"--preview", "--json"});
    Say("Previewing...");
    if(!Account().empty()) {
      cmd_.Run(a, [this, a](const OttResult &r) {
        Ready();
        payoff_->Clear();
        if(r.json.is_null() || !r.json.contains("gate")) {
          preview_->SetValue(wxString::FromUTF8("No preview: " + (r.error.empty() ? r.err : r.error)));
          Say(r.error.empty() ? r.err : r.error, true);
          return;
        }
        ShowBrokerPreview(r.json);
        const ojson &g = JV(r.json, "gate");
        if(JV(g, "ok").is_boolean() && JV(g, "ok").get<bool>()) {
          previewed_ = a;
          place_->Enable();
          Say("Preview ok: the gate passes (nothing sent)");
        } else
          Say("The risk gate refuses it (see the preview)", true);
      });
      return;
    }
    cmd_.Run(a, [this, a](const OttResult &r) {
      Ready();
      if(r.json.is_null() || !r.json.contains("ok")) {
        preview_->SetValue(wxString::FromUTF8("No preview: " + r.error));
        payoff_->Clear();
        Say(r.error, true);
        return;
      }
      ShowPreview(r.json);
      if(r.json.value("ok", false)) {
        previewed_ = a;
        place_->Enable();
        Say("Preview ok: Place... enters it in the virtual account");
      } else
        Say("It would be rejected: " + JS(r.json, "reason"), true);
    });
  }

  // `ott broker order --preview --json`: the order, the gate's answer and the exact request (nothing sent)
  void ShowBrokerPreview(const ojson &p) {
    std::string t;
    const ojson &o = JV(p, "order"), &g = JV(p, "gate"), &q = JV(p, "request");
    t += "Preview at " + JS(p, "broker") + " (" + JS(p, "mode") + ")" + (JS(p, "mode") == "live" ? "  ** LIVE **" : "") + "  nothing sent\n";
    t += JS(o, "side") + " " + Num(JD(o, "qty")) + " " + (JS(o, "symbol").empty() ? std::string("combo") : JS(o, "symbol")) + " " + JS(o, "asset") + "  " +
         JS(o, "type") + (JD(o, "limit") ? " " + Num(JD(o, "limit")) : "") + (JD(o, "stop") ? " stop " + Num(JD(o, "stop")) : "") + "  " + JS(o, "tif") + "\n";
    if(!JS(o, "class").empty()) t += JS(o, "class") + ": take profit " + Num(JD(o, "take_profit")) + ", stop loss " + Num(JD(o, "stop_loss")) + "\n";
    if(JD(o, "trail_percent")) t += "trail " + Num(JD(o, "trail_percent")) + "%\n";
    if(JD(o, "trail_price")) t += "trail " + Num(JD(o, "trail_price")) + "\n";
    const bool ok = JV(g, "ok").is_boolean() && JV(g, "ok").get<bool>();
    t += "\nRisk gate: " + std::string(ok ? "passes" : "REFUSES") + "   value " + Money(JD(g, "value")) + "   loss to the stop " + Money(JD(g, "loss")) + "\n";
    for(const auto &x : JA(g, "problems")) t += "  - " + (x.is_string() ? x.get<std::string>() : x.dump()) + "\n";
    // the wash sale check against the tax records (ott tax): a warning, never a refusal
    if(p.contains("wash_sale") && !JS(JV(p, "wash_sale"), "text").empty()) t += "\n" + JS(JV(p, "wash_sale"), "text");
    t += "\nThe request:\n" + JS(q, "method") + " " + JS(q, "url") + "\n" + JV(q, "body").dump(2) + "\n";
    preview_->SetValue(wxString::FromUTF8(t));
  }

  void ShowPreview(const ojson &p) {
    std::string t;
    const ojson &o = JV(p, "order");
    t += "Preview (virtual) at " + JS(p, "time") + " ET\n";
    t += JS(o, "intent") + " " + JS(o, "quantity") + " " + JS(o, "symbol") + "  " + JS(o, "type") +
         (JD(o, "limit") ? " " + Num(JD(o, "limit")) : "") + (JD(o, "stop") ? " stop " + Num(JD(o, "stop")) : "") + "  " + JS(o, "tif") + "\n";
    if(!p.value("ok", false)) t += "\nWOULD BE REJECTED: " + JS(p, "reason") + "\n";
    if(JS(p, "kind") == "crypto") {
      t += "est price " + Num(JD(p, "est_price"), 2) + "  notional " + Money(JD(p, "notional")) + "  fee " + Money(JD(p, "fees")) + "\n";
      if(JD(p, "margin")) t += "initial margin " + Money(JD(p, "margin")) + "\n";
      t += "crypto cash " + Money(JD(p, "cash")) + "\n";
      payoff_->Clear();
    } else {
      for(const auto &l : JA(p, "legs"))
        t += "leg " + JS(l, "intent") + " " + JS(l, "qty") + " " + JS(l, "contract") + "  est " + Num(JD(l, "price")) + "  (bid " +
             Num(JD(l, "bid")) + " / ask " + Num(JD(l, "ask")) + ")\n";
      t += "est price " + Num(JD(p, "net")) + "  fees " + Money(JD(p, "fees")) + "  cash change " + Money(JD(p, "cash_change"), true) + "\n";
      t += "buying power " + Money(JD(p, "bp_before")) + " -> " + Money(JD(p, "bp_after")) + "\n";
      if(JD(p, "requirement_after") || JD(p, "requirement_before"))
        t += "requirement " + Money(JD(p, "requirement_before")) + " -> " + Money(JD(p, "requirement_after")) + "\n";
      auto g = [&](const char *k) {
        const ojson &x = JV(p, k);
        return "delta " + Num(JD(x, "delta")) + "  gamma " + Num(JD(x, "gamma"), 4) + "  theta " + Num(JD(x, "theta")) + "  vega " + Num(JD(x, "vega"));
      };
      t += "Greeks before: " + g("greeks_before") + "\nGreeks after:  " + g("greeks_after") + "\n";
      const ojson &pf = JV(p, "payoff");
      std::vector<std::pair<double, double>> curve;
      for(const auto &pt : JA(pf, "curve"))
        if(pt.is_array() && pt.size() == 2) curve.push_back({pt[0].get<double>(), pt[1].get<double>()});
      if(curve.size() > 1 && JS(p, "kind") != "stock") {
        std::string be;
        for(const auto &x : JA(pf, "breakevens")) be += (be.empty() ? "" : " / ") + Num(x.get<double>());
        t += "payoff at the first expiry: max profit " + (pf.value("unbounded_profit", false) ? std::string("unbounded") : Money(JD(pf, "max_profit"))) +
             ", max loss " + (pf.value("unbounded_loss", false) ? std::string("unbounded") : Money(JD(pf, "max_loss"))) +
             (be.empty() ? "" : ", break-even " + be) + "\n";
        payoff_->SetCurve(curve, 0, "This order's payoff at expiry");
      } else
        payoff_->Clear();
    }
    preview_->SetValue(wxString::FromUTF8(t));
  }

  void PlaceAtBroker() {
    std::string line;
    for(const auto &x : previewed_)
      if(x != "--preview" && x != "--json") line += x + " ";
    const bool live = Live();
    if(!Ask(this, live ? "Send a LIVE order?" : "Send the paper order?",
            wxString::FromUTF8("ott " + line + "\n\n" +
                               (live ? "This sends a real order to your LIVE " + Account() + " account, with real money."
                                     : "This sends the order to the broker's paper account.")),
            live ? "Send LIVE" : "Send", "Cancel", live ? MsgKind::error : MsgKind::warning))
      return;
    if(live && !Ask(this, "Last check: LIVE", "Real money. The broker fills it at the market's prices. Send it?", "Yes, send LIVE", "Cancel", MsgKind::error))
      return;
    std::vector<std::string> a;
    for(const auto &x : previewed_)
      if(x != "--preview" && x != "--json") a.push_back(x);
    a.push_back("--yes");
    place_->Disable();
    Say("Sending...");
    cmd_.Run(a, [this](const OttResult &r) {
      std::string out = r.out + (r.err.empty() ? "" : "\n" + r.err);
      preview_->SetValue(wxString::FromUTF8((r.ok ? "Sent:\n\n" : "Not sent:\n\n") + out));
      Say(r.ok ? "Sent to " + Account() + " (ott broker log)" : "Not sent: " + (r.error.empty() ? r.err : r.error), !r.ok);
      previewed_.clear();
    });
  }

  void Place() {
    if(previewed_.empty()) return;
    if(!Account().empty()) {
      PlaceAtBroker();
      return;
    }
    std::string line;
    for(std::size_t i = 1; i < previewed_.size(); i++)
      if(previewed_[i] != "--preview" && previewed_[i] != "--json") line += previewed_[i] + " ";
    if(!Ask(this, "Place the virtual order?", wxString::FromUTF8("ott order " + line + "\n\nThis enters the order in OTT's virtual account."),
            "Place", "Cancel", MsgKind::warning))
      return;
    std::vector<std::string> a;
    for(const auto &x : previewed_)
      if(x != "--preview" && x != "--json") a.push_back(x);
    a.push_back("--yes");
    place_->Disable();
    Say("Placing...");
    cmd_.Run(a, [this](const OttResult &r) {
      std::string out = r.out + (r.err.empty() ? "" : "\n" + r.err);
      preview_->SetValue(wxString::FromUTF8((r.ok ? "Placed (virtual):\n\n" : "Not placed:\n\n") + out));
      Say(r.ok ? "Placed in the virtual account" : "Not placed: " + r.error, !r.ok);
      previewed_.clear();
    });
  }

  wxChoice *account_ = nullptr, *action_ = nullptr, *type_ = nullptr, *tif_ = nullptr, *class_ = nullptr;
  wxTextCtrl *risk_stop_ = nullptr, *take_profit_ = nullptr, *stop_loss_ = nullptr, *trail_ = nullptr, *quote_ = nullptr;
  wxStaticText *note_ = nullptr;
  std::vector<std::string> accounts_;
  std::string start_account_;
  wxTextCtrl *qty_ = nullptr, *limit_ = nullptr, *stop_ = nullptr, *leverage_ = nullptr, *tag_ = nullptr, *preview_ = nullptr;
  wxCheckBox *combo_ = nullptr;
  std::vector<Leg> legs_;
  wxButton *place_ = nullptr;
  PayoffPanel *payoff_ = nullptr;
  std::vector<std::string> previewed_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<TicketFrame>(argc, argv, "ott_ticket", "OTT order ticket: virtual or broker (paper, live) orders, single or multi-leg, preview first");
}
