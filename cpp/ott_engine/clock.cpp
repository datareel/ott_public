// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 11/27/2026
// Date Last Modified: 11/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// SimClock (see clock.h).
// ----------------------------------------------------------- //
#include "clock.h"

#include <chrono>
#include <thread>

namespace ooa {

SimClock SimClock::replay(Timestamp start) { return SimClock(Mode::Replay, start, nullptr, nullptr); }

SimClock SimClock::live(WallFn wall, SleepFn sleep) {
  Timestamp start = wall();
  return SimClock(Mode::Live, start, std::move(wall), std::move(sleep));
}

Timestamp SimClock::now() const { return mode_ == Mode::Replay ? now_ : wall_(); }

Timestamp SimClock::advance_to(Timestamp t) {
  if(mode_ == Mode::Replay) {
    if(t > now_) now_ = t;
    return now_;
  }
  // Live: sleep until t (the sleep may wake early, so loop on the wall clock)
  for(Timestamp w = wall_(); w < t; w = wall_()) sleep_(t - w);
  return wall_();
}

Timestamp SimClock::system_wall() {
  using namespace std::chrono;
  return duration_cast<nanoseconds>(system_clock::now().time_since_epoch()).count();
}

void SimClock::system_sleep(Timestamp ns) { std::this_thread::sleep_for(std::chrono::nanoseconds(ns)); }

}  // namespace ooa
