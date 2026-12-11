// ----------------------------------------------------------- //
// C++ Header File
// C++ Compiler Used: GNU, MSVC
// Produced By: DataReel Software Development Team
// File Creation Date: 12/08/2026
// Date Last Modified: 12/08/2026
// Copyright (c) 2001-2026 DataReel Software Development
// ----------------------------------------------------------- //
// Stand-in for osa_prod cpp/osa_hold/yahoo_serve.h, the part fam_fund.h uses: YahooServe::start / ask / stop and
// YahooError. osa_prod keeps one Python child (and a C++ reader) running for the whole run over pipes (fork, poll);
// here each ask runs python/ott_yahoo/ticker_serve.py (osa_prod's ticker_serve.py, copied unchanged) once through
// the platform layer: the init line, the request, quit, on its standard input; the answer is its second line. The
// gap between two asks (request_delay) is kept here, since each child starts with its own throttle. No record /
// replay folders and no environment variables.
// ----------------------------------------------------------- //
#ifndef OTT_HOLD_YAHOO_SERVE_STANDIN_H
#define OTT_HOLD_YAHOO_SERVE_STANDIN_H

#include <chrono>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "hold_fmt.h"
#include "platform.h"

namespace hold {

// The script's path (python/ott_yahoo/ticker_serve.py), set by the caller
inline std::string &yahoo_serve_script() {
  static std::string s;
  return s;
}

class YahooServe {
public:
  struct YahooError : std::runtime_error {
    std::string type;
    YahooError(std::string t, const std::string &m) : std::runtime_error(m), type(std::move(t)) {}
  };

  bool start(const std::string &python_exe, int retries, double retry_wait, double request_delay, const std::string &env_prefix) {
    (void)env_prefix;
    py_ = python_exe;
    init_ = J{{"retries", retries}, {"wait", retry_wait}, {"request_delay", 0.0}};
    delay_ = request_delay;
    return !py_.empty() && !yahoo_serve_script().empty();
  }

  J ask(const J &req) {
    if(py_.empty() || yahoo_serve_script().empty()) throw YahooError("RuntimeError", "the Yahoo reader did not start");
    if(asked_) {
      auto due = last_ + std::chrono::milliseconds(static_cast<long long>(delay_ * 1000));
      auto now = std::chrono::steady_clock::now();
      if(due > now) std::this_thread::sleep_until(due);
    }
    asked_ = true;
    last_ = std::chrono::steady_clock::now();
    const std::string input = init_.dump() + "\n" + req.dump() + "\n" + J{{"quit", true}}.dump() + "\n";
    // a child that does not answer in 5 minutes (retries with back-off included) is stopped
    ott::platform::ProgramResult r = ott::platform::run_program({py_, yahoo_serve_script()}, input, 300);
    if(!r.started) throw YahooError("RuntimeError", "the Yahoo child did not start: " + r.error);
    std::istringstream is(r.out);
    std::string line, answer;
    int n = 0;
    while(std::getline(is, line))
      if(!line.empty() && ++n == 2) answer = line;
    J ans;
    try {
      ans = answer.empty() ? J() : loads(answer);
    } catch(const std::exception &) {
      ans = J();
    }
    if(!ans.is_object()) throw YahooError("RuntimeError", "the Yahoo child stopped or did not answer");
    ans.erase("throttle");
    if(ans.contains("error")) throw YahooError(ans.value("type", "RuntimeError"), py_str(ans["error"]));
    return ans;
  }

  void stop() {}

private:
  std::string py_;
  J init_;
  double delay_ = 2.0;
  bool asked_ = false;
  std::chrono::steady_clock::time_point last_;
};

}  // namespace hold

#endif  // OTT_HOLD_YAHOO_SERVE_STANDIN_H
