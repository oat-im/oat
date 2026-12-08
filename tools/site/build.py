#!/usr/bin/env python3
"""Builds the documentation site from the markdown in docs/ into a directory
of static files, which .github/workflows/docs.yml publishes to GitHub Pages.

    pip install -r tools/site/requirements.txt
    python3 tools/site/build.py --out build/site
    python3 -m http.server -d build/site        # then open localhost:8000

What goes in is in tools/site/site.toml: the guides (a directory each, one
chapter per numbered .md file) and the pages that already exist in the
repository. The markdown is written to read well on GitHub too, so there is no
front matter: a page's title is its first heading, and links between pages are
ordinary relative links to .md files, which are rewritten here. A link to any
other file in the repository becomes a link to it on GitHub.

The chapter lists in docs/guide/README.md and in each guide's README.md are
generated, between the `<!-- chapters -->` and `<!-- /chapters -->` markers.
The build fails when one is out of date; --sync-index rewrites them. It also
fails on a link to a page, heading or file that does not exist.

The published site keeps a copy for every release: library.oat.im/latest/ is
the main branch and library.oat.im/v0.2.4/ is that release, for good. --version
says which of those a build is for. Every link inside a build is relative, so
it works from any folder; tools/site/archive.py puts the folders together.
"""
import argparse
import html
import json
import math
import os
import re
import shutil
import sys
import tomllib
from urllib.parse import urlsplit

from markdown_it import MarkdownIt
from pygments import lex
from pygments.lexers import get_lexer_by_name
from pygments.token import Token
from pygments.util import ClassNotFound

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
THEME = os.path.join(HERE, "theme")
esc = html.escape

errors = []


def fail(message):
    errors.append(message)


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


# One glyph per guide, drawn as lines on a 24 by 24 grid.
ICONS = {
    "sprout": '<circle cx="12" cy="12" r="8.5"/><path d="M10 8.2l6 3.8-6 3.8z"/>',
    "bulb": ('<circle cx="12" cy="12" r="8.5"/><path d="M12 3.5v17M3.5 12h17" opacity=".45"/>'
             '<path d="M12 12l4.6-4.6"/><circle cx="16.6" cy="7.4" r="1.4" fill="currentColor"/>'),
    "bricks": ('<rect x="3.5" y="3.5" width="7" height="7"/><rect x="13.5" y="3.5" width="7" height="7"/>'
               '<rect x="3.5" y="13.5" width="7" height="7"/>'
               '<rect x="13.5" y="13.5" width="7" height="7" fill="currentColor" fill-opacity=".35"/>'),
    "disk": ('<rect x="6.5" y="6.5" width="11" height="11"/>'
             '<path d="M9.5 3v3.5M14.5 3v3.5M9.5 17.5V21M14.5 17.5V21M3 9.5h3.5M3 14.5h3.5M17.5 9.5H21M17.5 14.5H21"/>'),
    "prompt": '<rect x="2.5" y="4.5" width="19" height="15"/><path d="M6.5 9.5l3 2.5-3 2.5M12.5 15h5"/>',
    "wave": '<path d="M2.5 12h19" opacity=".45"/><path d="M3 12q2.25-9 4.5 0t4.5 0 4.5 0 4.5 0"/>',
    "parcel": '<path d="M4.5 11v8.5h15V11"/><path d="M12 15.5V3.5M8 7.5l4-4 4 4"/>',
    "book": '<path d="M4.5 6.5h15M4.5 12h15M4.5 17.5h9"/>',
}


def icon(name, size=24, cls="px"):
    return f'<svg class="{cls}" width="{size}" height="{size}" viewBox="0 0 24 24" aria-hidden="true">{ICONS[name]}</svg>'


# ---------------------------------------------------------------------------
# Code
# ---------------------------------------------------------------------------

LANG_NAMES = {"cpp": "C++", "cmake": "CMake", "bash": "shell", "sh": "shell", "console": "terminal",
              "json": "JSON", "jsonc": "JSON", "powershell": "PowerShell", "toml": "TOML", "yaml": "YAML",
              "text": "text", "": "text"}
OAT_SCALARS = {"u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "usize", "isize"}


def parse_info(info):
    """'cpp file=a/b.cpp fails="x y"' -> ('cpp', {'file': 'a/b.cpp', 'fails': 'x y'})"""
    parts = re.findall(r'[^\s"=]+(?:="[^"]*"|=[^\s"]*)?', info.strip())
    lang = parts[0] if parts else ""
    attrs = {}
    for p in parts[1:]:
        key, eq, value = p.partition("=")
        attrs[key] = value.strip('"') if eq else True
    return lang, attrs


def token_class(ttype, value):
    if ttype in Token.Comment.Preproc or ttype in Token.Comment.PreprocFile:
        return "pp"
    if ttype in Token.Comment:
        return "co"
    if ttype in Token.Keyword.Type:
        return "ty"
    if ttype in Token.Keyword or ttype in Token.Name.Builtin or ttype in Token.Operator.Word:
        return "kw"
    if ttype in Token.Literal.String:
        return "st"
    if ttype in Token.Literal.Number:
        return "nu"
    if ttype in Token.Name.Function:
        return "fn"
    if ttype in Token.Name.Class or ttype in Token.Name.Namespace:
        return "ty"
    if ttype in Token.Name.Variable:  # ${...} in CMake and shell
        return "nu"
    if ttype in Token.Name:
        if value in OAT_SCALARS or re.fullmatch(r"[A-Z][A-Za-z0-9]*[a-z][A-Za-z0-9]*", value):
            return "ty"
        if re.fullmatch(r"[A-Z][A-Z0-9_]{2,}", value):
            return "mc"
    return None


def highlight(code, lang):
    try:
        lexer = get_lexer_by_name({"jsonc": "json", "cpp": "cpp"}.get(lang, lang), stripnl=False, ensurenl=False)
    except ClassNotFound:
        return esc(code)
    # The C++ lexer only sees a // comment that ends in a newline, so lend it one.
    lent = not code.endswith("\n")
    out = []
    for ttype, value in lex(code + "\n" if lent else code, lexer):
        cls = token_class(ttype, value)
        out.append(f'<span class="{cls}">{esc(value)}</span>' if cls else esc(value))
    html = "".join(out)
    if lent:
        cut = html.rfind("\n")
        html = html[:cut] + html[cut + 1:]
    return html


def console_html(code):
    out = []
    for line in code.split("\n"):
        if line.startswith("$ "):
            out.append(f'<span class="pr">$</span> <span class="cmd">{esc(line[2:])}</span>')
        elif line.strip() == "...":
            out.append('<span class="co">...</span>')
        else:
            out.append(esc(line))
    return "\n".join(out)


def render_fence(code, info):
    lang, attrs = parse_info(info)
    code = code.rstrip("\n")
    classes = ["code"]
    if lang == "console":
        classes.append("term")
        body = console_html(code)
        label = "terminal"
    else:
        body = highlight(code, lang)
        label = LANG_NAMES.get(lang, lang)
    title = label
    if isinstance(attrs.get("file"), str):
        # file=<project>/<path>: readers see the path inside their project.
        title = attrs["file"].split("/", 1)[-1] + (", continued" if "append" in attrs else "")
        classes.append("file")
    badge = ""
    if "fails" in attrs:
        classes.append("fails")
        badge = '<span class="badge">does not compile</span>'
    return (f'<div class="{" ".join(classes)}"><div class="bar">'
            f'<span class="name">{esc(title)}</span>{badge}<button class="copy" type="button">copy</button></div>'
            f'<pre><code>{body}</code></pre></div>\n')


# ---------------------------------------------------------------------------
# Markdown
# ---------------------------------------------------------------------------

ALERTS = {"NOTE": "Note", "TIP": "Tip", "IMPORTANT": "Important", "WARNING": "Watch out", "CAUTION": "Careful"}


def slugify(text, used):
    """The id GitHub gives a heading, so anchors work in both places."""
    slug = re.sub(r"[^\w\- ]", "", text.strip().lower()).replace(" ", "-")
    base, n = slug, 1
    while slug in used:
        slug = f"{base}-{n}"
        n += 1
    used.add(slug)
    return slug


def inline_text(token):
    return "".join(c.content for c in token.children or [] if c.type in ("text", "code_inline"))


class Page:
    def __init__(self, src, url, kind, guide=None):
        self.src, self.url, self.kind, self.guide = src, url, kind, guide
        self.title = self.html = self.summary = self.summary_md = ""
        self.toc = []        # (level, id, text)
        self.ids = set()
        self.links = []      # (target page src or None, anchor, as written)
        self.text = ""       # for the search index
        self.number = 0      # chapter number within its guide


class Site:
    def __init__(self, config):
        self.config = config
        self.meta = config["site"]
        self.version = "latest"      # the folder this build is published in
        self.ref = self.meta["branch"]  # what links into the repository point at
        self.guides = []
        self.pages = {}      # src -> Page
        self.images = {}     # repo path -> site path

    def add(self, page):
        self.pages[page.src] = page
        return page


def repo_path(page, target):
    """A relative link in a page, as a path from the repository root."""
    return os.path.normpath(os.path.join(os.path.dirname(page.src), target)).replace(os.sep, "/")


def relative(from_url, to_url):
    """The path from one site URL (a directory, '' for the root) to another."""
    depth = from_url.count("/")
    return "../" * depth + to_url if depth or to_url else "./"


class Renderer:
    def __init__(self, site):
        self.site = site
        self.md = MarkdownIt("commonmark", {"html": True}).enable(["table", "strikethrough"])
        self.md.add_render_rule("fence", lambda _self, tokens, i, options, env: render_fence(tokens[i].content, tokens[i].info))

    def href(self, page, target):
        """Rewrites a link target. Returns the new one."""
        if re.match(r"[a-z][a-z0-9+.-]*:", target) or target.startswith("//"):
            return target
        path, _, anchor = target.partition("#")
        if not path:
            page.links.append((page.src, anchor, target))
            return target
        full = repo_path(page, path)
        if full in self.site.pages:
            page.links.append((full, anchor, target))
            return relative(page.url, self.site.pages[full].url) + (f"#{anchor}" if anchor else "")
        if not os.path.exists(os.path.join(ROOT, full)):
            fail(f"{page.src}: link to {target}, which does not exist")
            return target
        kind = "tree" if os.path.isdir(os.path.join(ROOT, full)) else "blob"
        return f'{self.site.meta["repo"]}/{kind}/{self.site.ref}/{full}' + (f"#{anchor}" if anchor else "")

    def image(self, page, target):
        if re.match(r"[a-z][a-z0-9+.-]*:", target):
            return target, ""
        full = repo_path(page, target)
        if not os.path.exists(os.path.join(ROOT, full)):
            fail(f"{page.src}: image {target} does not exist")
            return target, ""
        dest = "assets/img/" + re.sub(r"^docs/images/", "", full)
        self.site.images[full] = dest
        size = ""
        if full.endswith(".svg"):
            m = re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', read(full)[:2000])
            if m:
                size = f' width="{round(float(m.group(1)))}" height="{round(float(m.group(2)))}"'
        return relative(page.url, dest), size

    def render(self, page, text):
        # The chapter lists and the "Next:" line are for GitHub; the site has its own.
        text = re.sub(r"<!-- chapters -->.*?<!-- /chapters -->", "", text, flags=re.S)
        text = re.sub(r"\n---\s*\n+Next: .*\s*$", "\n", text)
        text = re.sub(r"<!-- prelude\n.*?-->", "", text, flags=re.S)
        tokens = self.md.parse(text)

        out, i, plain = [], 0, []
        while i < len(tokens):
            t = tokens[i]
            if t.type == "heading_open":
                inline = tokens[i + 1]
                title = inline_text(inline)
                if t.tag == "h1" and not page.title:
                    page.title = title
                    i += 3
                    continue
                hid = slugify(title, page.ids)
                t.attrSet("id", hid)
                if t.tag in ("h2", "h3"):
                    page.toc.append((int(t.tag[1]), hid, title))
                plain.append(title)
            elif t.type == "blockquote_open":
                inline = tokens[i + 2] if i + 2 < len(tokens) else None
                m = inline and inline.type == "inline" and re.match(r"\[!(\w+)\]\s*\n?", inline.content)
                if m and m.group(1) in ALERTS:
                    kind = m.group(1)
                    inline.content = inline.content[m.end():]
                    inline.children = self.md.parseInline(inline.content)[0].children
                    close = i + 1
                    depth = 1
                    while depth:
                        depth += {"blockquote_open": 1, "blockquote_close": -1}.get(tokens[close].type, 0)
                        close += 1
                    t.type, t.tag = "html_block", ""
                    t.content = f'<div class="alert {kind.lower()}"><p class="alert-title">{ALERTS[kind]}</p>'
                    tokens[close - 1].type, tokens[close - 1].content = "html_block", "</div>\n"
            if t.type == "inline":
                self.rewrite_inline(page, t)
                if not page.summary and tokens[i - 1].type == "paragraph_open" and tokens[i - 1].level == 0:
                    page.summary = inline_text(t) or t.content
                    page.summary_md = t.content.replace("\n", " ")
                plain.append(inline_text(t))
            elif t.type in ("html_block", "html_inline"):
                t.content = self.rewrite_html(page, t.content)
            elif t.type == "fence":
                plain.append(t.content)
            out.append(t)
            i += 1
        if not page.title:
            fail(f"{page.src}: no first-level heading")
        body = self.md.renderer.render(out, self.md.options, {})
        body = re.sub(r"<table>", '<div class="table"><table>', body).replace("</table>", "</table></div>")
        page.html = body
        page.text = re.sub(r"\s+", " ", " ".join(plain))

    def rewrite_inline(self, page, token):
        children = token.children or []
        for c in children:
            if c.type == "link_open":
                c.attrSet("href", self.href(page, c.attrGet("href")))
            elif c.type == "image":
                src, size = self.image(page, c.attrGet("src"))
                alt = esc(c.content)
                caption = c.attrGet("title")
                c.type = "html_inline"
                c.content = f'<img src="{esc(src)}" alt="{alt}"{size} loading="lazy">'
                if len([k for k in children if k.type not in ("softbreak",)]) == 1:
                    # The picture links to itself, so that a small screen can open it and zoom.
                    c.content = (f'<span class="figure"><a href="{esc(src)}">{c.content}</a>'
                                 + (f'<span class="caption">{inline_code(caption)}</span>' if caption else "") + "</span>")
            elif c.type == "html_inline":
                c.content = self.rewrite_html(page, c.content)

    def rewrite_html(self, page, text):
        def attr(m):
            name, value = m.group(1), m.group(2)
            if name == "href":
                return f'href="{esc(self.href(page, value))}"'
            return f'{name}="{esc(self.image(page, value)[0])}"'
        return re.sub(r'\b(href|src|srcset)="([^"]+)"', attr, text)


# ---------------------------------------------------------------------------
# What is on the site
# ---------------------------------------------------------------------------

def chapter_slug(filename):
    return re.sub(r"^\d+-", "", filename[:-3])


def discover(config):
    site = Site(config)
    site.home = site.add(Page("docs/guide/README.md", "", "home"))
    for g in config["guide"]:
        guide = type("Guide", (), dict(g))()
        guide.page = site.add(Page(f"{g['dir']}/README.md", f"{g['slug']}/", "guide", guide))
        guide.chapters = []
        for name in sorted(os.listdir(os.path.join(ROOT, g["dir"]))):
            if re.match(r"\d+-.*\.md$", name):
                page = site.add(Page(f"{g['dir']}/{name}", f"{g['slug']}/{chapter_slug(name)}/", "chapter", guide))
                guide.chapters.append(page)
                page.number = len(guide.chapters)
        site.guides.append(guide)
    site.extras = [site.add(Page(p["src"], f"{p['slug']}/", "page")) for p in config.get("page", [])]
    return site


def inline_code(text):
    """Escaped text with `spans` as code: for captions, which arrive as a plain title attribute."""
    return re.sub(r"`([^`]+)`", r"<code>\1</code>", esc(text))


def chapter_list(page, chapters, numbered=True):
    """The generated list between the chapter markers of a README, as markdown."""
    lines = []
    for n, c in enumerate(chapters, 1):
        target = os.path.relpath(os.path.join(ROOT, c.src), os.path.dirname(os.path.join(ROOT, page.src))).replace(os.sep, "/")
        summary = f": {c.summary_md}" if c.summary and len(c.summary) < 160 else ""
        lines.append(f"{n}. [{c.title}]({target}){summary}")
    return "\n".join(lines)


def sync_indexes(site, write):
    """Checks, or with `write` rewrites, the generated chapter lists."""
    wanted = {}
    for guide in site.guides:
        wanted[guide.page.src] = chapter_list(guide.page, guide.chapters)
    blocks = []
    for guide in site.guides:
        target = os.path.relpath(os.path.join(ROOT, guide.page.src), os.path.join(ROOT, "docs/guide")).replace(os.sep, "/")
        blocks.append(f"### [{guide.page.title}]({target})\n\n{guide.page.summary_md}\n\n" + chapter_list(site.home, guide.chapters))
    wanted[site.home.src] = "\n\n".join(blocks)
    for src, body in wanted.items():
        text = read(src)
        new = re.sub(r"<!-- chapters -->.*?<!-- /chapters -->", lambda m: f"<!-- chapters -->\n{body}\n<!-- /chapters -->", text, flags=re.S)
        if "<!-- chapters -->" not in text:
            fail(f"{src}: no <!-- chapters --> ... <!-- /chapters --> markers for the generated chapter list")
        elif new != text:
            if write:
                with open(os.path.join(ROOT, src), "w", encoding="utf-8") as f:
                    f.write(new)
                print("updated", src)
            else:
                fail(f"{src}: the chapter list is out of date; run tools/site/build.py --sync-index")


# ---------------------------------------------------------------------------
# HTML
# ---------------------------------------------------------------------------

MARK = re.search(r' d="([^"]+)"', read("docs/images/oat-mark.svg")).group(1)


def mark(size):
    return f'<svg class="mark" width="{size}" height="{size}" viewBox="0 0 270.93333 270.93333" aria-hidden="true"><path fill="currentColor" d="{MARK}"/></svg>'


def gauge(count, at):
    """A bar gauge with one segment per chapter: those before `at` lit, `at` itself brightest."""
    segments = "".join(f'<i class="{"on" if n < at else "now" if n == at else ""}"></i>' for n in range(1, count + 1))
    return f'<span class="gauge" aria-hidden="true">{segments}</span>'


def sidebar(site, page):
    r = lambda url: relative(page.url, url)
    out = ['<nav class="side" id="side" aria-label="Guides">']
    for g in site.guides:
        current = page.guide is g
        out.append(f'<details class="f-{g.flavour}"{" open" if current else ""}><summary>{icon(g.icon, 18)}<span>{esc(g.page.title)}</span></summary><ol>')
        here = ' aria-current="page"' if page is g.page else ""
        out.append(f'<li class="about"><a href="{r(g.page.url)}"{here}>About this guide</a></li>')
        for c in g.chapters:
            here = ' aria-current="page"' if c is page else ""
            out.append(f'<li><a href="{r(c.url)}" data-page="{c.url}"{here}><b>{c.number}</b>{esc(c.title)}</a></li>')
        out.append("</ol></details>")
    out.append(f'<details class="f-cyan"{" open" if page.kind == "page" else ""}><summary>{icon("book", 18)}<span>Reference</span></summary><ol>')
    for p in site.extras:
        here = ' aria-current="page"' if p is page else ""
        out.append(f'<li><a href="{r(p.url)}"{here}>{esc(p.title)}</a></li>')
    out.append("</ol></details></nav>")
    return "".join(out)


def layout(site, page, main, cls, flavour="cyan", toc=""):
    r = lambda url: relative(page.url, url)
    meta = site.meta
    title = meta["title"] if page.kind == "home" else f'{page.title} · {meta["title"]}'
    description = esc(page.summary or meta["tagline"], quote=True)
    home = f'{meta["url"]}/{site.version}'
    pinned = site.version != "latest"
    # Only the latest guides are for search engines; an old release would compete with them.
    index = '<meta name="robots" content="noindex">' if pinned or page.url == "404.html" else f'<link rel="canonical" href="{home}/{page.url}">'
    archived = (f'<p class="archived">The guides as of <b>{esc(site.version)}</b>. <a href="{r("")}../latest/">Read the latest</a></p>\n'
                if pinned else "")
    return f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{esc(title)}</title>
<meta name="description" content="{description}">
<meta name="color-scheme" content="light dark">
{index}
<meta property="og:title" content="{esc(title, quote=True)}">
<meta property="og:description" content="{description}">
<meta property="og:image" content="{home}/assets/img/oat-social.png">
<meta property="og:type" content="website">
<link rel="icon" href="{r("assets/favicon.svg")}" type="image/svg+xml">
<link rel="preload" href="{r("assets/fonts/Geist.woff2")}" as="font" type="font/woff2" crossorigin>
<link rel="stylesheet" href="{r("assets/style.css")}">
<script defer src="{r("assets/site.js")}"></script>
</head>
<body class="{cls} f-{flavour}" data-root="{r("")}" data-page="{page.url}" data-version="{esc(site.version, quote=True)}">
<a class="skip" href="#main">Skip to the page</a>
<header class="top">
  <button class="menu" type="button" aria-controls="side" aria-expanded="false" aria-label="Guides"><i></i><i></i><i></i></button>
  <a class="brand" href="{r("")}">{mark(30)}<b>oat</b><span class="tag">guides</span></a>
  <select class="ver" aria-label="Version of oat these guides are for" disabled><option>{esc(site.version)}</option></select>
  <div class="search" role="search">
    <input id="q" type="search" placeholder="Search the guides" aria-label="Search the guides" autocomplete="off" spellcheck="false">
    <kbd>/</kbd>
    <div id="hits" class="hits" hidden></div>
  </div>
  <nav class="links" aria-label="Site">
    <a href="{r("reference/")}">Reference</a>
    <a href="{r("rules/")}">Rules</a>
    <a href="{meta["repo"]}">GitHub</a>
  </nav>
</header>
{archived}<div class="frame">
{sidebar(site, page)}
<main id="main">
{main}
</main>
{toc}
</div>
<footer class="foot">
  <span>{mark(18)} oat is under the BSD 3-Clause license.</span>
  <span><a href="{meta["repo"]}">github.com/oat-im/oat</a></span>
</footer>
</body>
</html>
"""


def toc_html(page):
    if len(page.toc) < 2:
        return ""
    items = "".join(f'<li class="l{level}"><a href="#{hid}">{esc(text)}</a></li>' for level, hid, text in page.toc)
    return f'<aside class="toc" aria-label="On this page"><p>On this page</p><ol>{items}</ol></aside>'


def edit_link(site, page):
    if site.version != "latest":
        return f'<a class="edit" href="{site.meta["repo"]}/blob/{site.ref}/{page.src}">This page on GitHub, as of {esc(site.version)}</a>'
    return f'<a class="edit" href="{site.meta["repo"]}/edit/{site.ref}/{page.src}">Edit this page on GitHub</a>'


def render_chapter(site, page):
    g = page.guide
    r = lambda url: relative(page.url, url)
    flat = [c for guide in site.guides for c in guide.chapters]
    at = flat.index(page)
    prev = flat[at - 1] if at else None
    nxt = flat[at + 1] if at + 1 < len(flat) else None

    def step(p, cls, label):
        if not p:
            return f'<span class="step {cls} none"></span>'
        other = f'<small>{esc(p.guide.page.title)}</small>' if p.guide is not g else ""
        return f'<a class="step {cls}" href="{r(p.url)}"><em>{label}</em><strong>{esc(p.title)}</strong>{other}</a>'

    head = (f'<p class="crumb"><a href="{r(g.page.url)}">{icon(g.icon, 16)}{esc(g.page.title)}</a>'
            f'<span>chapter {page.number} of {len(g.chapters)}</span>{gauge(len(g.chapters), page.number)}</p>')
    main = (f'<article class="doc">{head}<h1>{esc(page.title)}</h1>{page.html}'
            f'<nav class="steps" aria-label="Chapters">{step(prev, "prev", "Back")}{step(nxt, "next", "Next")}</nav>'
            f'{edit_link(site, page)}</article>')
    return layout(site, page, main, "chapter", g.flavour, toc_html(page))


def render_guide(site, page):
    g = page.guide
    r = lambda url: relative(page.url, url)
    items = "".join(
        f'<li><a href="{r(c.url)}" data-page="{c.url}"><b>{c.number}</b><span><strong>{esc(c.title)}</strong>'
        f'<small>{esc(c.summary)}</small></span></a></li>' for c in g.chapters)
    start = f'<a class="button" href="{r(g.chapters[0].url)}">Start reading</a>' if g.chapters else ""
    main = (f'<article class="doc"><p class="crumb"><a href="{r("")}">All guides</a><span>{len(g.chapters)} chapter{"" if len(g.chapters) == 1 else "s"}</span></p>'
            f'<h1 class="guide-title">{icon(g.icon, 44)}{esc(page.title)}</h1>{page.html}{start}'
            f'<ol class="chapters">{items}</ol>{edit_link(site, page)}</article>')
    return layout(site, page, main, "guide", g.flavour)


def render_page(site, page):
    main = f'<article class="doc"><p class="crumb"><a href="{relative(page.url, "")}">All guides</a><span>reference</span></p><h1>{esc(page.title)}</h1>{page.html}{edit_link(site, page)}</article>'
    return layout(site, page, main, "chapter", "cyan", toc_html(page))


# The guides' colours as they show on a screen, which is dark in both modes.
SCREEN = {"cyan": "#45d4f0", "green": "#4be08a", "violet": "#a58bff", "magenta": "#f06acb", "red": "#ff5f66",
          "amber": "#ffa630", "blue": "#62a6ff"}


def scope(site):
    """The instrument on the front page: the guides as peaks on a spectrum, one marker each. A peak's
    height is the guide's number of chapters, and each marker and key is a link to its guide."""
    W, H = 560, 404                      # the bezel
    sx, sy, sw, sh = 22, 36, 516, 296    # the screen
    guides = site.guides
    count = max(len(guides), 1)
    most = max([len(g.chapters) for g in guides] + [1])
    floor = sy + sh - 44
    xs = [sx + sw * (i + 0.5) / count for i in range(count)]
    amps = [(floor - sy - 84) * len(g.chapters) / most for g in guides]

    def level(x):
        y = sum(a / (1 + ((x - cx) / 4.5) ** 2) for cx, a in zip(xs, amps))
        noise = 5 * math.sin(x * 0.9) * math.sin(x * 0.37 + 1.3) + 3 * math.sin(x * 2.3 + 0.5)
        return floor - y - noise

    trace = " ".join(f"{x:.1f},{level(x):.1f}" for x in [sx + 2 + i * 1.5 for i in range(int((sw - 4) / 1.5) + 1)])
    out = [f'<div class="scope"><svg viewBox="0 0 {W} {H}" role="img" aria-label="A spectrum display with one peak for each guide">',
           f'<rect x=".5" y=".5" width="{W - 1}" height="{H - 1}" rx="9" fill="var(--bezel)" stroke="var(--bezel2)"/>',
           f'<rect x="3.5" y="3.5" width="{W - 7}" height="{H - 7}" rx="6.5" fill="none" stroke="#fff" stroke-opacity=".35"/>']
    for cx, cy in ((15, 15), (W - 15, 15), (15, H - 15), (W - 15, H - 15)):
        out.append(f'<circle cx="{cx}" cy="{cy}" r="5" fill="var(--bezel)" stroke="var(--bezel2)"/>'
                   f'<path d="M{cx - 3},{cy - 2}l6,4" stroke="var(--bezel2)" stroke-width="1.3"/>')
    out.append(f'<text x="{W / 2}" y="24" text-anchor="middle" font-size="10.5" letter-spacing="2.2" fill="var(--bezelink)">SPECTRUM</text>')
    out.append(f'<rect x="{sx}" y="{sy}" width="{sw}" height="{sh}" rx="5" fill="var(--screen)" stroke="#000"/>')
    # The graticule: ten divisions across, eight down, the centre lines a little brighter.
    for i in range(1, 10):
        x = sx + sw * i / 10
        out.append(f'<path d="M{x:.1f},{sy + 1}v{sh - 2}" stroke="#4be08a" stroke-opacity="{".28" if i == 5 else ".13"}"/>')
    for i in range(1, 8):
        y = sy + sh * i / 8
        out.append(f'<path d="M{sx + 1},{y:.1f}h{sw - 2}" stroke="#4be08a" stroke-opacity="{".28" if i == 4 else ".13"}"/>')
    chapters = sum(len(g.chapters) for g in guides)
    out.append(f'<text x="{sx + 10}" y="{sy + 17}" font-size="10" letter-spacing="1" fill="#45d4f0">REF {most} CH</text>')
    out.append(f'<text x="{sx + sw - 10}" y="{sy + 17}" text-anchor="end" font-size="10" letter-spacing="1" fill="#45d4f0">'
               f'SPAN {len(guides)} GUIDES<tspan fill="#6f7a86"> / </tspan>{chapters} CHAPTERS</text>')
    out.append(f'<clipPath id="scope-screen"><rect x="{sx}" y="{sy}" width="{sw}" height="{sh}" rx="5"/></clipPath>')
    out.append(f'<g clip-path="url(#scope-screen)"><polyline points="{trace}" fill="none" stroke="#4be08a" stroke-width="1.4" stroke-linejoin="round"/>'
               f'<path class="sweep" d="M{sx},{sy}v{sh}" stroke="#4be08a" stroke-opacity=".5"/></g>')
    key_w = sw / count
    for i, g in enumerate(guides):
        colour = SCREEN.get(g.flavour, "#45d4f0")
        cx, top = xs[i], floor - amps[i]
        label = g.slug.upper()[:8]
        out.append(
            f'<a href="{g.page.url}" aria-label="{esc(g.page.title)}"><title>{esc(g.page.title)}: {len(g.chapters)} chapters</title>'
            f'<rect class="hit" x="{sx + key_w * i:.1f}" y="{sy + 26}" width="{key_w:.1f}" height="{sh - 27}"/>'
            f'<path d="M{cx:.1f},{top - 9:.1f}l5,-6 -5,-6 -5,6z" fill="{colour}"/>'
            f'<text x="{cx:.1f}" y="{top - 26:.1f}" text-anchor="middle" font-size="11" font-weight="600" fill="{colour}">{i + 1}</text>'
            f'<text x="{cx:.1f}" y="{sy + sh - 12}" text-anchor="middle" font-size="9.5" letter-spacing=".8" fill="#a9b3bd">{label}</text>'
            f'<rect class="key" x="{sx + key_w * i + 4:.1f}" y="{sy + sh + 14}" width="{key_w - 8:.1f}" height="30" rx="3" '
            f'fill="#e9e7dd" stroke="var(--bezel2)"/>'
            f'<rect x="{sx + key_w * i + 10:.1f}" y="{sy + sh + 25}" width="8" height="8" fill="{colour}" stroke="#55534a" stroke-width=".8"/>'
            f'<text x="{sx + key_w * i + 23:.1f}" y="{sy + sh + 33.5}" font-size="10" font-weight="600" fill="#33312b">{len(g.chapters)} CH</text></a>')
    out.append("</svg></div>")
    return "".join(out)


def render_home(site, page):
    cards = []
    for n, g in enumerate(site.guides, 1):
        chapters = "".join(f'<li><a href="{c.url}" data-page="{c.url}">{esc(c.title)}</a></li>' for c in g.chapters)
        segments = "".join(f'<i data-page="{c.url}"></i>' for c in g.chapters)
        cards.append(
            f'<section class="card f-{g.flavour}"><header><span class="num">Guide {n:02d}</span>'
            f'<span class="level">{esc(g.level)}</span></header>'
            f'<h2>{icon(g.icon, 28)}<a href="{g.page.url}">{esc(g.page.title)}</a></h2><p>{esc(g.page.summary)}</p>'
            f'<ol>{chapters}</ol><footer><span class="gauge" title="Chapters you have opened">{segments}</span>'
            f'<a class="button" href="{g.chapters[0].url if g.chapters else g.page.url}">Open</a></footer></section>')
    with open(os.path.join(THEME, "home.html"), encoding="utf-8") as f:
        hero = f.read()
    first = site.guides[0].chapters[0].url if site.guides and site.guides[0].chapters else ""
    # The index's own summary is the hero's text, and its pointer to this site is no use on this site.
    intro = re.sub(r"^\s*<p>.*?</p>", "", page.html, count=1, flags=re.S)
    intro = re.sub(r"<p>(?:(?!</p>).)*" + re.escape(site.meta["url"].split("//")[-1]) + r"(?:(?!</p>).)*</p>", "", intro, flags=re.S)
    hero = hero.replace("{{mark}}", mark(64)).replace("{{scope}}", scope(site)).replace("{{first}}", first).replace("{{intro}}", intro)
    extras = "".join(f'<li><a href="{p.url}"><strong>{esc(p.title)}</strong><small>{esc(p.summary)}</small></a></li>' for p in site.extras)
    main = (f'{hero}<h2 class="shelf" id="guides">The guides</h2><div class="cards">{"".join(cards)}</div>'
            f'<h2 class="shelf" id="reference">Reference</h2><ul class="extras">{extras}</ul>')
    return layout(site, page, main, "home")


def write(out, url, text):
    path = os.path.join(out, url, "index.html") if not url.endswith(".html") else os.path.join(out, url)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "site"))
    ap.add_argument("--sync-index", action="store_true", help="rewrite the generated chapter lists in the READMEs")
    ap.add_argument("--version", default="latest", metavar="NAME",
                    help="the folder the site is published in: latest, or a release such as v0.2.4")
    ap.add_argument("--ref", metavar="GIT_REF",
                    help="what links into the repository point at (default: the branch for latest, else the version)")
    args = ap.parse_args()
    if not re.fullmatch(r"latest|v\d+(\.\d+)*", args.version):
        sys.exit(f"--version {args.version}: expected latest or a release such as v0.2.4")

    with open(os.path.join(HERE, "site.toml"), "rb") as f:
        site = discover(tomllib.load(f))
    site.version = args.version
    site.ref = args.ref or (site.meta["branch"] if args.version == "latest" else args.version)
    renderer = Renderer(site)
    for page in site.pages.values():
        renderer.render(page, read(page.src))
    sync_indexes(site, args.sync_index)

    for page in site.pages.values():
        for target, anchor, written in page.links:
            if anchor and anchor not in site.pages[target].ids:
                fail(f"{page.src}: link to {written}, but {target} has no heading with that anchor")

    out = args.out
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(os.path.join(out, "assets"))
    for name in ("style.css", "site.js", "fonts"):
        src = os.path.join(THEME, name)
        (shutil.copytree if os.path.isdir(src) else shutil.copy)(src, os.path.join(out, "assets", name))
    with open(os.path.join(out, "assets", "favicon.svg"), "w") as f:
        f.write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 270.93333 270.93333"><style>path{fill:#2d2d1f}'
                f'@media (prefers-color-scheme:dark){{path{{fill:#f1ece0}}}}</style><path d="{MARK}"/></svg>')
    site.images["docs/images/oat-social.png"] = "assets/img/oat-social.png"
    for src, dest in site.images.items():
        os.makedirs(os.path.dirname(os.path.join(out, dest)), exist_ok=True)
        shutil.copy(os.path.join(ROOT, src), os.path.join(out, dest))

    render = {"home": render_home, "guide": render_guide, "chapter": render_chapter, "page": render_page}
    index = []
    for page in site.pages.values():
        write(out, page.url, render[page.kind](site, page))
        if page.kind != "home":
            index.append({"u": page.url, "t": page.title, "g": page.guide.page.title if page.guide else "Reference",
                          "h": [text for _, _, text in page.toc], "x": page.text[:6000]})
    with open(os.path.join(out, "search.json"), "w", encoding="utf-8") as f:
        json.dump(index, f, ensure_ascii=False, separators=(",", ":"))
    # GitHub Pages serves one 404 page for the whole host, from any depth, so its
    # links start at the host. tools/site/archive.py puts the latest one at the top.
    base = urlsplit(site.meta["url"]).path.rstrip("/") + f"/{site.version}/"
    missing = Page("", "404.html", "page")
    missing.title, missing.summary = "Nothing here", "This page does not exist."
    body = ('<article class="doc lost"><p class="crumb"><span>404</span></p><h1>Nothing here</h1><p>That page does not exist, '
            f'or it moved. The guides are all listed on the <a href="{base}">front page</a>.</p></article>')
    text = layout(site, missing, body, "chapter")
    text = re.sub(r'(href|src)="(?:\./)?(?!https?:|#|/)', rf'\1="{base}', text)
    write(out, "404.html", text.replace('data-root="./"', f'data-root="{base}"'))
    with open(os.path.join(out, "sitemap.xml"), "w") as f:
        urls = "".join(f"<url><loc>{site.meta['url']}/{site.version}/{p.url}</loc></url>" for p in site.pages.values())
        f.write(f'<?xml version="1.0" encoding="UTF-8"?><urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">{urls}</urlset>\n')

    if errors:
        for e in errors:
            print("error:", e, file=sys.stderr)
        sys.exit(f"{len(errors)} error(s)")
    chapters = sum(len(g.chapters) for g in site.guides)
    print(f"{out}: {len(site.pages)} pages ({len(site.guides)} guides, {chapters} chapters), {len(site.images)} images")


if __name__ == "__main__":
    main()
