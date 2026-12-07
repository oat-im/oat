"""Terminal screenshots as SVG: run a real program on a pseudo-terminal, keep
what its screen shows, and draw that as a dark terminal window.

    from . import term

    def shot_counter(find_bin):
        frames = term.capture([find_bin("counter")], 60, 16,
                              [(1.5, None), (0.4, b"+"), (0.4, b"+")], quit_keys=b"q")
        return term.render(frames, "counter")     # gen_guide_figures.py saves it

capture() needs the `pyte` package (pip install pyte) and a system with
pseudo-terminals, so Linux or macOS. render() and frames_from_ansi() need
neither a terminal nor a program.

Block elements, box-drawing lines and braille are drawn as shapes, not as
font glyphs, so bars and borders join without seams whatever font the reader
has; text runs are stretched to their cells with textLength for the same reason.
"""
import os
import re
import select
import signal
import struct
import subprocess
import time
import unicodedata
from xml.sax.saxutils import escape

from .lib import MONO, PALETTE, n

# The sixteen ANSI colours, tuned to sit with the guide's palette. Programs that
# use 256-colour or RGB values get exactly what they asked for.
ANSI = {
    "black": "#3a3a2c", "red": "#e0705a", "green": "#8fbf5a", "brown": "#e2ae68", "blue": "#6fa3d6",
    "magenta": "#b9a2e6", "cyan": "#6fc3d6", "white": "#d9d2be",
    "brightblack": "#857f6a", "brightred": "#f0906c", "brightgreen": "#a9c97c", "brightbrown": "#f0cf8c",
    "brightblue": "#93bce6", "brightmagenta": "#d0bff0", "brightcyan": "#9ad8e6", "brightwhite": "#fffdf8",
}
BOLD, DIM, ITALIC, UNDERLINE, STRIKE = 1, 2, 4, 8, 16

CW, CH, FONT = 9.0, 19.0, 15.0  # one cell, and the font size that fills it
PAD, BAR = 14, 34


class Cell:
    __slots__ = ("ch", "fg", "bg", "attrs")

    def __init__(self, ch=" ", fg=None, bg=None, attrs=0):
        self.ch, self.fg, self.bg, self.attrs = ch, fg, bg, attrs  # fg, bg: "#rrggbb" or None for the default

    def key(self):
        return (self.ch, self.fg, self.bg, self.attrs)


class Frame:
    """What a terminal shows at one moment: rows of Cell, cols by rows."""

    def __init__(self, cols, rows, cells, cursor=None):
        self.cols, self.rows, self.cells, self.cursor = cols, rows, cells, cursor

    def text(self):
        """The screen as plain text, for checking what was captured."""
        return "\n".join("".join(c.ch for c in row).rstrip() for row in self.cells)


# ---------------------------------------------------------------------------
# Capture
# ---------------------------------------------------------------------------

def _screen(cols, rows):
    import pyte

    class Screen(pyte.Screen):
        """pyte ignores SGR 2 (dim); this keeps it, as a mark on the foreground colour."""

        def __init__(self, *a, **kw):
            self.dim = False
            super().__init__(*a, **kw)

        def select_graphic_rendition(self, *attrs):
            i = 0
            if not attrs:
                self.dim = False
            while i < len(attrs):
                a = attrs[i]
                if a in (38, 48):  # an extended colour: skip its parameters
                    i += 3 if i + 1 < len(attrs) and attrs[i + 1] == 5 else 5
                    continue
                if a == 2:
                    self.dim = True
                elif a in (0, 22):
                    self.dim = False
                i += 1
            super().select_graphic_rendition(*attrs)
            fg = self.cursor.attrs.fg
            fg = fg[4:] if fg.startswith("dim:") else fg
            self.cursor.attrs = self.cursor.attrs._replace(fg=("dim:" + fg) if self.dim else fg)

        def reset(self):
            self.dim = False
            super().reset()

    screen = Screen(cols, rows)
    return screen, pyte.ByteStream(screen)


class _Strip:
    """Removes what pyte would print as text: APC, DCS, PM and SOS strings (Kitty graphics,
    Sixel, ...), kept across chunk boundaries."""

    def __init__(self):
        self.held = b""
        self.in_string = False

    def feed(self, data):
        data = self.held + data
        self.held = b""
        out = bytearray()
        i = 0
        while i < len(data):
            if self.in_string:
                end = data.find(b"\x1b\\", i)
                if end < 0:
                    if data.endswith(b"\x1b"):
                        self.held = b"\x1b"
                    return bytes(out)
                self.in_string = False
                i = end + 2
                continue
            esc = data.find(b"\x1b", i)
            if esc < 0:
                out += data[i:]
                break
            out += data[i:esc]
            if esc + 1 >= len(data):
                self.held = b"\x1b"
                break
            if data[esc + 1] in b"_P^X":
                self.in_string = True
                i = esc + 2
            else:
                out += data[esc:esc + 2]
                i = esc + 2
        return bytes(out)


def _color(value):
    if value == "default":
        return None
    if value in ANSI:
        return ANSI[value]
    return "#" + value if re.fullmatch(r"[0-9a-fA-F]{6}", value) else None


def _snapshot(screen):
    rows = []
    for y in range(screen.lines):
        line = screen.buffer[y]
        row = []
        for x in range(screen.columns):
            ch = line[x]
            fg, dim = ch.fg, False
            if fg.startswith("dim:"):
                fg, dim = fg[4:], True
            fg, bg = _color(fg), _color(ch.bg)
            if ch.reverse:
                fg, bg = (bg or "term"), (fg or "termtx")
            attrs = ((BOLD if ch.bold else 0) | (DIM if dim else 0) | (ITALIC if ch.italics else 0) |
                     (UNDERLINE if ch.underscore else 0) | (STRIKE if ch.strikethrough else 0))
            row.append(Cell(ch.data, fg, bg, attrs))  # data is "" for the right half of a wide glyph
        rows.append(row)
    cursor = None if screen.cursor.hidden else (screen.cursor.x, screen.cursor.y)
    return Frame(screen.columns, screen.lines, rows, cursor)


def frames_from_ansi(data, cols, rows):
    """One Frame from bytes a program wrote (escape sequences and all), without running anything."""
    screen, stream = _screen(cols, rows)
    if isinstance(data, str):
        data = data.encode()
    stream.feed(_Strip().feed(data.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")))
    return [_snapshot(screen)]


def capture(argv, cols, rows, steps, env=None, cwd=None, quit_keys=None, answer_queries=True):
    """Runs argv on a cols x rows pseudo-terminal and returns one Frame per step.

    steps           [(seconds, keys), ...]: type `keys` (bytes, or None), let the program run for
                    `seconds`, then take a snapshot
    env             extra environment variables; TERM=xterm-256color and COLORTERM=truecolor are set
    quit_keys       bytes to type at the end, e.g. b"q", before the program is sent SIGTERM
    answer_queries  reply to the terminal's "what are you" query (DA1) as a plain terminal without
                    graphics, so a tui::Application stops waiting for an answer at once
    """
    import fcntl
    import pty
    import termios

    master, slave = pty.openpty()
    fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))
    full_env = dict(os.environ, TERM="xterm-256color", COLORTERM="truecolor", LINES=str(rows), COLUMNS=str(cols))
    full_env.update(env or {})

    def child_setup():
        os.setsid()
        fcntl.ioctl(0, termios.TIOCSCTTY, 0)

    proc = subprocess.Popen(argv, stdin=slave, stdout=slave, stderr=slave, env=full_env, cwd=cwd,
                            preexec_fn=child_setup, close_fds=True)
    os.close(slave)
    screen, stream = _screen(cols, rows)
    strip = _Strip()
    frames = []
    alive = True

    def pump(seconds):
        nonlocal alive
        deadline = time.monotonic() + seconds
        while alive:
            left = deadline - time.monotonic()
            if left <= 0:
                break
            ready, _, _ = select.select([master], [], [], left)
            if not ready:
                break
            try:
                data = os.read(master, 65536)
            except OSError:
                data = b""
            if not data:
                alive = False
                break
            if answer_queries and b"\x1b[c" in data:
                os.write(master, b"\x1b[?62;22c")
            stream.feed(strip.feed(data))

    try:
        for seconds, keys in steps:
            if keys and alive:
                os.write(master, keys)
            pump(seconds)
            frames.append(_snapshot(screen))
        if quit_keys and alive:
            os.write(master, quit_keys)
            deadline = time.monotonic() + 1.5
            while alive and proc.poll() is None and time.monotonic() < deadline:
                pump(0.05)  # a program that is not read from blocks on its own output
    finally:
        if proc.poll() is None:
            proc.send_signal(signal.SIGTERM)
            try:
                proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
        os.close(master)
    return frames


# ---------------------------------------------------------------------------
# Glyphs drawn as shapes
# ---------------------------------------------------------------------------

L, H, D = 1, 2, 3  # light, heavy, double
# (up, down, left, right)
BOX = {
    "─": (0, 0, L, L), "│": (L, L, 0, 0), "┌": (0, L, 0, L), "┐": (0, L, L, 0), "└": (L, 0, 0, L), "┘": (L, 0, L, 0),
    "├": (L, L, 0, L), "┤": (L, L, L, 0), "┬": (0, L, L, L), "┴": (L, 0, L, L), "┼": (L, L, L, L),
    "━": (0, 0, H, H), "┃": (H, H, 0, 0), "┏": (0, H, 0, H), "┓": (0, H, H, 0), "┗": (H, 0, 0, H), "┛": (H, 0, H, 0),
    "┣": (H, H, 0, H), "┫": (H, H, H, 0), "┳": (0, H, H, H), "┻": (H, 0, H, H), "╋": (H, H, H, H),
    "═": (0, 0, D, D), "║": (D, D, 0, 0), "╔": (0, D, 0, D), "╗": (0, D, D, 0), "╚": (D, 0, 0, D), "╝": (D, 0, D, 0),
    "╠": (D, D, 0, D), "╣": (D, D, D, 0), "╦": (0, D, D, D), "╩": (D, 0, D, D), "╬": (D, D, D, D),
    "╴": (0, 0, L, 0), "╵": (L, 0, 0, 0), "╶": (0, 0, 0, L), "╷": (0, L, 0, 0),
    "╸": (0, 0, H, 0), "╹": (H, 0, 0, 0), "╺": (0, 0, 0, H), "╻": (0, H, 0, 0),
}
ROUND = {"╭": (1, 1), "╮": (-1, 1), "╰": (1, -1), "╯": (-1, -1)}  # which way its arms go: (x, y)
THIN, THICK, GAP = 1.4, 3.0, 1.9


def _block_rects(ch):
    """A block element as rects in a unit cell: (x, y, w, h, opacity)."""
    o = ord(ch)
    if o == 0x2580:
        return [(0, 0, 1, 0.5, 1)]
    if 0x2581 <= o <= 0x2588:
        k = (o - 0x2580) / 8
        return [(0, 1 - k, 1, k, 1)]
    if 0x2589 <= o <= 0x258F:
        return [(0, 0, (0x2590 - o) / 8, 1, 1)]
    if o == 0x2590:
        return [(0.5, 0, 0.5, 1, 1)]
    if 0x2591 <= o <= 0x2593:
        return [(0, 0, 1, 1, (o - 0x2590) / 4)]
    if o == 0x2594:
        return [(0, 0, 1, 0.125, 1)]
    if o == 0x2595:
        return [(0.875, 0, 0.125, 1, 1)]
    quads = {0x2596: "c", 0x2597: "d", 0x2598: "a", 0x2599: "acd", 0x259A: "ad", 0x259B: "abc", 0x259C: "abd",
             0x259D: "b", 0x259E: "bc", 0x259F: "bcd"}.get(o)
    if quads:
        where = {"a": (0, 0), "b": (0.5, 0), "c": (0, 0.5), "d": (0.5, 0.5)}
        return [(where[q][0], where[q][1], 0.5, 0.5, 1) for q in quads]
    return None


def _box_rects(ch, x, y):
    """A box-drawing character as rects in pixels."""
    up, down, left, right = BOX[ch]
    cx, cy = x + CW / 2, y + CH / 2
    out = []
    if D in (up, down, left, right):
        g, t = GAP, THIN
        for side, sx in ((left, cx - g), (right, cx + g)):  # the two vertical lines
            if up:
                out.append((sx - t / 2, y, t, cy - g - y + t / 2))
            if down:
                out.append((sx - t / 2, cy + g - t / 2, t, y + CH - cy - g + t / 2))
            if not side and (up or down):
                out.append((sx - t / 2, cy - g - t / 2, t, 2 * g + t))
        for side, sy in ((up, cy - g), (down, cy + g)):  # the two horizontal lines
            if left:
                out.append((x, sy - t / 2, cx - g - x + t / 2, t))
            if right:
                out.append((cx + g - t / 2, sy - t / 2, x + CW - cx - g + t / 2, t))
            if not side and (left or right):
                out.append((cx - g - t / 2, sy - t / 2, 2 * g + t, t))
        return out
    widest = THICK if H in (up, down, left, right) else THIN
    for arm, horizontal, toward_start in ((up, False, True), (down, False, False), (left, True, True), (right, True, False)):
        if not arm:
            continue
        t = THICK if arm == H else THIN
        if horizontal:
            x0 = x if toward_start else cx - widest / 2
            x1 = cx + widest / 2 if toward_start else x + CW
            out.append((x0, cy - t / 2, x1 - x0, t))
        else:
            y0 = y if toward_start else cy - widest / 2
            y1 = cy + widest / 2 if toward_start else y + CH
            out.append((cx - t / 2, y0, t, y1 - y0))
    return out


def _merge(rects):
    """Joins rects (x, y, w, h) that touch: first along rows, then down columns."""
    def run(items, key, start, size):
        items.sort(key=lambda r: (key(r), r[start]))
        out = []
        for r in items:
            if out and key(out[-1]) == key(r) and abs(out[-1][start] + out[-1][size] - r[start]) < 0.06:
                last = list(out[-1])
                last[size] = r[start] + r[size] - last[start]
                out[-1] = tuple(last)
            elif out and key(out[-1]) == key(r) and r[start] < out[-1][start] + out[-1][size]:
                last = list(out[-1])  # overlapping: keep the union
                last[size] = max(last[size], r[start] + r[size] - last[start])
                out[-1] = tuple(last)
            else:
                out.append(r)
        return out

    rounded = [tuple(round(v, 2) for v in r) for r in rects]
    rows = run(rounded, lambda r: (r[1], r[3]), 0, 2)
    return run(rows, lambda r: (r[0], r[2]), 1, 3)


def _path(rects):
    return "".join(f"M{n(x)},{n(y)}h{n(w)}v{n(h)}h{n(-w)}z" for x, y, w, h in rects)


def _is_wide(ch):
    return len(ch) > 0 and unicodedata.east_asian_width(ch[0]) in ("W", "F")


def _fill(color):
    return {"term": 'class="fb"', "termtx": 'class="ft"'}.get(color) or f'fill="{color}"'


def _stroke(color):
    return {"term": 'class="sb"', "termtx": 'class="st"'}.get(color) or f'stroke="{color}"'


class _Layer:
    """The shapes and text of one frame, or of the cells that changed since the first."""

    def __init__(self, quantize):
        self.quantize = quantize
        self.bg = {}          # colour -> rects
        self.geo = {}         # (colour, opacity) -> rects
        self.dots = {}        # (colour, opacity) -> braille dot centres
        self.arcs = {}        # (colour, opacity) -> path data
        self.text = []        # (x, y, cells wide, text, colour, attrs)
        self.lines = {}       # colour -> underline and strike rects

    def q(self, color):
        """Rounds an RGB colour to 5 bits a channel, so that neighbours of nearly one colour merge."""
        if not self.quantize or color is None or not color.startswith("#"):
            return color
        return "#" + "".join(f"{min(255, round(int(color[i:i + 2], 16) / 8) * 8):02x}" for i in (1, 3, 5))

    def add_cells(self, frame, wanted, always_bg):
        for y in range(frame.rows):
            row = frame.cells[y]
            py = y * CH
            run = None  # [x0, last x, text, colour, attrs]

            def flush():
                nonlocal run
                if run:
                    body = run[2].rstrip(" ")
                    if body:
                        self.text.append((run[0] * CW, py, len(body), body, run[3], run[4]))
                run = None

            for x in range(frame.cols):
                cell = row[x]
                if not wanted(x, y) or cell.ch == "":
                    if not wanted(x, y):
                        flush()
                    continue
                px = x * CW
                wide = _is_wide(cell.ch)
                width = CW * (2 if wide else 1)
                bg = self.q(cell.bg) or ("term" if always_bg else None)
                if bg:
                    self.bg.setdefault(bg, []).append((px, py, width, CH))
                fg = self.q(cell.fg) or "termtx"
                opacity = 0.55 if cell.attrs & DIM else 1
                ch = cell.ch
                if cell.attrs & (UNDERLINE | STRIKE) and ch != "":
                    ly = py + CH - 2.5 if cell.attrs & UNDERLINE else py + CH / 2
                    self.lines.setdefault(fg, []).append((px, ly, width, 1.2))
                if ch == " ":
                    if run and run[1] == x - 1:
                        run[2] += " "
                        run[1] = x
                    continue
                first = ch[0]
                blocks = _block_rects(first) if len(ch) == 1 else None
                if blocks:
                    flush()
                    for bx, by, bw, bh, alpha in blocks:
                        self.geo.setdefault((fg, round(alpha * opacity, 2)), []).append(
                            (px + bx * CW, py + by * CH, bw * CW, bh * CH))
                elif len(ch) == 1 and first in BOX:
                    flush()
                    self.geo.setdefault((fg, opacity), []).extend(_box_rects(first, px, py))
                elif len(ch) == 1 and first in ROUND:
                    flush()
                    dx, dy = ROUND[first]
                    cx, cy, r = px + CW / 2, py + CH / 2, CW / 2
                    self.arcs.setdefault((fg, opacity), []).append(
                        f"M{n(cx)},{n(cy + dy * CH / 2)}V{n(cy + dy * r)}Q{n(cx)},{n(cy)} {n(cx + dx * r)},{n(cy)}")
                elif len(ch) == 1 and 0x2800 <= ord(first) <= 0x28FF:
                    flush()
                    bits = ord(first) - 0x2800
                    for bit, (cx_, cy_) in enumerate(((0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (1, 2), (0, 3), (1, 3))):
                        if bits & (1 << bit):
                            self.dots.setdefault((fg, opacity), []).append(
                                (px + CW * (0.25 + 0.5 * cx_), py + CH * (0.125 + 0.25 * cy_)))
                elif wide or len(ch) > 1:
                    flush()
                    self.text.append((px, py, 2 if wide else 1, ch, fg, cell.attrs))
                else:
                    style = (fg, cell.attrs & ~(UNDERLINE | STRIKE))
                    if run and run[1] == x - 1 and (run[3], run[4]) == style:
                        run[2] += ch
                        run[1] = x
                    else:
                        flush()
                        run = [x, x, ch, style[0], style[1]]
            flush()

    def svg(self):
        out = []
        if self.bg:
            out.append('<g shape-rendering="crispEdges">')
            for color, rects in self.bg.items():
                out.append(f'<path {_fill(color)} d="{_path(_merge(rects))}"/>')
            out.append("</g>")
        if self.geo or self.lines:
            out.append('<g shape-rendering="crispEdges">')
            for (color, opacity), rects in self.geo.items():
                alpha = f' opacity="{opacity}"' if opacity != 1 else ""
                out.append(f'<path {_fill(color)}{alpha} d="{_path(_merge(rects))}"/>')
            for color, rects in self.lines.items():
                out.append(f'<path {_fill(color)} d="{_path(_merge(rects))}"/>')
            out.append("</g>")
        if self.arcs:
            out.append(f'<g fill="none" stroke-width="{THIN}">')
            for (color, opacity), paths in self.arcs.items():
                alpha = f' opacity="{opacity}"' if opacity != 1 else ""
                out.append(f'<path {_stroke(color)}{alpha} d="{"".join(paths)}"/>')
            out.append("</g>")
        if self.dots:
            out.append(f'<g fill="none" stroke-width="{n(CW * 0.34)}" stroke-linecap="round">')
            for (color, opacity), dots in self.dots.items():
                alpha = f' opacity="{opacity}"' if opacity != 1 else ""
                d = "".join(f"M{n(x)},{n(y)}h0" for x, y in dots)
                out.append(f'<path {_stroke(color)}{alpha} d="{d}"/>')
            out.append("</g>")
        for x, y, width, body, color, attrs in self.text:
            extra = "" if color == "termtx" else " " + _fill(color)
            if attrs & BOLD:
                extra += ' font-weight="700"'
            if attrs & ITALIC:
                extra += ' font-style="italic"'
            if attrs & DIM:
                extra += ' opacity=".55"'
            length = f' textLength="{n(width * CW)}" lengthAdjust="spacing"' if len(body) > 1 else ""
            out.append(f'<text x="{n(x)}" y="{n(y + CH * 0.74)}"{length}{extra}>{escape(body)}</text>')
        return "".join(out)


def render(frames, title="", seconds=2.5, name="shot", quantize="auto"):
    """Frames as one SVG: a terminal window, and with several frames a loop that shows each for
    `seconds`, with a row of pearls in the title bar counting them. Only the cells that differ
    from the first frame are stored for the later ones. `name` prefixes the animation's names.
    quantize rounds RGB colours to 5 bits a channel so that a heatmap's cells merge; "auto" does
    it only for a screen with more than 256 colours."""
    if isinstance(frames, Frame):
        frames = [frames]
    first = frames[0]
    cols, rows = first.cols, first.rows
    prefix = re.sub(r"[^a-z0-9]", "", name.lower()) or "shot"
    grid_w, grid_h = cols * CW, rows * CH
    w, h = grid_w + 2 * PAD + 4, grid_h + 2 * PAD + BAR + 4
    if quantize == "auto":
        distinct = {c for f in frames for row in f.cells for cell in row for c in (cell.fg, cell.bg)}
        quantize = len(distinct) > 256
    layers = []
    base = _Layer(quantize)
    base.add_cells(first, lambda x, y: True, False)
    layers.append(base.svg())
    count = len(frames)
    for frame in frames[1:]:
        changed = {(x, y) for y in range(rows) for x in range(cols)
                   if frame.cells[y][x].key() != first.cells[y][x].key()}
        # A wide glyph changes both of its cells.
        for x, y in list(changed):
            if frame.cells[y][x].ch == "" and x > 0:
                changed.add((x - 1, y))
        layer = _Layer(quantize)
        layer.add_cells(frame, lambda x, y: (x, y) in changed, True)
        layers.append(layer.svg())

    light = ";".join(f"--{k}:{PALETTE[k][0]}" for k in ("bg", "ink", "tx2", "tx3", "line", "term", "termline", "termtx",
                                                         "shadow", "berry", "honey", "matcha", "accent"))
    dark = ";".join(f"--{k}:{PALETTE[k][1]}" for k in ("bg", "ink", "tx2", "tx3", "line", "term", "shadow", "berry",
                                                        "honey", "matcha", "accent"))
    css = [f".ts{{{light}}}", f"@media (prefers-color-scheme:dark){{.ts{{{dark}}}}}",
           f".ts text{{font-family:{MONO};font-size:{n(FONT)}px;white-space:pre}}",
           ".ft{fill:var(--termtx)}.fb{fill:var(--term)}.st{stroke:var(--termtx)}.sb{stroke:var(--term)}"]
    total = count * seconds
    body = [f'<g class="ft" transform="translate({n(PAD + 2)},{n(BAR + PAD + 2)})">', f"<g>{layers[0]}</g>"]
    pearls = ""
    if count > 1:
        fp = min(0.25 / total * 100, 100 / count / 2)
        for i in range(1, count):
            a, b = i / count * 100, (i + 1) / count * 100
            keys = f"0%{{opacity:0}}{n(a)}%{{opacity:0}}{n(a + fp)}%{{opacity:1}}"
            keys += f"100%{{opacity:1}}" if i == count - 1 else f"{n(b)}%{{opacity:1}}{n(b + fp)}%{{opacity:0}}100%{{opacity:0}}"
            rest = 1 if i == count - 1 else 0
            css.append(f".{prefix}-f{i}{{opacity:{rest};animation:{prefix}-f{i} {n(total)}s linear infinite}}"
                       f"@keyframes {prefix}-f{i}{{{keys}}}")
            body.append(f'<g class="{prefix}-f{i}">{layers[i]}</g>')
        for i in range(count):
            cx = w - 22 - (count - 1 - i) * 18
            pearls += f'<circle cx="{n(cx)}" cy="{n(BAR / 2 + 1)}" r="5" style="fill:var(--bg);stroke:var(--tx3);stroke-width:1.5"/>'
            fill = f'<circle cx="{n(cx)}" cy="{n(BAR / 2 + 1)}" r="5" style="fill:var(--accent);stroke:var(--accent);stroke-width:1.5"'
            if i == 0:
                pearls += fill + "/>"
            else:
                a = i / count * 100
                css.append(f".{prefix}-p{i}{{animation:{prefix}-p{i} {n(total)}s linear infinite}}"
                           f"@keyframes {prefix}-p{i}{{0%{{opacity:0}}{n(a)}%{{opacity:0}}{n(a + fp)}%{{opacity:1}}100%{{opacity:1}}}}")
                pearls += fill + f' class="{prefix}-p{i}"/>'
        classes = ",".join([f".{prefix}-f{i}" for i in range(1, count)] + [f".{prefix}-p{i}" for i in range(1, count)])
        css.append(f"@media (prefers-reduced-motion:reduce){{{classes}{{animation:none}}}}")
    body.append("</g>")

    label = title or "terminal"
    described = f"{label}: a terminal screenshot" + (f" (animated, {count} frames, {n(seconds)} s each)" if count > 1 else "")
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n(w + 5)} {n(h + 5)}" width="{n(w + 5)}" height="{n(h + 5)}" '
           f'role="img" class="ts" xml:space="preserve">',
           f"<title>{escape(described)}</title>",
           f"<style>{''.join(css)}</style>",
           f'<rect x="6" y="6" width="{n(w - 2)}" height="{n(h - 2)}" rx="8" style="fill:var(--shadow)"/>',
           f'<rect x="1" y="1" width="{n(w - 2)}" height="{n(h - 2)}" rx="8" style="fill:var(--term);stroke:var(--ink);stroke-width:2"/>',
           f'<path d="M2,{BAR} V10 a8,8 0 0 1 8,-8 H{n(w - 10)} a8,8 0 0 1 8,8 V{BAR} Z" style="fill:var(--bg)"/>',
           f'<line x1="1" y1="{BAR}" x2="{n(w - 1)}" y2="{BAR}" style="stroke:var(--ink);stroke-width:2"/>']
    for i, color in enumerate(("berry", "honey", "matcha")):
        out.append(f'<circle cx="{21 + i * 18}" cy="{BAR / 2 + 1}" r="5" style="fill:var(--{color});stroke:var(--ink);stroke-width:1.5"/>')
    out.append(f'<text x="{n(w / 2)}" y="{n(BAR / 2 + 6.5)}" text-anchor="middle" style="fill:var(--tx2);font-size:16px">{escape(label)}</text>')
    out.append(pearls)
    out += body
    out.append("</svg>\n")
    return "".join(out)
