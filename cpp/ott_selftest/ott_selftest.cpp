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
// ott_selftest: checks that the vendored DataReel 7.5 and ott_common work on this node, before any OTT program runs
// on it (as osa_prod's osa_selftest and oca_prod's oca_selftest; the DataReel checks are osa_selftest's).
//
//   ott_selftest [scratch_dir]      (default: a new folder in the system scratch folder, removed at the end)
//
// 1. Database settings: the 64-bit engine (8-byte file addresses), so a database moves between Linux and Windows.
// 2. gxDatabase: create a file, allocate and write a record, close, reopen read only, read it back.
// 3. gxBtree: insert 1,000 keys, find every one, walk them in order.
// 4. gxVectorIndex: 500 vectors of 16 floats; Exact() returns a stored vector as its own nearest neighbor, and
//    Search() (the graph) agrees with Exact() on the top result.
// 5. ott_common: the platform's name, home and data folder, a private folder, an atomic replace, the file lock.
// 6. The quote store (OOA's chain store on DataReel): records written, found by symbol and time, a chain read back.
// Prints one line per check; exit 0 when all pass, 1 otherwise.
// ----------------------------------------------------------- //

#include "gxdlcode.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

#include "gxbtree.h"
#include "gxdbase.h"
#include "gxvindex.h"

#include "calendar.h"
#include "chain_store.h"
#include "platform.h"

namespace fs = std::filesystem;

static int failures = 0;
static void check(bool ok, const std::string &what) {
  std::cout << (ok ? "ok   " : "FAIL ") << what << "\n";
  if(!ok) failures++;
}

// A fixed 16-byte name key for the B-tree check
const BtreeNodeOrder_t KeyOrder = 16;
const int KeyNameSize = 16;
class NameKey : public DatabaseKeyB {
public:
  NameKey() : DatabaseKeyB((char *)name) { memset(name, 0, sizeof(name)); }
  explicit NameKey(const char *s) : DatabaseKeyB((char *)name) { set(s); }
  void set(const char *s) {
    memset(name, 0, sizeof(name));
    std::size_t n = strlen(s);
    memcpy(name, s, n < static_cast<std::size_t>(KeyNameSize - 1) ? n : KeyNameSize - 1);
  }
  size_t KeySize() { return sizeof(name); }
  int operator==(const DatabaseKeyB &key) const {
    return strncmp(name, ((const NameKey &)key).name, KeyNameSize) == 0;
  }
  int operator>(const DatabaseKeyB &key) const {
    return strncmp(name, ((const NameKey &)key).name, KeyNameSize) > 0;
  }
  int CompareKey(const DatabaseKeyB &key) const {
    return strncmp(name, ((const NameKey &)key).name, KeyNameSize);
  }
  char name[KeyNameSize];
};

static void database_check(const fs::path &dir) {
  std::string fname = (dir / "selftest.gxd").u8string();
  const char rec[] = "ott_public selftest record";
  FAU_t addr = 0;
  {
    gxDatabase db;
    check(db.Create(fname.c_str()) == gxDBASE_NO_ERROR, "gxDatabase create");
    addr = db.Alloc(sizeof(rec));
    check(addr > 0, "gxDatabase alloc");
    check(db.Write(rec, sizeof(rec), addr) == gxDBASE_NO_ERROR, "gxDatabase write");
    check(db.Close() == gxDBASE_NO_ERROR, "gxDatabase close");
  }
  gxDatabase db;
  check(db.Open(fname.c_str(), gxDBASE_READONLY) == gxDBASE_NO_ERROR, "gxDatabase reopen read only");
  char back[sizeof(rec)] = {0};
  check(db.Read(back, sizeof(back), addr) == gxDBASE_NO_ERROR && memcmp(back, rec, sizeof(rec)) == 0,
        "gxDatabase read back the record");
  db.Close();
}

static void btree_check(const fs::path &dir) {
  std::string fname = (dir / "selftest.btx").u8string();
  NameKey key, compare_key;
  gxBtree btx(key, KeyOrder);
  btx.Create(fname.c_str());
  check(btx.gxDatabasePtr()->GetDatabaseError() == gxDBASE_NO_ERROR, "gxBtree create");
  const int n = 1000;
  char buf[KeyNameSize];
  int inserted = 0, found = 0;
  for(int i = 0; i < n; i++) {
    snprintf(buf, sizeof(buf), "key%06d", (i * 7919) % n);   // out of order
    key.set(buf);
    if(btx.Insert(key, compare_key)) inserted++;
  }
  check(inserted == n, "gxBtree insert 1000 keys");
  for(int i = 0; i < n; i++) {
    snprintf(buf, sizeof(buf), "key%06d", i);
    key.set(buf);
    if(btx.Find(key, compare_key)) found++;
  }
  check(found == n, "gxBtree find every key");
  int walked = 0, ordered = 1;
  std::string prev;
  if(btx.FindFirst(key)) {
    do {
      std::string cur(key.name);
      if(!prev.empty() && cur <= prev) ordered = 0;
      prev = cur;
      walked++;
    } while(btx.FindNext(key, compare_key));
  }
  check(walked == n && ordered, "gxBtree walks the keys in order");
  btx.Close();
}

static void vector_check(const fs::path &dir) {
  std::string fname = (dir / "selftest.vix").u8string();
  const unsigned dim = 16, n = 500;
  std::mt19937 rng(20261117);
  std::uniform_real_distribution<float> u(-1.0f, 1.0f);
  std::vector<float> vecs(n * dim);
  for(auto &v : vecs) v = u(rng);
  gxVectorIndex vix;
  check(vix.Create(fname.c_str(), dim, gxvFLOAT32, gxvL2, 16, "ott/selftest/v1") == gxv_NO_ERROR,
        "gxVectorIndex create (dim 16, L2)");
  unsigned ins = 0;
  for(unsigned i = 0; i < n; i++)
    if(vix.Insert((long long)(i + 1), &vecs[i * dim]) == gxv_NO_ERROR) ins++;
  check(ins == n && vix.Count() == n, "gxVectorIndex insert 500 vectors");
  unsigned self_hits = 0, agree = 0;
  for(unsigned i = 0; i < n; i += 25) {
    std::vector<gxvResult> exact, approx;
    if(vix.Exact(&vecs[i * dim], 3, exact) == gxv_NO_ERROR && !exact.empty() && exact[0].id == (long long)(i + 1))
      self_hits++;
    if(vix.Search(&vecs[i * dim], 3, approx, 64) == gxv_NO_ERROR && !approx.empty() && !exact.empty() &&
       approx[0].id == exact[0].id)
      agree++;
  }
  check(self_hits == n / 25, "gxVectorIndex Exact() finds each stored vector first");
  check(agree == n / 25, "gxVectorIndex Search() agrees with Exact() on the top result");
  check(vix.Close() == gxv_NO_ERROR, "gxVectorIndex close");
  gxVectorIndex again;
  check(again.Open(fname.c_str(), gxDBASE_READONLY, "ott/selftest/v1") == gxv_NO_ERROR && again.Count() == n,
        "gxVectorIndex reopen read only with the same spec");
  again.Close();
}

static void settings_check() {
  check(sizeof(FAU_t) == 8, "DataReel 64-bit database engine (8-byte file addresses)");
}

static void platform_check(const fs::path &dir) {
  std::string os = ott::platform::os_name();
  check(os == "linux" || os == "windows", "platform: " + os);
  check(!ott::platform::home_dir().empty(), "platform: home folder " + ott::platform::home_dir());
  std::cout << "     the data folder default is " << ott::platform::default_data_dir() << "\n";
  std::string err;
  std::string priv = ott::platform::path_join(dir.u8string(), "private");
  check(ott::platform::make_private_dir(priv, &err), "platform: a private folder");
  std::string a = ott::platform::path_join(priv, "a"), b = ott::platform::path_join(priv, "b");
  std::ofstream(fs::u8path(a)) << "1";
  std::ofstream(fs::u8path(b)) << "0";
  check(ott::platform::replace_file(a, b, &err) && !fs::exists(fs::u8path(a)), "platform: atomic replace");
  ott::platform::FileLock one, two;
  std::string lock = ott::platform::path_join(priv, "ott.lock");
  check(one.acquire(lock, false, &err) && !two.acquire(lock, false, &err), "platform: the file lock is exclusive");
}

static void store_check(const fs::path &dir) {
  using namespace ooa;
  std::string err;
  ChainStore store;
  std::string sdir = ott::platform::path_join(dir.u8string(), "store");
  check(store.open(sdir, true, &err), "quote store create");
  Timestamp t0 = eastern_to_utc(Date{2026, 12, 7}, 9, 30);
  int put = 0;
  for(int i = 0; i < 100; i++) {
    MarketRecord u;
    u.ts = t0 + i * 60LL * 1000000000LL;
    u.kind = MarketRecord::Kind::Underlying;
    u.underlying = i % 2 ? "BTC-USD" : "SPY";
    u.last = (600 + i) * 10000LL;
    MarketRecord o;
    o.ts = u.ts;
    o.contract = *parse_occ("SPY261218C00600000");
    o.underlying = "SPY";
    o.bid = (10 + i) * 10000LL;
    o.ask = o.bid + 500;
    if(store.put(u) && store.put(o)) put++;
  }
  check(put == 100 && store.count() == 200, "quote store write 200 records");
  auto u = store.underlying_at("SPY", t0 + 50 * 60LL * 1000000000LL);
  check(u && u->last == 650 * 10000LL, "quote store finds a print by symbol and time");
  auto chain = store.chain_at("SPY", INT64_MAX);
  check(chain.size() == 1 && chain[0].bid == 109 * 10000LL, "quote store reads the chain back");
  store.close();
  ChainStore again;
  check(again.open(sdir, false, &err) && again.count() == 200, "quote store reopen");
}

int main(int argc, char **argv) {
  ott::platform::init_console();
  bool own = argc < 2;
  fs::path dir;
  if(own) {
    dir = fs::u8path(ott::platform::temp_dir()) /
          ("ott_selftest_" + std::to_string(ott::platform::process_id()) + "_" +
           std::to_string(ott::platform::wall_clock_ns() % 1000000000LL));
    std::error_code ec;
    if(fs::exists(dir) || !fs::create_directories(dir, ec)) {
      std::cerr << "ott_selftest: cannot create " << dir.u8string() << "\n";
      return 1;
    }
  } else {
    dir = fs::u8path(argv[1]);
    fs::create_directories(dir);
  }
  std::cout << "ott_selftest: DataReel 7.5 and ott_common on " << ott::platform::os_name() << " in " << dir.u8string()
            << "\n";
  settings_check();
  database_check(dir);
  btree_check(dir);
  vector_check(dir);
  platform_check(dir);
  store_check(dir);
  if(own) fs::remove_all(dir);
  std::cout << (failures ? "FAILED: " + std::to_string(failures) + " check(s)" : std::string("all checks passed"))
            << "\n";
  return failures ? 1 : 0;
}
