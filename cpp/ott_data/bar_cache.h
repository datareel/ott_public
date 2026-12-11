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
// The bar cache: every bar a source answered, in a DataReel 7.5 object database (<data>/cache/bars/):
//   bars.gxd     gxDatabase: one fixed-size record a bar (the bar, the source, when it was fetched)
//   bars.btx     gxBtree: (symbol, interval seconds, bar start) -> record address
// A bar fetched again replaces the cached one (the last answer wins: a day's bar changes until the close).
// ----------------------------------------------------------- //
#ifndef OTT_DATA_BAR_CACHE_H
#define OTT_DATA_BAR_CACHE_H

#include <memory>
#include <string>
#include <vector>

#include "sources.h"

namespace ott {
namespace data {

class BarCache {
public:
  BarCache();
  ~BarCache();
  BarCache(const BarCache &) = delete;
  BarCache &operator=(const BarCache &) = delete;

  bool open(const std::string &dir, bool create, std::string *error = nullptr);
  void close();
  bool is_open() const;

  // Add or replace bars (interval in seconds)
  bool put(const std::string &symbol, std::int64_t interval, const std::vector<Bar> &bars, const std::string &source,
           std::int64_t fetched_at);
  // from <= t < to, in time order
  std::vector<Bar> get(const std::string &symbol, std::int64_t interval, std::int64_t from, std::int64_t to);
  std::int64_t count() const;
  // The source that answered the bar (the cache's "where from")
  std::string source_of(const std::string &symbol, std::int64_t interval, std::int64_t t);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace data
}  // namespace ott

#endif  // OTT_DATA_BAR_CACHE_H
