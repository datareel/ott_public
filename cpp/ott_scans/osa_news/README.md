# osa_news

OSA's news item and rating code, copied from osa_prod cpp/osa_managers at 9e0331a. OTT's ../news_run.h runs it on
OTT's headlines (`ott news`); test_scans checks it against osa_prod's own build byte for byte
(automate/tests/parity/news_case.h).

| | |
|---|---|
| Status | being built (phase 2) |
| Language | C++17 |
| Builds | the `ott_news` library (with ../news_run.cpp), on PCRE2 (8 bit: Linux the system's libpcre2-8, Windows built from source, see cpp/CMakeLists.txt) |
| Development version | osa_prod cpp/osa_managers (the C++ port of osa_public's python/osa_news items.py, rating.py, subject.py) |

## Files

| File | What it is for |
|---|---|
| news_items.h | the news item: text cleaning (html.unescape, the white space rules), times (parse_time, iso, the US Eastern day), the item id, the catalyst tags, the six ratings (explode, up_lot, up_little, down_little, down_lot, dumped) with the rule and its confidence, merge, make_item, subjects, rate_for, set_symbol_ratings, the Python re semantics on PCRE2 (stand-in: Companies::add(), OTT's company names) |
| news_items.cpp | the code (stand-in: the clock, US Eastern time, utc_strftime, the item id's SHA-1 and the files without the C library's time zone, POSIX calls or OpenSSL; the company names from OTT, not OSA's facts cache, Finviz tables and SEC file; see its header) |
| news_tables.h | the generated tables: HTML5 entities, Unicode case and space tables, the tag, kind, time and rating patterns (38 rating rules), company suffixes (unchanged) |

## Notes

Not copied: the news store and its database (news_store, osa_news_db), the news APIs and the manager that polls them
(news_apis, news_http, news_feed, news_email, news_manager: OTT reads headlines through its own sources, ott_data),
the hot list worker, its instant check, wakes and runner detector (osa_news_hot: `ott news --hot` applies the hot
list test, the check is manual), the rating calibration and the news learning (osa_news_learn).
