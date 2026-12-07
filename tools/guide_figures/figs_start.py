"""Figures for the first guide, Start here."""
from .lib import Figure, text_w

SIGNAL = "#e2ae68"  # the words to look for, on the dark terminal strip in both colour schemes


def caption(f, y, number, lines):
    """The numbered sentence under an animated figure; a list gives it a second line."""
    if isinstance(lines, str):
        lines = [lines]
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + "".join(f.text(chip.right + 12, y + i * 26, line, 18, "ink") for i, line in enumerate(lines))


def command(f, right, y, text):
    """A one-line dark strip with a shell command, its right edge at `right`."""
    w = text_w(text, 16, "mono") + 56
    f.used.add(("f", "matcha"))
    return (f.rect(right - w, y, w, 36, fill="term", stroke="ink", r=6)
            + f.text(right - w + 16, y + 24, f'<tspan class="f-matcha">$</tspan> {text}', 16, "termtx", "mono", 600,
                     raw=True))


def hello_memory():
    f = Figure("hello-memory", 960, 540, "The hello program's memory: the array squares is three fields on the stack "
               "that point at eight slots on the heap, which the five pushes fill one by one; the string line "
               "points at a block of its own")
    f.add(f.text(40, 54, "Where the squares live", 26, weight=700),
          f.text(40, 104, "the stack: main()'s variables", 16, "tx2"),
          f.text(400, 104, "the heap: blocks that h handed out", 16, "tx2"))
    squares = [1, 4, 9, 16, 25]
    text = list("1 4 9 16 25 ")
    plan = [  # (elements pushed, text built, the statement, the sentence)
        (0, False, "Array<u32> squares;", "Before the loop, squares is 16 bytes of zeros. Nothing is on the heap."),
        (1, False, "squares.push(1, h);", "The first push finds no room, so the array asks h for a block of 8 slots."),
        (2, False, "squares.push(4, h);", "The second finds a free slot. Nothing is allocated: only len changes."),
        (3, False, "squares.push(9, h);", "Each push copies its value into the next slot, 4 bytes along."),
        (4, False, "squares.push(16, h);", "The h is still passed: any push may be the one that needs more room."),
        (5, False, "squares.push(25, h);", "Five pushes, one allocation. len is 5 and cap is 8: three slots to spare."),
        (5, True, 'line.appendf(h, "%u ", n);', "appendf builds the text in a block of its own and ends it with a 0 byte."),
    ]
    frames = []
    for i, (count, built, statement, sentence) in enumerate(plan):
        out = [f.code(920 - text_w(statement, 17, "mono"), 52, statement, 17)]
        # squares: a pointer and two 32-bit counts.
        changed = "hi" if 0 < count and not built else "used"
        s = f.cells(40, 140, ["●" if count else "null", count, 8 if count else 0], widths=[110, 65, 65],
                    index=["data", "len", "cap"], states=["used", changed, "hi" if count == 1 else "used"])
        out += [s, f.text(40, s.bottom + 26, "Array<u32> squares", 16, "tx2", "mono")]
        if count:
            states = ["used"] * count + ["empty"] * (8 - count)
            if not built:
                states[count - 1] = "hi"
            block = f.cells(400, 140, squares[:count] + [""] * (8 - count), w=60, states=states, index=True,
                            caption="one block of 8 slots, 4 bytes each")
            out += [block, f.arrow(s.right + 4, s.my, block.left - 2, block.my)]
        # line: the same three fields, for characters.
        l = f.cells(40, 318, ["●" if built else "null", 12 if built else 0, 16 if built else 0], widths=[110, 65, 65],
                    index=["data", "len", "cap"], states=["used", "hi", "hi"] if built else None)
        out += [l, f.text(40, l.bottom + 26, "StrBuf line", 16, "tx2", "mono")]
        if built:
            chars = text + ["\\0"] + [""] * 3
            states = ["taro"] * 12 + ["hi"] + ["empty"] * 3
            bytes_ = f.cells(400, 318, chars, w=32, states=states, size=16,
                             caption="12 characters, a 0 byte, and room for 3 more")
            out += [bytes_, f.arrow(l.right + 4, l.my, bytes_.left - 2, bytes_.my)]
        out.append(caption(f, 492, i + 1, sentence))
        frames.append("".join(out))
    f.add(f.steps(frames, 2.8))
    return f


def libraries():
    f = Figure("start-libraries", 960, 480, "The six oat libraries: oat::core is the foundation and needs nothing; "
               "oat::tui, oat::math and the two OS backends oat::sdl3 and oat::posix stand on it, and a program "
               "links one backend; oat::net stands on oat::sdl3")
    f.add(f.text(40, 54, "Six libraries, one foundation", 26, weight=700))
    core = f.box(40, 362, 880, 84, "oat::core", "honey", font="mono",
                 sub="arrays, maps, strings, pools, arenas, sorting: needs nothing but a compiler")
    tui = f.box(40, 214, 186, 76, "oat::tui", "berry", sub="terminal UI", font="mono")
    math = f.box(240, 214, 186, 76, "oat::math", "peach", sub="signal math", font="mono")
    group = f.rect(452, 200, 468, 104, fill=None, stroke="tx3", width=1.5, r=10, dashed=True)
    sdl3 = f.box(466, 214, 200, 76, "oat::sdl3", "sky", sub="games · needs SDL3", font="mono")
    posix = f.box(702, 214, 204, 76, "oat::posix", "sky", sub="servers · no Windows", font="mono")
    net = f.box(466, 84, 200, 70, "oat::net", "sky", sub="needs SDL3_net", font="mono")
    f.add(group, core, tui, math, sdl3, posix, net,
          f.text(684, 258, "or", 17, "tx2", anchor="middle", italic=True),
          f.text(920, 186, "<oat/os.h>: a program links one of the two", 16, "tx2", anchor="end"),
          f.text(40, 186, "each needs only the core", 16, "tx2"))
    for box in (tui, math, sdl3, posix):
        f.add(f.arrow(box.mx, box.bottom + 6, box.mx, core.top - 4, "tx2"))
    f.add(f.arrow(net.mx, net.bottom + 6, net.mx, sdl3.top - 4, "tx2"),
          f.text(tui.mx + 14, 334, "stands on", 16, "tx2"))
    return f


def toolchain():
    f = Figure("start-toolchain", 960, 462, "The four tools: CMake reads CMakeLists.txt and has Git download oat, "
               "the build tool runs the compiler on each source file, and the result is the program")
    f.add(f.text(40, 54, "Four tools, two commands", 26, weight=700))
    steps = [
        ("cmake -S . -B build", "CMake reads CMakeLists.txt, has Git download oat, and writes a plan into build/."),
        ("cmake --build build", "The build tool follows the plan: it runs the compiler once for each source file."),
        ("./build/hello", "What comes out is an ordinary program. Run it."),
    ]
    frames = []
    for i, (cmd, sentence) in enumerate(steps):
        on = lambda *at: "matcha" if i in at else None
        files = f.box(40, 150, 160, 96, color=on(0))
        cmake = f.box(232, 150, 140, 96, "CMake", on(0), sub="3.29 or newer")
        tool = f.box(404, 150, 180, 96, "a build tool", on(1), sub="Make, Ninja, MSBuild")
        compiler = f.box(616, 150, 160, 96, "a compiler", on(1), sub="GCC, Clang, MSVC")
        program = f.box(808, 150, 112, 96, "hello", on(2), sub="the program", font="mono")
        git = f.box(232, 312, 140, 64, "Git", on(0), sub="downloads oat")
        out = [files, cmake, tool, compiler, program, git, command(f, 920, 30, cmd),
               f.text(files.mx, 190, "CMakeLists.txt", 16, "ink", "mono", anchor="middle"),
               f.text(files.mx, 218, "src/main.cpp", 16, "ink", "mono", anchor="middle"),
               f.text(files.mx, 136, "your project", 16, "tx2", anchor="middle")]
        for a, b, step in ((files, cmake, 0), (cmake, tool, 1), (tool, compiler, 1), (compiler, program, 1)):
            active = i == step
            out.append(f.arrow(a.right + 6, a.my, b.left - 3, b.my, "matcha" if active else "tx3", flow=active))
        out.append(f.arrow(git.mx, git.top - 3, git.mx, cmake.bottom + 7, "matcha" if i == 0 else "tx3", flow=i == 0))
        out.append(caption(f, 424, i + 1, sentence))
        frames.append("".join(out))
    f.add(f.steps(frames, 3.6))
    return f


def build_pipeline():
    f = Figure("start-build-pipeline", 960, 500, "A build set up by oat_use: CMakeLists.txt is read once; then on "
               "every build the lint checks the sources, oat's headers are precompiled, each source file is "
               "compiled with them in front, and the objects are linked with liboat.a into the program")
    f.add(f.text(40, 54, "What oat_use adds to a build", 26, weight=700),
          f.code(920 - text_w("oat_use(hello LINT src)", 17, "mono"), 52, "oat_use(hello LINT src)", 17, lang="cmake"))
    stages = [  # (name, reads, makes, the sentence)
        ("configure", "CMakeLists.txt", "the plan",
         ["cmake -S . -B build reads CMakeLists.txt once.", "oat_use puts the lint, the precompiled header and liboat.a into the plan."]),
        ("lint", "src/*.h  *.cpp", "ok, or stop",
         ["LINT src: every build starts by reading your sources as text.",
          "An #include <...>, a std:: or a .value() stops the build here."]),
        ("precompile", "<oat/oat.h>", "cmake_pch.hxx",
         ["oat's headers, and the ones you added, are compiled once", "and kept. They change rarely, so this step rarely repeats."]),
        ("compile", "main.cpp", "main.cpp.o",
         ["Each source file is compiled with the precompiled header in", "front of it. That is why main.cpp includes nothing."]),
        ("link", "*.o  liboat.a", "hello",
         ["The objects are joined with liboat.a, oat's own code,", "compiled separately and optimized even in a Debug build."]),
    ]
    xs = [40 + i * 180 for i in range(5)]
    f.add(f.brace(xs[0], xs[0] + 160, 146, "once", below=False),
          f.brace(xs[1], xs[4] + 160, 146, "every cmake --build build", below=False))
    frames = []
    for i, (_, _, _, sentence) in enumerate(stages):
        out = []
        for j, (name, reads, makes, _) in enumerate(stages):
            box = f.box(xs[j], 166, 160, 64, name, "matcha" if j == i else None)
            out += [box,
                    f.text(box.mx, 262, reads, 16, "tx2", "mono", anchor="middle"),
                    f.text(box.mx, 284, "↓", 16, "tx3", anchor="middle"),
                    f.text(box.mx, 310, makes, 16, "ink", "mono", 600 if j == i else None, anchor="middle")]
            if j:
                out.append(f.arrow(xs[j] - 16, 198, xs[j] - 3, 198, "matcha" if j == i else "tx3", width=2))
        out.append(caption(f, 408, i + 1, sentence))
        frames.append("".join(out))
    f.add(f.steps(frames, 4.2, rest=1))
    return f


def error_stages():
    f = Figure("start-error-stages", 960, 446, "The four stages of a build and how each one's errors begin: "
               "configuring prints CMake Error at, the lint prints oat lint, the compiler prints file, line, "
               "column and error, and the running program prints oat assert failed")
    f.add(f.text(40, 54, "Which stage stopped", 26, weight=700),
          f.text(920, 52, "read the first error, not the last", 16, "tx2", anchor="end"))
    rows = [  # (stage, command, colour, text before, the words to look for, text after)
        ("1. Configure", "cmake -S . -B build", "sky", "", "CMake Error at", " CMakeLists.txt:1 (cmake_minimum_required):"),
        ("2. Lint", "cmake --build build", "honey", "src/main.cpp:1: ", "oat lint:", " #include &lt;vector&gt;"),
        ("3. Compile", "cmake --build build", "peach", "src/main.cpp:5:23: ", "error:", " cannot bind non-const lvalue ..."),
        ("4. Run", "./build/hello", "berry", "oat/array.h:133: ", "oat assert failed:", " i &lt; len"),
    ]
    for i, (stage, cmd, colour, before, words, after) in enumerate(rows):
        y = 92 + i * 86
        box = f.box(40, y, 250, 62, color=colour)
        strip = f.rect(326, y, 594, 62, fill="term", stroke="ink", r=6)
        line = f'{before}<tspan fill="{SIGNAL}" font-weight="700">{words}</tspan>{after}'
        f.add(f.shadow(326, y, 594, 62), strip, box,
              f.text(56, y + 26, stage, 17, weight=600),
              f.text(56, y + 49, cmd, 16, "tx2", "mono"),
              f.text(344, y + 37, line, 16, "termtx", "mono", raw=True),
              f.arrow(box.right + 6, box.my, strip.left - 3, strip.my, "tx2"))
        if i:
            f.add(f.arrow(165, y - 20, 165, y - 3, "tx2"))
    return f


FIGURES = {"hello-memory": hello_memory, "start-libraries": libraries, "start-toolchain": toolchain,
           "start-build-pipeline": build_pipeline, "start-error-stages": error_stages}
