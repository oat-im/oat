#!/usr/bin/env python3
"""Writes the reference pages from the comments in the headers.

A reference page is a comment of `///` lines in the header, above what it
documents. Its first line names the page:

    /// @header                      the page for the header itself
    /// @page Uuid/v7                a page, by its path under the header's directory
    /// @page File/read  os::File::read
                                     the same, with its title where the title is not the path
                                     with `::` for `/` (a namespace, several names, an operator)

The lines after it are the page in Markdown. The page's declaration block is
the declaration that follows the comment, as the header has it, unless the
comment starts with a ```cpp nocheck block of its own (overloads on one page,
a declaration tidied for the reader). A line that must end in a backslash ends
in `\\~` in the comment, because a compiler warns about a comment line that
ends in a backslash.

    python3 tools/gen_reference.py --out build/reference

tools/site/build.py calls pages() directly; nothing generated is committed.
"""
import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INCLUDE = os.path.join(ROOT, "include", "oat")
DOC = re.compile(r"\s*///( ?)(.*)$")
START = re.compile(r"\s*/// @(header|page)\b\s*(.*)$")


def is_comment(line):
    return line.lstrip().startswith("//")


def declaration(lines, at):
    """The declaration that starts at line `at`, as the header has it: a whole
    macro or enumeration, and anything else up to its `;` or without its body."""
    while at < len(lines) and (not lines[at].strip() or is_comment(lines[at])):
        at += 1
    if at >= len(lines):
        return ""
    indent = len(lines[at]) - len(lines[at].lstrip())
    cut = lambda l: l[indent:] if l[:indent].strip() == "" else l.lstrip()
    if lines[at].lstrip().startswith("#"):
        out = [cut(lines[at])]
        while out[-1].endswith("\\") and at + 1 < len(lines):
            at += 1
            out.append(cut(lines[at]))
        return "\n".join(out)
    out, depth, whole = [], 0, None
    for i in range(at, len(lines)):
        line = cut(lines[i])
        if whole is None and line.strip() and not line.lstrip().startswith("template"):
            whole = bool(re.match(r"\s*enum\b", line))  # an enumeration is shown with its enumerators
        code = re.sub(r"//.*", "", line)
        for k, ch in enumerate(code):
            if ch in "([":
                depth += 1
            elif ch in ")]":
                depth -= 1
            elif depth == 0 and ch == ";":
                return "\n".join(out + [line[:k + 1]])
            elif depth == 0 and ch == "{" and not whole:
                return "\n".join(out + [line[:k].rstrip() + ";"]).replace("\n;", ";")
        out.append(line)
    return "\n".join(out)


def header_pages(path):
    """(page path, text) for each page in one header. `path` is relative to include/oat."""
    with open(os.path.join(INCLUDE, path), encoding="utf-8") as f:
        lines = f.read().split("\n")
    base = path[:-2]  # os/file
    i = 0
    while i < len(lines):
        m = START.match(lines[i])
        if not m:
            i += 1
            continue
        body, i = [], i + 1
        while i < len(lines) and DOC.match(lines[i]) and not START.match(lines[i]):
            text = DOC.match(lines[i]).group(2)
            body.append(text[:-1] if text.endswith("\\~") else text)
            i += 1
        while body and not body[-1]:
            body.pop()
        if m.group(1) == "header":
            yield base, f"# oat/{path}\n\n" + "\n".join(body) + "\n"
            continue
        rel, _, title = m.group(2).partition(" ")
        title = title.strip() or rel.replace("/", "::")
        up = "../" * rel.count("/")
        if body and body[0].startswith("```cpp nocheck"):
            end = body.index("```", 1)
            decl, body = "\n".join(body[1:end]), body[end + 1:]
            while body and not body[0]:
                body.pop(0)
        else:
            decl = declaration(lines, i)
        text = (f"# {title.strip()}\n\nDefined in [`<oat/{path}>`]({up}../{os.path.basename(base)}.md)\n\n"
                f"```cpp nocheck\n{decl}\n```\n")
        yield f"{base}/{rel}", text + ("\n" + "\n".join(body) + "\n" if body else "")


def pages():
    """Every generated page: its path under the reference, without .md -> its text."""
    out = {}
    for d, _, files in sorted(os.walk(INCLUDE)):
        for name in sorted(files):
            if name.endswith(".h"):
                rel = os.path.relpath(os.path.join(d, name), INCLUDE).replace(os.sep, "/")
                for page, text in header_pages(rel):
                    if page in out:
                        sys.exit(f"include/oat/{rel}: two comments write the page {page}")
                    out[page] = text
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--out", required=True, help="the directory to write the .md files in")
    args = ap.parse_args()
    made = pages()
    for rel, text in made.items():
        dest = os.path.join(args.out, rel + ".md")
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, "w", encoding="utf-8") as f:
            f.write(text)
    print(f"{args.out}: {len(made)} pages")


if __name__ == "__main__":
    main()
