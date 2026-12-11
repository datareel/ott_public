# assets

The look of the manual: ocacore.com's stylesheet, script and logo, plus the docs' own layer. build_docs.py copies them
into docs/html/assets/ (the bundled manual); on the website the site's own copies are used and docs.css / docs.js
are written next to them.

| | |
|---|---|
| Status | being built (phase 8) |
| Language | CSS, JavaScript |

## Files

| File | What it is for |
|---|---|
| ocacore.css | ocacore.com's stylesheet (from the websites repo, datareel/ocacore/css), so the bundled manual matches the site |
| ocacore.js | ocacore.com's script: the menu, the background network, the reveals (no network requests) |
| ocacore_mark.svg | the ocacore logo mark |
| docs.css | the docs layer: the side menu, contents, search, code and terminal panels, tabs, callouts, examples, phone layout |
| docs.js | the docs behaviour: copy buttons, Linux / Windows tabs (remembered), the phone menu, the contents highlight, the search (press /) |
