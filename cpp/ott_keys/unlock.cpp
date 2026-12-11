// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/10/2026
// Date Last Modified: 12/10/2026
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
// The keys database's password from a KMS, a vault or a command (unlock.h)
// ----------------------------------------------------------- //
#include "unlock.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "nlohmann/json.hpp"
#include "platform.h"

namespace fs = std::filesystem;

namespace ott {
namespace keys {

namespace {
const int kTimeout = 120;   // seconds for one tool run (a sign-in prompt in a browser is the tool's, not ours)

std::string first_line(const std::string &s) {
  std::string l = s.substr(0, s.find('\n'));
  if(!l.empty() && l.back() == '\r') l.pop_back();
  return l;
}

// The tool's own error line (never its output, which may hold the password)
std::string tool_error(const std::string &tool, const platform::ProgramResult &p) {
  if(!p.started) return "cannot run " + tool + (p.error.empty() ? "" : ": " + p.error);
  if(p.timed_out) return tool + " did not finish in " + std::to_string(kTimeout) + " s";
  std::string e = first_line(p.err);
  return tool + " failed (exit code " + std::to_string(p.exit_code) + ")" + (e.empty() ? "" : ": " + e);
}

void wipe_result(platform::ProgramResult &p) {
  platform::wipe(p.out);
  platform::wipe(p.err);
}

// A run that was killed (Ctrl-C, a crash) leaves its .ott_unlock_<pid>.tmp behind: zero and remove those of processes
// that are gone
void scrub_stale(const std::string &dir) {
  std::error_code ec;
  for(fs::directory_iterator it(fs::u8path(dir), ec), end; !ec && it != end; it.increment(ec)) {
    const std::string n = it->path().filename().u8string();
    const std::string pre = ".ott_unlock_", suf = ".tmp";
    if(n.size() <= pre.size() + suf.size() || n.compare(0, pre.size(), pre) != 0 ||
       n.compare(n.size() - suf.size(), suf.size(), suf) != 0)
      continue;
    const std::string id = n.substr(pre.size(), n.size() - pre.size() - suf.size());
    if(id.empty() || id.find_first_not_of("0123456789") != std::string::npos) continue;
    long pid = std::strtol(id.c_str(), nullptr, 10);
    if(pid == platform::process_id() || !platform::process_alive(pid)) platform::scrub_file(it->path().u8string());
  }
}

// A temporary file in the private keys folder (mode 600), created new and written in place (no copy, no fsync), used,
// then zeroed in place and removed
struct TempFile {
  std::string path;
  bool make(const std::string &dir, const std::string &data, std::string &error) {
    std::string err;
    if(!platform::make_private_dir(dir, &err)) {
      error = err;
      return false;
    }
    scrub_stale(dir);
    path = platform::path_join(dir, ".ott_unlock_" + std::to_string(platform::process_id()) + ".tmp");
    if(!platform::write_scratch_file(path, data, &err)) {
      error = err;
      path.clear();
      return false;
    }
    return true;
  }
  std::string read() const {
    std::ifstream f(fs::u8path(path), std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
  }
  ~TempFile() {
    if(!path.empty()) platform::scrub_file(path);
  }
};

void chomp(std::string &s) {
  while(!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
}

std::vector<std::string> aws_extra(const UnlockConfig &c) {
  std::vector<std::string> v;
  if(!c.region.empty()) v.insert(v.end(), {"--region", c.region});
  if(!c.profile.empty()) v.insert(v.end(), {"--profile", c.profile});
  return v;
}

const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
}  // namespace

std::string base64_encode(const std::string &in) {
  std::string out;
  out.reserve((in.size() + 2) / 3 * 4);
  std::size_t i = 0;
  for(; i + 2 < in.size(); i += 3) {
    unsigned v = (static_cast<unsigned char>(in[i]) << 16) | (static_cast<unsigned char>(in[i + 1]) << 8) |
                 static_cast<unsigned char>(in[i + 2]);
    out += kB64[(v >> 18) & 63];
    out += kB64[(v >> 12) & 63];
    out += kB64[(v >> 6) & 63];
    out += kB64[v & 63];
  }
  if(i < in.size()) {
    unsigned v = static_cast<unsigned char>(in[i]) << 16;
    if(i + 1 < in.size()) v |= static_cast<unsigned char>(in[i + 1]) << 8;
    out += kB64[(v >> 18) & 63];
    out += kB64[(v >> 12) & 63];
    out += i + 1 < in.size() ? kB64[(v >> 6) & 63] : '=';
    out += '=';
  }
  return out;
}

bool base64_decode(const std::string &in, std::string &out) {
  out.clear();
  unsigned v = 0;
  int bits = 0;
  for(char c : in) {
    if(c == '=' || c == '\n' || c == '\r' || c == ' ') continue;
    const char *p = std::char_traits<char>::find(kB64, 64, c);
    if(!p) return false;
    v = (v << 6) | static_cast<unsigned>(p - kB64);
    bits += 6;
    if(bits >= 8) {
      bits -= 8;
      out += static_cast<char>((v >> bits) & 0xff);
    }
  }
  return true;
}

const std::vector<std::pair<std::string, std::string>> &unlock_providers() {
  static const std::vector<std::pair<std::string, std::string>> p = {
      {"aws", "AWS KMS (aws kms encrypt / decrypt; --key-id ID, optional --region, --profile)"},
      {"gcp", "Google Cloud KMS (gcloud kms encrypt / decrypt; --key projects/P/locations/L/keyRings/R/cryptoKeys/K)"},
      {"azure", "Azure Key Vault (az keyvault secret set / show; --vault NAME --secret NAME)"},
      {"vault", "HashiCorp Vault KV (vault kv put / get; --path PATH [--field password])"},
      {"command", "any command that prints the password on its first line (--command \"PROGRAM ARGS\")"},
  };
  return p;
}

std::string unlock_config_path(const std::string &keys_dir) { return platform::path_join(keys_dir, "ott_keys_unlock.json"); }

std::vector<std::string> split_command(const std::string &line) {
  std::vector<std::string> words;
  std::string w;
  bool in_word = false;
  char quote = 0;
  for(char c : line) {
    if(quote) {
      if(c == quote) quote = 0;
      else w += c;
    } else if(c == '"' || c == '\'') {
      quote = c;
      in_word = true;
    } else if(c == ' ' || c == '\t') {
      if(in_word) words.push_back(w);
      w.clear();
      in_word = false;
    } else {
      w += c;
      in_word = true;
    }
  }
  if(in_word) words.push_back(w);
  return words;
}

std::string unlock_tool(const UnlockConfig &c) {
  if(!c.tool.empty()) return c.tool;
  if(c.provider == "aws") return "aws";
  if(c.provider == "gcp") return "gcloud";
  if(c.provider == "azure") return "az";
  if(c.provider == "vault") return "vault";
  if(c.provider == "command" && !c.command.empty()) return c.command[0];
  return "";
}

bool check_unlock_config(const UnlockConfig &c, std::string &error) {
  if(c.provider == "aws") {
    if(c.key.empty()) error = "aws needs --key-id (a KMS key id, ARN or alias/NAME)";
  } else if(c.provider == "gcp") {
    if(c.key.rfind("projects/", 0) != 0 || c.key.find("/cryptoKeys/") == std::string::npos)
      error = "gcp needs --key projects/PROJECT/locations/LOCATION/keyRings/RING/cryptoKeys/KEY";
  } else if(c.provider == "azure") {
    if(c.vault_name.empty() || c.secret.empty()) error = "azure needs --vault NAME and --secret NAME";
  } else if(c.provider == "vault") {
    if(c.path.empty()) error = "vault needs --path (a KV path, e.g. secret/ott/keys)";
  } else if(c.provider == "command") {
    if(c.command.empty()) error = "command needs --command \"PROGRAM ARGS\"";
  } else {
    error = "no provider " + c.provider + " (aws, gcp, azure, vault, command)";
  }
  return error.empty();
}

bool load_unlock_config(const std::string &keys_dir, UnlockConfig &c, std::string &error) {
  c = UnlockConfig();
  const std::string f = unlock_config_path(keys_dir);
  std::error_code ec;
  if(!fs::exists(fs::u8path(f), ec)) return false;
  // The file names a program that every key read runs: it must be the user's own, and nobody else may change it or
  // its folder
  if(platform::owned_by_other(f) || platform::owned_by_other(keys_dir) || platform::others_can_access(f) ||
     platform::others_can_access(keys_dir)) {
    error = f + " or its folder belongs to another user or others can read or write it: refused (chmod 700 the folder, 600 "
                "the file, or ott keys kms remove and set it up again)";
    return false;
  }
  std::ifstream in(fs::u8path(f));
  nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
  if(j.is_discarded() || !j.is_object()) {
    error = f + " is not JSON";
    return false;
  }
  auto str = [&](const char *k) {
    auto it = j.find(k);
    return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
  };
  c.provider = str("provider");
  c.key = str("key");
  c.region = str("region");
  c.profile = str("profile");
  c.vault_name = str("vault_name");
  c.secret = str("secret");
  c.path = str("path");
  c.field = str("field");
  c.ciphertext = str("ciphertext");
  c.tool = str("tool");
  if(j.contains("command") && j["command"].is_array())
    for(const auto &w : j["command"])
      if(w.is_string()) c.command.push_back(w.get<std::string>());
  if(!check_unlock_config(c, error)) {
    error = f + ": " + error;
    return false;
  }
  if((c.provider == "aws" || c.provider == "gcp") && c.ciphertext.empty()) {
    error = f + ": no ciphertext (run ott keys kms setup again)";
    return false;
  }
  return true;
}

bool save_unlock_config(const std::string &keys_dir, const UnlockConfig &c, std::string &error) {
  nlohmann::ordered_json j;
  j["provider"] = c.provider;
  j["note"] = "the keys database's password comes from this provider (ott keys kms); no secret is in this file";
  auto put = [&](const char *k, const std::string &v) {
    if(!v.empty()) j[k] = v;
  };
  put("key", c.key);
  put("region", c.region);
  put("profile", c.profile);
  put("vault_name", c.vault_name);
  put("secret", c.secret);
  put("path", c.path);
  put("field", c.field);
  put("tool", c.tool);
  if(!c.command.empty()) j["command"] = c.command;
  put("ciphertext", c.ciphertext);
  std::string err;
  if(!platform::make_private_dir(keys_dir, &err) || !platform::write_private_file(unlock_config_path(keys_dir), j.dump(2) + "\n", &err)) {
    error = err;
    return false;
  }
  return true;
}

bool unlock_store(UnlockConfig &c, const std::string &keys_dir, const std::string &password, std::string &error) {
  if(!check_unlock_config(c, error)) return false;
  if(c.provider == "command") return true;   // the person keeps it where the command reads it
  const std::string name = unlock_tool(c);   // in messages; the tool is run by its full path
  const std::string tool = platform::find_program(name);
  if(tool.empty()) {
    error = unlock_tool(c) + " not found: install it (and sign in)";
    return false;
  }
  platform::ProgramResult p;
  if(c.provider == "aws") {
    TempFile t;
    if(!t.make(keys_dir, password, error)) return false;
    std::vector<std::string> a = {tool, "kms", "encrypt", "--key-id", c.key, "--plaintext", "fileb://" + t.path,
                                  "--output", "text", "--query", "CiphertextBlob"};
    auto x = aws_extra(c);
    a.insert(a.end(), x.begin(), x.end());
    p = platform::run_program(a, "", kTimeout);
    if(!p.started || p.exit_code != 0 || p.timed_out) {
      error = tool_error(name, p);
      wipe_result(p);
      return false;
    }
    c.ciphertext = first_line(p.out);
    std::string check;
    if(c.ciphertext.empty() || !base64_decode(c.ciphertext, check)) {
      error = name + " gave no ciphertext";
      return false;
    }
    return true;
  }
  if(c.provider == "gcp") {
    TempFile t;   // the ciphertext comes back in a file (not secret); the password goes on standard input
    if(!t.make(keys_dir, "", error)) return false;
    p = platform::run_program({tool, "kms", "encrypt", "--key", c.key, "--plaintext-file", "-", "--ciphertext-file", t.path},
                              password, kTimeout);
    if(!p.started || p.exit_code != 0 || p.timed_out) {
      error = tool_error(name, p);
      wipe_result(p);
      return false;
    }
    std::string ct = t.read();
    if(ct.empty()) {
      error = name + " wrote no ciphertext";
      return false;
    }
    c.ciphertext = base64_encode(ct);
    return true;
  }
  if(c.provider == "azure") {
    TempFile t;
    if(!t.make(keys_dir, password, error)) return false;
    p = platform::run_program({tool, "keyvault", "secret", "set", "--vault-name", c.vault_name, "--name", c.secret, "--file",
                               t.path, "--output", "none"},
                              "", kTimeout);
  } else if(c.provider == "vault") {
    const std::string field = c.field.empty() ? "password" : c.field;
    p = platform::run_program({tool, "kv", "put", c.path, field + "=-"}, password, kTimeout);
  }
  bool ok = p.started && p.exit_code == 0 && !p.timed_out;
  if(!ok) error = tool_error(name, p);
  wipe_result(p);
  return ok;
}

bool unlock_fetch(const UnlockConfig &c, const std::string &keys_dir, std::string &password, std::string &error) {
  password.clear();
  if(!check_unlock_config(c, error)) return false;
  const std::string name = unlock_tool(c);   // in messages; the tool is run by its full path
  const std::string tool = platform::find_program(name);
  if(tool.empty()) {
    error = unlock_tool(c) + " not found: install it (and sign in), or name it with \"tool\" in " + unlock_config_path(keys_dir);
    return false;
  }
  platform::ProgramResult p;
  if(c.provider == "aws" || c.provider == "gcp") {
    std::string ct;
    if(!base64_decode(c.ciphertext, ct) || ct.empty()) {
      error = "the ciphertext in " + unlock_config_path(keys_dir) + " is not base64";
      return false;
    }
    TempFile t;
    if(!t.make(keys_dir, ct, error)) return false;
    if(c.provider == "aws") {
      std::vector<std::string> a = {tool, "kms", "decrypt", "--key-id", c.key, "--ciphertext-blob", "fileb://" + t.path,
                                    "--output", "text", "--query", "Plaintext"};
      auto x = aws_extra(c);
      a.insert(a.end(), x.begin(), x.end());
      p = platform::run_program(a, "", kTimeout);
      if(p.started && p.exit_code == 0 && !p.timed_out) {
        std::string b64 = first_line(p.out);
        bool ok = base64_decode(b64, password);
        platform::wipe(b64);
        wipe_result(p);
        if(!ok) {
          platform::wipe(password);
          error = name + " gave no base64 plaintext";
          return false;
        }
        chomp(password);
        return !password.empty() || (error = name + " gave an empty password", false);
      }
    } else {
      p = platform::run_program({tool, "kms", "decrypt", "--key", c.key, "--ciphertext-file", t.path, "--plaintext-file", "-"},
                                "", kTimeout);
    }
  } else if(c.provider == "azure") {
    p = platform::run_program({tool, "keyvault", "secret", "show", "--vault-name", c.vault_name, "--name", c.secret, "--query",
                               "value", "--output", "tsv"},
                              "", kTimeout);
  } else if(c.provider == "vault") {
    const std::string field = c.field.empty() ? "password" : c.field;
    p = platform::run_program({tool, "kv", "get", "-field=" + field, c.path}, "", kTimeout);
  } else {   // command: the first line of its output
    std::vector<std::string> a = c.command;
    a[0] = tool;
    p = platform::run_program(a, "", kTimeout);
  }
  if(!p.started || p.exit_code != 0 || p.timed_out) {
    error = tool_error(name, p);
    wipe_result(p);
    return false;
  }
  password = c.provider == "command" ? first_line(p.out) : p.out;
  wipe_result(p);
  chomp(password);
  if(password.empty()) {
    error = name + " gave an empty password";
    return false;
  }
  return true;
}

}  // namespace keys
}  // namespace ott
