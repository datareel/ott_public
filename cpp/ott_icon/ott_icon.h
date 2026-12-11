// ----------------------------------------------------------- //
// C++ Header File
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
// The OTT icon for the wx windows (share/icons: the owner's "Open Core" hexagon, ocacore's colors). The PNGs are built
// into the program (ott_icon_png.h, written by ott_icon_embed.cmake), every size drawn for itself (16-40 px from the
// simplified SVG):
//
//   bundle()          the window icons (SetIcons): every size, the title bar, the task bar and Alt-Tab pick theirs
//   image(n)          one size (an exact one, else the next larger one scaled down)
//   badged(n, c)      the icon with a round status dot of color c in its lower right corner
//   tray(c)           the tray icon: badged() at every tray size (16-48), for wxTaskBarIcon::SetIcon
//
// The launcher (phase 3) uses the same calls. Windows also gets the icon as the .exe's resource (ott.rc).
// ----------------------------------------------------------- //
#ifndef OTT_ICON_H
#define OTT_ICON_H

#include <wx/wx.h>
#include <wx/bmpbndl.h>
#include <wx/iconbndl.h>
#include <wx/imagpng.h>
#include <wx/mstream.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "ott_icon_png.h"

namespace ott {
namespace icon {

inline void png_handler() {
  if(!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxImage::AddHandler(new wxPNGHandler);
}

// One size: the embedded one of that size, else the next larger one scaled down (the largest scaled up past 256)
inline wxImage image(int size) {
  png_handler();
  const Png *best = nullptr;
  for(const Png &p : pngs)
    if(p.size >= size && (!best || p.size < best->size)) best = &p;
  if(!best)
    for(const Png &p : pngs)
      if(!best || p.size > best->size) best = &p;
  wxMemoryInputStream in(best->data, best->len);
  wxImage img(in, wxBITMAP_TYPE_PNG);
  if(img.IsOk() && img.GetWidth() != size) img.Rescale(size, size, wxIMAGE_QUALITY_HIGH);
  if(img.IsOk() && !img.HasAlpha()) img.InitAlpha();
  return img;
}

// Every embedded size, for wxTopLevelWindow::SetIcons
inline wxIconBundle bundle() {
  wxIconBundle b;
  for(const Png &p : pngs) {
    wxImage img = image(p.size);
    if(!img.IsOk()) continue;
    wxIcon ic;
    ic.CopyFromBitmap(wxBitmap(img));
    b.AddIcon(ic);
  }
  return b;
}

// The icon with a status dot (lower right; a dark ring keeps it apart from the art), drawn with smooth edges
inline wxImage badged(int size, const wxColour &c) {
  wxImage img = image(size);
  if(!img.IsOk()) return img;
  const double r = std::max(3.0, size * 0.24), ring = std::max(1.0, size / 16.0);
  const double cx = size - r - 0.5, cy = size - r - 0.5;
  const unsigned char dark[3] = {7, 11, 22};   // the tile's navy #070b16
  unsigned char *px = img.GetData(), *al = img.GetAlpha();
  for(int y = 0; y < size; y++)
    for(int x = 0; x < size; x++) {
      const double d = std::hypot(x + 0.5 - (cx + 0.5), y + 0.5 - (cy + 0.5));
      const double outer = std::min(1.0, std::max(0.0, r + 0.5 - d));
      if(outer <= 0) continue;
      const double inner = std::min(1.0, std::max(0.0, r - ring + 0.5 - d));
      const unsigned char col[3] = {c.Red(), c.Green(), c.Blue()};
      const int i = y * size + x;
      for(int k = 0; k < 3; k++) {
        const double dot = col[k] * inner + dark[k] * (1 - inner);   // the dot over its ring
        const double a0 = al[i] / 255.0;
        const double a = outer + a0 * (1 - outer);
        const double v = a > 0 ? (dot * outer + px[i * 3 + k] * a0 * (1 - outer)) / a : 0;
        px[i * 3 + k] = (unsigned char)std::lround(std::min(255.0, std::max(0.0, v)));
      }
      al[i] = (unsigned char)std::lround(255 * (outer + al[i] / 255.0 * (1 - outer)));
    }
  return img;
}

// The tray icon with its status dot at the sizes a tray asks for (Windows 16-32 by DPI, GNOME 22-24, KDE up to 48)
inline wxBitmapBundle tray(const wxColour &c) {
  std::vector<wxBitmap> v;
  for(int n : {16, 20, 22, 24, 32, 40, 48}) {
    wxImage img = badged(n, c);
    if(img.IsOk()) v.push_back(wxBitmap(img));
  }
  return wxBitmapBundle::FromBitmaps(v);
}

}  // namespace icon
}  // namespace ott

#endif  // OTT_ICON_H
