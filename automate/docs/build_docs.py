#!/usr/bin/env python3
# Copyright (c) 2022-2026 DataReel Software Development
# SPDX-License-Identifier: GPL-3.0-or-later
# Licensed under the GNU GPL v3 or later with the additional terms in
# NOTICE. Not financial advice: for data analysis only.
"""Build OTT's documentation from docs/manual/*.md (PLAN.md phase 8).

    python3 automate/docs/build_docs.py                 the bundled HTML set -> docs/html/ (installed with every package)
    python3 automate/docs/build_docs.py --site REPO     the web set -> REPO/tools/ocacore/pages/tools_docs/ (the websites
                                                        repo; build_site.py wraps them in the ocacore.com layout under
                                                        /tools/docs/)
    python3 automate/docs/build_docs.py --check         docs/html/ is up to date with the sources (the suite)

One source, two outputs: a page is Markdown with a front matter block (title, description). The extras:
    {{example NAME}}            docs/examples/NAME.sh and NAME.ps1 in Linux / Windows tabs, then the real output
                                (docs/examples/output/NAME.txt, written by automate/docs/run_examples.sh)
    {{shot NAME|caption}}       a window screenshot, docs/images/NAME.png
    ```linux / ```windows       two fences in a row: one block in Linux / Windows tabs
    ```console                  a terminal panel (a command and what it printed)
    > **Warning:** / **Note:**  a callout
Every page gets the sticky contents, the breadcrumbs, the next / previous links, the copy buttons and the search
(an index of every page's headings and text, searched in the browser).
"""
import argparse
import html
import json
import os
import re
import shutil
import sys

import markdown

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MANUAL = os.path.join(REPO, "docs", "manual")
EXAMPLES = os.path.join(REPO, "docs", "examples")
IMAGES = os.path.join(REPO, "docs", "images")
ASSETS = os.path.join(HERE, "assets")
BUNDLE = os.path.join(REPO, "docs", "html")
SITE_DOCS_URL = "https://ocacore.com/tools/docs/"


def version():
    try:
        return open(os.path.join(REPO, "version.txt"), encoding="utf-8").read().strip()
    except OSError:
        return ""


def read_pages():
    pages = []
    for name in sorted(os.listdir(MANUAL)):
        if not name.endswith(".md") or name == "README.md":
            continue
        text = open(os.path.join(MANUAL, name), encoding="utf-8").read()
        m = re.match(r"---\n(.*?)\n---\n", text, re.S)
        if not m:
            sys.exit(f"{name}: no front matter block")
        meta = {}
        for line in m.group(1).splitlines():
            k, _, v = line.partition(":")
            meta[k.strip()] = v.strip()
        for k in ("title", "description", "group"):
            if k not in meta:
                sys.exit(f"{name}: front matter needs {k}")
        slug = re.sub(r"^\d+-", "", name[:-3])
        pages.append({"file": name, "slug": slug, "meta": meta, "src": text[m.end():]})
    return pages


# ---- the extras, turned into HTML before Markdown (each kept whole by a placeholder) ----

class Stash:
    def __init__(self):
        self.parts = []

    def put(self, h):
        self.parts.append(h)
        return f"\n\nOTTSTASH{len(self.parts) - 1}X\n\n"

    def restore(self, text):
        for i, h in enumerate(self.parts):
            text = text.replace(f"<p>OTTSTASH{i}X</p>", h).replace(f"OTTSTASH{i}X", h)
        return text


def copy_btn():
    return '<button class="copy" type="button" aria-label="Copy" title="Copy">Copy</button>'


def code_block(code, lang, cls=""):
    return (f'<div class="code {cls}"><div class="code-bar"><span>{html.escape(lang)}</span>{copy_btn()}</div>'
            f'<pre><code>{html.escape(code.rstrip())}</code></pre></div>')


def terminal(code, title="terminal"):
    return (f'<div class="term"><div class="term-bar"><i></i><i></i><i></i><span>{html.escape(title)}</span>{copy_btn()}</div>'
            f'<pre><code>{html.escape(code.rstrip())}</code></pre></div>')


TAB_N = [0]


def tabs(linux, windows, linux_lang="bash", windows_lang="powershell"):
    TAB_N[0] += 1
    n = TAB_N[0]
    return (f'<div class="tabs" data-tabs="os">'
            f'<div class="tab-row" role="tablist">'
            f'<button role="tab" type="button" class="on" data-os="linux" aria-selected="true" id="t{n}l">Linux</button>'
            f'<button role="tab" type="button" data-os="windows" aria-selected="false" id="t{n}w">Windows</button></div>'
            f'<div class="tab-pane on" data-os="linux" role="tabpanel" aria-labelledby="t{n}l">{code_block(linux, linux_lang)}</div>'
            f'<div class="tab-pane" data-os="windows" role="tabpanel" aria-labelledby="t{n}w">{code_block(windows, windows_lang)}</div></div>')


def example(name):
    sh = os.path.join(EXAMPLES, name + ".sh")
    ps = os.path.join(EXAMPLES, name + ".ps1")
    out = os.path.join(EXAMPLES, "output", name + ".txt")
    for p in (sh, ps, out):
        if not os.path.exists(p):
            sys.exit(f"example {name}: missing {os.path.relpath(p, REPO)} (automate/docs/run_examples.sh writes the output)")

    def body(path):
        lines = open(path, encoding="utf-8").read().splitlines()
        # drop the license header and the scratch folder setup: everything up to the "# ----" line
        for i, l in enumerate(lines):
            if l.startswith("# ----"):
                lines = lines[i + 1:]
                break
        return "\n".join(lines).strip()

    return (f'<div class="example"><div class="example-head"><span class="badge">Example</span> '
            f'<code>docs/examples/{html.escape(name)}.sh</code> / <code>.ps1</code></div>'
            + tabs(body(sh), body(ps))
            + terminal(open(out, encoding="utf-8").read(), "output (run in a scratch data folder)") + "</div>")


def shot(name, caption, img_root):
    if not os.path.exists(os.path.join(IMAGES, name + ".png")):
        sys.exit(f"shot {name}: missing docs/images/{name}.png")
    return (f'<figure class="shot"><img src="{img_root}{html.escape(name)}.png" alt="{html.escape(caption)}" loading="lazy">'
            f'<figcaption>{html.escape(caption)}</figcaption></figure>')


FENCE = re.compile(r"^```([\w+-]*)[^\n]*\n(.*?)^```[ \t]*$", re.S | re.M)


def pre(src, st, img_root):
    # linux + windows fences next to each other: tabs
    src = re.sub(r"^```linux(?:[ \t]+(\w+))?[^\n]*\n(.*?)^```[ \t]*\n+```windows(?:[ \t]+(\w+))?[^\n]*\n(.*?)^```[ \t]*$",
                 lambda m: st.put(tabs(m.group(2), m.group(4), m.group(1) or "bash", m.group(3) or "powershell")),
                 src, flags=re.S | re.M)

    def fence(m):
        lang, code = m.group(1), m.group(2)
        if lang == "console":
            return st.put(terminal(code))
        return st.put(code_block(code, lang or "text"))
    src = FENCE.sub(fence, src)
    src = re.sub(r"\{\{example ([\w.-]+)\}\}", lambda m: st.put(example(m.group(1))), src)
    src = re.sub(r"\{\{shot ([\w.-]+)\|([^}]*)\}\}", lambda m: st.put(shot(m.group(1), m.group(2), img_root)), src)
    return src


def callouts(h):
    def one(m):
        inner = m.group(1)
        kind = "warn" if re.search(r"<strong>(Warning|Live|Caution)", inner) else "note"
        return f'<aside class="callout {kind}" role="note">{inner}</aside>'
    return re.sub(r"<blockquote>(.*?)</blockquote>", one, h, flags=re.S)


def render(page, img_root):
    st = Stash()
    src = pre(page["src"], st, img_root)
    md = markdown.Markdown(extensions=["tables", "toc", "sane_lists", "attr_list"],
                           extension_configs={"toc": {"toc_depth": "2-3", "permalink": "#", "permalink_class": "anchor"}})
    h = md.convert(src)
    # a table cell's code span writes a pipe as \| (so the table keeps its columns): show it as a plain |
    h = re.sub(r"<code>(.*?)</code>", lambda m: "<code>" + m.group(1).replace("\\|", "|") + "</code>", h, flags=re.S)
    h = st.restore(h)
    h = callouts(h)
    h = h.replace("<table>", '<div class="table-wrap"><table>').replace("</table>", "</table></div>")
    toc = md.toc_tokens
    return h, toc


def toc_html(tokens):
    if not tokens:
        return ""
    out = ["<ul>"]
    for t in tokens:
        for h2 in ([t] if t["level"] == 2 else t.get("children", [])):
            out.append(f'<li><a href="#{h2["id"]}">{html.escape(html.unescape(h2["name"]))}</a>')
            kids = [k for k in h2.get("children", []) if k["level"] == 3]
            if kids:
                out.append("<ul>" + "".join(f'<li><a href="#{k["id"]}">{html.escape(html.unescape(k["name"]))}</a></li>' for k in kids) + "</ul>")
            out.append("</li>")
    out.append("</ul>")
    return "".join(out)


def text_of(h):
    t = re.sub(r"<(script|style)[^>]*>.*?</\1>", " ", h, flags=re.S)
    t = re.sub(r"<[^>]+>", " ", t)
    return re.sub(r"\s+", " ", html.unescape(t)).strip()


def page_body(pages, i, h, toc, link):
    p = pages[i]
    m = p["meta"]
    prev_p = pages[i - 1] if i > 0 else None
    next_p = pages[i + 1] if i + 1 < len(pages) else None
    groups = []
    for q in pages:
        if q["meta"]["group"] not in groups:
            groups.append(q["meta"]["group"])
    side = ['<nav class="docs-nav" aria-label="Documentation">',
            '<div class="docs-search"><input type="search" id="docs-q" placeholder="Search the docs  ( / )" '
            'aria-label="Search the docs" autocomplete="off"><div id="docs-hits" class="docs-hits" hidden></div></div>']
    for g in groups:
        side.append(f'<div class="nav-group"><div class="nav-title">{html.escape(g)}</div><ul>')
        for j, q in enumerate(pages):
            if q["meta"]["group"] != g:
                continue
            on = ' class="on" aria-current="page"' if j == i else ""
            side.append(f'<li><a href="{link(q)}"{on}>{html.escape(q["meta"]["title"])}</a></li>')
        side.append("</ul></div>")
    side.append("</nav>")
    crumbs = (f'<nav class="crumbs" aria-label="Breadcrumbs"><a href="{link(pages[0])}">OTT docs</a><span>/</span>'
              f'<span>{html.escape(m["group"])}</span><span>/</span><span aria-current="page">{html.escape(m["title"])}</span></nav>')
    pn = ['<nav class="prevnext" aria-label="Previous and next">']
    pn.append(f'<a class="prev" href="{link(prev_p)}"><small>Previous</small>{html.escape(prev_p["meta"]["title"])}</a>' if prev_p else "<span></span>")
    pn.append(f'<a class="next" href="{link(next_p)}"><small>Next</small>{html.escape(next_p["meta"]["title"])}</a>' if next_p else "<span></span>")
    pn.append("</nav>")
    on_page = f'<aside class="docs-toc" aria-label="On this page"><div class="nav-title">On this page</div>{toc_html(toc)}</aside>' if toc else ""
    return (f'<section class="docs wrap">'
            f'<button class="docs-menu" type="button" aria-expanded="false" aria-controls="docs-side">Docs menu</button>'
            f'<div class="docs-grid"><div id="docs-side" class="docs-side">{"".join(side)}</div>'
            f'<article class="docs-main">{crumbs}<h1 class="docs-h1">{html.escape(m["title"])}</h1>'
            f'<p class="docs-lede">{html.escape(m["description"])}</p>{h}{"".join(pn)}</article>{on_page}</div></section>')


BUNDLE_LAYOUT = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} - OTT docs</title>
<meta name="description" content="{description}">
<meta name="theme-color" content="#04060d">
<link rel="stylesheet" href="assets/ocacore.css">
<link rel="stylesheet" href="assets/docs.css">
</head>
<body class="p-ott docs-page">
<a class="skip" href="#main">Skip to the content</a>
<div class="bg-grid" aria-hidden="true"></div>
<div class="bg-glow" aria-hidden="true"></div>
<canvas id="net" aria-hidden="true"></canvas>
<header class="site-header">
  <nav class="wrap nav" aria-label="Main">
    <a class="brand" href="index.html" aria-label="OTT docs home">
      <img src="assets/ocacore_mark.svg" alt="" width="34" height="34">
      <span>OTT<b>DOCS</b></span>
    </a>
    <ul class="menu"><li><a href="index.html" class="active">Docs</a></li><li><a href="https://ocacore.com/tools/">ocacore.com/tools</a></li></ul>
  </nav>
</header>
<main id="main">
{body}
</main>
<footer><div class="wrap"><div class="disclaimer"><b>Not financial advice.</b> OTT is software for data analysis and
education. Trading carries risk of loss; paper trade first and do your own research. GPL-3.0-or-later with the
additional terms in NOTICE.</div><div class="foot-bottom" style="margin-top:18px"><span>&copy; 2026 DataReel Software
Development</span><span>OTT {version}</span></div></div></footer>
<script src="assets/ocacore.js"></script>
<script src="assets/search_index.js"></script>
<script src="assets/docs.js"></script>
</body>
</html>
"""


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    old = open(path, encoding="utf-8").read() if os.path.exists(path) else None
    if old != text:
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        return True
    return False


def build_all(pages, img_root, link):
    TAB_N[0] = 0
    out = []
    index = []
    rendered = [render(p, img_root) for p in pages]
    for i, p in enumerate(pages):
        h, toc = rendered[i]
        body = page_body(pages, i, h, toc, link)
        heads = re.findall(r'<h[23][^>]*id="([^"]+)"[^>]*>(.*?)</h[23]>', h, re.S)
        index.append({"u": link(p), "t": p["meta"]["title"], "g": p["meta"]["group"], "d": p["meta"]["description"],
                      "h": [[i_, text_of(t).rstrip("#").strip()] for i_, t in heads], "x": text_of(h)[:6000]})
        out.append((p, body))
    return out, index


def bundle(check):
    pages = read_pages()
    built, index = build_all(pages, "images/", lambda q: ("index" if q["slug"] == "index" else q["slug"]) + ".html")
    files = {}
    for p, body in built:
        name = ("index" if p["slug"] == "index" else p["slug"]) + ".html"
        files[name] = BUNDLE_LAYOUT.format(title=html.escape(p["meta"]["title"]), description=html.escape(p["meta"]["description"]),
                                           body=body, version=html.escape(version()))
    files["assets/search_index.js"] = "window.OTT_DOCS_INDEX = " + json.dumps(index, separators=(",", ":"), ensure_ascii=False) + ";\n"
    for a in ("ocacore.css", "ocacore.js", "docs.css", "docs.js", "ocacore_mark.svg"):
        files["assets/" + a] = open(os.path.join(ASSETS, a), encoding="utf-8").read()
    stale = []
    for name, text in files.items():
        path = os.path.join(BUNDLE, name)
        if check:
            if not os.path.exists(path) or open(path, encoding="utf-8").read() != text:
                stale.append(name)
        else:
            write(path, text)
    imgs = sorted(f for f in os.listdir(IMAGES) if f.endswith(".png")) if os.path.isdir(IMAGES) else []
    for f in imgs:
        dst = os.path.join(BUNDLE, "images", f)
        src = os.path.join(IMAGES, f)
        if check:
            if not os.path.exists(dst) or open(dst, "rb").read() != open(src, "rb").read():
                stale.append("images/" + f)
        else:
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            shutil.copyfile(src, dst)
    known = set(files) | {"images/" + f for f in imgs}
    for root, _, fs in os.walk(BUNDLE):
        for f in fs:
            rel = os.path.relpath(os.path.join(root, f), BUNDLE).replace(os.sep, "/")
            if rel not in known:
                if check:
                    stale.append(rel + " (not from a source)")
                else:
                    os.remove(os.path.join(root, f))
    if check:
        if stale:
            print("docs/html is out of date (python3 automate/docs/build_docs.py): " + ", ".join(stale[:10]))
            return 1
        print(f"ok   docs/html matches docs/manual ({len(pages)} pages)")
        return 0
    print(f"docs/html: {len(pages)} pages, {len(imgs)} screenshots")
    return 0


SITE_HEAD = """<!--
title: {title} - OTT docs
description: {description}
out: tools/docs/{out}
nav: ott
scripts: docs_search_index.js, docs.js
styles: docs.css
-->
"""


def site(repo):
    pages = read_pages()
    built, index = build_all(pages, "../../images/ott_docs/", lambda q: "./" if q["slug"] == "index" else q["slug"] + ".html")
    pdir = os.path.join(repo, "tools", "ocacore", "pages", "tools_docs")
    if os.path.isdir(pdir):
        for f in os.listdir(pdir):
            os.remove(os.path.join(pdir, f))
    for p, body in built:
        out = "index.html" if p["slug"] == "index" else p["slug"] + ".html"
        write(os.path.join(pdir, p["slug"] + ".html"),
              SITE_HEAD.format(title=p["meta"]["title"], description=p["meta"]["description"], out=out) + body + "\n")
    site_root = os.path.join(repo, "datareel", "ocacore")
    write(os.path.join(site_root, "js", "docs_search_index.js"),
          "window.OTT_DOCS_INDEX = " + json.dumps(index, separators=(",", ":"), ensure_ascii=False) + ";\n")
    write(os.path.join(site_root, "js", "docs.js"), open(os.path.join(ASSETS, "docs.js"), encoding="utf-8").read())
    write(os.path.join(site_root, "css", "docs.css"), open(os.path.join(ASSETS, "docs.css"), encoding="utf-8").read())
    idir = os.path.join(site_root, "images", "ott_docs")
    os.makedirs(idir, exist_ok=True)
    for f in sorted(os.listdir(IMAGES)) if os.path.isdir(IMAGES) else []:
        if f.endswith(".png"):
            shutil.copyfile(os.path.join(IMAGES, f), os.path.join(idir, f))
    # for AI agents reading the site: an llms.txt of the manual's pages, and the agent guides in one file
    ddir = os.path.join(site_root, "tools", "docs")
    root_llms = open(os.path.join(REPO, "llms.txt"), encoding="utf-8").read()
    head = root_llms.split("\n## ", 1)[0].rstrip()
    lines = [head, "", "## Manual", ""]
    for p in pages:
        url = SITE_DOCS_URL + ("" if p["slug"] == "index" else p["slug"] + ".html")
        lines.append(f"- [{p['meta']['title']}]({url}): {p['meta']['description']}")
    lines += ["", "## Optional", "", f"- [llms-full.txt]({SITE_DOCS_URL}llms-full.txt): the agent rules and task guides "
              "(build, setup, data connections, brokers, tests, troubleshooting) in one file", ""]
    write(os.path.join(ddir, "llms.txt"), "\n".join(lines))
    shutil.copyfile(os.path.join(REPO, "llms-full.txt"), os.path.join(ddir, "llms-full.txt"))
    print(f"{pdir}: {len(pages)} pages (run tools/ocacore/build_site.py next)")
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--site", metavar="WEBSITES_REPO")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    if a.site:
        return site(a.site)
    return bundle(a.check)


if __name__ == "__main__":
    sys.exit(main())
