"""Figures for the guide "Shipping it"."""
from xml.sax.saxutils import escape

from .lib import Figure


def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


def three_ways():
    f = Figure("shipping-three-ways", 960, 500, "Three ways to get oat into a build: downloaded by FetchContent, "
               "kept as a folder in the repository, or installed once and found by find_package; all three end "
               "in the same oat_use line")
    f.add(f.text(40, 54, "Three ways to get oat", 26, weight=700))
    ways = [  # the CMake call, colour, where the source is, how it got there, when it is compiled, where
        ("FetchContent", "matcha", "build/_deps/oat-src", "downloaded when you configure",
         "compiled with your program", "by every clean build"),
        ("add_subdirectory", "sky", "third_party/oat", "a folder in your repository",
         "compiled with your program", "by every clean build"),
        ("find_package", "taro", "~/oat-0.2.5", "installed by cmake --install",
         "compiled once, on its own", "your build only links it"),
    ]
    width, gap = 268, 38
    bar = f.box(40, 392, 880, 76, color="honey")
    for i, (call, colour, path, how, when, where) in enumerate(ways):
        x = 40 + i * (width + gap)
        number = f.chip(x, 80, str(i + 1), colour, 16, filled=True)
        source = f.box(x, 126, width, 84, path, colour, sub=how, font="mono", size=17)
        compiled = f.box(x, 256, width, 84, when, None, sub=where, size=18)
        f.add(number, f.text(number.right + 10, 102, call, 18, "ink", "mono", 600), source, compiled,
              f.arrow(source.mx, source.bottom + 6, source.mx, compiled.top - 4, colour, flow=True),
              f.arrow(compiled.mx, compiled.bottom + 6, compiled.mx, bar.top - 4, colour, flow=True))
    f.add(bar, f.code(bar.x + 24, bar.y + 34, "oat_use(about LINT src)", 19, lang="cmake"),
          f.text(bar.x + 24, bar.y + 60, "the same line, whichever way oat arrived", 16, "tx2"))
    at = bar.right - 20
    for name in ("oat::os", "oat::math", "oat::tui", "oat::core"):
        chip = f.chip(0, 0, name, "tan", 16)
        at -= chip.w
        f.add(f.chip(at, bar.y + 22, name, "tan", 16))
        at -= 10
    return f


def arena_poison():
    f = Figure("shipping-arena-poison", 960, 520, "A pointer into an arena outlives reset(): the bytes are still "
               "there, so the program reads them without crashing, unless AddressSanitizer is on and oat has "
               "marked them as poisoned")
    f.add(f.text(40, 54, "A stale pointer into an arena", 26, weight=700),
          f.text(920, 52, "build with -fsanitize=address", 16, "tx2", "mono", anchor="end"))
    lines = ["readings.push(Reading{21.5f, 1}, temp);",
             "Reading* first = &readings[0];",
             "frame.reset();",
             'printf("%.1f\\n", first->celsius);']
    left, top, width = 40, 344, 880
    first_w = 230
    sentences = [
        "The reading is the first thing in the arena's block.",
        "first holds the address of those eight bytes.",
        "reset() takes the bytes back. oat tells AddressSanitizer they are off limits.",
        "Reading through first now stops the program, on the line that did it.",
    ]
    frames = []
    for i, sentence in enumerate(sentences):
        gone = i >= 2
        out = f.code_window(40, 84, 500, lines, "main.cpp", size=16, mark={i: "berry" if i == 3 else "honey"})
        out += f.cells(left, top, ["21.5, 1" if not gone else "21.5, 1", "free"], h=56, widths=[first_w, width - first_w],
                       states=["freed" if gone else "matcha", "empty"], size=17)
        out += f.text(left, top - 14, "the arena's block", 16, "tx2")
        if gone:
            out += f.text(left + first_w / 2, top + 80, "poisoned", 16, "berry", "mono", 600, "middle")
        else:
            out += f.text(left + first_w / 2, top + 80, "readings[0]", 16, "tx2", "mono", None, "middle")
        if i >= 1:
            colour = "berry" if gone else "ink"
            pointer = f.box(590, 250, 110, 40, "first", "berry" if gone else None, font="mono", size=17, shadow=False)
            out += pointer
            out += f.arrow(pointer.left - 2, pointer.my, left + first_w - 40, top - 6, colour, elbow="hv", dashed=gone)
        if i == 2:
            out += f.note(590, 96, 330, ["Without the sanitizer nothing marks", "them: the read still gives 21.5,",
                                         "until something else is put there."], "honey", title="Still readable")
        if i == 3:
            out += f.note(590, 96, 330, ["use-after-poison", "READ of size 4", "main.cpp:20 in main"], "berry",
                          title="AddressSanitizer")
        out += caption(f, 474, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.4))
    return f


def gdb_window(f, x, y, w, title, lines, size=16):
    """A terminal window of a debugger session: lines that start with (gdb) are what was typed."""
    step = round(size * 1.5)
    h = 34 + 18 + step * len(lines) + 10
    out = f.window(x, y, w, h, title, "term")
    f.used.add(("f", "matcha"))
    for i, line in enumerate(lines):
        ly = y + 34 + 14 + size + i * step
        if line.startswith("(gdb) "):
            body = f'<tspan class="f-matcha">(gdb)</tspan> {escape(line[6:])}'
            out += f.text(x + 22, ly, body, size, "termtx", "mono", 600, raw=True)
        else:
            out += f.text(x + 22, ly, line, size, "termtx", "mono", opacity=0.82)
    return out, h


def visualizers():
    f = Figure("shipping-visualizers", 960, 560, "The same three variables printed in GDB without and with oat's "
               "visualizers: the fields of the struct, then the elements")
    f.add(f.text(40, 54, "What a debugger shows", 26, weight=700),
          f.text(920, 52, "oat_visualizer_demo", 16, "tx2", "mono", anchor="end"))
    before = ["(gdb) print array",
              "$1 = {data = 0x5555555702b0, len = 3, cap = 8}",
              "(gdb) print map",
              "$2 = {raw = {entries = 0x555555570320, hashes = 0x555555570380, len = 2, cap = 8}}",
              "(gdb) print str",
              '$3 = {data = 0x555555570420 "hello oat", len = 9, cap = 10}']
    after = ["(gdb) source debug/oat_gdb.py",
             "(gdb) print array",
             "$4 = len=3 cap=8 = {{id = 0, hp = 10}, {id = 1, hp = 20}, {id = 2, hp = 30}}",
             "(gdb) print map",
             "$5 = len=2 = {[42] = {id = 42, hp = 1.5}, [7] = {id = 7, hp = 2.5}}",
             "(gdb) print str",
             '$6 = "hello oat"']
    first, h = gdb_window(f, 40, 84, 880, "without: the struct's fields", before)
    second, _ = gdb_window(f, 40, 84 + h + 26, 880, "with: the elements", after)
    f.add(first, second)
    return f


def platforms():
    f = Figure("shipping-platforms", 960, 560, "Which oat libraries can be built on Linux, macOS and Windows: "
               "core, tui and math everywhere, the posix backend on Linux and macOS only, the sdl3 backend and "
               "net wherever SDL3 is installed")
    f.add(f.text(40, 54, "What can be built where", 26, weight=700))
    label_w, cell_w, left = 250, 210, 40
    columns = ["Linux", "macOS", "Windows"]
    for i, name in enumerate(columns):
        f.add(f.text(left + label_w + i * cell_w + cell_w / 2, 104, name, 19, "ink", weight=700, anchor="middle"))
    yes, sdl, no = "matcha", "honey", "berry"
    rows = [
        ("oat::core", "containers, memory, strings", [("yes", yes), ("yes", yes), ("yes", yes)]),
        ("oat::tui", "terminal UI", [("yes", yes), ("yes", yes), ("Windows 10 1809+", yes)]),
        ("oat::math", "signal math", [("yes", yes), ("yes", yes), ("yes", yes)]),
        ("oat::posix", "OS backend, no dependencies", [("yes", yes), ("yes", yes), ("refused", no)]),
        ("oat::sdl3", "OS backend over SDL3", [("needs SDL3", sdl), ("needs SDL3", sdl), ("needs SDL3", sdl)]),
        ("oat::net", "sockets for the sdl3 backend", [("needs SDL3_net", sdl), ("needs SDL3_net", sdl),
                                                    ("needs SDL3_net", sdl)]),
    ]
    y, step = 124, 58
    for name, what, cells in rows:
        f.add(f.text(left, y + 22, name, 18, "ink", "mono", 600),
              f.text(left, y + 42, what, 16, "tx2"),
              f.cells(left + label_w, y, [value for value, _ in cells], w=cell_w, h=46,
                      states=[state for _, state in cells], size=17, font="sans", shadow=False))
        y += step
    y += 8
    f.add(f.text(left, y + 28, "oldest compiler", 18, "ink", weight=600))
    for i, compilers in enumerate((["GCC 14", "Clang 19 with libstdc++"], ["Apple Clang 21"], ["Visual Studio 2022 17.8"])):
        cx = left + label_w + i * cell_w + cell_w / 2
        for j, line in enumerate(compilers):
            f.add(f.text(cx, y + (28 if len(compilers) == 1 else 18) + j * 22, line, 16, "ink", anchor="middle"))
    return f


FIGURES = {
    "shipping-three-ways": three_ways,
    "shipping-arena-poison": arena_poison,
    "shipping-visualizers": visualizers,
    "shipping-platforms": platforms,
}
