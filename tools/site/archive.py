#!/usr/bin/env python3
"""Puts the published site together: the guides for the main branch in
latest/, and a folder for every release that never changes again.

    library.oat.im/            sends you to latest/
    library.oat.im/latest/     the main branch, rebuilt on every change
    library.oat.im/v0.2.4/     the guides as they were at v0.2.4
    library.oat.im/versions.json   what the version menu on every page reads

    python3 tools/site/archive.py --archive DIR --out build/pages
    python3 -m http.server -d build/pages

GitHub Pages publishes one tree and forgets the one before it, so the release
folders have to be kept somewhere. They are kept in the gh-pages branch, one
folder per release, and DIR is a checkout of it (a directory that does not
exist yet is an empty archive). .github/workflows/docs.yml runs this, commits
the folders named on the last line of output to gh-pages, and publishes --out.

A release tag `vX.Y.Z` with no folder in the archive gets one:

  - built from the tag, by the tag's own tools/site/build.py, when the tag has
    one that understands --version;
  - built from this checkout when the tag is older than that but the library
    (include/, src/, cmake/, CMakeLists.txt) has not changed since it, which is
    how the release the guides were first written against gets its folder;
  - not at all otherwise: a release older than the guides has nothing to show.

A folder that is in the archive is copied, never rebuilt, unless --rebuild
names it. So a fix to the theme reaches latest/ and not the old releases.
"""
import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import tomllib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
RELEASE = re.compile(r"v(\d+)\.(\d+)\.(\d+)")
LIBRARY = ("include", "src", "cmake", "CMakeLists.txt")


def git(*args, check=True):
    done = subprocess.run(("git", "-C", ROOT) + args, capture_output=True, text=True)
    if check and done.returncode:
        sys.exit(f"git {' '.join(args)}: {done.stderr.strip()}")
    return done


def order(name):
    return tuple(int(n) for n in RELEASE.fullmatch(name).groups())


def releases(directory):
    """The release folders in a directory, newest first."""
    if not os.path.isdir(directory):
        return []
    found = [n for n in os.listdir(directory)
             if RELEASE.fullmatch(n) and os.path.isfile(os.path.join(directory, n, "index.html"))]
    return sorted(found, key=order, reverse=True)


def build(tree, version, out, ref=None):
    command = [sys.executable, os.path.join(tree, "tools", "site", "build.py"), "--version", version, "--out", out]
    if ref:
        command += ["--ref", ref]
    done = subprocess.run(command, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"building {version} from {tree} failed:\n{done.stdout}{done.stderr}")


def build_release(tag, out):
    """Builds the folder for a release. Returns how, or None when there is nothing to build."""
    builder = git("show", f"{tag}:tools/site/build.py", check=False)
    if builder.returncode == 0 and '"--version"' in builder.stdout:
        with tempfile.TemporaryDirectory() as scratch:
            tree = os.path.join(scratch, "tree")
            git("worktree", "add", "--detach", "--force", tree, tag)
            try:
                build(tree, tag, out)
            finally:
                git("worktree", "remove", "--force", tree)
        return "from the tag"
    if git("diff", "--quiet", tag, "HEAD", "--", *LIBRARY, check=False).returncode == 0:
        # The tag has no guides, but they were written and tested against exactly this
        # library. Links into the repository name this commit, where the pages are.
        build(ROOT, tag, out, ref=git("rev-parse", "HEAD").stdout.strip())
        return "from this checkout: the library is unchanged since the tag"
    return None


def write(out, name, text):
    with open(os.path.join(out, name), "w", encoding="utf-8") as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--archive", required=True, metavar="DIR", help="where the release folders are kept: a checkout of gh-pages")
    ap.add_argument("--out", default=os.path.join(ROOT, "build", "pages"), help="the tree to publish")
    ap.add_argument("--rebuild", action="append", default=[], metavar="TAG", help="build this release again even though it has a folder")
    args = ap.parse_args()

    with open(os.path.join(HERE, "site.toml"), "rb") as f:
        url = tomllib.load(f)["site"]["url"]
    out = os.path.abspath(args.out)
    shutil.rmtree(out, ignore_errors=True)
    os.makedirs(out)

    kept = [n for n in releases(args.archive) if n not in args.rebuild]
    for name in kept:
        shutil.copytree(os.path.join(args.archive, name), os.path.join(out, name))
    tags = [t for t in git("tag", "--list", "v*").stdout.split() if RELEASE.fullmatch(t)]
    for unknown in set(args.rebuild) - set(tags):
        sys.exit(f"--rebuild {unknown}: there is no such release tag")
    added = []
    for tag in sorted(set(tags) - set(kept), key=order):
        how = build_release(tag, os.path.join(out, tag))
        print(f"{tag}: {'built ' + how if how else 'skipped, it is older than the guides'}")
        if how:
            added.append(tag)
    build(ROOT, "latest", os.path.join(out, "latest"))

    names = ["latest"] + releases(out)
    write(out, "versions.json", json.dumps({"versions": names}) + "\n")
    write(out, "index.html", f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>oat guides</title>
<link rel="canonical" href="{url}/latest/">
<meta http-equiv="refresh" content="0; url=latest/">
<script>location.replace("latest/" + location.search + location.hash)</script>
</head>
<body><p>The guides to oat are at <a href="latest/">{url.split("//")[-1]}/latest/</a>.</p></body>
</html>
""")
    for name in ("404.html", "sitemap.xml"):
        shutil.copy(os.path.join(out, "latest", name), os.path.join(out, name))
    write(out, "robots.txt", f"User-agent: *\nAllow: /\nSitemap: {url}/sitemap.xml\n")
    write(out, ".nojekyll", "")

    print(f"{out}: {', '.join(names)}")
    print("added: " + " ".join(added))


if __name__ == "__main__":
    main()
