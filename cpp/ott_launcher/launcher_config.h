// ----------------------------------------------------------- //
// launcher_config.h: the OTT app launcher's plain text configuration, no GUI (ott_launcher.cpp draws it;
// ott_launcher --list / --check print it, so the tests need no display).
//
// The file (~/.config/ott/ott_launcher.cfg, written from share/ott_launcher.example.cfg on the
// first run) has one section per app, in the order the tiles show:
//
//   [launcher]
//   title = OTT apps
//
//   [OTT Monitor]
//   command = {bin}/ott_monitor
//   description = The process manager: jobs, alerts and the tray icon
//   group = Monitor
//   label = MON
//   added = 2026-12-08
//
//   command      what to run, split like a shell line ("..." or '...' around an argument with spaces);
//                {bin} = the launcher's own folder, {home} = the home folder,
//                {data} = $OTT_DATA (default ~/ott_data); a leading ~/ is the home folder
//   description  one line shown when the mouse is over the tile (optional)
//   group        the tile's group (optional, default Apps): a group's tiles share a colour, groups keep the order
//   label        the big letters on the tile (optional; else the example's label, else letters from the name)
//   added        the day an app joined the example: an existing configuration gets it once, at the next start
//                (<config>.offered lists the apps offered, so an app the owner deletes stays deleted)
//
// Lines starting with # or ; are comments. The same format as osa_prod's launcher (copied from its
// cpp/osa_launcher/launcher_config.h); the two keep separate files.
// ----------------------------------------------------------- //
// OTT STAND-IN: ooa_prod's cpp/src/gui/launcher_config.h (a0f84dc) for OTT on Linux and Windows. Changed:
//   - the namespace is ottlaunch; the title "OTT apps"; tile names drop a leading "OTT "
//   - paths through ott::platform (no getenv, unistd, fork or /proc): the configuration is
//     $OTT_LAUNCHER_CONFIG, else ~/.config/ott/ott_launcher.cfg; the logs ~/.cache/ott_launcher
//   - the example is share/ott_launcher.example.cfg in the checkout (cpp/bin/../../share) or
//     <prefix>/share/ott/ott_launcher.example.cfg when installed
//   - {bin} (the launcher's own folder) in place of {repo}; {data} = $OTT_DATA, else ~/ott_data
//   - a program is looked up with find_program (.exe on Windows)
//   - running: the launcher keeps <logs>/<name>.pid for the apps it started and asks process_alive (no
//     /proc scan, so an app started outside the launcher shows as not running)
//   - Launch through platform::spawn_detached
// ----------------------------------------------------------- //
#ifndef __OTT_LAUNCHER_CONFIG_HPP__
#define __OTT_LAUNCHER_CONFIG_HPP__

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "platform.h"

namespace ottlaunch {

namespace fs = std::filesystem;

inline std::string Home() { return ott::platform::home_dir(); }

// The launcher's own folder (cpp/bin in a checkout, <prefix>/bin installed)
inline std::string BinDir()
{
  std::string self = ott::platform::self_path();
  return self.empty() ? "." : fs::u8path(self).parent_path().u8string();
}

inline std::string DataDir()
{
  std::string d = ott::platform::env("OTT_DATA");
  return !d.empty() ? d : ott::platform::default_data_dir();
}

inline std::string ConfigFile()
{
  std::string c = ott::platform::env("OTT_LAUNCHER_CONFIG");
  return !c.empty() ? c : (fs::u8path(Home()) / ".config" / "ott" / "ott_launcher.cfg").u8string();
}

// The example: share/ in the checkout (cpp/bin/../../share), else <prefix>/share/ott; $OTT_LAUNCHER_EXAMPLE first
inline std::string ExampleFile()
{
  std::string e = ott::platform::env("OTT_LAUNCHER_EXAMPLE");
  if(!e.empty()) return e;
  fs::path bin = fs::u8path(BinDir());
  fs::path tries[] = {bin / ".." / ".." / "share" / "ott_launcher.example.cfg",
                      bin / ".." / "share" / "ott" / "ott_launcher.example.cfg"};
  std::error_code ec;
  for(const fs::path &p : tries) if(fs::exists(p, ec)) return p.lexically_normal().u8string();
  return tries[0].lexically_normal().u8string();
}

inline std::string LogDir() { return (fs::u8path(Home()) / ".cache" / "ott_launcher").u8string(); }
inline std::string OfferedFile(const std::string &cfg) { return fs::path(cfg).replace_extension(".offered").string(); }
inline std::string WindowFile(const std::string &cfg)
{
  fs::path p(cfg);
  return (p.parent_path() / (p.stem().string() + ".window")).string();
}

inline std::string Trim(const std::string &s)
{
  size_t b = s.find_first_not_of(" \t\r\n");
  if(b == std::string::npos) return "";
  size_t e = s.find_last_not_of(" \t\r\n");
  return s.substr(b, e - b + 1);
}

struct App {
  std::string name, command, description, group = "Apps", label, added;
};

struct Config {
  std::map<std::string, std::string> launcher;   // the [launcher] section
  std::vector<App> apps;                         // the file's order
  std::vector<std::string> errors;               // "line N: ..." for lines it could not read
  std::string Title() const
  {
    auto it = launcher.find("title");
    return it == launcher.end() || it->second.empty() ? "OTT apps" : it->second;
  }
};

// Reads the configuration text (never throws: a bad line is in errors and skipped)
inline Config ParseConfig(const std::string &text)
{
  Config c;
  std::istringstream in(text);
  std::string line, section;
  App *app = nullptr;
  int n = 0;
  std::set<std::string> names;
  while(std::getline(in, line)) {
    n++;
    std::string t = Trim(line);
    if(t.empty() || t[0] == '#' || t[0] == ';') continue;
    if(t[0] == '[') {
      size_t e = t.find(']');
      if(e == std::string::npos || e < 2) { c.errors.push_back("line " + std::to_string(n) + ": a section without ]"); app = nullptr; section.clear(); continue; }
      section = Trim(t.substr(1, e - 1));
      if(section == "launcher") { app = nullptr; continue; }
      if(names.count(section)) { c.errors.push_back("line " + std::to_string(n) + ": [" + section + "] again (the first one is kept)"); app = nullptr; section = "\x01"; continue; }
      names.insert(section);
      c.apps.push_back(App());
      app = &c.apps.back();
      app->name = section;
      continue;
    }
    size_t eq = t.find('=');
    if(eq == std::string::npos) eq = t.find(':');
    if(eq == std::string::npos) { c.errors.push_back("line " + std::to_string(n) + ": not key = value"); continue; }
    std::string k = Trim(t.substr(0, eq)), v = Trim(t.substr(eq + 1));
    for(char &ch : k) ch = (char)std::tolower((unsigned char)ch);
    if(section == "launcher") { c.launcher[k] = v; continue; }
    if(!app) { if(section != "\x01") c.errors.push_back("line " + std::to_string(n) + ": " + k + " outside a section"); continue; }
    if(k == "command") app->command = v;
    else if(k == "description") app->description = v;
    else if(k == "group") app->group = v.empty() ? "Apps" : v;
    else if(k == "label") app->label = v;
    else if(k == "added") app->added = v;
    // other keys (an old columns line, a future key) are ignored
  }
  return c;
}

inline bool ReadText(const std::string &path, std::string &out)
{
  std::ifstream f(path, std::ios::binary);
  if(!f) return false;
  std::ostringstream s;
  s << f.rdbuf();
  out = s.str();
  return true;
}

// The whole file through a temp file renamed into place (a reader never sees half of it)
inline bool WriteAtomic(const std::string &path, const std::string &text)
{
  std::error_code ec;
  fs::create_directories(fs::path(path).parent_path(), ec);
  std::string tmp = (fs::path(path).parent_path() / ("." + fs::path(path).filename().string() + "." +
                                                     std::to_string(ott::platform::process_id()) + ".tmp")).string();
  {
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if(!f) return false;
    f << text;
    if(!f.good()) { f.close(); fs::remove(tmp, ec); return false; }
  }
  fs::rename(tmp, path, ec);
  if(ec) { fs::remove(tmp, ec); return false; }
  return true;
}

inline Config ReadConfig(const std::string &path)
{
  std::string text;
  if(!ReadText(path, text)) { Config c; c.errors.push_back("cannot read " + path); return c; }
  return ParseConfig(text);
}

inline std::string AppSection(const App &a)
{
  std::string s = "\n[" + a.name + "]\ncommand = " + a.command + "\n";
  if(!a.description.empty()) s += "description = " + a.description + "\n";
  s += "group = " + (a.group.empty() ? std::string("Apps") : a.group) + "\n";
  if(!a.label.empty()) s += "label = " + a.label + "\n";
  return s;
}

// Adds an app at the end of the file (comments and order kept; the old file kept as <file>.bak).
// Returns "" when done, else why not.
inline std::string AddApp(const std::string &path, const App &a)
{
  if(Trim(a.name).empty() || a.name.find_first_of("[]\n") != std::string::npos) return "the name is empty or has [ ] in it";
  if(Trim(a.command).empty()) return "the command is empty";
  std::string text;
  ReadText(path, text);
  Config c = ParseConfig(text);
  for(const App &x : c.apps) if(x.name == a.name) return "there is already an app named " + a.name;
  if(!text.empty() && !WriteAtomic(path + ".bak", text)) return "cannot write " + path + ".bak";
  if(!text.empty() && text.back() != '\n') text += "\n";
  return WriteAtomic(path, text + AppSection(a)) ? "" : "cannot write " + path;
}

// Appends the example's apps marked "added" that the configuration does not have and was never offered (each
// once: an app the owner deletes is not added again). Returns their names.
inline std::vector<std::string> MergeNewApps(const std::string &path, const std::string &example)
{
  std::vector<std::string> added;
  std::string etext;
  if(!ReadText(example, etext)) return added;
  Config ex = ParseConfig(etext);
  std::set<std::string> offered;
  std::string otext;
  if(ReadText(OfferedFile(path), otext)) {
    std::istringstream in(otext);
    std::string l;
    while(std::getline(in, l)) if(!Trim(l).empty()) offered.insert(Trim(l));
  }
  Config have = ReadConfig(path);
  std::set<std::string> names;
  for(const App &a : have.apps) names.insert(a.name);
  bool any = false;
  for(const App &a : ex.apps) {
    if(a.added.empty() || offered.count(a.name)) continue;
    if(!names.count(a.name) && AddApp(path, a).empty()) added.push_back(a.name);
    offered.insert(a.name);
    any = true;
  }
  if(any) {
    std::string out;
    for(const std::string &n : offered) out += n + "\n";
    WriteAtomic(OfferedFile(path), out);
  }
  return added;
}

// The configuration file, written from the example on the first run; later, the example's new apps
inline std::string EnsureConfig(const std::string &path, const std::string &example)
{
  std::error_code ec;
  if(!fs::exists(path, ec)) {
    std::string text;
    if(!ReadText(example, text)) text = "[launcher]\ntitle = OTT apps\n";
    WriteAtomic(path, text);
    // the first copy has every app: mark the example's "added" apps as offered
    Config ex = ParseConfig(text);
    std::string out;
    for(const App &a : ex.apps) if(!a.added.empty()) out += a.name + "\n";
    if(!out.empty()) WriteAtomic(OfferedFile(path), out);
  }
  else MergeNewApps(path, example);
  return path;
}

// A folder with / between its parts (Windows takes / too; a \ in a command line is the escape below)
inline std::string Slashes(std::string p)
{
#ifdef _WIN32
  std::replace(p.begin(), p.end(), '\\', '/');
#endif
  return p;
}

// {bin}, {home}, {data} filled in, ~/ expanded, then split like a shell line (quotes and backslashes).
// ok false: an unclosed quote.
inline std::vector<std::string> Argv(const std::string &command, bool *ok = nullptr)
{
  std::string t;
  for(size_t i = 0; i < command.size();) {
    if(command.compare(i, 5, "{bin}") == 0) { t += Slashes(BinDir()); i += 5; }
    else if(command.compare(i, 6, "{home}") == 0) { t += Slashes(Home()); i += 6; }
    else if(command.compare(i, 6, "{data}") == 0) { t += Slashes(DataDir()); i += 6; }
    else t += command[i++];
  }
  std::vector<std::string> out;
  std::string cur;
  bool have = false, good = true;
  char q = 0;
  for(size_t i = 0; i < t.size(); i++) {
    char ch = t[i];
    if(q) {
      if(ch == q) q = 0;
      else if(ch == '\\' && q == '"' && i + 1 < t.size() && (t[i + 1] == '"' || t[i + 1] == '\\')) cur += t[++i];
      else cur += ch;
    }
    else if(ch == '"' || ch == '\'') { q = ch; have = true; }
    else if(ch == '\\' && i + 1 < t.size()) { cur += t[++i]; have = true; }
    else if(std::isspace((unsigned char)ch)) { if(have) { out.push_back(cur); cur.clear(); have = false; } }
    else { cur += ch; have = true; }
  }
  if(q) good = false;
  if(have) out.push_back(cur);
  for(std::string &a : out) if(a.rfind("~/", 0) == 0) a = Slashes(Home()) + a.substr(1);
  if(ok) *ok = good;
  return out;
}

// The program to run: as given when it has a folder in it (with .exe added on Windows when that is what is there),
// else from the PATH ("" when it is not there)
inline std::string ProgramPath(const std::string &prog)
{
  if(prog.find('/') != std::string::npos || prog.find('\\') != std::string::npos) {
    std::error_code ec;
    if(fs::exists(fs::u8path(prog), ec) && !fs::is_directory(fs::u8path(prog), ec)) return prog;
#ifdef _WIN32
    if(fs::exists(fs::u8path(prog + ".exe"), ec)) return prog + ".exe";
#endif
    return "";
  }
  return ott::platform::find_program(prog);
}

// Why the app cannot start ("" when it can)
inline std::string Problem(const App &a)
{
  bool ok = true;
  std::vector<std::string> argv = Argv(a.command, &ok);
  if(!ok) return "the command has a quote that is not closed";
  if(argv.empty()) return "no command";
  const std::string &prog = argv[0];
  if(!ProgramPath(prog).empty()) return "";
  if(prog.find('/') != std::string::npos || prog.find('\\') != std::string::npos) return prog + " is not there";
  return prog + " is not on the PATH";
}

// Letters for a tile without a label: the first letters of the name's words (OTT, and, the... left out; a bracketed
// part as a lower case suffix), or the first three letters of a one word name
inline std::string ShortLabel(const std::string &name)
{
  static const std::set<std::string> SKIP = {"ott", "and", "the", "of", "in", "a"};
  std::string base = name, extra;
  size_t o = name.rfind('(');
  if(o != std::string::npos && name.find(')', o) != std::string::npos && Trim(name.substr(name.find(')', o) + 1)).empty()) {
    extra = name.substr(o + 1, name.find(')', o) - o - 1);
    base = Trim(name.substr(0, o));
  }
  std::vector<std::string> all, words;
  std::string w;
  for(char ch : base + " ") {
    if(std::isalnum((unsigned char)ch)) w += ch;
    else if(!w.empty()) { all.push_back(w); w.clear(); }
  }
  for(const std::string &x : all) {
    std::string l = x;
    for(char &ch : l) ch = (char)std::tolower((unsigned char)ch);
    if(!SKIP.count(l)) words.push_back(x);
  }
  if(words.empty()) words = all;
  if(words.empty()) words.push_back("?");
  std::string t;
  if(words.size() == 1) t = words[0].substr(0, 3);
  else for(size_t i = 0; i < words.size() && i < 4; i++) t += words[i][0];
  for(char &ch : t) ch = (char)std::toupper((unsigned char)ch);
  if(!extra.empty()) {
    std::string e = extra.substr(0, 2);
    for(char &ch : e) ch = (char)std::tolower((unsigned char)ch);
    t += "." + e;
  }
  return t;
}

inline std::string TileLabel(const App &a, const std::map<std::string, std::string> &example_labels)
{
  if(!a.label.empty()) return a.label;
  auto it = example_labels.find(a.name);
  return it != example_labels.end() ? it->second : ShortLabel(a.name);
}

// The name on a tile: without a leading "OTT " (the window is the OTT apps; the hover shows the whole name)
inline std::string TileName(const std::string &name)
{
  if(name.size() > 4 && name.compare(0, 4, "OTT ") == 0) return name.substr(4);
  return name;
}

// The apps grouped by group, the groups and the apps in each in the file's order
inline std::vector<App> TileOrder(const std::vector<App> &apps)
{
  std::vector<std::string> groups;
  for(const App &a : apps) if(std::find(groups.begin(), groups.end(), a.group) == groups.end()) groups.push_back(a.group);
  std::vector<App> out;
  for(const std::string &g : groups) for(const App &a : apps) if(a.group == g) out.push_back(a);
  return out;
}

inline std::string SafeName(const App &a)
{
  std::string safe;
  for(char ch : a.name) safe += (std::isalnum((unsigned char)ch) || ch == '_' || ch == '.' || ch == '-') ? ch : '_';
  while(!safe.empty() && safe.front() == '_') safe.erase(0, 1);
  while(!safe.empty() && safe.back() == '_') safe.pop_back();
  std::string out;           // runs of _ as one
  for(char ch : safe) if(!(ch == '_' && !out.empty() && out.back() == '_')) out += ch;
  return out.empty() ? "app" : out;
}

inline std::string LogFile(const App &a) { return (fs::u8path(LogDir()) / (SafeName(a) + ".log")).u8string(); }
inline std::string PidFile(const App &a) { return (fs::u8path(LogDir()) / (SafeName(a) + ".pid")).u8string(); }

// The pids the launcher started for the app that still run (the pid file, one per line, pruned as they end)
inline std::vector<long> RunningPids(const App &a)
{
  std::vector<long> out;
  std::string text;
  if(!ReadText(PidFile(a), text)) return out;
  std::istringstream in(text);
  long pid = 0;
  while(in >> pid) if(pid > 0 && ott::platform::process_alive(pid)) out.push_back(pid);
  return out;
}

inline bool IsRunning(const App &a) { return !RunningPids(a).empty(); }

// Starts the app detached from the launcher (its own session, output to its log file), and keeps its pid in the
// app's pid file. Returns the pid, or -1 with why in err.
inline long Launch(const App &a, std::string &err, bool track = true)
{
  std::string why = Problem(a);
  if(!why.empty()) { err = why; return -1; }
  std::vector<std::string> argv = Argv(a.command);
  argv[0] = ProgramPath(argv[0]);
  std::error_code ec;
  fs::create_directories(fs::u8path(LogDir()), ec);
  std::string log = LogFile(a);
  {
    std::ofstream f(fs::u8path(log), std::ios::app);
    char ts[32];
    time_t now = time(nullptr);
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    std::string line;
    for(const std::string &x : argv) line += (line.empty() ? "" : " ") + x;
    f << "\n--- " << ts << " " << line << "\n";
  }
  long pid = -1;
  if(!ott::platform::spawn_detached(argv, log, &pid, &err)) return -1;
  if(track) {
    std::string pids;
    for(long p : RunningPids(a)) pids += std::to_string(p) + "\n";
    WriteAtomic(PidFile(a), pids + std::to_string(pid) + "\n");
  }
  return pid;
}

} // namespace ottlaunch

#endif // __OTT_LAUNCHER_CONFIG_HPP__
