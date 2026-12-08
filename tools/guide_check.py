#!/usr/bin/env python3
"""Checks that the code in the guides is real: every sample under docs/guide
is compiled, every project is built, and every output shown is compared with
what the program prints.

  guide_check.py                        check everything
  guide_check.py --only 2-thinking      only chapters whose path contains this
  guide_check.py --compiler g++-14      the compiler (default: $CXX, else c++)
  guide_check.py --sdl3                 also build the projects marked sdl3
  guide_check.py --fix-version          rewrite every GIT_TAG to oat's version, and stop
  guide_check.py --root DIR --work DIR --jobs N -v

What a sample is depends on the words after the language of its fence. GitHub
shows none of them, so a reader sees an ordinary code block.

Fragments: a `cpp` block is compiled (syntax and templates, nothing linked) in
one file per chapter that includes every oat header, <stdio.h>, <math.h> and
<string.h>, and says `using namespace oat;`.

  ```cpp                 statements. They become the body of a function with
                         the parameters Allocator& h, Allocator& temp,
                         Arena& frame and StrTable& names, which the body may
                         declare again.
  ```cpp cont            more statements of the fragment before it: the same
                         function, so they see its variables.
  ```cpp decl            declarations at namespace scope: structs, functions.
                         Later fragments of the chapter see them.
  ```cpp nocheck         not compiled: pseudo-code, another platform.
  ```cpp fails           must not compile, and for an error of its own. With
                         fails="some text" the compiler's output must contain
                         that text; quote oat's messages, which are the same
                         in every compiler. Goes with decl and with cont. It
                         is compiled with everything before it and is seen by
                         nothing after it.

  <!-- prelude           an HTML comment that starts like this is a `decl`
  struct Enemy { u32 hp; };   block the reader does not see.
  -->

Projects: a block with file=<project>/<path>, in any language, is a whole file
of a project. Project names are shared by all chapters, in path order. A later
block for the same file replaces it, as a tutorial edits a file as it goes.
With the word `append` it is added to the end of the file instead, after a
blank line, so that a chapter can show a file in parts with prose between.
A part can have a name, `append part=update`. A later block with `part=update`
and no `append` replaces that part where it stands and leaves the rest of the
file alone, so a chapter can change one function of a program it built before.

  ```cmake file=hello/CMakeLists.txt
  ```cpp file=hello/src/main.cpp

A project is configured and built with CMake when a run block names it, with
the files as they stand at that point, and at the end of every chapter that
changed it. FetchContent's oat is this checkout, a `third_party/oat` in the
CMakeLists.txt is a link to this checkout, and for `find_package(oat` oat is
installed once (core, posix, tui, math) and found there. The word `sdl3` on
any block of a project skips it unless --sdl3 is given; `nobuild` writes its
files and never builds it.

Output: a `console` block with run=<project> is checked. Lines that start with
`$ ` are commands, run by bash in the project's directory once it is built;
the lines under a command are what it must print on a terminal, stdout and
stderr together, within 20 seconds. Trailing spaces do not count, and a line that is exactly `...` stands for any
number of lines. Every command must exit with 0, or the last one with N when
the block says exit=N. A `console` block without run= is not checked.

  ```console run=hello
  $ ./build/hello
  hello from oat: 1 4 9 16 25
  ```

Version: every `GIT_TAG v1.2.3` must name the version in oat's CMakeLists.txt.

Fences inside a block quote are not seen. Diagnostics name the markdown file
and line.
"""
import argparse
import concurrent.futures
import difflib
import os
import re
import select
import shutil
import signal
import subprocess
import sys
import time

try:
    import pty
except ImportError:  # Windows: commands write to a pipe instead
    pty = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
HEADER = "".join(f"#include <{h}>\n" for h in (
    "oat/oat.h", "oat/os.h", "oat/posix.h", "oat/tui.h", "oat/math.h", "oat/net.h",
    "stdio.h", "math.h", "string.h")) + "using namespace oat;\n"
FLAGS = ["-std=c++23", "-fno-exceptions", "-fno-rtti", "-fsyntax-only", "-Wall", "-Wno-unused",
         "-Werror=unused-result", "-I", os.path.join(ROOT, "include")]
PARAMS = ", ".join(f"[[maybe_unused]] {p}" for p in ("Allocator& h", "Allocator& temp", "Arena& frame", "StrTable& names"))
FENCE = re.compile(r"^( *)(`{3,}|~{3,})\s*([^`]*)$")
ATTR = re.compile(r'([\w.+-]+)(?:=("[^"]*"|\S+))?')
PIN = re.compile(r"(GIT_TAG\s+v)(\d+\.\d+\.\d+)")
VERSION = re.search(r"project\(oat VERSION ([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)


class Block:
    def __init__(self, lang, attrs, text, line):
        self.lang, self.attrs, self.text, self.line = lang, attrs, text, line  # line: of the first line of text


class Chapter:
    def __init__(self, path):
        self.path = path
        self.shown = os.path.relpath(path)
        if self.shown.startswith(".."):
            self.shown = os.path.abspath(path)
        self.source = open(path, encoding="utf-8").read()
        self.blocks = parse(self.source)
        self.failures = []
        self.counts = {}

    def fail(self, line, what):
        self.failures.append(f"{self.shown}:{line}: {what}" if line else f"{self.shown}: {what}")

    def count(self, what, n=1):
        self.counts[what] = self.counts.get(what, 0) + n


def parse(source):
    """The fenced blocks and preludes of a markdown file, in order."""
    blocks, lines, i = [], source.split("\n"), 0
    while i < len(lines):
        opened = FENCE.match(lines[i])
        prelude = lines[i].strip() == "<!-- prelude"
        if not opened and not prelude:
            i += 1
            continue
        if prelude:
            indent, done = 0, lambda s: s.strip() == "-->"
            lang, attrs = "cpp", {"decl": True}
        else:
            indent, fence = len(opened.group(1)), opened.group(2)
            done = lambda s: re.fullmatch(rf" *{re.escape(fence[0])}{{{len(fence)},}}\s*", s)
            lang, _, rest = opened.group(3).strip().partition(" ")
            attrs = {k: (v.strip('"') if v else True) for k, v in ATTR.findall(rest)}
        start = i + 1
        i = start
        while i < len(lines) and not done(lines[i]):
            i += 1
        body = [l[indent:] if l[:indent].isspace() else l for l in lines[start:i]]
        blocks.append(Block(lang, attrs, "\n".join(body) + "\n", start + 1))
        i += 1
    return blocks


# ---------------------------------------------------------------------------
# Fragments
# ---------------------------------------------------------------------------

def render(items, path):
    out = [HEADER]
    for kind, n, parts in items:
        if kind == "fn":
            out.append(f"[[maybe_unused]] static void fragment_{n}({PARAMS}) {{ {{\n")
        for line, text in parts:
            out.append(f'#line {line} "{path}"\n{text}')
        if kind == "fn":
            out.append("} }\n")
    return "".join(out)


def fragment_units(ch):
    """(source, block, expectation) for each file to compile: the chapter's
    fragments together, expected to compile, and one for each `fails` block."""
    items, units, n = [], [], 0
    for b in ch.blocks:
        if b.lang != "cpp" or "file" in b.attrs or "nocheck" in b.attrs:
            continue
        part = (b.line, b.text)
        last_fn = max((i for i, item in enumerate(items) if item[0] == "fn"), default=None)
        if "cont" in b.attrs and last_fn is None:
            ch.fail(b.line, "`cont` has no fragment before it to continue")
            continue
        fails = b.attrs.get("fails") or "fails" in b.attrs
        if "decl" in b.attrs:
            now = items + [("decl", 0, [part])]
        elif "cont" in b.attrs:
            kind, m, parts = items[last_fn]
            now = items[:last_fn] + items[last_fn + 1:] + [(kind, m, parts + [part])]
        else:
            n += 1
            now = items + [("fn", n, [part])]
        if fails:
            units.append((render(now, ch.shown), b, fails))
            ch.count("must-fail")
        else:
            items = now
            ch.count("fragments")
    if items:
        units.append((render(items, ch.shown), None, None))
    return units


def compile_unit(compiler, file, source):
    with open(file, "w", encoding="utf-8") as f:
        f.write(source)
    r = subprocess.run([compiler, *FLAGS, file], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    return r.returncode, r.stdout


def clip(text, limit=40):
    lines = text.rstrip().split("\n")
    if len(lines) > limit:
        lines = lines[:limit] + [f"... ({len(lines) - limit} more lines)"]
    return "\n".join("    " + l for l in lines)


def judge(ch, block, expect, code, output):
    if block is None:
        if code != 0:
            ch.fail(0, "the fragments do not compile:\n" + clip(output))
        return
    # The errors must be the block's own, not those of something before it.
    last = block.line + block.text.count("\n")
    cited = {int(n) for n in re.findall(re.escape(ch.shown) + r":(\d+)", output)}
    if code == 0:
        ch.fail(block.line, "marked `fails`, but it compiles")
    elif not any(block.line <= n <= last for n in cited):
        ch.fail(block.line, "marked `fails`, but the errors are in what comes before it")
    elif expect is not True and expect not in output:
        ch.fail(block.line, f'fails, but not with "{expect}":\n' + clip(output))


# ---------------------------------------------------------------------------
# Projects
# ---------------------------------------------------------------------------

class Projects:
    def __init__(self, args, chapters):
        self.args = args
        self.dir = os.path.join(args.work, "projects")
        self.files = {}    # project -> {path: text}, as the document stands
        self.pieces = {}  # (project, path) -> [[part name or None, text]]
        self.dirty = set() # changed since they were last built
        self.built = {}    # project -> True, False, or None for skipped
        self.oat_prefix = None
        self.flags = {}
        for ch in chapters:
            for b in ch.blocks:
                name = b.attrs["file"].partition("/")[0] if isinstance(b.attrs.get("file"), str) else b.attrs.get("run")
                if isinstance(name, str):
                    self.flags.setdefault(name, set()).update(k for k in ("sdl3", "nobuild") if k in b.attrs)

    def sh(self, cmd, cwd, timeout=900):
        if self.args.verbose:
            print("+", cmd if isinstance(cmd, str) else " ".join(cmd), flush=True)
        # Its own process group, so a timeout ends what the command started too.
        p = subprocess.Popen(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                             errors="replace", start_new_session=True)
        try:
            out = p.communicate(timeout=timeout)[0]
            return p.returncode, out
        except subprocess.TimeoutExpired:
            os.killpg(p.pid, signal.SIGKILL)
            return -1, p.communicate()[0] + f"\n(timed out after {timeout} s)"

    def terminal(self, cmd, cwd, timeout=20):
        """Runs a shell command on a pseudo-terminal, so that its output is
        buffered and ordered the way the reader sees it."""
        if pty is None:
            return self.sh(["bash", "-c", cmd], cwd, timeout)
        if self.args.verbose:
            print("+", cmd, flush=True)
        master, slave = pty.openpty()
        p = subprocess.Popen(["bash", "-c", cmd], cwd=cwd, stdin=subprocess.DEVNULL, stdout=slave, stderr=slave,
                             start_new_session=True, env={**os.environ, "TERM": "dumb"})
        os.close(slave)
        out, deadline, note = b"", time.time() + timeout, ""
        while True:
            left = deadline - time.time()
            if left <= 0:
                os.killpg(p.pid, signal.SIGKILL)
                note = f"\n(timed out after {timeout} s)"
                break
            if select.select([master], [], [], left)[0]:
                try:
                    chunk = os.read(master, 65536)
                except OSError:  # Linux: nothing has the terminal open any more
                    break
                if not chunk:
                    break
                out += chunk
        os.close(master)
        code = p.wait()
        return (-1 if note else code), out.decode(errors="replace").replace("\r\n", "\n") + note

    def generator(self):
        return ["-G", "Ninja"] if shutil.which("ninja") else []

    def configure(self, cmd, cwd, build):
        """Runs CMake's configure step unless the build tree has had it; a tree
        configured another way (another compiler) starts again from nothing.
        Returns the output if it fails."""
        stamp, wanted = build + ".configured", "\n".join(cmd)
        if not (os.path.exists(os.path.join(build, "CMakeCache.txt")) and os.path.exists(stamp) and open(stamp).read() == wanted):
            shutil.rmtree(build, ignore_errors=True)
            code, out = self.sh(cmd, cwd)
            if code != 0:
                return out
            with open(stamp, "w") as f:
                f.write(wanted)
        return None

    def installed_oat(self):
        """(True, where oat is installed under the work directory) or (False,
        the output of the step that failed). Built once."""
        if self.oat_prefix is None:
            build, prefix = os.path.join(self.args.work, "oat-build"), os.path.join(self.args.work, "oat-install")
            posix = "OFF" if os.name == "nt" else "ON"
            out = self.configure(
                ["cmake", "-S", ROOT, "-B", build, *self.generator(), f"-DCMAKE_CXX_COMPILER={self.args.compiler}",
                 "-DOAT_BUILD_OS=OFF", f"-DOAT_BUILD_POSIX={posix}", "-DOAT_BUILD_TUI=ON", "-DOAT_BUILD_MATH=ON",
                 "-DOAT_BUILD_TESTS=OFF", "-DOAT_BUILD_EXAMPLES=OFF", "-DOAT_INSTALL=ON", f"-DCMAKE_INSTALL_PREFIX={prefix}"],
                ROOT, build)
            for step in ([] if out else [["cmake", "--build", build], ["cmake", "--install", build]]):
                code, out = self.sh(step, ROOT)
                if code != 0:
                    break
                out = None
            self.oat_prefix = (False, out) if out else (True, prefix)
        return self.oat_prefix

    def write(self, name):
        """Puts the project's files on disk, touching only what changed."""
        base = os.path.join(self.dir, name)
        manifest = os.path.join(base, ".guide_check")
        old = open(manifest).read().split("\n") if os.path.exists(manifest) else []
        for path in old:
            if path and path not in self.files[name] and os.path.isfile(os.path.join(base, path)):
                os.remove(os.path.join(base, path))
        for path, text in self.files[name].items():
            full = os.path.join(base, path)
            os.makedirs(os.path.dirname(full), exist_ok=True)
            if not os.path.exists(full) or open(full, encoding="utf-8").read() != text:
                with open(full, "w", encoding="utf-8") as f:
                    f.write(text)
        with open(manifest, "w") as f:
            f.write("\n".join(sorted(self.files[name])))
        return base

    def build(self, name):
        """True if it built, None if it was skipped, else the output."""
        base = self.write(name)
        flags = self.flags.get(name, ())
        if "nobuild" in flags or ("sdl3" in flags and not self.args.sdl3):
            return None
        lists = self.files[name].get("CMakeLists.txt")
        if lists is None:
            return "the project has no CMakeLists.txt"
        build = os.path.join(base, "build")
        configure = ["cmake", "-S", ".", "-B", "build", *self.generator(), f"-DCMAKE_CXX_COMPILER={self.args.compiler}",
                     f"-DFETCHCONTENT_SOURCE_DIR_OAT={ROOT}"]
        if "third_party/oat" in lists:
            link = os.path.join(base, "third_party", "oat")
            os.makedirs(os.path.dirname(link), exist_ok=True)
            if not os.path.islink(link):
                os.symlink(ROOT, link)
        if "find_package(oat" in lists:
            ok, prefix = self.installed_oat()
            if not ok:
                return "installing oat for find_package failed:\n" + prefix
            configure.append(f"-DCMAKE_PREFIX_PATH={prefix}")
        out = self.configure(configure, base, build)
        if out:
            return out
        code, out = self.sh(["cmake", "--build", "build"], base)
        return True if code == 0 else out

    def keep(self, name, ch):
        """Copies what the project built to bin/<guide>/<chapter>/ under the
        work directory. A project that several chapters build has a program
        for each of them there, which is what the screenshots run."""
        build = os.path.join(self.dir, name, "build")
        guide, chapter = os.path.normpath(ch.path).split(os.sep)[-2:]
        out = os.path.join(self.args.work, "bin", guide, os.path.splitext(chapter)[0])
        for entry in os.scandir(build):
            if entry.is_file() and os.access(entry.path, os.X_OK) and os.path.splitext(entry.name)[1] in ("", ".exe"):
                os.makedirs(out, exist_ok=True)
                shutil.copy2(entry.path, os.path.join(out, entry.name))

    def ensure_built(self, name, ch, line):
        if name in self.dirty or name not in self.built:
            self.dirty.discard(name)
            result = self.build(name)
            self.built[name] = result if result in (True, None) else False
            if result is None:
                ch.count("skipped")
            elif result is True:
                ch.count("builds")
                self.keep(name, ch)
            else:
                ch.fail(line, f"project {name} does not build:\n" + clip(result))
        return self.built[name]

    def run(self, ch, b):
        name = b.attrs["run"]
        if name not in self.files:
            ch.fail(b.line, f"run={name}: no block has given that project a file yet")
            return
        built = self.ensure_built(name, ch, b.line)
        if not built:
            if built is False:
                ch.fail(b.line, f"not run: project {name} did not build")
            return
        commands = []
        for text in b.text.rstrip("\n").split("\n"):
            if text.startswith("$ "):
                commands.append((text[2:], []))
            elif commands:
                commands[-1][1].append(text.rstrip())
            elif text.strip():
                ch.fail(b.line, "a run block starts with a `$ ` command line")
                return
        for i, (cmd, expected) in enumerate(commands):
            want = int(b.attrs.get("exit", 0)) if i == len(commands) - 1 else 0
            code, out = self.terminal(cmd, os.path.join(self.dir, name))
            actual = [l.rstrip() for l in out.split("\n")]
            while actual and not actual[-1]:
                actual.pop()
            while expected and not expected[-1]:
                expected.pop()
            ch.count("commands")
            if code != want:
                ch.fail(b.line, f"`{cmd}` exited with {code}, not {want}:\n" + clip(out))
            elif not same(expected, actual):
                diff = difflib.unified_diff(expected, actual, "the guide", "the program", lineterm="")
                ch.fail(b.line, f"`{cmd}` prints something else:\n" + clip("\n".join(diff)))

    def chapter(self, ch, checked):
        changed = {}  # project -> the line of the last block that changed it
        for b in ch.blocks:
            file = b.attrs.get("file")
            if isinstance(file, str):
                name, _, path = file.partition("/")
                parts = path.split("/")
                if not name or not path or name in (".", "..") or ".." in parts or "" in parts:
                    ch.fail(b.line, f"file={file}: expected <project>/<path inside it>")
                    continue
                files = self.files.setdefault(name, {})
                # A file is a list of parts, so that a named one can be replaced where it stands.
                pieces = self.pieces.setdefault((name, path), [])
                part = b.attrs.get("part") if isinstance(b.attrs.get("part"), str) else None
                if "append" in b.attrs:
                    pieces.append([part, b.text])
                elif part:
                    old = [piece for piece in pieces if piece[0] == part]
                    if old:
                        old[0][1] = b.text
                    elif not pieces:
                        pieces.append([part, b.text])  # the first part of a new file
                    else:
                        ch.fail(b.line, f"file={file} part={part}: the file has no part of that name to replace")
                        continue
                else:
                    pieces[:] = [[None, b.text]]
                text = "\n".join(piece[1] for piece in pieces)
                if files.get(path) != text:
                    files[path] = text
                    self.dirty.add(name)
                    changed[name] = b.line
            elif b.lang == "console" and isinstance(b.attrs.get("run"), str) and checked:
                self.run(ch, b)
        for name, line in changed.items() if checked else ():
            if name in self.dirty:
                self.ensure_built(name, ch, line)


def same(expected, actual):
    """Line by line, where an expected `...` is any number of lines."""
    at = {0}  # the positions in `actual` the lines of `expected` so far can end at
    for line in expected:
        if line == "...":
            at = set(range(min(at), len(actual) + 1)) if at else at
        else:
            at = {j + 1 for j in at if j < len(actual) and actual[j] == line}
    return len(actual) in at


# ---------------------------------------------------------------------------

def check_pins(ch, fix):
    wrong = [(ch.source[:m.start()].count("\n") + 1, m.group(2)) for m in PIN.finditer(ch.source) if m.group(2) != VERSION]
    if wrong and fix:
        with open(ch.path, "w", encoding="utf-8") as f:
            f.write(PIN.sub(lambda m: m.group(1) + VERSION, ch.source))
        print(f"{ch.shown}: {len(wrong)} GIT_TAG set to v{VERSION}")
    for line, version in wrong:
        ch.fail(line, f"GIT_TAG v{version}, but oat is {VERSION}: run tools/guide_check.py --fix-version")


def main():
    p = argparse.ArgumentParser(description="Compile and run the code in the guides.")
    p.add_argument("--compiler", default=os.environ.get("CXX") or "c++")
    p.add_argument("--root", default=os.path.join(ROOT, "docs", "guide"))
    p.add_argument("--work", default=os.path.join(ROOT, "build", "guide-check"))
    p.add_argument("--only", default="", help="only chapters whose path contains this")
    p.add_argument("--jobs", type=int, default=os.cpu_count() or 1)
    p.add_argument("--sdl3", action="store_true", help="also build the projects marked sdl3")
    p.add_argument("--fix-version", action="store_true", help="rewrite every GIT_TAG to oat's version, and stop")
    p.add_argument("-v", "--verbose", action="store_true")
    args = p.parse_args()
    args.work = os.path.abspath(args.work)

    started = time.time()
    paths = sorted(os.path.join(d, f) for d, _, files in os.walk(args.root) for f in files if f.endswith(".md"))
    chapters = [Chapter(path) for path in paths]
    if not chapters:
        sys.exit(f"guide_check: no .md files under {args.root}")
    for ch in chapters:
        check_pins(ch, args.fix_version)
    if args.fix_version:
        return
    checked = [ch for ch in chapters if args.only in ch.path]

    # The fragments compile on other threads while the projects build on this one.
    fragments = os.path.join(args.work, "fragments")
    os.makedirs(fragments, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(args.jobs) as pool:
        pending = []
        for ch in checked:
            stem = os.path.join(fragments, re.sub(r"[^A-Za-z0-9.-]+", "_", os.path.relpath(ch.path, args.root)))
            for i, (source, block, expect) in enumerate(fragment_units(ch)):
                file = f"{stem}.{'all' if block is None else f'fails{i}'}.cpp"
                pending.append((ch, block, expect, pool.submit(compile_unit, args.compiler, file, source)))
        projects = Projects(args, chapters)
        for ch in chapters:
            projects.chapter(ch, ch in checked)
        for ch, block, expect, future in pending:
            judge(ch, block, expect, *future.result())

    total, failures = {}, 0
    width = max(len(ch.shown) for ch in checked) if checked else 0
    for ch in checked:
        counts = ", ".join(f"{n} {what}" for what, n in ch.counts.items()) or "nothing to check"
        print(f"{ch.shown:<{width}}  {'FAIL' if ch.failures else 'ok  '}  {counts}")
        for failure in sorted(ch.failures, key=lambda f: int((re.match(r".*?:(\d+): ", f) or [0, 0])[1])):
            print("  " + failure)
        failures += len(ch.failures)
        for what, n in ch.counts.items():
            total[what] = total.get(what, 0) + n
    counts = ", ".join(f"{n} {what}" for what, n in total.items())
    print(f"guide_check: {len(checked)} files, {counts or 'nothing to check'}; {failures} failed; {time.time() - started:.1f} s")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
