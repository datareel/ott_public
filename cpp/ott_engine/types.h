// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 11/27/2026
// Date Last Modified: 11/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// ooa core types: time and price as integers, so a replay gives the same answer on every run and every node.
//
//   Timestamp  nanoseconds since 1970-01-01 00:00:00 UTC
//   Price      ten-thousandths of a dollar (1 = $0.0001); OPRA quotes are in cents or nickels, so no rounding
// ----------------------------------------------------------- //
#ifndef OOA_CORE_TYPES_H
#define OOA_CORE_TYPES_H

#include <cstdint>

namespace ooa {

using Timestamp = std::int64_t;   // ns since the Unix epoch, UTC
using Price = std::int64_t;       // 1/10,000 of a dollar

constexpr Timestamp kNsPerSecond = 1000000000LL;
constexpr Price kPriceScale = 10000;   // Price units per dollar

}  // namespace ooa

#endif  // OOA_CORE_TYPES_H
