"""The drawing kit for the guides' figures: themed SVG, light and dark from one
file, animated with CSS keyframes and no scripts (GitHub serves SVG images with
their styles but without scripts, which is all this needs).

    from .lib import Figure

    def my_figure():
        f = Figure("my-figure", 960, 300, "What the picture shows, in a sentence")
        f.add(f.box(40, 60, 200, 80, "heap()"),
              f.arrow(240, 100, 340, 100, label="alloc"))
        return f                      # gen_guide_figures.py saves it

Every helper returns a Part: a str of SVG that also carries its geometry
(x, y, w, h and friends), so it can be measured, passed to add(), or wrapped by
the animation helpers. Colours are palette names ("ink", "matcha", ...) or a
literal such as "#ff0000". Coordinates are in the viewBox, 960 wide by
convention; keep text at 16 or larger.
"""
import math
import os
import re
from xml.sax.saxutils import escape

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT_DIR = os.path.join(ROOT, "docs", "images", "guide")

SANS = "Geist, Inter, system-ui, -apple-system, 'Segoe UI', Helvetica, Arial, sans-serif"
MONO = "'Geist Mono', ui-monospace, 'SF Mono', SFMono-Regular, Menlo, Consolas, 'Liberation Mono', monospace"

# token: (light, dark). The site theme draws with the same values under its own names:
# accent is its cyan, matcha green, taro violet, berry magenta, peach red, honey amber, sky blue.
PALETTE = {
    "bg": ("#f2f3f1", "#06080b"), "panel": ("#fafbfa", "#0a0e13"), "ink": ("#11151a", "#e8edf1"),
    "tx2": ("#434d57", "#a9b3bd"), "tx3": ("#717b85", "#6f7a86"), "line": ("#d2d6d3", "#212932"),
    "accent": ("#0b6f8c", "#45d4f0"), "tan": ("#8a949e", "#77838f"),
    "matcha": ("#17784a", "#4be08a"), "taro": ("#6747d1", "#a58bff"), "berry": ("#b3287f", "#f06acb"),
    "peach": ("#c9303e", "#ff5f66"), "honey": ("#b85a00", "#ffa630"), "sky": ("#1d5fcc", "#62a6ff"),
    "kw": ("#6747d1", "#a58bff"), "ty": ("#0b6f8c", "#45d4f0"), "st": ("#17784a", "#4be08a"),
    "nu": ("#b85a00", "#ffa630"), "co": ("#717b85", "#6f7a86"),
    "term": ("#05070a", "#05070a"), "termline": ("#1b232b", "#1b232b"), "termtx": ("#dfe6ec", "#dfe6ec"),
    # The band across the top of a window.
    "band": ("#e4e7e4", "#11161c"),
}
FLAVOURS = ("accent", "matcha", "taro", "berry", "peach", "honey", "sky", "tan")

CPP_KEYWORDS = set("""if else return using namespace for while do const auto static void struct enum class
switch case break continue default template typename constexpr inline true false nullptr sizeof bool int
char float double unsigned signed long short this operator public private""".split())
CMAKE_KEYWORDS = set("""set option include project add_subdirectory add_executable add_library
target_link_libraries target_precompile_headers target_compile_definitions find_package oat_use
oat_enable_lint cmake_minimum_required FetchContent_Declare FetchContent_MakeAvailable if endif else""".split())
SCALARS = {"u8", "u16", "u32", "u64", "i8", "i16", "i32", "i64", "f32", "f64", "usize", "isize"}
_TOKEN_CPP = re.compile(r'(//.*$)|("(?:[^"\\]|\\.)*"|\'(?:[^\'\\]|\\.)*\')|(#\s*\w+)|(\b\d[\w.\']*\b)|(\b[A-Za-z_]\w*\b)')
_TOKEN_CMAKE = re.compile(r'(#.*$)|("[^"]*")|(\$\{[^}]*\})|(\b\d[\d.]*\b)|(\b[A-Za-z_]\w*\b)')


def text_w(s, size=18, font="sans"):
    """An estimate of the width of `s`: exact enough to size a box around it."""
    return len(s) * size * (0.6 if font == "mono" else 0.54)


def n(v):
    """A coordinate with at most one decimal."""
    r = round(float(v), 1)
    return str(int(r)) if r == int(r) else str(r)


_UNSET = object()


def _house_style(svg):
    """The look every figure shares, whatever its helpers were asked for: corners barely rounded
    and outlines thin, as on an instrument's display."""
    svg = re.sub(r'rx="([\d.]+)"', lambda m: 'rx="2"' if float(m.group(1)) > 2 else m.group(0), svg)
    return re.sub(r'stroke-width="(2|2\.5)"', 'stroke-width="1.5"', svg)


class Part(str):
    """A string of SVG that remembers where it is."""

    def __new__(cls, svg, **geometry):
        self = super().__new__(cls, svg)
        self.__dict__.update(geometry)
        return self

    # Edges and centres for whatever has x, y, w, h.
    @property
    def left(self): return self.x
    @property
    def right(self): return self.x + self.w
    @property
    def top(self): return self.y
    @property
    def bottom(self): return self.y + self.h
    @property
    def mx(self): return self.x + self.w / 2
    @property
    def my(self): return self.y + self.h / 2


class Cells(Part):
    """A row of cells from Figure.cells(): cx(i), cell_left(i), cell_right(i)."""

    def cx(self, i): return self.xs[i] + self.ws[i] / 2
    def cell_left(self, i): return self.xs[i]
    def cell_right(self, i): return self.xs[i] + self.ws[i]


class Figure:
    def __init__(self, name, width=960, height=400, title=""):
        self.name = name
        self.w = width
        self.h = height
        self.title = title or name
        self.prefix = re.sub(r"[^a-z0-9]", "", name.lower()) or "fig"
        self.parts = []
        self.css = []
        self.defs = []
        self.used = set()  # utility classes in use
        self.serial = 0
        self.hatch = False

    # ------------------------------------------------------------------ core

    def add(self, *parts):
        """Appends SVG to the figure, in drawing order."""
        self.parts.extend(str(p) for p in parts)
        return self

    def uid(self, kind="k"):
        self.serial += 1
        return f"{self.prefix}-{kind}{self.serial}"

    def _cls(self, fill=_UNSET, stroke=_UNSET, extra=""):
        """class/fill/stroke attributes for a shape; None or "none" paints nothing."""
        classes, attrs = [c for c in extra.split() if c], []
        for kind, color in (("f", fill), ("s", stroke)):
            name = "fill" if kind == "f" else "stroke"
            if color is _UNSET:
                continue
            if color is None or color == "none":
                attrs.append(f'{name}="none"')
            elif color in PALETTE:
                self.used.add((kind, color))
                classes.append(f"{kind}-{color}")
            else:
                attrs.append(f'{name}="{color}"')
        out = f'class="{" ".join(classes)}"' if classes else ""
        return (out + " " + " ".join(attrs)).strip()

    def group(self, *parts, cls=None, transform=None, opacity=None):
        attrs = ""
        if cls:
            attrs += f' class="{cls}"'
        if transform:
            attrs += f' transform="{transform}"'
        if opacity is not None:
            attrs += f' opacity="{opacity}"'
        return Part(f"<g{attrs}>{''.join(str(p) for p in parts)}</g>")

    # ------------------------------------------------------------------ text

    def text(self, x, y, s, size=18, color="ink", font="sans", weight=None, anchor=None, raw=False,
             italic=False, opacity=None):
        """One line of text with its baseline at y. anchor: "middle" or "end"."""
        attrs = f'x="{n(x)}" y="{n(y)}" {self._cls(fill=color, extra=font)} font-size="{n(size)}"'
        if weight:
            attrs += f' font-weight="{weight}"'
        if anchor:
            attrs += f' text-anchor="{anchor}"'
        if italic:
            attrs += ' font-style="italic"'
        if opacity is not None:
            attrs += f' opacity="{opacity}"'
        if font == "mono":
            attrs += ' xml:space="preserve"'
        width = text_w(s if not raw else re.sub(r"<[^>]+>", "", s), size, font)
        left = x - width if anchor == "end" else x - width / 2 if anchor == "middle" else x
        return Part(f"<text {attrs}>{s if raw else escape(s)}</text>", x=left, y=y - size, w=width, h=size * 1.3)

    def tt(self, s, color=None):
        """Inline code inside text(..., raw=True): f.text(x, y, "read it with " + f.tt("*r"), raw=True).
        Escape the rest of such a string yourself (& as &amp;, < as &lt;)."""
        cls = "mono"
        if color:
            self.used.add(("f", color))
            cls += f" f-{color}"
        return f'<tspan class="{cls}">{escape(s)}</tspan>'

    def lines(self, x, y, lines, size=18, step=None, **kw):
        """Several lines of text, the first baseline at y."""
        step = step or round(size * 1.45)
        if isinstance(lines, str):
            lines = lines.split("\n")
        parts = [self.text(x, y + i * step, line, size, **kw) for i, line in enumerate(lines)]
        width = max((p.w for p in parts), default=0)
        return Part("".join(parts), x=min((p.x for p in parts), default=x), y=y - size, w=width,
                    h=step * (len(lines) - 1) + size * 1.3)

    def code_line(self, line, lang="cpp"):
        """One line of code as tspans, coloured by a small tokenizer."""
        token = _TOKEN_CMAKE if lang == "cmake" else _TOKEN_CPP
        keywords = CMAKE_KEYWORDS if lang == "cmake" else CPP_KEYWORDS
        out, at, after_include = [], 0, False
        for m in token.finditer(line):
            between = line[at:m.start()]
            word = m.group(0)
            if after_include and "<" in between:
                break  # the rest is <a/header.h>
            out.append(escape(between))
            if m.group(1):
                cls = "co"
            elif m.group(2):
                cls = "st"
            elif m.group(3):
                cls = "kw" if lang == "cpp" else "nu"
                after_include = lang == "cpp" and word.endswith("include")
            elif m.group(4):
                cls = "nu"
            elif word in keywords or (lang == "cpp" and word.startswith("OAT_")):
                cls = "kw"
            elif lang == "cpp" and (word[0].isupper() or word in SCALARS):
                cls = "ty"
            else:
                cls = None
            if cls:
                self.used.add(("f", cls))
                out.append(f'<tspan class="f-{cls}">{escape(word)}</tspan>')
            else:
                out.append(escape(word))
            at = m.end()
        rest = line[at:]
        if after_include and rest.strip():
            self.used.add(("f", "st"))
            lead = rest[:len(rest) - len(rest.lstrip())]
            out.append(f'{escape(lead)}<tspan class="f-st">{escape(rest.strip())}</tspan>')
        else:
            out.append(escape(rest))
        return "".join(out)

    def code(self, x, y, lines, size=17, step=None, lang="cpp", mark=None, mark_w=None, color="ink"):
        """Syntax-coloured code, the first baseline at y. `lang` is "cpp", "cmake" or "text".
        mark={line index: colour} tints a band behind those lines, mark_w wide."""
        if isinstance(lines, str):
            lines = lines.split("\n")
        step = step or round(size * 1.5)
        width = max((text_w(l, size, "mono") for l in lines), default=0)
        out = []
        for i, colour in (mark or {}).items():
            out.append(f'<rect x="{n(x - 8)}" y="{n(y + i * step - size * 1.05)}" width="{n((mark_w or width) + 16)}" '
                       f'height="{n(step)}" rx="4" {self._cls(fill=colour)} fill-opacity=".22"/>')
        for i, line in enumerate(lines):
            if not line:
                continue
            body = escape(line) if lang == "text" else self.code_line(line, lang)
            out.append(self.text(x, y + i * step, body, size, color, "mono", raw=True))
        return Part("".join(out), x=x, y=y - size, w=width, h=step * (len(lines) - 1) + size * 1.3)

    # ---------------------------------------------------------------- shapes

    def rect(self, x, y, w, h, fill="panel", stroke="ink", width=2, r=6, dashed=False, opacity=None, tint=None):
        """A plain rectangle. tint=(colour, opacity) lays a wash of a flavour over the fill."""
        attrs = f'x="{n(x)}" y="{n(y)}" width="{n(w)}" height="{n(h)}" rx="{n(r)}"'
        extra = f' stroke-width="{n(width)}"' if stroke not in (None, "none") else ""
        if dashed:
            extra += ' stroke-dasharray="6 5"'
        if opacity is not None:
            extra += f' opacity="{opacity}"'
        out = ""
        if tint:
            out += f"<rect {attrs} {self._cls(fill=fill)}/>"
            out += f'<rect {attrs} {self._cls(fill=tint[0], stroke=stroke)} fill-opacity="{tint[1]}"{extra}/>'
        else:
            out += f"<rect {attrs} {self._cls(fill=fill, stroke=stroke)}{extra}/>"
        return Part(out, x=x, y=y, w=w, h=h)

    def shadow(self, x, y, w, h, r=6, offset=4):
        """Nothing: panels are flat outlines. Kept so that figures written with shadows still draw."""
        return ""

    def box(self, x, y, w, h, label=None, color=None, sub=None, shadow=True, r=6, dashed=False, fill="panel",
            size=18, font="sans", weight=600, align="middle"):
        """A panel. `color` is a flavour: the border takes it and the fill a wash
        of it. `label` is centred (or align="start"); `sub` is a second, quieter line under it."""
        out = self.shadow(x, y, w, h, r) if shadow and not dashed else ""
        out += self.rect(x, y, w, h, fill=fill, stroke=color or "ink", r=r, dashed=dashed,
                         tint=(color, 0.16) if color else None)
        if label is not None:
            tx = x + w / 2 if align == "middle" else x + 16
            anchor = "middle" if align == "middle" else None
            ty = y + h / 2 + size * 0.35 - (size * 0.62 if sub else 0)
            out += self.text(tx, ty, label, size, "ink", font, weight, anchor)
            if sub:
                out += self.text(tx, ty + size * 1.25, sub, max(16, size - 2), "tx2", "sans", None, anchor)
        return Part(out, x=x, y=y, w=w, h=h)

    def cells(self, x, y, values, w=56, h=48, states=None, widths=None, index=None, index_below=False,
              caption=None, size=18, font="mono", shadow=True, r=4, weight=None):
        """A row of memory cells: the workhorse for arrays, arenas, tables and pools.

        values   the text of each cell ("" or None for none)
        states   one per cell: "used" (default), "empty" (dashed, no shadow), "freed" (hatched, the
                 value struck out), "ghost" (faint), "hi" (accent), or a flavour ("matcha", "taro",
                 "berry", "peach", "honey", "sky") for a wash of that colour
        widths   one per cell when they differ; otherwise every cell is w wide
        index    True for 0, 1, 2... above the cells, or a list of labels (index_below puts them under)
        caption  a brace under the row with this text
        """
        count = len(values)
        ws = list(widths) if widths else [w] * count
        states = list(states) if states else ["used"] * count
        xs, at = [], x
        for cw in ws:
            xs.append(at)
            at += cw
        total = at - x
        out = []
        # One shadow per run of solid cells.
        if shadow:
            i = 0
            while i < count:
                if states[i] in ("empty", "ghost"):
                    i += 1
                    continue
                j = i
                while j < count and states[j] not in ("empty", "ghost"):
                    j += 1
                out.append(self.shadow(xs[i], y, xs[j - 1] + ws[j - 1] - xs[i], h, r))
                i = j
        order = sorted(range(count), key=lambda i: (states[i] in FLAVOURS or states[i] == "hi", states[i] != "empty"))
        for i in order:
            state, cx = states[i] or "used", xs[i] + ws[i] / 2
            value = "" if values[i] is None else str(values[i])
            colour = "ink"
            if state == "empty":
                out.append(self.rect(xs[i], y, ws[i], h, fill="bg", stroke="tx3", width=1.5, r=r, dashed=True))
                colour = "tx3"
            elif state == "ghost":
                out.append(self.rect(xs[i], y, ws[i], h, fill=None, stroke="tx3", width=1.5, r=r, dashed=True))
                colour = "tx3"
            elif state == "freed":
                self.hatch = True
                out.append(self.rect(xs[i], y, ws[i], h, fill="bg", stroke="tx3", r=r))
                out.append(f'<rect x="{n(xs[i])}" y="{n(y)}" width="{n(ws[i])}" height="{n(h)}" rx="{n(r)}" '
                           f'fill="url(#{self.prefix}-hatch)"/>')
                colour = "tx3"
            elif state == "hi":
                out.append(self.rect(xs[i], y, ws[i], h, stroke="accent", width=3, r=r, tint=("accent", 0.22)))
            elif state in FLAVOURS:
                out.append(self.rect(xs[i], y, ws[i], h, stroke=state, r=r, tint=(state, 0.2)))
            else:
                out.append(self.rect(xs[i], y, ws[i], h, r=r))
            if value:
                label = self.text(cx, y + h / 2 + size * 0.35, value, size, colour, font, weight, "middle")
                out.append(label)
                if state == "freed":
                    half = text_w(value, size, font) / 2 + 3
                    out.append(f'<line x1="{n(cx - half)}" y1="{n(y + h / 2)}" x2="{n(cx + half)}" y2="{n(y + h / 2)}" '
                               f'{self._cls(stroke="tx3")} stroke-width="1.5"/>')
        if index:
            labels = [str(i) for i in range(count)] if index is True else list(index)
            ly = y + h + 20 if index_below else y - 9
            for i, label in enumerate(labels):
                if label:
                    out.append(self.text(xs[i] + ws[i] / 2, ly, label, 16, "tx3", "mono", None, "middle"))
        bottom = y + h + (26 if index and index_below else 0)
        if caption:
            out.append(self.brace(x, x + total, bottom + 8, caption))
            bottom += 44
        return Cells("".join(str(p) for p in out), x=x, y=y, w=total, h=h, xs=xs, ws=ws, below=bottom)

    def brace(self, x0, x1, y, label=None, below=True, color="tx2", size=16):
        """A curly brace from x0 to x1 with its point away from the thing it spans."""
        d = 8 if below else -8
        mid = (x0 + x1) / 2
        path = (f"M{n(x0)},{n(y)} q0,{d} 8,{d} H{n(mid - 8)} q8,0 8,{d} q0,{-d} 8,{-d} H{n(x1 - 8)} q8,0 8,{-d}")
        out = f'<path d="{path}" {self._cls(stroke=color)} stroke-width="1.5" fill="none"/>'
        if label:
            ty = y + 2 * d + (size if below else -4)
            out += self.text(mid, ty, label, size, color, "sans", None, "middle")
        return Part(out, x=x0, y=min(y, y + 2 * d), w=x1 - x0, h=abs(2 * d) + (size * 1.3 if label else 0))

    def arrow(self, x0, y0, x1, y1, color="ink", label=None, dashed=False, elbow=None, bend=0, width=2,
              head=True, both=False, flow=False, label_dx=0, label_dy=-8, label_size=16, label_color=None):
        """An arrow from (x0, y0) to (x1, y1).

        elbow  "hv" goes across then up or down, "vh" the other way round; a number goes across
               to that x, then up or down, then across (for a detour between two boxes)
        bend   pixels of sideways bow for a curved arrow (positive bows to the left of travel)
        flow   dashes that march towards the head, for "data moves this way"
        """
        pts = [(x0, y0)]
        if elbow == "hv":
            pts.append((x1, y0))
        elif elbow == "vh":
            pts.append((x0, y1))
        elif isinstance(elbow, (int, float)) and not isinstance(elbow, bool):
            pts += [(elbow, y0), (elbow, y1)]
        pts.append((x1, y1))
        head_len, head_w = 6 + 2.5 * width, 3.5 + 1.75 * width

        def trimmed(a, b, by):
            length = math.hypot(b[0] - a[0], b[1] - a[1]) or 1
            return (b[0] - (b[0] - a[0]) / length * by, b[1] - (b[1] - a[1]) / length * by)

        def head_at(a, b):
            ang = math.atan2(b[1] - a[1], b[0] - a[0])
            bx, by = b[0] - head_len * math.cos(ang), b[1] - head_len * math.sin(ang)
            px, py = head_w * math.sin(ang), -head_w * math.cos(ang)
            return (f'<polygon points="{n(b[0])},{n(b[1])} {n(bx + px)},{n(by + py)} {n(bx - px)},{n(by - py)}" '
                    f'{self._cls(fill=color)}/>')

        heads = ""
        if bend:
            mx, my = (x0 + x1) / 2, (y0 + y1) / 2
            length = math.hypot(x1 - x0, y1 - y0) or 1
            cx, cy = mx + (y1 - y0) / length * bend, my - (x1 - x0) / length * bend
            end = trimmed((cx, cy), (x1, y1), head_len * 0.7) if head else (x1, y1)
            start = trimmed((cx, cy), (x0, y0), head_len * 0.7) if both else (x0, y0)
            d = f"M{n(start[0])},{n(start[1])} Q{n(cx)},{n(cy)} {n(end[0])},{n(end[1])}"
            if head:
                heads += head_at((cx, cy), (x1, y1))
            if both:
                heads += head_at((cx, cy), (x0, y0))
            lx, ly = (mx + cx) / 2, (my + cy) / 2
        else:
            if head:
                heads += head_at(pts[-2], pts[-1])
                pts[-1] = trimmed(pts[-2], pts[-1], head_len * 0.7)
            if both:
                heads += head_at(pts[1], (x0, y0))
                pts[0] = trimmed(pts[1], pts[0], head_len * 0.7)
            d = "M" + " L".join(f"{n(px)},{n(py)}" for px, py in pts)
            # The label sits on the longest segment.
            a, b = max(zip(pts, pts[1:]), key=lambda s: math.hypot(s[1][0] - s[0][0], s[1][1] - s[0][1]))
            lx, ly = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
        if flow:
            self._flow_css()
        cls = self._cls(stroke=color, extra=f"{self.prefix}-flow" if flow else "")
        extra = ' stroke-dasharray="6 5"' if dashed and not flow else ""
        out = f'<path d="{d}" {cls} stroke-width="{n(width)}" fill="none" stroke-linejoin="round"{extra}/>' + heads
        if label:
            out += self.text(lx + label_dx, ly + label_dy, label, label_size, label_color or color, "sans", None, "middle")
        return Part(out, x=min(x0, x1), y=min(y0, y1), w=abs(x1 - x0), h=abs(y1 - y0))

    def _flow_css(self):
        rule = (f".{self.prefix}-flow{{stroke-dasharray:7 6;animation:{self.prefix}-flow 1s linear infinite}}"
                f"@keyframes {self.prefix}-flow{{to{{stroke-dashoffset:-13}}}}"
                f"@media (prefers-reduced-motion:reduce){{.{self.prefix}-flow{{animation:none}}}}")
        if rule not in self.css:
            self.css.append(rule)

    def chip(self, x, y, label, color="tan", size=16, font="mono", filled=False, weight=None):
        """A pill with a label; (x, y) is its top left. Its width is in .w."""
        w, h = text_w(label, size, font) + 26, size + 14
        if filled:
            out = self.rect(x, y, w, h, fill=color, stroke=color, width=1.5, r=h / 2)
            out += self.text(x + w / 2, y + h / 2 + size * 0.35, label, size, "bg", font, weight or 600, "middle")
        else:
            out = self.rect(x, y, w, h, fill="bg", stroke=color, width=1.5, r=h / 2, tint=(color, 0.14))
            out += self.text(x + w / 2, y + h / 2 + size * 0.35, label, size, "ink", font, weight, "middle")
        return Part(out, x=x, y=y, w=w, h=h)

    def note(self, x, y, w, lines, color="honey", size=16, title=None, tail=None):
        """A callout bubble. `tail` is "left", "right", "up" or "down": the side its pointer is on."""
        if isinstance(lines, str):
            lines = lines.split("\n")
        step = round(size * 1.45)
        h = 16 + (step + 2 if title else 0) + step * len(lines) + 8
        out = self.rect(x, y, w, h, fill="bg", stroke=color, r=10, tint=(color, 0.16))
        if tail:
            cx, cy = x + w / 2, y + h / 2
            # (on the border, the tip, on the border), and how far to reach inside to cover the border
            a, tip, b, inx, iny = {"left": ((x, cy - 9), (x - 13, cy), (x, cy + 9), 2.5, 0),
                                   "right": ((x + w, cy - 9), (x + w + 13, cy), (x + w, cy + 9), -2.5, 0),
                                   "up": ((cx - 9, y), (cx, y - 13), (cx + 9, y), 0, 2.5),
                                   "down": ((cx - 9, y + h), (cx, y + h + 13), (cx + 9, y + h), 0, -2.5)}[tail]
            shape = (f"{n(a[0] + inx)},{n(a[1] + iny)} {n(a[0])},{n(a[1])} {n(tip[0])},{n(tip[1])} "
                     f"{n(b[0])},{n(b[1])} {n(b[0] + inx)},{n(b[1] + iny)}")
            out += f'<polygon points="{shape}" {self._cls(fill="bg")}/>'
            out += f'<polygon points="{shape}" {self._cls(fill=color)} fill-opacity=".16"/>'
            out += (f'<polyline points="{n(a[0])},{n(a[1])} {n(tip[0])},{n(tip[1])} {n(b[0])},{n(b[1])}" '
                    f'{self._cls(stroke=color)} stroke-width="2" fill="none" stroke-linejoin="round" stroke-linecap="round"/>')
        ty = y + 14 + size
        if title:
            out += self.text(x + 16, ty, title, size, "ink", "sans", 700)
            ty += step + 2
        for i, line in enumerate(lines):
            out += self.text(x + 16, ty + i * step, line, size, "ink" if not title else "tx2", "sans")
        return Part(out, x=x, y=y, w=w, h=h)

    def window(self, x, y, w, h, title="", kind="panel", shadow=True):
        """A panel with a band across the top that holds its title. kind="panel" for code and
        diagrams, "term" for a dark terminal. The area inside is in .bx, .by, .bw, .bh."""
        bar = 34
        term = kind == "term"
        out = self.rect(x, y, w, h, fill="term" if term else "panel", stroke="ink")
        out += f'<rect x="{n(x + 1)}" y="{n(y + 1)}" width="{n(w - 2)}" height="{n(bar - 1)}" {self._cls(fill="termline" if term else "band")}/>'
        out += f'<line x1="{n(x)}" y1="{n(y + bar)}" x2="{n(x + w)}" y2="{n(y + bar)}" {self._cls(stroke="ink")} stroke-width="1.5"/>'
        mark = "matcha" if term else "accent"
        out += f'<rect x="{n(x + 14)}" y="{n(y + bar / 2 - 4)}" width="8" height="8" {self._cls(fill=mark)}/>'
        if title:
            out += self.text(x + 32, y + bar / 2 + 5, title, 15, "termtx" if term else "tx2", "mono")
        return Part(out, x=x, y=y, w=w, h=h, bx=x + 2, by=y + bar + 1, bw=w - 4, bh=h - bar - 3)

    def code_window(self, x, y, w, lines, title="", lang="cpp", size=17, mark=None):
        """A window sized to its code."""
        if isinstance(lines, str):
            lines = lines.split("\n")
        step = round(size * 1.5)
        h = 34 + 18 + step * len(lines) + 10
        win = self.window(x, y, w, h, title)
        body = self.code(x + 22, y + 34 + 14 + size, lines, size, step, lang, mark, w - 44)
        return Part(win + body, x=x, y=y, w=w, h=h)

    def terminal(self, x, y, w, lines, title="", size=16):
        """A dark terminal window sized to its lines. A line that starts with "$ " is a command."""
        if isinstance(lines, str):
            lines = lines.split("\n")
        step = round(size * 1.5)
        h = 34 + 18 + step * len(lines) + 10
        out = self.window(x, y, w, h, title, "term")
        for i, line in enumerate(lines):
            ly = y + 34 + 14 + size + i * step
            if line.startswith("$ "):
                self.used.add(("f", "matcha"))
                body = f'<tspan class="f-matcha">$</tspan> {escape(line[2:])}'
                out += self.text(x + 22, ly, body, size, "termtx", "mono", 600, raw=True)
            elif line:
                out += self.text(x + 22, ly, line, size, "termtx", "mono", opacity=0.82)
        return Part(out, x=x, y=y, w=w, h=h)

    # ------------------------------------------------------------- animation

    def animate(self, svg, frames, seconds, rest=None, ease="linear", origin=None):
        """Wraps `svg` in a group animated through CSS keyframes, looping forever.

        frames  [(percent, "css declarations"), ...], for example
                [(0, "opacity:0"), (20, "opacity:1"), (100, "opacity:1")] or
                [(0, "transform:translate(0px,0px)"), (50, "transform:translate(120px,0px)")]
        rest    the declarations to hold when the reader asked for reduced motion, and wherever
                animations do not run; the last frame's by default
        """
        cls = self.uid("a")
        keys = "".join(f"{n(p)}%{{{decl}}}" for p, decl in frames)
        rest = frames[-1][1] if rest is None else rest
        extra = f"transform-box:fill-box;transform-origin:{origin};" if origin else ""
        self.css.append(f".{cls}{{{extra}{rest};animation:{cls} {n(seconds)}s {ease} infinite}}"
                        f"@keyframes {cls}{{{keys}}}"
                        f"@media (prefers-reduced-motion:reduce){{.{cls}{{animation:none}}}}")
        return Part(f'<g class="{cls}">{svg}</g>')

    def timeline(self, items, seconds_each, count=None, fade=0.35, rest=None):
        """Shows each (svg, first, last) from step `first` up to but not including step `last`,
        in a loop of `count` steps. `rest` is the step a reader with reduced motion sees, and
        what shows wherever animations do not run: the last one by default."""
        count = count or max(last for _, _, last in items)
        rest = count - 1 if rest is None else rest
        total = count * seconds_each
        fp = min(fade / total * 100, 100 / count / 2)
        out = []
        for svg, first, last in items:
            if first <= 0 and last >= count:
                out.append(f"<g>{svg}</g>")
                continue
            a, b = first / count * 100, last / count * 100
            frames = [(0, f"opacity:{1 if first <= 0 else 0}")]
            if first > 0:
                frames += [(a, "opacity:0"), (a + fp, "opacity:1")]
            if last < count:
                frames += [(b, "opacity:1"), (min(b + fp, 100), "opacity:0")]
            frames.append((100, f"opacity:{1 if last >= count else 0}"))
            out.append(self.animate(svg, frames, total, rest=f"opacity:{1 if first <= rest < last else 0}"))
        return Part("".join(out))

    def pearls(self, x, y, count, seconds_each, color="accent", rest=None):
        """A row of segments, the first centred at (x, y), that light one per step: where a sequence is."""
        out, items = [], []
        for i in range(count):
            cx = x + i * 18
            out.append(f'<rect x="{n(cx - 6)}" y="{n(y - 5)}" width="12" height="10" {self._cls(fill="line")}/>')
            items.append((f'<rect x="{n(cx - 6)}" y="{n(y - 5)}" width="12" height="10" {self._cls(fill=color)}/>', i, count))
        return Part("".join(out) + self.timeline(items, seconds_each, count, fade=0.2, rest=rest), x=x - 6, y=y - 5,
                    w=(count - 1) * 18 + 12, h=10)

    def steps(self, groups, seconds_each=3.0, cumulative=False, pearls=True, fade=0.35, rest=None):
        """Shows the groups one after another, forever. With cumulative, a group stays once it has
        appeared. pearls: True puts the progress segments in the bottom right corner, (x, y) elsewhere,
        False leaves them out. rest: the index of the group a reader with reduced motion sees (the
        last by default), so pick the most informative one."""
        count = len(groups)
        items = [(g, i, count if cumulative else i + 1) for i, g in enumerate(groups)]
        out = self.timeline(items, seconds_each, count, fade, rest)
        if pearls:
            px, py = pearls if isinstance(pearls, tuple) else (self.w - 30 - (count - 1) * 18, self.h - 26)
            out = Part(out + self.pearls(px, py, count, seconds_each, rest=rest))
        return out

    def slide(self, svg, stops, seconds_each, move=0.5, rest=None):
        """Moves `svg` between positions in step with steps(): stops is one (dx, dy) per step, and
        the move to the next takes `move` seconds at the start of that step."""
        count = len(stops)
        total = count * seconds_each
        mp = min(move / total * 100, 100 / count)
        frames = []
        for i, (dx, dy) in enumerate(stops):
            at = f"transform:translate({n(dx)}px,{n(dy)}px)"
            if i:
                frames.append((i / count * 100 + mp, at))
            else:
                frames.append((0, at))
            frames.append(((i + 1) / count * 100, at))
        dx, dy = stops[count - 1 if rest is None else rest]
        return self.animate(svg, frames, total, rest=f"transform:translate({n(dx)}px,{n(dy)}px)", ease="ease-in-out")

    # ---------------------------------------------------------------- output

    def svg(self):
        light = ";".join(f"--{k}:{v[0]}" for k, v in PALETTE.items())
        dark = ";".join(f"--{k}:{v[1]}" for k, v in PALETTE.items() if v[0] != v[1])
        css = [f".gf{{{light}}}", f"@media (prefers-color-scheme:dark){{.gf{{{dark}}}}}",
               f".sans{{font-family:{SANS};font-variant-ligatures:none}}", f".mono{{font-family:{MONO}}}",
               ".card{fill:var(--bg);stroke:var(--line);stroke-width:1}"]
        for kind, color in sorted(self.used):
            css.append(f".{kind}-{color}{{{'fill' if kind == 'f' else 'stroke'}:var(--{color})}}")
        css += self.css
        defs = list(self.defs)
        if self.hatch:
            defs.append(f'<pattern id="{self.prefix}-hatch" width="8" height="8" patternUnits="userSpaceOnUse" '
                        'patternTransform="rotate(45)"><line x1="0" y1="0" x2="0" y2="8" stroke="var(--tx3)" '
                        'style="stroke:var(--tx3)" stroke-width="2.5" stroke-opacity=".45"/></pattern>')
        out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {n(self.w)} {n(self.h)}" width="{n(self.w)}" '
               f'height="{n(self.h)}" role="img" class="gf">',
               f"<title>{escape(self.title)}</title>",
               f"<style>{''.join(css)}</style>"]
        if defs:
            out.append(f"<defs>{''.join(defs)}</defs>")
        out.append(f'<rect x=".5" y=".5" width="{n(self.w - 1)}" height="{n(self.h - 1)}" class="card"/>')
        out += [_house_style(p) for p in self.parts]
        out.append("</svg>\n")
        return "".join(out)

    def save(self, name=None):
        """Writes docs/images/guide/<name>.svg and returns its path."""
        os.makedirs(OUT_DIR, exist_ok=True)
        path = os.path.join(OUT_DIR, (name or self.name) + ".svg")
        with open(path, "w", encoding="utf-8") as f:
            f.write(self.svg())
        return path
