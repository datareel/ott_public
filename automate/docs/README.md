# docs

The documentation tools (PLAN.md phase 8): one Markdown source (docs/manual/) builds the manual bundled with every
package (docs/html/, `ott docs`) and the same pages on ocacore.com/tools/docs/ (the websites repo). The examples in
docs/examples/ run here, and their real output goes on the pages.

| | |
|---|---|
| Status | being built (phase 8) |
| Language | Python 3 (the `markdown` module, python3-markdown), sh, PowerShell |
| Runs from | by hand after a docs change; the suite (ctest test_docs) |
| Reads | docs/manual/, docs/examples/, docs/images/ |
| Writes | docs/html/, docs/examples/output/; with --site, the websites repo's tools/ocacore/pages/tools_docs/ and datareel/ocacore/{css,js,images/ott_docs}/ |

## Files

| File | What it is for |
|---|---|
| build_docs.py | builds the pages: docs/html/ (default), the website pages (`--site REPO`), or checks docs/html/ is current (`--check`) |
| run_examples.sh | runs docs/examples/NN-*.sh, each in a scratch data folder; `--write` saves the output the pages show, `--compare` fails when it changed |
| run_examples.ps1 | runs the PowerShell twins (docs/examples/NN-*.ps1) on Windows, each in a scratch data folder |
| build_llms.py | writes llms-full.txt (AGENTS.md and the docs/ai guides in one file) and checks the agent files' links; `--check` for the suite |
| check_docs.sh | the docs check (ctest test_docs): `ott docs` finds the manual, docs/html/ current, the command reference covers every command and option, every example runs and matches, no trademark wording |

## Directories

| Directory | What it is for |
|---|---|
| assets/ | the pages' stylesheets, scripts and logo (it has its own README.md) |

## Build and test

    python3 automate/docs/build_docs.py                          # docs/html/
    sh automate/docs/run_examples.sh cpp/bin/ott --write         # every example's output, then build again
    automate/docs/check_docs.sh cpp/bin/ott                      # what the suite checks
    python3 automate/docs/build_docs.py --site ~/git/websites && python3 ~/git/websites/tools/ocacore/build_site.py

## Notes

A page is docs/manual/NN-slug.md with a front matter block (title, description, group); NN orders the pages and the
group names the side menu's section. The extras ({{example}}, {{shot}}, Linux / Windows tabs, callouts) are listed at
the top of build_docs.py. The pages make no network request: no web fonts, no outside scripts (the website adds its
own fonts). No trademark wording anywhere (none is claimed for OTT, OCACORE or DataReel).
