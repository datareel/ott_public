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
// ott_chart: one symbol's chart (docs/windows.md): candles, volume, EMA 9 / 20, the plan's levels (OSA's SIP entry,
// stop and targets; the TAM swing plan's buy range, adds, stop and sell points) and OSA's SIP forecast cone after the
// last 5 minute bar. Every number comes from the command line: `ott fetch bars SYM --json` (`ott chart SYM --json`
// with --source=store), `ott plan SYM --json` (a coin: `ott cip PAIR --json`) and `ott cone SYM --json`.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <ctime>
#include <map>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/dcbuffer.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

struct Bar {
  long long t = 0;   // seconds UTC
  double o = 0, h = 0, l = 0, c = 0, v = 0;
};

struct Level {
  std::string label;
  double price = 0;
  wxColour colour;
};

struct ConeStep {
  int minutes = 0;
  double q10 = 0, q25 = 0, q50 = 0, q75 = 0, q90 = 0;
};

std::vector<double> Ema(const std::vector<Bar> &b, int n) {
  std::vector<double> out(b.size(), NAN);
  if(b.empty()) return out;
  double k = 2.0 / (n + 1), e = b[0].c;
  for(std::size_t i = 0; i < b.size(); i++) {
    e = i == 0 ? b[0].c : b[i].c * k + e * (1 - k);
    if((int)i >= n - 1) out[i] = e;
  }
  return out;
}

// Eastern time text of a bar (the market's clock), from its UTC seconds: US DST rules since 2007
std::string EtText(long long t, bool daily) {
  auto civil = [](long long days, int &y, unsigned &m, unsigned &d) {
    days += 719468;
    long long era = (days >= 0 ? days : days - 146096) / 146097;
    unsigned doe = (unsigned)(days - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = (int)(yoe + era * 400);
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    if(m <= 2) y++;
  };
  auto days_from = [](int y, unsigned m, unsigned d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
  };
  int y;
  unsigned m, d;
  civil(t / 86400, y, m, d);
  // DST: second Sunday of March 2:00 local to first Sunday of November 2:00 local
  auto nth_sunday = [&](unsigned month, int nth) {
    long long first = days_from(y, month, 1);
    int wd = (int)((first + 4) % 7);   // 1970-01-01 was a Thursday (4)
    if(wd < 0) wd += 7;
    return first + (7 - wd) % 7 + 7 * (nth - 1);
  };
  long long start = nth_sunday(3, 2) * 86400 + 7 * 3600, end = nth_sunday(11, 1) * 86400 + 6 * 3600;
  long long et = t - ((t >= start && t < end) ? 4 : 5) * 3600;
  civil(et / 86400, y, m, d);
  char b[32];
  long long sod = ((et % 86400) + 86400) % 86400;
  if(daily) std::snprintf(b, sizeof b, "%04d-%02u-%02u", y, m, d);
  else std::snprintf(b, sizeof b, "%02u/%02u %02lld:%02lld", m, d, sod / 3600, (sod / 60) % 60);
  return b;
}

// ----------------------------------------------------------- //
// The chart
// ----------------------------------------------------------- //
class ChartPanel : public wxPanel {
public:
  explicit ChartPanel(wxWindow *parent) : wxPanel(parent, wxID_ANY, wxDefaultPosition, wxSize(900, 520)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, &ChartPanel::OnPaint, this);
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) { Refresh(); e.Skip(); });
    Bind(wxEVT_MOTION, [this](wxMouseEvent &e) { mouse_ = e.GetPosition(); Refresh(false); });
    Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent &) { mouse_ = wxPoint(-1, -1); Refresh(false); });
  }
  void SetBars(std::vector<Bar> b, const std::string &title, long long interval_s) {
    bars_ = std::move(b);
    title_ = title;
    interval_s_ = interval_s;
    ema9_ = Ema(bars_, 9);
    ema20_ = Ema(bars_, 20);
    Refresh();
  }
  void SetLevels(std::vector<Level> l) { levels_ = std::move(l); Refresh(); }
  void SetCone(std::vector<ConeStep> c) { cone_ = std::move(c); Refresh(); }
  bool show_ema = true, show_volume = true, show_levels = true, show_cone = true;

private:
  void OnPaint(wxPaintEvent &) {
    wxAutoBufferedPaintDC dc(this);
    const wxSize sz = GetClientSize();
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    wxFont f = UiFont(8.5), fb = UiFont(10, true);
    if(bars_.empty()) {
      Text(dc, "No bars yet: type a symbol and press Enter", 16, sz.y / 2 - 8, pal.muted, f);
      return;
    }
    const bool cone = show_cone && !cone_.empty();
    const int L = 8, R = 74, T = 28, B = 22;
    const int cone_w = cone ? std::max(90, (sz.x - L - R) / 6) : 0;
    const int plot_w = std::max(50, sz.x - L - R - cone_w);
    const int vol_h = show_volume ? std::max(40, (sz.y - T - B) / 5) : 0;
    const int price_h = std::max(60, sz.y - T - B - vol_h - (vol_h ? 6 : 0));
    // the price range: the bars, the levels near them and the cone
    double lo = 1e300, hi = -1e300, vmax = 0;
    for(const Bar &b : bars_) {
      lo = std::min(lo, b.l);
      hi = std::max(hi, b.h);
      vmax = std::max(vmax, b.v);
    }
    const double span0 = std::max(hi - lo, hi * 0.002);
    if(show_levels)
      for(const Level &lv : levels_)
        if(lv.price > lo - span0 * 0.6 && lv.price < hi + span0 * 0.6) {
          lo = std::min(lo, lv.price);
          hi = std::max(hi, lv.price);
        }
    if(cone)
      for(const ConeStep &c : cone_) {
        lo = std::min(lo, c.q10);
        hi = std::max(hi, c.q90);
      }
    double pad = std::max((hi - lo) * 0.04, hi * 0.0005);
    lo -= pad;
    hi += pad;
    const int n = (int)bars_.size();
    const double bw = (double)plot_w / n;
    auto X = [&](int i) { return L + (int)std::lround((i + 0.5) * bw); };
    auto Y = [&](double p) { return T + (int)std::lround((hi - p) / (hi - lo) * price_h); };
    // grid and the price axis
    dc.SetPen(wxPen(pal.grid, 1));
    for(int k = 0; k <= 5; k++) {
      double p = lo + (hi - lo) * k / 5;
      int y = Y(p);
      dc.DrawLine(L, y, L + plot_w + cone_w, y);
      Text(dc, Num(p, p < 10 ? 4 : 2), sz.x - R + 6, y - 7, pal.muted, f);
    }
    // time labels
    const bool daily = interval_s_ >= 86400;
    int every = std::max(1, n / 6);
    for(int i = 0; i < n; i += every) {
      std::string t = EtText(bars_[i].t, daily);
      int x = X(i);
      dc.SetPen(wxPen(pal.grid, 1, wxPENSTYLE_DOT));
      dc.DrawLine(x, T, x, T + price_h + (vol_h ? vol_h + 6 : 0));
      Text(dc, t, std::max(L, std::min(x - TextWidth(dc, t, f) / 2, L + plot_w - TextWidth(dc, t, f))), sz.y - B + 4, pal.muted, f);
    }
    // volume
    if(vol_h && vmax > 0) {
      int base = T + price_h + 6 + vol_h;
      for(int i = 0; i < n; i++) {
        const Bar &b = bars_[i];
        int h = (int)std::lround(b.v / vmax * (vol_h - 2));
        wxColour c = b.c >= b.o ? pal.up : pal.down;
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(c.ChangeLightness(140)));
        dc.DrawRectangle(X(i) - std::max(1, (int)(bw * 0.35)), base - h, std::max(1, (int)(bw * 0.7)), h);
      }
    }
    // candles
    for(int i = 0; i < n; i++) {
      const Bar &b = bars_[i];
      wxColour c = b.c >= b.o ? pal.up : pal.down;
      int x = X(i);
      dc.SetPen(wxPen(c, 1));
      dc.DrawLine(x, Y(b.h), x, Y(b.l) + 1);
      int y1 = Y(std::max(b.o, b.c)), y2 = Y(std::min(b.o, b.c));
      int w = std::max(1, (int)(bw * 0.7));
      dc.SetBrush(wxBrush(c));
      dc.DrawRectangle(x - w / 2, y1, w, std::max(1, y2 - y1));
    }
    // EMA 9 and 20
    if(show_ema) {
      auto line = [&](const std::vector<double> &v, const wxColour &c) {
        dc.SetPen(wxPen(c, 2));
        for(int i = 1; i < n; i++)
          if(!std::isnan(v[i - 1]) && !std::isnan(v[i])) dc.DrawLine(X(i - 1), Y(v[i - 1]), X(i), Y(v[i]));
      };
      line(ema9_, pal.accent);
      line(ema20_, pal.warn);
    }
    // the plan's levels
    if(show_levels)
      for(const Level &lv : levels_) {
        if(lv.price < lo || lv.price > hi) continue;
        int y = Y(lv.price);
        dc.SetPen(wxPen(lv.colour, 1, wxPENSTYLE_LONG_DASH));
        dc.DrawLine(L, y, L + plot_w + cone_w, y);
        std::string t = lv.label + " " + Num(lv.price, lv.price < 10 ? 4 : 2);
        Pill(dc, t, L + 4, y - 9, lv.colour, f);
      }
    // the cone after the last bar
    if(cone) {
      int x0 = X(n - 1);
      double last = bars_.back().c;
      int maxm = 0;
      for(const ConeStep &c : cone_) maxm = std::max(maxm, c.minutes);
      auto CX = [&](int m) { return x0 + (int)std::lround((double)m / std::max(1, maxm) * (cone_w - 8)); };
      auto band = [&](double ConeStep::*a, double ConeStep::*b, const wxColour &col) {
        std::vector<wxPoint> pts = {wxPoint(x0, Y(last))};
        for(const ConeStep &c : cone_) pts.push_back(wxPoint(CX(c.minutes), Y(c.*b)));
        for(auto it = cone_.rbegin(); it != cone_.rend(); ++it) pts.push_back(wxPoint(CX(it->minutes), Y((*it).*a)));
        dc.SetPen(*wxTRANSPARENT_PEN);
        dc.SetBrush(wxBrush(col));
        dc.DrawPolygon((int)pts.size(), pts.data());
      };
      band(&ConeStep::q10, &ConeStep::q90, pal.accent.ChangeLightness(170));
      band(&ConeStep::q25, &ConeStep::q75, pal.accent.ChangeLightness(140));
      dc.SetPen(wxPen(pal.accent, 2));
      int px = x0, py = Y(last);
      for(const ConeStep &c : cone_) {
        dc.DrawLine(px, py, CX(c.minutes), Y(c.q50));
        px = CX(c.minutes);
        py = Y(c.q50);
      }
      const ConeStep &e = cone_.back();
      Text(dc, std::to_string(e.minutes) + " min: " + Num(e.q10) + " - " + Num(e.q90), x0 + 4, T - 18, pal.accent, f);
    }
    // the title and the bar under the mouse
    int i = mouse_.x >= L && mouse_.x < L + plot_w ? (int)((mouse_.x - L) / bw) : n - 1;
    i = std::max(0, std::min(n - 1, i));
    const Bar &b = bars_[i];
    std::string head = title_ + "   " + EtText(b.t, daily) + (daily ? "" : " ET") + "   O " + Num(b.o) + "  H " + Num(b.h) +
                       "  L " + Num(b.l) + "  C " + Num(b.c) + "  V " + Num(b.v, 0);
    if(show_ema && !std::isnan(ema9_[i])) head += "   EMA9 " + Num(ema9_[i]);
    if(show_ema && !std::isnan(ema20_[i])) head += "  EMA20 " + Num(ema20_[i]);
    Text(dc, osamon::Fit(dc, head, sz.x - 16 - (cone ? 220 : 0), fb), L, 6, pal.text, fb);
    if(mouse_.x >= L && mouse_.x < L + plot_w && mouse_.y >= T && mouse_.y < T + price_h) {
      dc.SetPen(wxPen(pal.muted, 1, wxPENSTYLE_DOT));
      dc.DrawLine(X(i), T, X(i), T + price_h);
      dc.DrawLine(L, mouse_.y, L + plot_w + cone_w, mouse_.y);
      double p = hi - (double)(mouse_.y - T) / price_h * (hi - lo);
      Pill(dc, Num(p, p < 10 ? 4 : 2), sz.x - R + 2, mouse_.y - 9, pal.muted, f);
    }
  }

  std::vector<Bar> bars_;
  std::vector<double> ema9_, ema20_;
  std::vector<Level> levels_;
  std::vector<ConeStep> cone_;
  std::string title_;
  long long interval_s_ = 300;
  wxPoint mouse_ = wxPoint(-1, -1);
};

// ----------------------------------------------------------- //
// The window
// ----------------------------------------------------------- //
const std::vector<std::string> INTERVALS = {"1m", "5m", "15m", "1h", "1d"};
const long long INTERVAL_S[] = {60, 300, 900, 3600, 86400};
const int INTERVAL_DAYS[] = {1, 3, 10, 30, 365};

class ChartFrame : public OttFrame {
public:
  explicit ChartFrame(const WindowOptions &o) : OttFrame(o, "OTT Chart") {
    SymbolBox(o.symbol.empty() ? "SPY" : o.symbol, [this] { Load(); });
    Label("Bars");
    interval_ = Choice(INTERVALS, 1, [this] { Load(); });
    ema_ = Check("EMA 9 / 20", true, [this] { ShowOptions(); });
    volume_ = Check("Volume", true, [this] { ShowOptions(); });
    levels_ = Check("Plan levels", true, [this] { Load(); });
    cone_ = Check("Cone", true, [this] { Load(); });
    Button("Refresh", "Read the bars, the plan and the cone again", [this] { Load(); });
    chart_ = new ChartPanel(Body());
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(chart_, 1, wxEXPAND);
    Finish(s, wxSize(1100, 680));
    CallAfter([this] { Load(); });
  }

private:
  bool Crypto(const std::string &s) const { return s.find('-') != std::string::npos; }

  void ShowOptions() {
    chart_->show_ema = ema_->GetValue();
    chart_->show_volume = volume_->GetValue();
    chart_->show_levels = levels_->GetValue();
    chart_->show_cone = cone_->GetValue();
    chart_->Refresh();
  }

  void Load() {
    const std::string sym = Symbol();
    if(sym.empty()) return;
    cmd_.Cancel();
    ShowOptions();
    chart_->SetLevels({});
    chart_->SetCone({});
    const int k = std::max(0, interval_->GetSelection());
    std::vector<std::string> args;
    if(opt_.source == "store")
      args = {"chart", sym, "--" + INTERVALS[k], "--bars", "300", "--json"};
    else {
      args = {"fetch", "bars", sym, "--interval", INTERVALS[k], "--days", std::to_string(INTERVAL_DAYS[k]), "--json"};
      if(!opt_.source.empty()) args.insert(args.end(), {"--source", opt_.source});
    }
    Say("Reading " + sym + " " + INTERVALS[k] + " bars...");
    SetTitle(wxString::FromUTF8(sym + " - OTT Chart"));
    cmd_.Run(args, [this, sym, k](const OttResult &r) {
      if(!r.ok || !r.json.contains("bars")) {
        Say(sym + ": " + (r.error.empty() ? "no bars" : r.error), true);
        chart_->SetBars({}, sym, INTERVAL_S[k]);
        Ready();
        return;
      }
      std::vector<Bar> bars;
      for(const auto &x : r.json["bars"]) {
        if(!x.is_array() || x.size() < 6) continue;
        Bar b;
        b.t = x[0].get<long long>();
        b.o = x[1].get<double>();
        b.h = x[2].get<double>();
        b.l = x[3].get<double>();
        b.c = x[4].get<double>();
        b.v = x[5].get<double>();
        bars.push_back(b);
      }
      if(bars.size() > 400) bars.erase(bars.begin(), bars.end() - 400);
      chart_->SetBars(bars, sym + "  " + INTERVALS[k], INTERVAL_S[k]);
      Say(sym + ": " + std::to_string(bars.size()) + " " + INTERVALS[k] + " bars from " + JS(r.json, "source"));
      LoadLevels(sym, k);
    });
  }

  // The plan's levels (a stock: ott plan; a coin: ott cip), then the cone
  void LoadLevels(const std::string &sym, int k) {
    if(!levels_->GetValue() || opt_.source == "store") {
      LoadCone(sym, k);
      return;
    }
    Say("Reading " + sym + "'s plan (OSA's day trade view and swing plan)...");
    std::vector<std::string> args = Crypto(sym) ? std::vector<std::string>{"cip", sym, "--json"}
                                                : std::vector<std::string>{"plan", sym, "--json"};
    cmd_.Run(args, [this, sym, k](const OttResult &r) {
      std::vector<Level> lv;
      auto add = [&](const ojson &j, const char *key, const std::string &label, const wxColour &c) {
        if(j.is_object() && j.contains(key) && j[key].is_number() && j[key].get<double>() > 0)
          lv.push_back({label, j[key].get<double>(), c});
      };
      if(r.ok && Crypto(sym)) {   // OCA's CIP row
        add(r.json, "Entry", "entry", pal.accent);
        add(r.json, "Stop", "stop", pal.down);
        add(r.json, "Target_1", "target 1", pal.up);
        add(r.json, "Target_2", "target 2", pal.up);
      } else if(r.ok) {
        const ojson &sip = r.json.contains("sip") ? r.json["sip"] : ojson();
        if(sip.is_object() && sip.contains("scored"))
          for(const auto &row : sip["scored"])
            if(JS(row, "Ticker") == sym) {
              add(row, "Entry", "day entry", pal.accent);
              add(row, "Stop", "day stop", pal.down);
              add(row, "Target_1", "day target 1", pal.up);
              add(row, "Target_2", "day target 2", pal.up);
            }
        const ojson &sw = r.json.contains("swing") ? r.json["swing"] : ojson();
        if(sw.is_object() && sw.contains("picks"))
          for(const auto &p : sw["picks"]) {
            if(JS(p, "ticker") != sym || !p["plan"].is_object()) continue;
            const ojson &pl = p["plan"];
            add(pl, "entry_low", "swing buy low", pal.buy);
            add(pl, "entry_high", "swing buy high", pal.buy);
            add(pl, "stop", "swing stop", pal.stop);
            if(pl.contains("adds"))
              for(const auto &a : pl["adds"]) add(a, "price", JS(a, "label"), pal.held);
            if(pl.contains("targets"))
              for(const auto &t : pl["targets"]) add(t, "price", JS(t, "label"), pal.up);
          }
      }
      chart_->SetLevels(lv);
      if(!r.ok) Say(sym + ": no plan levels (" + r.error + ")", true);
      else Say(sym + ": " + std::to_string(lv.size()) + " plan levels");
      LoadCone(sym, k);
    }, 300);
  }

  void LoadCone(const std::string &sym, int k) {
    if(!cone_->GetValue() || INTERVALS[k] != "5m" || Crypto(sym) || opt_.source == "store") {
      Ready();
      return;
    }
    cmd_.Run({"cone", sym, "--json"}, [this, sym](const OttResult &r) {
      std::vector<ConeStep> steps;
      if(r.ok && r.json.contains("horizons"))
        for(auto it = r.json["horizons"].begin(); it != r.json["horizons"].end(); ++it) {
          const ojson &h = it.value();
          if(!h.is_object() || h.value("cut", true) || !h.contains("q10")) continue;
          steps.push_back({std::atoi(it.key().c_str()), JD(h, "q10"), JD(h, "q25"), JD(h, "q50"), JD(h, "q75"), JD(h, "q90")});
        }
      std::sort(steps.begin(), steps.end(), [](const ConeStep &a, const ConeStep &b) { return a.minutes < b.minutes; });
      chart_->SetCone(steps);
      if(!r.ok) Say(sym + ": no cone now (" + r.error + ")");
      Ready();
    });
  }

  ChartPanel *chart_ = nullptr;
  wxChoice *interval_ = nullptr;
  wxCheckBox *ema_ = nullptr, *volume_ = nullptr, *levels_ = nullptr, *cone_ = nullptr;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<ChartFrame>(argc, argv, "ott_chart",
                               "OTT chart: candles, volume, EMA 9 / 20, the plan's levels and OSA's forecast cone");
}
