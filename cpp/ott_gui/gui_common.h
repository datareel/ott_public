// ----------------------------------------------------------- //
// C++ Header File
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
// What the OTT windows share (wxWidgets 3.3; the look is osamon's, view_common.h, copied through ooa_prod):
//
//   WindowOptions  --data-dir=DIR, --symbol=T, --snapshot=FILE (write the window to a PNG once it has its data,
//                  then exit: the tests' headless check), --snapshot-delay=MS, --help
//   SetOttIcons    the OTT icon on a window (cpp/ott_icon)
//   ArmSnapshot    the snapshot: the window's own pixels through GTK where it is built in (a screen copy is black
//                  under Wayland), else a copy of the screen under the window
//   OttCommand     runs the `ott` command line next to this program (cpp/bin, or the installed bin folder) in a
//                  worker thread with --json and hands its answer to the window on the GUI thread: every window
//                  shows what the command line computes, nothing is computed twice
//   PayoffPanel    a P&L-at-expiry curve (green above zero, red below) with the price marked (ooa_prod's)
//   ListColumns / ListFill / ListSelected   a report-view wxListCtrl from rows of strings (ooa_prod's)
//   Num, JD, JS, JMoney                     numbers with thousands separators and JSON reads (ooa_prod's)
//   OttFrame       a window's frame: the tool bar row (symbol box, buttons), the status line, the About box (the
//                  version and NOTICE), the snapshot armed once the window says it has its data (Ready())
//   RunWindow<F>   main(): reads the options, then runs the window F(options)
// ----------------------------------------------------------- //
#ifndef OTT_GUI_COMMON_H
#define OTT_GUI_COMMON_H

#include <wx/wx.h>
#include <wx/listctrl.h>

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "nlohmann/json.hpp"

namespace ottgui {

using ojson = nlohmann::json;

struct WindowOptions {
  std::string data_dir;     // "" = $OTT_DATA, else ~/ott_data (the command line's rule)
  std::string symbol;
  std::string source;       // --source=NAME: the data source to ask first ("store": the quote store, offline)
  std::string answers;      // --answers=DIR: read each answer from DIR/<key>.json instead of running ott (tests)
  std::string legs;         // --legs=BTO:OCC*1|STO:OCC*1: an option combo to start with (the ticket, the chain)
  std::string day;          // --day=YYYY-MM-DD: the day to show first (the replay, the journal)
  std::string account;      // --account=virtual|BROKER:paper|BROKER:live: the account to start on (the ticket)
  std::string page;         // --page=NAME: the page to show first (the alerts: rules; the scoreboard: compare)
  std::string snapshot;
  int snapshot_delay_ms = 2500;
  // Parse argv; false (after printing usage) when the program should exit with exit_code
  bool Parse(int argc, char **argv, const char *program, const char *description, int &exit_code);
};

void SetOttIcons(wxTopLevelWindow *win);

// Write the frame to file once ready() says it has its data (checked every 250 ms after delay_ms; at most 60 s),
// then end the program with exit code 0 (1 when the PNG could not be written)
void ArmSnapshot(wxFrame *frame, const std::string &file, int delay_ms, std::function<bool()> ready);

// The ott program next to this one ("" when it is not there)
std::string OttProgram();
// Another OTT window (or program) next to this one, started on its own (closing this one leaves it running)
bool OpenWindow(const std::string &program, const std::vector<std::string> &args, std::string *error = nullptr);
// --answers=DIR: the windows read DIR/<key>.json (key: the command's words before the first option or symbol,
// joined by _: scan_sip, plan, order_list, positions) instead of running ott; set once at start
void SetAnswersDir(const std::string &dir);
std::string AnswerKey(const std::vector<std::string> &args);

struct OttResult {
  bool ok = false;          // ran and exited 0
  int exit_code = -1;
  ojson json;               // the --json answer (null when the output was not JSON)
  std::string out, err;     // the output as text, and its error output
  std::string error;        // why it could not run
};

// Runs `ott <args>` (with --data-dir when the window has one) in a worker thread; done() is called on the GUI
// thread. The owner must outlive the run or call Cancel(): a cancelled run's answer is dropped.
class OttCommand {
public:
  explicit OttCommand(std::string data_dir = "") : data_dir_(std::move(data_dir)) {}
  ~OttCommand() { Cancel(); }
  void Run(const std::vector<std::string> &args, std::function<void(const OttResult &)> done, int timeout_s = 120);
  bool Busy() const { return busy_ && *busy_; }
  void Cancel();

private:
  std::string data_dir_;
  std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);
  std::shared_ptr<bool> busy_ = std::make_shared<bool>(false);
};

// The same, waiting for the answer (the tests, the --list modes)
OttResult RunOtt(const std::vector<std::string> &args, const std::string &data_dir = "", int timeout_s = 120);

class PayoffPanel : public wxPanel {
public:
  explicit PayoffPanel(wxWindow *parent);
  void SetCurve(std::vector<std::pair<double, double>> curve, double spot, const std::string &title);
  void Clear() { SetCurve({}, 0, ""); }

private:
  void OnPaint(wxPaintEvent &);
  std::vector<std::pair<double, double>> curve_;
  double spot_ = 0;
  std::string title_;
};

// A row of osamon cards (label, big value, up to three lines), as wide as the window
struct CardInfo {
  std::string label, value;
  wxColour colour;                  // the value's colour (wxNullColour: the text colour)
  std::vector<std::string> lines;
};
class CardsPanel : public wxPanel {
public:
  explicit CardsPanel(wxWindow *parent, int height = 96);
  void SetCards(std::vector<CardInfo> cards);

private:
  void OnPaint(wxPaintEvent &);
  std::vector<CardInfo> cards_;
};

// A report-view list: columns once (a name starting with '<' is a left-aligned text column), then rows (strings);
// keeps the selected row's first column selected
void ListColumns(wxListCtrl *l, const std::vector<std::pair<std::string, int>> &cols);
void ListFill(wxListCtrl *l, const std::vector<std::vector<std::string>> &rows);
long ListSelected(wxListCtrl *l);

// ---- the windows' frame ----
class OttFrame : public wxFrame {
public:
  OttFrame(const WindowOptions &opt, const std::string &title);

protected:
  // The tool bar row's parts, left to right
  wxTextCtrl *SymbolBox(const std::string &initial, std::function<void()> on_enter, int width = 110);
  wxButton *Button(const char *label, const char *tip, std::function<void()> fn);
  wxChoice *Choice(const std::vector<std::string> &items, int selected, std::function<void()> on_change);
  wxCheckBox *Check(const char *label, bool on, std::function<void()> on_change);
  void Label(const char *text);
  void Spacer() { bar_->AddStretchSpacer(1); }
  // The body (under the tool bar), then Finish() once: the status line, the size, the snapshot
  wxPanel *Body() { return body_; }
  void Finish(wxSizer *body_sizer, const wxSize &want);
  void Say(const std::string &text, bool error = false);
  void Ready() { ready_ = true; }      // the window has its data (or knows it cannot get it): a snapshot may go
  std::string Symbol() const;           // the symbol box, upper case, trimmed ("" when there is none)
  void About();

  WindowOptions opt_;
  OttCommand cmd_;
  wxPanel *root_ = nullptr, *body_ = nullptr;
  wxBoxSizer *bar_ = nullptr;
  wxTextCtrl *symbol_ = nullptr;
  wxStaticText *status_ = nullptr;
  bool ready_ = false;
};

// main() of a window: RunWindow<ChartFrame>(argc, argv, "ott_chart", "OTT chart: ...")
template <class F>
int RunWindow(int argc, char **argv, const char *program, const char *description);

std::string Num(double v, int decimals = 2);           // 1,234.56
std::string JMoney(const ojson &j, const char *k);     // a money field as text ("-" when missing)
double JD(const ojson &j, const char *k, double d = 0);
std::string JS(const ojson &j, const char *k);
double JN(const ojson &j, const char *k, double d = 0);   // a number, or a number written as text (the journal's qty)
// j[k] when it is an array, else an empty one (MSVC cannot name ojson::array() in a lambda inside a lambda)
const ojson &JA(const ojson &j, const char *k);
// j[k], else null (the same reason)
const ojson &JV(const ojson &j, const char *k);
std::vector<std::string> RecentDays(int n);              // today and the n - 1 days before, YYYY-MM-DD (local)

// ---- RunWindow ----
void InitWindowApp(const char *program, const WindowOptions &opt);   // the app name (the .desktop file), palette, images, --answers

template <class F>
class WindowApp : public wxApp {
public:
  WindowApp(WindowOptions o, const char *program) : opt_(std::move(o)), program_(program) {}
  bool OnInit() override {
    InitWindowApp(program_, opt_);
    F *f = new F(opt_);
    static_cast<wxFrame *>(f)->Show();   // a window may have a Show of its own
    return true;
  }

private:
  WindowOptions opt_;
  const char *program_;
};

template <class F>
int RunWindow(int argc, char **argv, const char *program, const char *description) {
  WindowOptions o;
  int code = 0;
  if(!o.Parse(argc, argv, program, description, code)) return code;
  wxApp::SetInstance(new WindowApp<F>(o, program));
  int one = 1;   // the options are ours: wx sees only the program name
  return wxEntry(one, argv);
}

}  // namespace ottgui

#endif  // OTT_GUI_COMMON_H
