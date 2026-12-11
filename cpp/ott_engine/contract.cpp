// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 11/27/2026
// Date Last Modified: 11/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// Contract defaults (see contract.h).
// ----------------------------------------------------------- //
#include "contract.h"

namespace ooa {

namespace {

// Index option roots: cash settlement. European exercise except OEX (American). AM settled: the standard
// monthly roots SPX, NDX, RUT, DJX and VIX; the weekly/PM roots (SPXW, NDXP, RUTW, VIXW, XSP, OEX, XEO) settle PM.
const char *const kIndexRoots[] = {"SPX", "SPXW", "XSP", "NDX", "NDXP", "RUT", "RUTW", "VIX", "VIXW", "DJX", "OEX", "XEO"};
const char *const kAmRoots[] = {"SPX", "NDX", "RUT", "DJX", "VIX"};

bool in(const std::string &root, const char *const *list, std::size_t n) {
  for(std::size_t i = 0; i < n; i++)
    if(root == list[i]) return true;
  return false;
}
bool is_index_root(const std::string &root) { return in(root, kIndexRoots, sizeof(kIndexRoots) / sizeof(*kIndexRoots)); }
bool is_am_root(const std::string &root) { return in(root, kAmRoots, sizeof(kAmRoots) / sizeof(*kAmRoots)); }

}  // namespace

Contract default_contract(const OccSymbol &id) {
  Contract c;
  c.id = id;
  c.underlying = id.root;
  if(is_index_root(id.root)) {
    c.exercise = id.root == "OEX" ? ExerciseStyle::American : ExerciseStyle::European;
    c.settlement = Settlement::Cash;
    c.settle_time = is_am_root(id.root) ? SettlementTime::AM : SettlementTime::PM;
    // The weekly / PM roots settle on their index: SPXW -> SPX, NDXP -> NDX, RUTW -> RUT, VIXW -> VIX
    // (XSP settles on its own level, 1/10 of SPX)
    static const char *const kIndexOf[][2] = {{"SPXW", "SPX"}, {"NDXP", "NDX"}, {"RUTW", "RUT"}, {"VIXW", "VIX"}};
    for(const auto &m : kIndexOf)
      if(id.root == m[0]) c.underlying = m[1];
    c.multiplier = 100;   // $100 per index point
  } else {
    // An adjusted equity root carries a trailing digit (AAPL1); the underlying is the root without it.
    std::string u = id.root;
    while(u.size() > 1 && u.back() >= '0' && u.back() <= '9') u.pop_back();
    c.underlying = u;
  }
  return c;
}

const char *to_string(ExerciseStyle e) { return e == ExerciseStyle::American ? "american" : "european"; }
const char *to_string(Settlement s) { return s == Settlement::Physical ? "physical" : "cash"; }
const char *to_string(SettlementTime s) { return s == SettlementTime::PM ? "pm" : "am"; }

}  // namespace ooa
