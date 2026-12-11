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
// ott_vol: the implied volatility surface (docs/windows.md). From `ott options SYM --chain --json` over the first
// expiries: each strike's IV by Black-Scholes on the mid, the out of the money side (puts below the price, calls above;
// the average of both when both read), as a heat map of strike by expiry, the smile of each expiry, and the term
// structure (the at the money IV by days to expiry). Skew (the 10% down put IV less the 10% up call IV) is on the cards.
// ----------------------------------------------------------- //
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <wx/wx.h>
#include <wx/dcbuffer.h>

#include "gui_common.h"
#include "view_common.h"

using namespace osamon;
using namespace ottgui;

namespace {

struct Surface {
  double spot = 0;
  std::vector<std::string> expiries;   // in order
  std::vector<int> days;
  std::vector<double> strikes;         // all strikes, in order
  std::map<std::pair<int, double>, double> iv;   // (expiry index, strike) -> IV (0.25 = 25%)
  double lo = 0, hi = 0;
  bool Has(int e, double k) const { return iv.count({e, k}) != 0; }
  double At(int e, double k) const { return iv.at({e, k}); }
  // The at the money IV of an expiry: the strikes either side of the price, weighted
  double Atm(int e) const {
    double below = NAN, above = NAN, kb = 0, ka = 0;
    for(double k : strikes) {
      if(!Has(e, k)) continue;
      if(k <= spot) below = At(e, k), kb = k;
      else if(std::isnan(above)) above = At(e, k), ka = k;
    }
    if(std::isnan(below)) return above;
    if(std::isnan(above) || ka <= kb) return below;
    double w = (spot - kb) / (ka - kb);
    return below * (1 - w) + above * w;
  }
  // The IV nearest a strike
  double Near(int e, double target) const {
    double best = NAN, d = 1e300;
    for(double k : strikes)
      if(Has(e, k) && std::fabs(k - target) < d) d = std::fabs(k - target), best = At(e, k);
    return best;
  }
};

wxColour Heat(double t) {   // 0 = low IV (cool), 1 = high (warm)
  t = std::max(0.0, std::min(1.0, t));
  const wxColour a(48, 110, 200), m(240, 220, 120), b(210, 60, 50);
  auto mix = [](const wxColour &x, const wxColour &y, double f) {
    return wxColour((unsigned char)(x.Red() + (y.Red() - x.Red()) * f), (unsigned char)(x.Green() + (y.Green() - x.Green()) * f),
                    (unsigned char)(x.Blue() + (y.Blue() - x.Blue()) * f));
  };
  return t < 0.5 ? mix(a, m, t * 2) : mix(m, b, (t - 0.5) * 2);
}

const wxColour LINES[] = {wxColour(40, 110, 220), wxColour(220, 110, 30), wxColour(40, 160, 90), wxColour(170, 70, 200),
                          wxColour(200, 50, 80), wxColour(30, 160, 170), wxColour(120, 120, 120), wxColour(150, 120, 40)};

class SurfacePanel : public wxPanel {
public:
  explicit SurfacePanel(wxWindow *p) : wxPanel(p, wxID_ANY, wxDefaultPosition, wxSize(600, 400)) {
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Bind(wxEVT_PAINT, [this](wxPaintEvent &) { Paint(); });
    Bind(wxEVT_SIZE, [this](wxSizeEvent &e) {
      Refresh();
      e.Skip();
    });
  }
  void Set(const Surface &s) {
    s_ = s;
    Refresh();
  }

private:
  void Paint() {
    wxAutoBufferedPaintDC dc(this);
    const wxSize sz = GetClientSize();
    dc.SetBackground(wxBrush(pal.surface));
    dc.Clear();
    const wxFont f = UiFont(8.5), fb = UiFont(9, true);
    if(s_.expiries.empty()) {
      Text(dc, "No chain read yet", 16, 16, pal.muted, f);
      return;
    }
    const int W = sz.x, H = sz.y, top = 8;
    // The heat map: top half, full width
    const int mapH = std::max(120, H / 2 - 20), labelW = 120, x0 = 8 + labelW, y0 = top + 22;
    Text(dc, "IV by strike (columns) and expiry (rows); the line marks the price", 8, top, pal.text, fb);
    const int cols = (int)s_.strikes.size(), rows = (int)s_.expiries.size();
    const double cw = cols ? double(W - x0 - 12) / cols : 0, ch = rows ? double(mapH - 34) / rows : 0;
    for(int e = 0; e < rows; e++) {
      const int y = y0 + (int)(e * ch);
      Text(dc, s_.expiries[e] + " (" + std::to_string(s_.days[e]) + "d)", 8, y + (int)ch / 2 - 7, pal.text2, f);
      for(int c = 0; c < cols; c++) {
        const int x = x0 + (int)(c * cw), w = (int)((c + 1) * cw) - (int)(c * cw);
        double k = s_.strikes[c];
        if(!s_.Has(e, k)) {
          dc.SetBrush(wxBrush(pal.surface2));
          dc.SetPen(wxPen(pal.border));
          dc.DrawRectangle(x, y, w, (int)ch);
          continue;
        }
        double v = s_.At(e, k);
        dc.SetBrush(wxBrush(Heat(s_.hi > s_.lo ? (v - s_.lo) / (s_.hi - s_.lo) : 0.5)));
        dc.SetPen(wxPen(pal.surface));
        dc.DrawRectangle(x, y, w, (int)ch);
        if(cw > 34 && ch > 15) {
          std::string t = Fmt("%.0f", v * 100);
          Text(dc, t, x + (w - TextWidth(dc, t, f)) / 2, y + (int)ch / 2 - 7, wxColour(20, 20, 20), f);
        }
      }
    }
    const int yb = y0 + (int)(rows * ch) + 2;
    for(int c = 0; c < cols; c += std::max(1, (int)(48 / std::max(1.0, cw)))) {
      std::string t = Num(s_.strikes[c]);
      Text(dc, t, x0 + (int)(c * cw + cw / 2) - TextWidth(dc, t, f) / 2, yb, pal.muted, f);
    }
    for(int c = 0; c + 1 < cols; c++)   // the price
      if(s_.strikes[c] <= s_.spot && s_.strikes[c + 1] > s_.spot) {
        int x = x0 + (int)((c + 1 + (s_.spot - s_.strikes[c + 1]) / (s_.strikes[c + 1] - s_.strikes[c])) * cw + cw / 2);
        dc.SetPen(wxPen(pal.text, 2));
        dc.DrawLine(x, y0 - 2, x, yb);
      }
    // The smiles (bottom left) and the term structure (bottom right)
    const int by = y0 + mapH, bh = H - by - 8, half = (W - 24) / 2;
    Smiles(dc, 8, by, half, bh, f, fb);
    Term(dc, 16 + half, by, half, bh, f, fb);
  }

  void Frame(wxDC &dc, int x, int y, int w, int h, double ylo, double yhi, const wxFont &f) {
    dc.SetPen(wxPen(pal.grid));
    for(int i = 0; i <= 4; i++) {
      int yy = y + h - (int)(h * i / 4.0);
      dc.DrawLine(x, yy, x + w, yy);
      Text(dc, Fmt("%.0f%%", (ylo + (yhi - ylo) * i / 4) * 100), x - 40, yy - 7, pal.muted, f);
    }
  }

  void Smiles(wxDC &dc, int X, int Y, int W, int H, const wxFont &f, const wxFont &fb) {
    Text(dc, "The smile of each expiry", X, Y, pal.text, fb);
    const int x = X + 44, y = Y + 22, w = W - 52, h = H - 44;
    if(w < 40 || h < 40 || s_.strikes.size() < 2) return;
    const double k0 = s_.strikes.front(), k1 = s_.strikes.back();
    Frame(dc, x, y, w, h, s_.lo, s_.hi, f);
    auto px = [&](double k) { return x + (int)((k - k0) / (k1 - k0) * w); };
    auto py = [&](double v) { return y + h - (int)((v - s_.lo) / std::max(1e-9, s_.hi - s_.lo) * h); };
    for(int e = 0; e < (int)s_.expiries.size(); e++) {
      dc.SetPen(wxPen(LINES[e % 8], 2));
      wxPoint last(-1, -1);
      for(double k : s_.strikes) {
        if(!s_.Has(e, k)) continue;
        wxPoint p(px(k), py(s_.At(e, k)));
        if(last.x >= 0) dc.DrawLine(last, p);
        last = p;
      }
      Text(dc, s_.expiries[e], x + 6 + (e % 4) * 90, y + h + 18 + (e / 4) * 0, LINES[e % 8], f);
    }
    dc.SetPen(wxPen(pal.text, 1, wxPENSTYLE_SHORT_DASH));
    dc.DrawLine(px(s_.spot), y, px(s_.spot), y + h);
    Text(dc, Num(k0), x, y + h + 2, pal.muted, f);
    Text(dc, Num(k1), x + w - TextWidth(dc, Num(k1), f), y + h + 2, pal.muted, f);
  }

  void Term(wxDC &dc, int X, int Y, int W, int H, const wxFont &f, const wxFont &fb) {
    Text(dc, "Term structure: the at the money IV by days to expiry", X, Y, pal.text, fb);
    const int x = X + 44, y = Y + 22, w = W - 52, h = H - 44;
    std::vector<std::pair<int, double>> pts;
    for(int e = 0; e < (int)s_.expiries.size(); e++) {
      double v = s_.Atm(e);
      if(!std::isnan(v)) pts.push_back({s_.days[e], v});
    }
    if(w < 40 || h < 40 || pts.empty()) return;
    double lo = 1e9, hi = 0;
    for(auto &p : pts) lo = std::min(lo, p.second), hi = std::max(hi, p.second);
    const double pad = std::max(0.02, (hi - lo) * 0.2);
    lo = std::max(0.0, lo - pad), hi += pad;
    Frame(dc, x, y, w, h, lo, hi, f);
    const int d0 = 0, d1 = std::max(1, pts.back().first);
    auto px = [&](int d) { return x + (int)(double(d - d0) / (d1 - d0) * w); };
    auto py = [&](double v) { return y + h - (int)((v - lo) / (hi - lo) * h); };
    dc.SetPen(wxPen(pal.accent, 2));
    dc.SetBrush(wxBrush(pal.accent));
    for(std::size_t i = 0; i < pts.size(); i++) {
      wxPoint p(px(pts[i].first), py(pts[i].second));
      if(i) dc.DrawLine(wxPoint(px(pts[i - 1].first), py(pts[i - 1].second)), p);
      dc.DrawCircle(p, 3);
      std::string t = Fmt("%.0f%%", pts[i].second * 100);
      Text(dc, t, p.x - TextWidth(dc, t, f) / 2, p.y - 18, pal.text2, f);
    }
    Text(dc, "0d", x, y + h + 2, pal.muted, f);
    Text(dc, std::to_string(d1) + "d", x + w - 24, y + h + 2, pal.muted, f);
  }

  Surface s_;
};

class VolFrame : public OttFrame {
public:
  explicit VolFrame(const WindowOptions &o) : OttFrame(o, "OTT Vol Surface") {
    SymbolBox(o.symbol.empty() ? "SPY" : o.symbol, [this] { Load(); });
    Label("Expiries");
    expiries_ = Choice({"3", "4", "6", "8"}, 2, [this] { Load(); });
    Label("Strikes each side");
    strikes_ = Choice({"6", "10", "15", "25"}, 1, [this] { Load(); });
    Button("Refresh", "Read the chain again", [this] { Load(); });
    Button("Chain", "Open the option chain on this symbol", [this] { OpenWindow("ott_chain", {"--symbol=" + Symbol()}); });
    cards_ = new CardsPanel(Body(), 100);
    surface_ = new SurfacePanel(Body());
    wxBoxSizer *s = new wxBoxSizer(wxVERTICAL);
    s->Add(cards_, 0, wxEXPAND | wxBOTTOM, 8);
    s->Add(surface_, 1, wxEXPAND);
    Finish(s, wxSize(1250, 820));
    CallAfter([this] { Load(); });
  }

private:
  void Load() {
    const std::string sym = Symbol();
    if(sym.empty()) return;
    const std::string ne = expiries_->GetString(expiries_->GetSelection()).ToStdString(),
                      nk = strikes_->GetString(strikes_->GetSelection()).ToStdString();
    Say("Reading " + sym + "'s option chain...");
    SetTitle(wxString::FromUTF8(sym + " - OTT Vol Surface"));
    cmd_.Run({"options", sym, "--chain", "--expiries", ne, "--strikes", nk, "--json"}, [this, sym](const OttResult &r) {
      Ready();
      if(!r.ok) {
        Say(sym + ": " + r.error, true);
        return;
      }
      Surface s;
      s.spot = JD(r.json, "spot");
      std::map<std::string, int> days;
      std::map<std::pair<std::string, double>, std::vector<double>> by;   // OTM side, or both
      std::set<double> ks;
      for(const auto &c : JA(r.json, "chain")) {
        if(!c.contains("iv") || !c["iv"].is_number()) continue;
        const double k = JD(c, "strike"), v = c["iv"].get<double>();
        const std::string e = JS(c, "expiry"), right = JS(c, "right");
        if(v <= 0 || v > 5) continue;
        days[e] = (int)JD(c, "days");
        ks.insert(k);
        const bool otm = right == "C" ? k >= s.spot : k <= s.spot;
        auto &list = by[{e, k}];
        if(otm) list.insert(list.begin(), v);   // the out of the money side first
        else list.push_back(v);
      }
      for(const auto &d : days) s.expiries.push_back(d.first), s.days.push_back(d.second);
      s.strikes.assign(ks.begin(), ks.end());
      s.lo = 1e9;
      for(const auto &kv : by) {
        int e = (int)(std::find(s.expiries.begin(), s.expiries.end(), kv.first.first) - s.expiries.begin());
        double v = kv.second.size() > 1 && std::fabs(kv.first.second - s.spot) < s.spot * 0.01 ? (kv.second[0] + kv.second[1]) / 2 : kv.second[0];
        s.iv[{e, kv.first.second}] = v;
        s.lo = std::min(s.lo, v);
        s.hi = std::max(s.hi, v);
      }
      if(s.iv.empty()) s.lo = 0;
      surface_->Set(s);
      std::vector<CardInfo> cards;
      if(!s.expiries.empty()) {
        const double atm = s.Atm(0), atm_last = s.Atm((int)s.expiries.size() - 1);
        const double skew = s.Near(0, s.spot * 0.9) - s.Near(0, s.spot * 1.1);
        const double move = s.spot * atm * std::sqrt(std::max(1, s.days[0]) / 365.0);
        cards = {{sym + " price", Num(s.spot), pal.text, {"chain from " + JS(r.json, "chain_source"), JS(r.json, "time").substr(0, 16) + " ET"}},
                 {"At the money IV", Fmt("%.1f%%", atm * 100), pal.text,
                  {s.expiries[0] + " (" + std::to_string(s.days[0]) + " days)", "a 1 sd move by then: +/- " + Num(move)}},
                 {"Term structure", atm_last > atm ? "upward" : "inverted", atm_last > atm ? pal.text : pal.warn,
                  {Fmt("%.1f%%", atm * 100) + " -> " + Fmt("%.1f%%", atm_last * 100), atm_last > atm ? "the usual: further out costs more"
                                                                                                  : "near term fear (an event?)"}},
                 {"Skew (first expiry)", std::isnan(skew) ? "-" : Fmt("%+.1f pts", skew * 100), skew > 0 ? pal.down : pal.up,
                  {"the 10% down IV less the 10% up IV", skew > 0 ? "puts dearer: downside hedged" : "calls dearer: upside chased"}}};
      }
      cards_->SetCards(cards);
      Say(sym + ": IV on " + std::to_string(s.iv.size()) + " strikes over " + std::to_string(s.expiries.size()) +
          " expiries (Black-Scholes on the mid). Not financial advice.");
    }, 300);
  }

  wxChoice *expiries_ = nullptr, *strikes_ = nullptr;
  CardsPanel *cards_ = nullptr;
  SurfacePanel *surface_ = nullptr;
};

}  // namespace

int main(int argc, char **argv) {
  return RunWindow<VolFrame>(argc, argv, "ott_vol", "OTT vol surface: IV by strike and expiry, the smiles, the term structure, the skew");
}
