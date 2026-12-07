#!/usr/bin/env python3
"""Writes the README's two slideshows to docs/images: oat-light.svg and
oat-dark.svg for the top, and oat-shots-light.svg and oat-shots-dark.svg, which
shows the screenshots in docs/images/shots. Each slide is a group that a CSS animation shows in its turn;
GitHub serves SVG images with their styles but without scripts, which is all
this needs. Run from anywhere:  python3 tools/gen_readme_slides.py
"""
import base64
import math
import os
import re
from xml.sax.saxutils import escape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
W, H = 1200, 675
SECONDS = 7  # each slide
VERSION = re.search(r"project\(oat VERSION ([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)
MARK = re.search(r' d="([^"]+)"', open(os.path.join(ROOT, "docs/images/oat-mark.svg")).read()).group(1)

SANS = "Geist, Inter, system-ui, -apple-system, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "'Geist Mono', ui-monospace, 'SF Mono', SFMono-Regular, Menlo, Consolas, 'Liberation Mono', monospace"

# The colours of oat.im: a dark olive on cream, with tan between.
THEMES = {
    "light": dict(bg="#f4efe4", bg2="#e6dcc6", panel="#fffdf8", line="#d9cfb9", tx="#2d2d1f", tx2="#5c5844",
                  tx3="#8b8570", accent="#6f7d2c", tan="#b6a282", dim="#d9cfb9", kw="#8a4b12", ty="#3f6b2a",
                  st="#946200", nu="#a2401c", co="#8b8570", term="#23231a", termline="#3d3d2d", termtx="#e9e3d2"),
    "dark": dict(bg="#1c1c14", bg2="#12120c", panel="#26261b", line="#3d3d2d", tx="#f1ece0", tx2="#c9c1aa",
                 tx3="#8f8872", accent="#b9c86a", tan="#b6a282", dim="#3d3d2d", kw="#e2ae68", ty="#a9c97c",
                 st="#e6c98c", nu="#e8a074", co="#857f6a", term="#12120c", termline="#3d3d2d", termtx="#e9e3d2"),
}

KEYWORDS = {"if", "return", "using", "namespace", "for", "const", "auto", "static", "void", "set", "add_subdirectory",
            "target_link_libraries", "find_package", "target_precompile_headers", "oat_enable_lint"}
TOKEN = re.compile(r'(//.*$|#.*$)|("[^"]*")|(\b\d[\d.]*f?\b)|(\b[A-Za-z_][A-Za-z0-9_]*\b)')


def code_line(text):
    """One line of code as tspans, coloured by a small tokenizer."""
    out, at = [], 0
    for m in TOKEN.finditer(text):
        out.append(escape(text[at:m.start()]))
        word = m.group(0)
        if m.group(1):
            cls = "co"
        elif m.group(2):
            cls = "st"
        elif m.group(3):
            cls = "nu"
        elif word in KEYWORDS:
            cls = "kw"
        elif word[0].isupper() or word in {"u8", "u32", "u64", "f32"}:
            cls = "ty"
        else:
            cls = None
        out.append(f'<tspan class="{cls}">{escape(word)}</tspan>' if cls else escape(word))
        at = m.end()
    out.append(escape(text[at:]))
    return "".join(out)


def text(x, y, s, size=22, cls="tx", font="sans", weight=None, anchor=None, raw=False):
    attrs = f'x="{x}" y="{y}" class="{cls} {font}" font-size="{size}"'
    if weight:
        attrs += f' font-weight="{weight}"'
    if anchor:
        attrs += f' text-anchor="{anchor}"'
    return f'<text {attrs} xml:space="preserve">{s if raw else escape(s)}</text>'


def code(x, y, lines, size=21, step=31):
    return "".join(text(x, y + i * step, code_line(l), size, "tx", "mono", raw=True) for i, l in enumerate(lines))


def panel(x, y, w, h, cls="panel"):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="14" class="{cls}"/>'


def mark(x, y, size, cls="mk"):
    return f'<svg x="{x}" y="{y}" width="{size}" height="{size}" viewBox="0 0 270.93333 270.93333"><path class="{cls}" d="{MARK}"/></svg>'


def heading(title, sub):
    return text(64, 168, title, 46, "tx", "sans", 700) + text(64, 208, sub, 22, "tx2")


def bars(x, y, rows, unit, width=640, step=58, label_w=250):
    """rows: (label, value, emphasised). Bars are scaled to the largest value."""
    top = max(v for _, v, _ in rows)
    out = []
    for i, (label, value, strong) in enumerate(rows):
        yy = y + i * step
        w = max(6, width * value / top)
        out.append(text(x, yy + 24, label, 21, "tx" if strong else "tx2", "sans", 600 if strong else None))
        out.append(f'<rect x="{x + label_w}" y="{yy}" width="{w:.1f}" height="34" rx="6" class="{"bar" if strong else "bar2"}"/>')
        shown = f"{value:,.0f}" if value >= 100 else f"{value:.1f}"
        out.append(text(x + label_w + w + 14, yy + 24, f"{shown} {unit}", 21, "tx" if strong else "tx2", "mono"))
    return "".join(out)


def slide_title():
    chips = ["C++23", "no exceptions", "no RTTI", "Linux", "macOS", "Windows"]
    out = [mark(64, 150, 300)]
    out.append(text(400, 300, "oat", 150, "tx", "sans", 800))
    out.append(text(404, 356, "The parts of the C++ standard library a game uses,", 27, "tx2"))
    out.append(text(404, 392, "built to compile fast.", 27, "tx2"))
    x = 404
    for c in chips:
        w = 26 + 11.4 * len(c)
        out.append(f'<rect x="{x}" y="424" width="{w:.0f}" height="38" rx="19" class="chip"/>')
        out.append(text(x + w / 2, 449, c, 18, "tx2", "mono", anchor="middle"))
        x += w + 12
    return "".join(out)


def slide_containers():
    lines = [
        "Allocator h = heap();",
        "",
        "Array<Enemy> enemies;               // 16 bytes",
        "enemies.push(Enemy{.hp = 10}, h);   // the allocator goes to calls that grow",
        "",
        "Map<Sym, u32> score;                // flat, open addressing",
        'score.get_or_insert(names.intern("eric"), h) += 100;',
        "",
        'Result<Span<u8>> file = os::read_entire_file("levels/1.txt", temp);',
        "if (!file) return err(file.error());",
    ]
    return heading("Containers whose memory is optimized for speed", "Sixteen-byte arrays, flat maps, arenas, and errors as values.") + panel(64, 240, 1072, 350) + code(96, 290, lines)


def slide_compile():
    rows = [("oat", 324, True), ("std", 3190, False)]
    out = heading("Builds in a fraction of the time", "Every container, 20 element types, -O0.")
    out += panel(64, 240, 1072, 350) + bars(104, 330, rows, "ms", width=700, step=110, label_w=120)
    return out


def slide_debug():
    out = heading("Lightning-fast debug builds", "Nanoseconds per element at -O0.")
    out += panel(64, 240, 1072, 350)
    out += text(104, 300, "push", 20, "tx3", "mono") + bars(104, 340, [("oat", 2.80, True), ("std", 21.47, False), ("EASTL", 13.46, False)], "ns", width=240, step=70, label_w=110)
    out += text(640, 300, "map insert", 20, "tx3", "mono") + bars(640, 340, [("oat", 47.2, True), ("std", 251.7, False), ("EASTL", 188.2, False)], "ns", width=240, step=70, label_w=110)
    return out


def slide_tui():
    out = heading("A modern TUI in C++", "Bytes in, bytes out: a diffing renderer, layout, widgets, input, charts, images.")
    out += panel(64, 240, 1072, 350, "term")
    # Spectrum analyzer: bars with a ramp and peak marks.
    out += text(92, 276, "╭─ Spectrum ───────────────────────────────╮", 17, "tt", "mono")
    for i in range(40):
        v = 0.12 + 0.8 * math.exp(-((i - 7) / 4.0) ** 2) + 0.55 * math.exp(-((i - 22) / 3.0) ** 2) + 0.3 * math.exp(-((i - 33) / 2.5) ** 2)
        v = min(v, 1.0)
        h = 250 * v
        x = 100 + i * 13.2
        out += f'<rect x="{x:.1f}" y="{560 - h:.1f}" width="10" height="{h:.1f}" fill="url(#ramp)"/>'
        out += f'<rect x="{x:.1f}" y="{560 - h - 12:.1f}" width="10" height="3" class="peak"/>'
    # Eye diagram: traces of a filtered bit stream, two symbols wide.
    out += text(668, 276, "╭─ Eye diagram ──────────────────────╮", 17, "tt", "mono")
    for a, b, c in ((1, 1, 1), (1, -1, 1), (-1, 1, -1), (-1, -1, -1), (1, 1, -1), (-1, -1, 1), (1, -1, -1), (-1, 1, 1)):
        pts = []
        for s in range(61):
            t = s / 60.0 * 2
            level = a + (b - a) * 0.5 * (1 - math.cos(math.pi * min(1, t))) if t < 1 else b + (c - b) * 0.5 * (1 - math.cos(math.pi * (t - 1)))
            pts.append(f"{680 + t * 215:.1f},{430 - level * 100:.1f}")
        out += f'<polyline points="{" ".join(pts)}" class="eye"/>'
    return out


def slide_math():
    out = heading("Signal math on every vector width", "A 4,096-point complex FFT, in microseconds.")
    out += panel(64, 240, 1072, 350)
    out += text(104, 296, "Core i9-11900F", 20, "tx3", "mono")
    out += bars(104, 326, [("oat, AVX-512", 4.4, True), ("oat, AVX2", 6.2, True), ("oat, SSE2", 7.4, True), ("FFTW 3 (f64)", 8.0, False)], "\u00b5s", width=250, step=60, label_w=220)
    out += text(690, 296, "Apple M4 Pro", 20, "tx3", "mono")
    out += bars(690, 326, [("oat, NEON", 4.6, True), ("vDSP", 2.2, False)], "\u00b5s", width=170, step=60, label_w=130)
    return out


def slide_use():
    lines = [
        "add_subdirectory(third_party/oat)",
        "target_link_libraries(game PRIVATE oat::core oat::sdl3)",
        "target_precompile_headers(game PRIVATE <oat/oat.h> <oat/os.h>)",
        "",
        "# or installed, or from the vcpkg overlay port",
        "find_package(oat CONFIG REQUIRED)",
        "target_link_libraries(server PRIVATE oat::core oat::posix oat::tui oat::math)",
    ]
    out = heading("Drops into a CMake project", "A subdirectory, an installed package, or a vcpkg port. Static libraries, built as unity files.")
    return out + panel(64, 240, 1072, 350) + code(96, 300, lines, 20, 36)


def slide_tests():
    items = [
        ("Sanitizers", "ASan and UBSan over every test executable, TSan over the threaded ones"),
        ("Fuzzing", "seven libFuzzer harnesses that check properties, not only crashes"),
        ("Backends", "one set of OS tests, linked against sdl3 and against posix"),
        ("Rules", "every static assert has a file that must fail to compile"),
        ("Compilers", "GCC 14, Clang 19, Apple Clang and MSVC, warnings as errors"),
    ]
    out = heading("Tested and fuzzed", "Sanitizers, seven fuzz harnesses and four compilers, on every change.")
    out += panel(64, 240, 1072, 350)
    for i, (name, what) in enumerate(items):
        y = 300 + i * 58
        out += f'<circle cx="112" cy="{y - 7}" r="6" class="dot"/>' + text(136, y, name, 22, "tx", "sans", 700) + text(300, y, what, 21, "tx2")
    return out


SLIDES = [slide_title, slide_containers, slide_compile, slide_debug, slide_tui, slide_math, slide_use, slide_tests]


def shot(index, name, title, lines, where):
    """A screenshot on one side, alternating, and what it shows on the other."""
    data = base64.b64encode(open(os.path.join(ROOT, "docs", "images", "shots", name + ".jpg"), "rb").read()).decode()
    left = index % 2 == 1
    ix, tx = (64, 764) if left else (476, 64)
    out = f'<clipPath id="clip{index}"><rect x="{ix}" y="130" width="660" height="440" rx="10"/></clipPath>'
    out += f'<image x="{ix}" y="130" width="660" height="440" preserveAspectRatio="xMidYMid slice" clip-path="url(#clip{index})" href="data:image/jpeg;base64,{data}"/>'
    out += f'<rect x="{ix}" y="130" width="660" height="440" rx="10" class="frame"/>'
    y = 250
    for line in title:
        out += text(tx, y, line, 36, "tx", "sans", 700)
        y += 44
    y += 6
    for line in lines:
        out += text(tx, y, line, 21, "tx2")
        y += 31
    return out + text(tx, y + 20, where, 19, "tx3", "mono")


SHOTS = [
    lambda: shot(0, "sdr", ["A receiver", "display"], ["IQ samples through the FFT", "into a spectrum, a waterfall,", "a constellation and an eye", "diagram."], "examples/sdr"),
    lambda: shot(1, "charts", ["Charts from", "spans of f32"], ["Bars, lines, dots, a waveform,", "a spectrum, a heatmap, an eye", "diagram, a histogram, candles."], "<oat/tui/charts.h>"),
    lambda: shot(2, "dashboard", ["Images in", "the terminal"], ["Pixel art through Kitty", "graphics, Sixel or half blocks,", "beside tables, gauges and a log."], "examples/tui_dashboard"),
    lambda: shot(3, "fractal", ["Two pixels", "to a cell"], ["A heatmap in half blocks and", "truecolor. Only the cells that", "changed are sent."], "draw_heatmap"),
]


def chrome(index, count, brand=False):
    """What every slide carries: the mark, the address, and where it is in the show."""
    out = ""
    if index or brand:
        out += mark(60, 52, 44) + text(108, 86, "oat", 30, "tx", "sans", 800)
    out += text(64, 630, "github.com/oat-im/oat", 18, "tx3", "mono") + text(W - 64, 630, f"v{VERSION}", 18, "tx3", "mono", None, "end")
    gap, total = 8, W - 128
    seg = (total - gap * (count - 1)) / count
    for i in range(count):
        x = 64 + i * (seg + gap)
        out += f'<rect x="{x:.1f}" y="648" width="{seg:.1f}" height="4" rx="2" class="{"segd" if i < index else "seg"}"/>'
        if i == index:
            out += f'<rect x="{x:.1f}" y="648" width="{seg:.1f}" height="4" rx="2" class="segd fill"/>'
    return out


def build(theme, slides, title):
    c = THEMES[theme]
    n = len(slides)
    cycle = n * SECONDS
    on = 100.0 / n
    css = f"""
.sans{{font-family:{SANS}}} .mono{{font-family:{MONO}}}
.tx{{fill:{c['tx']}}} .tx2{{fill:{c['tx2']}}} .tx3{{fill:{c['tx3']}}} .mk{{fill:{c['tx']}}}
.kw{{fill:{c['kw']}}} .ty{{fill:{c['ty']}}} .st{{fill:{c['st']}}} .nu{{fill:{c['nu']}}} .co{{fill:{c['co']}}}
.panel{{fill:{c['panel']};stroke:{c['line']}}} .term{{fill:{c['term']};stroke:{c['termline']}}} .tt{{fill:{c['termtx']}}}
.chip{{fill:none;stroke:{c['tan']};stroke-width:1.5}} .bar{{fill:{c['accent']}}} .bar2{{fill:{c['tan']}}}
.dot{{fill:{c['accent']}}} .peak{{fill:{c['termtx']}}} .eye{{fill:none;stroke:#e2ae68;stroke-width:2.5;stroke-opacity:.55}}
.frame{{fill:none;stroke:{c['line']};stroke-width:1.5}} .seg{{fill:{c['dim']}}} .segd{{fill:{c['tx2']}}}
.s{{opacity:0;animation:show {cycle}s linear infinite backwards}}
.fill{{transform-box:fill-box;transform-origin:left;animation:fill {cycle}s linear infinite backwards;animation-delay:inherit}}
@keyframes show{{0%{{opacity:0}} 0.5%{{opacity:1}} {on - 0.5:.3f}%{{opacity:1}} {on:.3f}%{{opacity:0}} 100%{{opacity:0}}}}
@keyframes fill{{0%{{transform:scaleX(0)}} {on:.3f}%{{transform:scaleX(1)}} 100%{{transform:scaleX(1)}}}}
@media (prefers-reduced-motion:reduce){{.s,.fill{{animation:none}} .s:first-of-type{{opacity:1}}}}
"""
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" role="img">',
           f"<title>oat: {title} (animated, {n} slides, {SECONDS} s each)</title>",
           f"<style>{css}</style>",
           f'<defs><radialGradient id="bg" cx="50%" cy="45%" r="75%"><stop offset="0" stop-color="{c["bg"]}"/><stop offset="1" stop-color="{c["bg2"]}"/></radialGradient>'
           '<linearGradient id="ramp" gradientUnits="userSpaceOnUse" x1="0" y1="560" x2="0" y2="300"><stop offset="0" stop-color="#6f9a3a"/><stop offset=".6" stop-color="#e2ae68"/><stop offset="1" stop-color="#d9603a"/></linearGradient></defs>',
           f'<rect width="{W}" height="{H}" fill="url(#bg)"/>']
    for i, slide in enumerate(slides):
        out.append(f'<g class="s" style="animation-delay:{i * SECONDS}s">{chrome(i, n, slides is SHOTS)}{slide()}</g>')
    out.append("</svg>\n")
    return "".join(out)


for name in THEMES:
    for stem, slides, title in ((f"oat-{name}", SLIDES, "feature slideshow"), (f"oat-shots-{name}", SHOTS, "screenshots")):
        path = os.path.join(ROOT, "docs", "images", stem + ".svg")
        with open(path, "w") as f:
            f.write(build(name, slides, title))
        print(path, os.path.getsize(path), "bytes")
