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
// ott_headlines: the news window (docs/windows.md). OSA's news ratings (explode, up a lot, up a little ... dumped, the rule that
// rated it, the confidence) and the hot list test (is it new, liquid and strong enough to trade) for one stock, or for
// the watch list and the holdings when the symbol box is empty, from `ott news [SYM] --hours N --json`. The selected
// headline's summary and why it is or is not hot are below; Open link opens the story in the browser. Every 5 minutes
// it reads again.
// ----------------------------------------------------------- //
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/utils.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

struct Row {
  std::string symbol, time, rating, rule, title, publisher, url, summary, why;
  double conf = 0, score = 0;
  bool hot = false;
};

wxColour RatingColour(const std::string &r) {
  if(r == "explode" || r == "up_lot") return pal.up;
  if(r == "up_little") return wxColour(70, 140, 90);
  if(r == "down_little") return wxColour(190, 110, 60);
  if(r == "down_lot" || r == "dumped") return pal.down;
  return pal.text2;
}

// "2026-12-09T01:35:10Z" -> "12-09 01:35 UTC"; an Eastern time (no Z) -> "12-09 13:05 ET"
std::string When(const std::string &t) {
  if(t.size() < 16) return t;
  return t.substr(5, 5) + " " + t.substr(11, 5) + (t.back() == 'Z' ? " UTC" : " ET");
}

class NewsFrame : public OttFrame {
public:
  explicit NewsFrame(const WindowOptions &o) : OttFrame(o, "OTT News") {
    SymbolBox(o.symbol, [this] { Load(); });
    Label("Hours");
    hours_ = Choice({"12", "24", "48", "72", "168"}, 2, [this] { Load(); });
    hot_ = Check("Hot only", false, [this] { Fill(); });
    all_ = Check("Mentions too", false, [this] { Load(); });
    all_->SetToolTip("Also the stories that only mention the stock (roundups, another company's news)");
    Button("Refresh", "Read the news again", [this] { Load(); });
    Button("Open link", "Open the selected story in the browser", [this] { Link(); });
    Button("Plan", "Open the plan on the selected story's stock", [this] {
      long i = Sel();
      if(i >= 0) OpenWindow("ott_plan", {"--symbol=" + shown_[i].symbol});
    });
    cards_ = new CardsPanel(Body(), 96);
    list_ = new wxListCtrl(Body(), wxID_ANY, wxDefaultPosition, wxDefaultSize, wxLC_REPORT | wxLC_SINGLE_SEL);
    ListColumns(list_, {{"<Time", 130}, {"<Symbol", 70}, {"<Rating", 100}, {"Conf", 54}, {"<Hot", 44}, {"<Headline", 560}, {"<Publisher", 140},
                        {"<Rule", 200}});
    list_->Bind(wxEVT_LIST_ITEM_SELECTED, [this](wxListEvent &) { Detail(); });
    list_->Bind(wxEVT_LIST_ITEM_ACTIVATED, [this](wxListEvent &) { Link(); });
    detail_ = new wxTextCtrl(Body(), wxID_ANY, "", wxDefaultPosition, wxSize(-1, 120), wxTE_MULTILINE | wxTE_READONLY | wxTE_RICH2);
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(list_, 1, wxEXPAND | wxBOTTOM, 8);
    s->Add(detail_, 0, wxEXPAND);
    Finish(s, wxSize(1300, 760));
    timer_.Bind(wxEVT_TIMER, [this](wxTimerEvent &) {
      if(!cmd_.Busy()) Load();
    });
    timer_.Start(300000);
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    const std::string sym = Symbol(), h = hours_->GetString(hours_->GetSelection()).ToStdString();
    std::vector<std::string> args = {"news"};
    if(!sym.empty()) args.push_back(sym);
    args.insert(args.end(), {"--hours", h, "--json"});
    if(all_->GetValue()) args.push_back("--all");
    Say("Reading the news for " + (sym.empty() ? std::string("the watch list and the holdings") : sym) + "...");
    SetTitle(wxString::FromUTF8((sym.empty() ? std::string("Watch list") : sym) + " - OTT News"));
    cmd_.Run(args, [this, sym](const OttResult &r) {
      Ready();
      rows_.clear();
      if(!r.ok) {
        Fill();
        Say(r.error, true);
        return;
      }
      for(const auto &s : JA(r.json, "symbols"))
        for(const auto &it : JA(s, "items")) {
          const ojson &fs = JV(it, "for_symbol"), &h = JV(it, "hot");
          Row x;
          x.symbol = JS(s, "symbol");
          x.time = JS(it, "time");
          x.rating = JS(fs, "rating");
          x.rule = JS(fs, "rule");
          x.conf = JD(fs, "conf");
          x.score = JD(fs, "score");
          x.title = JS(it, "title");
          x.publisher = JS(it, "publisher").empty() ? JS(it, "source") : JS(it, "publisher");
          x.url = JS(it, "url");
          x.summary = JS(it, "summary");
          x.hot = h.is_object() && h.value("hot", false);
          x.why = h.is_object() ? JS(h, "why") : "";
          rows_.push_back(x);
        }
      std::stable_sort(rows_.begin(), rows_.end(), [](const Row &a, const Row &b) { return a.time > b.time; });
      Fill();
      Say(std::to_string(rows_.size()) + " stories (OSA's news rules; the refresh is every 5 minutes). Not financial advice.");
    }, 300);
  }

  void Fill() {
    shown_.clear();
    for(const Row &x : rows_)
      if(!hot_->GetValue() || x.hot) shown_.push_back(x);
    std::vector<std::vector<std::string>> cells;
    std::map<std::string, int> per;
    int hot = 0, up = 0, down = 0;
    for(const Row &x : shown_) {
      cells.push_back({When(x.time), x.symbol, x.rating, Fmt("%.2f", x.conf), x.hot ? "HOT" : "", x.title, x.publisher, x.rule});
      per[x.symbol]++;
      hot += x.hot;
      up += x.score > 0;
      down += x.score < 0;
    }
    list_->DeleteAllItems();
    ListFill(list_, cells);
    for(std::size_t i = 0; i < shown_.size(); i++) list_->SetItemTextColour(i, RatingColour(shown_[i].rating));
    std::string busiest;
    int most = 0;
    for(const auto &kv : per)
      if(kv.second > most) most = kv.second, busiest = kv.first;
    cards_->SetCards({{"Stories", std::to_string(shown_.size()), pal.text, {std::to_string(per.size()) + " symbols"}},
                      {"Hot", std::to_string(hot), hot ? pal.warn : pal.text, {"new, liquid and strong enough to trade"}},
                      {"Up / down", std::to_string(up) + " / " + std::to_string(down), up >= down ? pal.up : pal.down, {"by OSA's rating"}},
                      {"Busiest", busiest.empty() ? "-" : busiest, pal.text, {most ? std::to_string(most) + " stories" : ""}}});
    detail_->Clear();
  }

  long Sel() {
    long i = ListSelected(list_);
    return i >= 0 && i < (long)shown_.size() ? i : -1;
  }

  void Detail() {
    long i = Sel();
    if(i < 0) return;
    const Row &x = shown_[i];
    std::string t = x.symbol + "  " + x.rating + " (" + x.rule + ", confidence " + Fmt("%.2f", x.conf) + ")  " +
                    (x.hot ? "HOT" : "not hot" + (x.why.empty() ? std::string() : ": " + x.why)) + "\n" + x.title + "\n";
    if(!x.summary.empty()) t += x.summary + "\n";
    if(!x.url.empty()) t += x.url + "\n";
    detail_->SetValue(wxString::FromUTF8(t));
  }

  void Link() {
    long i = Sel();
    if(i < 0 || shown_[i].url.empty()) {
      Say("The story has no link", true);
      return;
    }
    if(shown_[i].url.rfind("https://", 0) != 0 && shown_[i].url.rfind("http://", 0) != 0) {
      Say("Not a web link: " + shown_[i].url, true);
      return;
    }
    wxLaunchDefaultBrowser(wxString::FromUTF8(shown_[i].url));
  }

  wxChoice *hours_ = nullptr;
  wxCheckBox *hot_ = nullptr, *all_ = nullptr;
  wxListCtrl *list_ = nullptr;
  wxTextCtrl *detail_ = nullptr;
  CardsPanel *cards_ = nullptr;
  std::vector<Row> rows_, shown_;
  wxTimer timer_;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<NewsFrame>(argc, argv, "ott_headlines", "OTT news: OSA's news ratings and the hot list test, for a stock or the watch list");
}
