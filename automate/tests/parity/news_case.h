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
// OSA's news items parity case: made-up headlines that set off each of OSA's rating rules (buyouts, FDA, offerings,
// bankruptcy, beats, guidance cuts, upgrades, contracts, law firm ads, roundups naming two companies, ...), with
// HTML entities, odd spaces and Unicode quotes, the times as the APIs give them (ISO with and without a zone, RFC
// 2822, Unix seconds and milliseconds, naive US Eastern across both daylight saving changes). news_case_run() runs
// osa_prod's news_items.h on them: make_item (the cleaned title, the id, the tags, the rating, its rule and
// confidence), subjects, rate_for and set_symbol_ratings with made-up company names, merge, and the text and time
// helpers. One line a result, the items as OSA's store writes them (dumps_item).
// make_companies: the build's company names (osa_prod: a facts.json in a temp folder; OTT: Companies::add).
// Compiled twice: against osa_prod cpp/osa_managers (news_gen.cpp -> fixtures/news.tsv) and against OTT's copy
// (cpp/ott_scans/osa_news, test_scans).
// ----------------------------------------------------------- //
#ifndef OTT_PARITY_NEWS_CASE_H
#define OTT_PARITY_NEWS_CASE_H

#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "news_items.h"

namespace parity {

namespace news_case {

struct Head {
  const char *title;
  const char *syms;      // comma separated
  const char *summary;
  const char *kind;
};

inline std::vector<std::string> split(const std::string &s) {
  std::vector<std::string> out;
  std::size_t p = 0;
  while(p <= s.size()) {
    std::size_t q = s.find(',', p);
    if(q == std::string::npos) q = s.size();
    if(q > p) out.push_back(s.substr(p, q - p));
    p = q + 1;
  }
  return out;
}

inline const std::vector<Head> &heads() {
  static const std::vector<Head> h = {
      {"Acme Robotics to be Acquired by Zenith Industries for $12.50 per Share in Cash", "ACME,ZNTH", "", "news"},
      {"Biolumen Receives FDA Approval for BLX-101 in Rare Liver Disease", "BLMN", "The FDA approved the drug.", "news"},
      {"Biolumen Announces Pricing of $40 Million Underwritten Public Offering", "BLMN", "", "press release"},
      {"Corvex Files for Chapter 11 Bankruptcy Protection", "CRVX", "", "news"},
      {"Delta Grid Reports Record Q3 Revenue, Beats Estimates and Raises Full-Year Guidance", "DGRD", "", "news"},
      {"Delta Grid Misses Q3 Estimates, Cuts Full-Year Guidance", "DGRD", "", "news"},
      {"Analyst Raises Acme Robotics Price Target to $15", "ACME", "", "analyst"},
      {"Echo Pharma Downgraded to Sell at Big Bank", "ECHO", "", "analyst"},
      {"Echo Pharma Upgraded to Buy at Big Bank, Price Target $30", "ECHO", "", "analyst"},
      {"Fluxion Wins $200 Million Contract with U.S. Army", "FLXN", "", "news"},
      {"Fluxion Announces $100 Million Share Repurchase Program", "FLXN", "", "news"},
      {"Fluxion Regains Compliance with Nasdaq Minimum Bid Price Requirement", "FLXN", "", "news"},
      {"Gamma Bio Receives Nasdaq Deficiency Notice", "GMMA", "", "filing"},
      {"Gamma Bio Receives Complete Response Letter from FDA", "GMMA", "", "news"},
      {"Gamma Bio Phase 3 Trial Fails to Meet Primary Endpoint", "GMMA", "", "news"},
      {"Gamma Bio Announces Positive Topline Phase 3 Results", "GMMA", "", "news"},
      {"Helix Shares Soar After Partnership with MegaSoft", "HLX,MSFT", "", "news"},
      {"Helix Stock Plunges After CEO Resigns", "HLX", "", "news"},
      {"Investors Who Lost Money in Helix Should Contact Law Firm &amp; Partners Before Deadline", "HLX", "", "news"},
      {"Indigo Mining Charged by the SEC With Fraud", "INDM", "", "news"},
      {"Indigo Mining Auditor Resigns", "INDM", "", "filing"},
      {"Indigo Mining Announces 1-for-20 Reverse Stock Split", "INDM", "", "news"},
      {"Stockholders Approve the 1-for-20 Reverse Stock Split of Indigo Mining", "INDM", "", "news"},
      {"Jupiter Energy Announces At-The-Market Offering Program", "JPTR", "", "news"},
      {"Jupiter Energy Ends Merger Talks with Orbit Power", "JPTR,ORBP", "", "news"},
      {"Kappa Labs Short Squeeze Sends Shares Higher", "KPPA", "", "news"},
      {"Kappa Labs Added to S&P SmallCap 600", "KPPA", "", "news"},
      {"Kappa Labs Restates Previously Issued Financial Statements", "KPPA", "", "filing"},
      {"Kappa Labs Delays Annual Report on Form 10-K", "KPPA", "", "filing"},
      {"Lumen Auto Unveils New EV Platform", "LMAU", "", "news"},
      {"Top Stocks Today: Acme Robotics Soars, Delta Grid Falls", "ACME,DGRD", "Acme Robotics soars 40% on the buyout news.", "news"},
      {"Mira Health Receives FDA Breakthrough Therapy Designation", "MIRA", "", "news"},
      {"Mira Health Subpoenaed in Federal Probe", "MIRA", "", "news"},
      {"Nova Chips to Increase Authorized Share Capital", "NOVA", "", "filing"},
      {"Nova Chips \xe2\x80\x9cQuietly\xe2\x80\x9d   Ships  Record Units\xc2\xa0 &#39;Ahead&#39; of Schedule", "NOVA", "", "news"},
      {"Trading Halt: Omega Ventures", "OMGV", "", "halt"},
      {"Market Wrap: Stocks Mixed as Investors Await Fed", "SPY", "", "news"},
      {"<b>Pi Systems</b> Announces Special Dividend of $1.00", "PISY", "", "news"},
      {"", "PISY", "", "news"},
      {"Pi Systems Announces Something", "", "", "news"},
  };
  return h;
}

inline const std::map<std::string, std::string> &companies() {
  static const std::map<std::string, std::string> c = {
      {"ACME", "Acme Robotics Inc."}, {"ZNTH", "Zenith Industries Corp"}, {"BLMN", "Biolumen Therapeutics, Inc."},
      {"CRVX", "Corvex Holdings"}, {"DGRD", "Delta Grid Corp"}, {"ECHO", "Echo Pharma Ltd"}, {"FLXN", "Fluxion Inc"},
      {"GMMA", "Gamma Bio Inc"}, {"HLX", "Helix Corp"}, {"MSFT", "MegaSoft Corporation"}, {"INDM", "Indigo Mining Co"},
      {"JPTR", "Jupiter Energy Inc"}, {"ORBP", "Orbit Power Ltd"}, {"KPPA", "Kappa Labs Inc"}, {"LMAU", "Lumen Auto"},
      {"MIRA", "Mira Health Inc"}, {"NOVA", "Nova Chips Corp"}, {"OMGV", "Omega Ventures"}, {"PISY", "Pi Systems Inc"}};
  return c;
}

inline std::string run(const std::function<osan::Companies(const std::map<std::string, std::string> &)> &make_companies) {
  std::string out;
  auto line = [&](const std::string &tag, const std::string &v) { out += tag + "\t" + v + "\n"; };
  const double fetched = 1796747400.25;   // 2026-12-08 16:30:00.25 UTC
  osan::set_fake_now(fetched);
  osan::Companies co = make_companies(companies());
  const osan::When whens[] = {osan::When::of_text("2026-12-08T14:31:07Z"), osan::When::of_text("2026-12-08 09:31:07"),
                              osan::When::of_text("Tue, 08 Dec 2026 14:31:07 GMT"), osan::When::of_number(1796740267),
                              osan::When::of_number(1796740267123.0), osan::When::of_text("2026-12-08T09:31:07-05:00")};
  std::vector<osan::ojson> items;
  int n = 0;
  for(const Head &h : heads()) {
    const osan::When &w = whens[n++ % 6];
    auto it = osan::make_item(n % 2 ? "yahoo_news" : "finnhub", h.title, w, split(h.syms), "https://example.com/n/" + std::to_string(n),
                              h.summary, n % 3 ? "Wire One" : "Wire Two", h.kind, nullptr, fetched);
    if(!it) {
      line("item\t" + std::to_string(n), "null");
      continue;
    }
    osan::ojson subs = osan::subjects(*it, co);
    osan::set_symbol_ratings(*it, co);
    line("item\t" + std::to_string(n), osan::dumps_item(*it));
    line("subjects\t" + std::to_string(n), subs.dump());
    for(const auto &s : split(h.syms)) {
      osan::RateFor rf = osan::rate_for(*it, s, co.company(s));
      line("rate_for\t" + std::to_string(n) + "\t" + s, rf.rating + "|" + rf.rule + "|" + rf.conf.dump());
    }
    line("hits\t" + std::to_string(n), osan::ojson(osan::rating_rule_hits(std::string(h.title) + " " + h.summary)).dump());
    items.push_back(*it);
  }
  // the same story from a second API, a second symbol and tag: merged
  auto a = osan::make_item("finnhub", "Acme Robotics to be Acquired by Zenith Industries for $12.50 per Share in Cash",
                           osan::When::of_text("2026-12-08T14:31:07Z"), {"ACME"}, "https://example.com/a", "", "Wire Three",
                           "news", nullptr, fetched + 60);
  if(a && !items.empty()) {
    auto m = osan::merge(items[0], *a);
    line("merge", osan::dumps_item(m.first) + "\t" + (m.second ? "changed" : "same"));
    auto again = osan::merge(m.first, *a);
    line("merge_again", again.second ? "changed" : "same");
  }
  // the helpers
  for(const char *t : {"  Hello&nbsp;World &amp; Co \xe2\x80\x94 ok  ", "A&B&#x27;s \t\n  x", "\xc3\x89" "cole &eacute;t&eacute;"})
    line("clean", osan::clean_text(t) + "|" + osan::clean_text(t, 8) + "|" + osan::normalize_title(t));
  for(const char *t : {"Acme beats, raises guidance; FDA nod", "halted pending news", "files 8-K item 1.03"})
    line("tag", osan::ojson(osan::tag(t)).dump());
  line("symbols", osan::ojson(osan::clean_symbols({"acme", "BRK.B", "$TSLA", "TOOLONGSYM", "", "spy", "SPY"})).dump());
  for(double ts : {1772953199.0, 1772953200.0, 1772960400.0, 1793512799.0, 1793512800.0, 1793516400.0, 1796747400.5,
                   1167609600.0, 1143961200.0, 1162101600.0})
    line("time\t" + std::to_string(static_cast<long long>(ts)), osan::iso(ts) + "|" + osan::et_day(ts) + "|" +
                                                                    osan::utc_strftime(ts, "%a %d %b %Y %H:%M:%S %j %w"));
  for(const char *t : {"2026-03-08 01:30:00", "2026-03-08 02:30:00", "2026-03-08 03:30:00", "2026-11-01 01:30:00",
                       "2026-11-01 02:30:00", "2026-12-08", "2026-12-08T09:30:00.123456Z", "08 Dec 2026 09:30:00 -0500",
                       "garbage", ""}) {
    auto v = osan::parse_time(osan::When::of_text(t));
    char b[64];
    if(v) std::snprintf(b, sizeof b, "%.6f", *v);
    line(std::string("parse\t") + t, v ? b : "none");
  }
  for(const char *t : {"2026-12-08T14:31:07Z", "2026-12-08T14:31:07.5+00:00", "bad"}) {
    auto v = osan::parse_iso(t);
    char b[64];
    if(v) std::snprintf(b, sizeof b, "%.6f", *v);
    line(std::string("parse_iso\t") + t, v ? b : "none");
  }
  line("id", osan::item_id("Acme Robotics to be Acquired", 1796740267) + "|" + osan::item_id("", 0) + "|" +
                 osan::item_id("\xc3\x89" "cole", 1772953200));
  osan::set_fake_now(0);
  return out;
}

}  // namespace news_case

inline std::string news_case_run(const std::function<osan::Companies(const std::map<std::string, std::string> &)> &make_companies) {
  return news_case::run(make_companies);
}

}  // namespace parity

#endif  // OTT_PARITY_NEWS_CASE_H
