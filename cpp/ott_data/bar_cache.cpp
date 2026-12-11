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
// The bar cache (bar_cache.h), on DataReel 7.5 as the engine's chain store (ott_engine/chain_store.cpp).
// ----------------------------------------------------------- //
#include "gxdlcode.h"

#include "bar_cache.h"

#include <cstring>
#include <filesystem>

#include "gxbtree.h"
#include "gxdbase.h"

namespace fs = std::filesystem;

namespace ott {
namespace data {

namespace {

constexpr int kSym = 24;
const BtreeNodeOrder_t kOrder = 31;

struct StoredBar {
  char sym[kSym];
  std::int64_t interval;
  std::int64_t t;
  double o, h, l, c, v;
  char source[16];
  std::int64_t fetched_at;
};

int cmp_i64(std::int64_t a, std::int64_t b) { return a < b ? -1 : (a > b ? 1 : 0); }

struct KeyData {
  char sym[kSym];
  std::int64_t interval;
  std::int64_t t;
  FAU address;
};

class BarKey : public DatabaseKeyB {
public:
  BarKey() : DatabaseKeyB(&data) { std::memset(&data, 0, sizeof(data)); }
  BarKey(const std::string &sym, std::int64_t interval, std::int64_t t, FAU_t addr = 0) : BarKey() {
    std::strncpy(data.sym, sym.c_str(), kSym - 1);
    data.interval = interval;
    data.t = t;
    data.address = addr;
  }
  BarKey(const BarKey &o) : DatabaseKeyB(&data) { data = o.data; }
  BarKey &operator=(const BarKey &o) {
    data = o.data;
    db_key = &data;
    return *this;
  }
  size_t KeySize() override { return sizeof(data); }
  int CompareKey(const DatabaseKeyB &key) const {
    const KeyData &o = *(const KeyData *)key.db_key;
    int c = std::strncmp(data.sym, o.sym, kSym);
    if(c) return c < 0 ? -1 : 1;
    c = cmp_i64(data.interval, o.interval);
    return c ? c : cmp_i64(data.t, o.t);
  }
  int operator==(const DatabaseKeyB &key) const { return CompareKey(key) == 0; }
  int operator>(const DatabaseKeyB &key) const { return CompareKey(key) > 0; }
  KeyData data;
};

}  // namespace

struct BarCache::Impl {
  gxDatabase db;
  BarKey type;
  gxBtree index{type, kOrder};
  bool open = false;
};

BarCache::BarCache() : impl_(new Impl) {}
BarCache::~BarCache() { close(); }
bool BarCache::is_open() const { return impl_->open; }

bool BarCache::open(const std::string &dir, bool create, std::string *error) {
  close();
  auto fail = [&](const std::string &why) {
    if(error) *error = why;
    impl_.reset(new Impl);
    return false;
  };
  fs::path d = fs::u8path(dir), data = d / "bars.gxd", ix = d / "bars.btx";
  if(!fs::exists(data)) {
    if(!create) return fail(dir + ": no bar cache (bars.gxd)");
    std::error_code ec;
    fs::create_directories(d, ec);
    if(impl_->db.Create(data.string().c_str()) != gxDBASE_NO_ERROR) return fail("cannot create " + data.u8string());
    if(impl_->index.Create(ix.string().c_str()) != gxDBASE_NO_ERROR) return fail("cannot create " + ix.u8string());
  } else {
    if(impl_->db.Open(data.string().c_str()) != gxDBASE_NO_ERROR) return fail("cannot open " + data.u8string());
    if(impl_->index.Open(ix.string().c_str()) != gxDBASE_NO_ERROR) return fail("cannot open " + ix.u8string());
  }
  impl_->open = true;
  return true;
}

void BarCache::close() {
  if(!impl_ || !impl_->open) return;
  impl_->index.Close();
  impl_->db.Close();
  impl_->open = false;
}

std::int64_t BarCache::count() const { return impl_->open ? static_cast<std::int64_t>(impl_->index.NumKeys()) : 0; }

bool BarCache::put(const std::string &symbol, std::int64_t interval, const std::vector<Bar> &bars,
                   const std::string &source, std::int64_t fetched_at) {
  if(!impl_->open || symbol.empty() || symbol.size() >= kSym) return false;
  for(const Bar &b : bars) {
    StoredBar s;
    std::memset(&s, 0, sizeof(s));
    std::strncpy(s.sym, symbol.c_str(), kSym - 1);
    s.interval = interval;
    s.t = b.t;
    s.o = b.o;
    s.h = b.h;
    s.l = b.l;
    s.c = b.c;
    s.v = b.v;
    std::strncpy(s.source, source.c_str(), sizeof(s.source) - 1);
    s.fetched_at = fetched_at;
    BarKey k(symbol, interval, b.t), cmp;
    if(impl_->index.Find(k, cmp)) {   // replace in place: the key holds the record's address
      if(impl_->db.Write(&s, sizeof(s), k.data.address) != gxDBASE_NO_ERROR) return false;
      continue;
    }
    FAU_t addr = impl_->db.Alloc(sizeof(s));
    if(addr == (FAU_t)0 || impl_->db.Write(&s, sizeof(s), addr) != gxDBASE_NO_ERROR) return false;
    BarKey nk(symbol, interval, b.t, addr);
    if(!impl_->index.Insert(nk, cmp)) return false;
  }
  return true;
}

std::vector<Bar> BarCache::get(const std::string &symbol, std::int64_t interval, std::int64_t from, std::int64_t to) {
  std::vector<Bar> out;
  if(!impl_->open || symbol.empty() || symbol.size() >= kSym) return out;
  BarKey k(symbol, interval, INT64_MIN), cmp;
  if(!impl_->index.PartialFind(k, cmp)) return out;
  do {
    std::string ks(k.data.sym, strnlen(k.data.sym, kSym));
    if(ks != symbol || k.data.interval != interval || k.data.t >= to) {
      if(ks > symbol || (ks == symbol && (k.data.interval > interval || k.data.t >= to))) break;
      continue;
    }
    if(k.data.t < from) continue;
    StoredBar s;
    if(impl_->db.Read(&s, sizeof(s), k.data.address) != gxDBASE_NO_ERROR) break;
    out.push_back(Bar{s.t, s.o, s.h, s.l, s.c, s.v});
  } while(impl_->index.FindNext(k, cmp));
  return out;
}

std::string BarCache::source_of(const std::string &symbol, std::int64_t interval, std::int64_t t) {
  if(!impl_->open) return "";
  BarKey k(symbol, interval, t), cmp;
  if(!impl_->index.Find(k, cmp)) return "";
  StoredBar s;
  if(impl_->db.Read(&s, sizeof(s), k.data.address) != gxDBASE_NO_ERROR) return "";
  return std::string(s.source, strnlen(s.source, sizeof(s.source)));
}

}  // namespace data
}  // namespace ott
