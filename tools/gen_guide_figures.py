#!/usr/bin/env python3
"""Writes the guides' figures to docs/images/guide. Every module
tools/guide_figures/figs_*.py lists what it draws:

  FIGURES = {"name": fn}   fn() returns a Figure (or SVG text); always written
  SHOTS   = {"name": fn}   fn(find_bin) returns SVG text of a terminal screenshot
                           of a real program; written only with --shots

Run from anywhere:

  python3 tools/gen_guide_figures.py                      the figures
  python3 tools/gen_guide_figures.py --only array-growth  one of them
  python3 tools/gen_guide_figures.py --shots --bin-dir build [--bin-dir ...]
                                                          the screenshots too

find_bin(name) looks under each --bin-dir, at any depth, for an executable
file of that name. A name with a directory in it, "5-tui/03-drawing/tea-stand",
is the program a chapter of the guide builds: guide_check.py keeps each one
under bin/ in its work directory, so pass that directory as a --bin-dir. The screenshots need the pyte package and a system with
pseudo-terminals (Linux, macOS).
"""
import argparse
import glob
import importlib
import os
import sys
import xml.dom.minidom

sys.dont_write_bytecode = True  # no __pycache__ in the source tree
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from guide_figures.lib import OUT_DIR  # noqa: E402


def main():
    parser = argparse.ArgumentParser(description="Writes the guides' figures to docs/images/guide.")
    parser.add_argument("--only", action="append", default=[], metavar="NAME", help="write only this one (repeatable)")
    parser.add_argument("--shots", action="store_true", help="also take the terminal screenshots")
    parser.add_argument("--bin-dir", action="append", default=[], metavar="DIR",
                        help="where the programs the screenshots run were built (repeatable)")
    args = parser.parse_args()

    def find_bin(name):
        for root in args.bin_dir:
            path = os.path.join(root, "bin", name)
            if os.sep in name and os.access(path, os.X_OK):
                return path
            for directory, _, files in os.walk(root):
                path = os.path.join(directory, name)
                if name in files and os.access(path, os.X_OK):
                    return path
        sys.exit(f"gen_guide_figures: no executable '{name}' under {args.bin_dir or '(no --bin-dir given)'}")

    def write(name, svg):
        try:  # an <img> shows nothing at all for XML that is not well formed
            xml.dom.minidom.parseString(svg)
        except Exception as e:
            sys.exit(f"gen_guide_figures: {name} is not well-formed XML: {e}")
        os.makedirs(OUT_DIR, exist_ok=True)
        path = os.path.join(OUT_DIR, name + ".svg")
        with open(path, "w", encoding="utf-8") as f:
            f.write(svg)
        print(path, os.path.getsize(path), "bytes")

    known = set()
    for path in sorted(glob.glob(os.path.join(HERE, "guide_figures", "figs_*.py"))):
        module = importlib.import_module("guide_figures." + os.path.basename(path)[:-3])
        for name, fn in getattr(module, "FIGURES", {}).items():
            known.add(name)
            if args.only and name not in args.only:
                continue
            result = fn()
            write(name, result if isinstance(result, str) else result.svg())
        for name, fn in getattr(module, "SHOTS", {}).items():
            known.add(name)
            if not args.shots or (args.only and name not in args.only):
                continue
            write(name, fn(find_bin))
    missing = [name for name in args.only if name not in known]
    if missing:
        sys.exit(f"gen_guide_figures: no figure named {', '.join(missing)}")


if __name__ == "__main__":
    main()
