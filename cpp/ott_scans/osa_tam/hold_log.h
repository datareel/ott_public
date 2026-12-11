// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// Stand-in for osa_prod cpp/osa_hold/hold_run.h's Log (the run log; hold_run.h itself is the OSA run with its
// files, locks and news database, not used here): hold::LOG().out(level, logger, message), as fam_model.h calls it.
// The messages go to the sink the caller sets (none: dropped).
// ----------------------------------------------------------- //
#ifndef OTT_HOLD_LOG_H
#define OTT_HOLD_LOG_H

#include <functional>
#include <string>

#define OTT_HOLD_LOG_DEFINED 1

namespace hold {

struct Log {
  std::function<void(const std::string &level, const std::string &logger, const std::string &message)> sink;
  void out(const std::string &level, const std::string &logger, const std::string &message) {
    if(sink) sink(level, logger, message);
  }
};
inline Log &LOG() {
  static Log l;
  return l;
}

}  // namespace hold

#endif  // OTT_HOLD_LOG_H
