// ----------------------------------------------------------- //
// C++ Source Code File
// C++ Compiler Used: GNU
// Produced By: DataReel Software Development Team
// File Creation Date: 11/27/2026
// Date Last Modified: 11/27/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// EventQueue and the event loop (see event_queue.h).
// ----------------------------------------------------------- //
#include "event_queue.h"

namespace ooa {

Event EventQueue::pop() {
  Event e = heap_.top();
  heap_.pop();
  return e;
}

std::size_t run_events(EventQueue &queue, SimClock &clock, const EventHandler &handler, std::size_t max_events) {
  std::size_t n = 0;
  while(!queue.empty() && (max_events == 0 || n < max_events)) {
    Event e = queue.pop();
    Timestamp now = clock.advance_to(e.ts);
    queue.set_floor(now);   // anything the handler schedules in the past runs at now, after what is queued
    handler(e, now, queue);
    n++;
  }
  return n;
}

}  // namespace ooa
