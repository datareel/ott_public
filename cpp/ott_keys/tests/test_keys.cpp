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
// The key database on a scratch EPDB database made in the system's scratch folder (removed at the end), with
// made-up values: never a real key, never the person's own databases. The EPDB tests are skipped when
// epdb_auth_tool is not installed (exit 77 when nothing else ran). Also the platform layer's run_program(): arguments without a shell, input, both outputs. And a
// drsecrets-style scratch database (drsecrets' record titles, made-up values, a master key file): the map reads the
// view and data records and refuses the trade and live ones.
// ----------------------------------------------------------- //
#include <filesystem>
#include <fstream>

#include "test_main.h"
#include "keystore.h"
#include "unlock.h"
#include "drsecrets.h"
#include "nlohmann/json.hpp"
#include "platform.h"

using namespace ott;
namespace fs = std::filesystem;

namespace {
std::string scratch(const char *name) {
  std::string p = platform::path_join(platform::temp_dir(), std::string(name) + "_" + std::to_string(platform::process_id()));
  fs::remove_all(fs::u8path(p));
  return p;
}
bool have_epdb() {
  static const bool found = keys::KeyStore("", keys::Auth()).tool_found();
  return found;
}
keys::Auth pw(const char *p) {
  keys::Auth a;
  a.password = p;
  return a;
}
}  // namespace

TEST(password_unlock) {
  if(!have_epdb()) return;
  std::string dir = scratch("ott_test_keys");
  std::string db = platform::path_join(platform::path_join(dir, "keys"), "ott_keys.ehd");
  keys::KeyStore ks(db, pw("scratch-password-1"));
  keys::Result r = ks.create();
  CHECK(r.ok);
#ifndef _WIN32
  CHECK((fs::status(fs::u8path(platform::path_join(dir, "keys"))).permissions() & fs::perms::all) == fs::perms::owner_all);
#endif
  CHECK(!ks.create().ok);   // exists already
  std::vector<std::string> names;
  CHECK(ks.list(names).ok);
  CHECK(names.empty());
  // values with the input escapes: a backslash, a tab and '=' survive
  CHECK(ks.set("alpaca_paper", {{"username", "MADE-UP-ID"}, {"password", "made\\up\tsecret=x"}}).ok);
  CHECK(ks.set("coinbase/trade", {{"password", "MADE-UP-2"}}).ok);
  CHECK(ks.list(names).ok);
  CHECK_EQ(names.size(), 2u);
  CHECK_EQ(names[0], std::string("alpaca_paper"));
  std::string v;
  CHECK(ks.get("alpaca_paper", "password", v).ok);
  CHECK_EQ(v, std::string("made\\up\tsecret=x"));
  CHECK(ks.get("alpaca_paper", "username", v).ok);
  CHECK_EQ(v, std::string("MADE-UP-ID"));
  // update one field, the others stay
  CHECK(ks.set("alpaca_paper", {{"password", "MADE-UP-NEW"}}).ok);
  CHECK(ks.get("alpaca_paper", "password", v).ok);
  CHECK_EQ(v, std::string("MADE-UP-NEW"));
  CHECK(ks.get("alpaca_paper", "username", v).ok);
  CHECK_EQ(v, std::string("MADE-UP-ID"));
  platform::wipe(v);
  CHECK(v.empty());
  // refusals
  keys::Result nf = ks.get("finnhub", "password", v);
  CHECK(!nf.ok);
  CHECK_EQ(nf.code, 3);
  CHECK(!ks.set("bad name", {{"password", "x"}}).ok);
  CHECK(!ks.set("x", {{"bogus", "x"}}).ok);
  CHECK(!keys::valid_name("-rf"));
  CHECK(keys::valid_name("coinbase/trade"));
  keys::KeyStore wrong(db, pw("not-the-password"));
  keys::Result w = wrong.list(names);
  CHECK(!w.ok);
  CHECK_EQ(w.code, 2);
  CHECK(w.error.find("not-the-password") == std::string::npos);
  // remove
  CHECK(ks.remove("coinbase/trade").ok);
  CHECK(ks.list(names).ok);
  CHECK_EQ(names.size(), 1u);
  std::string info;
  CHECK(ks.info(info).ok);
  CHECK(info.find("\"records\": 1") != std::string::npos);
  CHECK(info.find("MADE-UP") == std::string::npos);
  fs::remove_all(fs::u8path(dir));
}

TEST(key_file_unlock) {
  if(!have_epdb()) return;
  std::string dir = scratch("ott_test_keys_kf");
  keys::Auth a;
  a.method = keys::Auth::Method::KeyFile;
  a.file = platform::path_join(platform::path_join(dir, "secret"), "ott_keys.key");
  keys::KeyStore ks(platform::path_join(dir, "k.ehd"), a);
  CHECK(ks.create().ok);
  CHECK(fs::exists(fs::u8path(a.file)));   // generated
  CHECK(ks.set("finnhub", {{"password", "MADE-UP-3"}}).ok);
  std::string v;
  CHECK(ks.get("finnhub", "password", v).ok);
  CHECK_EQ(v, std::string("MADE-UP-3"));
  keys::KeyStore by_password(platform::path_join(dir, "k.ehd"), pw("scratch-password-1"));
  std::vector<std::string> names;
  CHECK(!by_password.list(names).ok);
  fs::remove_all(fs::u8path(dir));
}

// A copy of a drsecrets database: drsecrets.sh's record titles, a master key file (drsecrets' master mode)
TEST(drsecrets_copy) {
  if(!have_epdb()) return;
  std::string dir = scratch("ott_test_keys_drs");
  keys::Auth a;
  a.method = keys::Auth::Method::KeyFile;
  a.file = platform::path_join(platform::path_join(dir, "master"), "drtrade_master.key");
  const std::string kdir = platform::path_join(dir, "keys");
  keys::KeyStore ks(platform::path_join(kdir, "drtrade_secrets.ehd"), a);
  CHECK(ks.create().ok);
  CHECK(ks.set("news/sec", {{"password", "Made Up made.up@example.invalid"}}).ok);
  CHECK(ks.set("news/fred", {{"password", "MADE-UP-FRED"}}).ok);
  CHECK(ks.set("alpaca/paper/case", {{"username", "MADE-UP-ID"}, {"password", "MADE-UP-SECRET"}}).ok);
  CHECK(ks.set("coinbase/view", {{"username", "MADE-UP-VIEW"}, {"notes", "MADE-UP-PEM"}}).ok);
  CHECK(ks.set("coinbase/trade", {{"username", "MADE-UP-TRADE"}}).ok);
  CHECK(ks.set("alpaca/live", {{"username", "MADE-UP-LIVE"}}).ok);
  {
    std::ofstream f(fs::u8path(platform::path_join(kdir, "drsecrets.json")));
    f << nlohmann::json{{"master_key", a.file}, {"alpaca_paper", "case"}}.dump() << "\n";   // a Windows path escaped
  }
  keys::DrsSettings s;
  std::string err;
  CHECK(keys::drsecrets_settings(kdir, s, err));
  CHECK(err.empty());
  CHECK_EQ(s.database, platform::path_join(kdir, "drtrade_secrets.ehd"));
  CHECK_EQ(s.master_key, a.file);
  // the master key file unlocks it, as drsecrets' master mode (epdb_auth_tool --key)
  keys::Auth m;
  m.method = keys::Auth::Method::KeyFile;
  m.file = s.master_key;
  keys::KeyStore copy(s.database, m);
  auto read = [&](const char *ott, const char *field, std::string &v) {
    std::string rec, fld, why;
    if(!keys::drsecrets_lookup(s, ott, field, rec, fld, why)) return false;
    return copy.get(rec, fld, v).ok;
  };
  std::string v;
  CHECK(read("sec_edgar", "password", v) && v == "Made Up made.up@example.invalid");
  CHECK(read("fred", "password", v) && v == "MADE-UP-FRED");
  CHECK(read("alpaca_paper", "username", v) && v == "MADE-UP-ID");
  CHECK(read("alpaca_paper", "password", v) && v == "MADE-UP-SECRET");
  CHECK(read("coinbase", "notes", v) && v == "MADE-UP-PEM");
  // trade and live records: refused by name, the tool never asked
  std::string rec, fld, why;
  CHECK(!keys::drsecrets_lookup(s, "coinbase/trade", "username", rec, fld, why) && !why.empty() && rec.empty());
  CHECK(!keys::drsecrets_lookup(s, "alpaca/live", "password", rec, fld, why) && rec.empty());
  CHECK(!keys::drsecrets_lookup(s, "coinbase_trade", "username", rec, fld, why) && rec.empty());
  CHECK(!keys::drsecrets_lookup(s, "alpaca_live", "password", rec, fld, why) && rec.empty());
  for(const auto &e : keys::drsecrets_map()) CHECK(!keys::drsecrets_is_blocked(e.record));
  // no alpaca_paper name: no Alpaca key
  keys::DrsSettings s2 = s;
  s2.alpaca_paper.clear();
  CHECK(!keys::drsecrets_lookup(s2, "alpaca_paper", "username", rec, fld, why) && why.find("alpaca_paper") != std::string::npos);
  // a bad settings file is an error, not a silent default
  {
    std::ofstream f(fs::u8path(platform::path_join(kdir, "drsecrets.json")));
    f << "{\"master_key\": 5}\n";
  }
  CHECK(!keys::drsecrets_settings(kdir, s, err) && !err.empty());
  fs::remove_all(fs::u8path(dir));
}

TEST(unlock_settings) {
  // base64 both ways, every padding length and binary bytes
  for(const std::string &x : {std::string(""), std::string("f"), std::string("fo"), std::string("foo"), std::string("foob"),
                              std::string("\0\xff\x10 made-up", 12)}) {
    std::string back;
    CHECK(keys::base64_decode(keys::base64_encode(x), back));
    CHECK(back == x);
  }
  CHECK_EQ(keys::base64_encode("foobar"), std::string("Zm9vYmFy"));
  std::string bad;
  CHECK(!keys::base64_decode("no*base64", bad));
  // a command line: spaces split, quotes group, no shell meaning
  auto w = keys::split_command("pass show \"ott keys\" 'a b' x;y");
  CHECK_EQ(w.size(), 5u);
  CHECK_EQ(w[2], std::string("ott keys"));
  CHECK_EQ(w[3], std::string("a b"));
  CHECK_EQ(w[4], std::string("x;y"));
  // each provider's settings are checked
  std::string err;
  keys::UnlockConfig c;
  c.provider = "aws";
  CHECK(!keys::check_unlock_config(c, err) && err.find("--key-id") != std::string::npos);
  c.key = "alias/ott";
  err.clear();
  CHECK(keys::check_unlock_config(c, err));
  c = keys::UnlockConfig();
  c.provider = "gcp";
  c.key = "my-key";
  CHECK(!keys::check_unlock_config(c, err));
  c.key = "projects/p/locations/global/keyRings/r/cryptoKeys/k";
  err.clear();
  CHECK(keys::check_unlock_config(c, err));
  c = keys::UnlockConfig();
  c.provider = "azure";
  c.vault_name = "v";
  CHECK(!keys::check_unlock_config(c, err));
  c = keys::UnlockConfig();
  c.provider = "smoke-signals";
  CHECK(!keys::check_unlock_config(c, err));
  CHECK_EQ(keys::unlock_providers().size(), 5u);
  // saved and read back, mode 600, no settings = false with no error
  std::string dir = scratch("ott_test_unlock");
  keys::UnlockConfig v, r;
  v.provider = "vault";
  v.path = "secret/ott/keys";
  err.clear();
  CHECK(!keys::load_unlock_config(dir, r, err) && err.empty());
  CHECK(keys::save_unlock_config(dir, v, err));
  CHECK(keys::load_unlock_config(dir, r, err));
  CHECK_EQ(r.provider, std::string("vault"));
  CHECK_EQ(r.path, std::string("secret/ott/keys"));
  CHECK(!platform::others_can_access(keys::unlock_config_path(dir)));
  fs::remove_all(fs::u8path(dir));
}

TEST(cdp_key_file) {
  // a made-up key in the layout Coinbase downloads (never a real key)
  const std::string dir = (fs::temp_directory_path() / "ott_test_keys_cdp").u8string();
  fs::create_directories(fs::u8path(dir));
  {
    std::ofstream f(fs::u8path(dir + "/k.json"), std::ios::binary);
    f << "{\n  \"name\": \"organizations/test-org/apiKeys/test-key\",\n"
         "  \"privateKey\": \"-----BEGIN EC PRIVATE KEY-----\\nAAAA\\nBBBB\\n-----END EC PRIVATE KEY-----\\n\"\n}\n";
    std::ofstream g(fs::u8path(dir + "/bad.json"), std::ios::binary);
    g << "{\"name\": \"x\"}";
  }
  std::string name, key, err;
  CHECK(keys::read_cdp_key_file(dir + "/k.json", name, key, err));
  CHECK(name == "organizations/test-org/apiKeys/test-key");
  CHECK(key == "-----BEGIN EC PRIVATE KEY-----\nAAAA\nBBBB\n-----END EC PRIVATE KEY-----\n");
  CHECK(!keys::read_cdp_key_file(dir + "/bad.json", name, key, err) && name.empty() && key.empty());
  CHECK(err.find("privateKey") != std::string::npos);
  CHECK(!keys::read_cdp_key_file(dir + "/none.json", name, key, err));
  fs::remove_all(fs::u8path(dir));
}

int main() {
  if(!have_epdb())
    std::printf("skip: the EPDB tests (epdb_auth_tool not found: %s)\n", keys::KeyStore("", keys::Auth()).tool().c_str());
  return ooa_test::run_all();
}
