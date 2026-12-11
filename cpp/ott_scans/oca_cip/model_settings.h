// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// OTT's stand-in for oca_prod cpp/oca_common/model_settings.h (the same include guard, so signals.h takes it as
// is): only the settings Field, Error and apply_doc, copied unchanged. oca_prod's file also has now_iso() and the
// settings file handling, which use the C library's POSIX-only local time call (OTT keeps those in its platform layer), and
// signals.h uses none of them.
// ----------------------------------------------------------- //
#ifndef __OCA_MODEL_SETTINGS_H__
#define __OCA_MODEL_SETTINGS_H__

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "nlohmann/json.hpp"

namespace oca {
namespace model_settings {

using json = nlohmann::json;

struct Field {
  std::string name;
  char type;              // i int, f float, b bool, s string, l list of strings
  void *ptr;
};

struct Error : std::runtime_error { explicit Error(const std::string &m) : std::runtime_error(m) {} };

// parse: check the whole file first (nothing is set unless every key is good), then set the fields
inline size_t apply_doc(const json &doc, const std::vector<Field> &fields) {
  if(!doc.is_object()) throw Error("the file must hold a JSON object");
  std::vector<std::string> unknown;
  for(auto it = doc.begin(); it != doc.end(); ++it) {
    bool known = false;
    for(auto &f : fields) if(f.name == it.key()) known = true;
    if(!known) unknown.push_back(it.key());
  }
  if(!unknown.empty()) {
    std::sort(unknown.begin(), unknown.end());
    std::string m;
    for(auto &u : unknown) m += (m.empty() ? "" : ", ") + u;
    throw Error("unknown keys: " + m);
  }
  for(auto &f : fields) {      // the field order, as the Python checks it
    if(!doc.contains(f.name)) continue;
    const json &v = doc[f.name];
    switch(f.type) {
      case 'b': if(!v.is_boolean()) throw Error(f.name + " must be true or false"); break;
      case 'i': if(!v.is_number_integer()) throw Error(f.name + " must be a whole number"); break;
      case 'f': if(!v.is_number()) throw Error(f.name + " must be a number"); break;
      case 's': if(!v.is_string()) throw Error(f.name + " must be a string"); break;
      case 'l': {
        bool ok = v.is_array();
        if(ok) for(auto &x : v) if(!x.is_string()) ok = false;
        if(!ok) throw Error(f.name + " must be a JSON array of strings");
        break;
      }
    }
  }
  size_t n = 0;
  for(auto &f : fields) {
    if(!doc.contains(f.name)) continue;
    const json &v = doc[f.name];
    switch(f.type) {
      case 'b': *(bool *)f.ptr = v.get<bool>(); break;
      case 'i': *(int *)f.ptr = (int)v.get<long long>(); break;
      case 'f': *(double *)f.ptr = v.get<double>(); break;
      case 's': *(std::string *)f.ptr = v.get<std::string>(); break;
      case 'l': { auto &l = *(std::vector<std::string> *)f.ptr; l.clear(); for(auto &x : v) l.push_back(x.get<std::string>()); break; }
    }
    n++;
  }
  return n;
}

}  // namespace model_settings
}  // namespace oca

#endif  // __OCA_MODEL_SETTINGS_H__
