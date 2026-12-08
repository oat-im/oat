"""Figures and screenshots for the Terminal UI guide."""
import re

from . import term
from .lib import Figure

UP, DOWN, RIGHT, LEFT = b"\x1b[A", b"\x1b[B", b"\x1b[C", b"\x1b[D"
# pyte spells the bright magenta background (SGR 105) this way; without this it would be lost.
term.ANSI.setdefault("bfightmagenta", term.ANSI["brightmagenta"])


def shot_counter(find_bin):
    frames = term.capture([find_bin("5-tui/01-first-app/tea-stand")], 64, 10,
                          [(1.2, None), (0.3, b"+"), (0.3, b"+"), (0.3, b"+"), (0.3, b"-")], quit_keys=b"q")
    return term.render(frames, "tui-counter", seconds=1.6, name="tui-counter")


def click(col, row):
    """A left click at a cell, counted from 0, as a terminal reports it."""
    at = b"%d;%d" % (col + 1, row + 1)
    return b"\x1b[<0;" + at + b"M\x1b[<0;" + at + b"m"


def shot_drawing(find_bin):
    frames = term.capture([find_bin("5-tui/03-drawing/tea-stand")], 64, 13, [(1.2, None)], quit_keys=b"q")
    return term.render(frames, "tui-drawing", name="tui-drawing")


def shot_layout(find_bin):
    frames = term.capture([find_bin("5-tui/04-layout/tea-stand")], 72, 18,
                          [(1.2, None), (0.3, click(40, 5)), (0.3, click(40, 14)), (0.3, click(8, 8))], quit_keys=b"q")
    return term.render(frames, "tui-layout, 72 x 18", seconds=1.8, name="tui-layout")


def side_by_side(shots, described, gap=28):
    """Several screenshots in one picture, each at its own size, so a small window looks small."""
    out, x, height = [], 0.0, 0.0
    for svg in shots:
        w, h = (float(v) for v in re.search(r'width="([\d.]+)" height="([\d.]+)"', svg).groups())
        out.append(svg.replace("<svg ", '<svg x="%g" ' % x, 1))
        x, height = x + w + gap, max(height, h)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %g %g" width="%g" height="%g" role="img">'
            "<title>%s</title>%s</svg>\n" % (x - gap, height, x - gap, height, described, "".join(out)))


def shot_layout_sizes(find_bin):
    small = term.capture([find_bin("5-tui/04-layout/tea-stand")], 44, 11, [(1.2, None)], quit_keys=b"q")
    narrow = term.capture([find_bin("5-tui/04-layout/tea-stand")], 34, 11, [(1.2, None)], quit_keys=b"q")
    return side_by_side([term.render(small, "44 x 11", name="tui-layout-small"),
                         term.render(narrow, "34 x 11", name="tui-layout-narrow")],
                        "tui-layout in two smaller windows: terminal screenshots")


def shot_widgets(find_bin):
    sell = b"\r"
    steps = [(1.2, None), (0.3, sell + DOWN + sell + sell), (0.3, DOWN + sell), (0.3, DOWN + DOWN + sell),
             (0.3, DOWN + DOWN + sell), (0.3, DOWN + sell + sell), (0.3, b"\t")]
    frames = term.capture([find_bin("5-tui/05-widgets/tea-stand")], 76, 22, steps, quit_keys=b"q")
    return term.render(frames, "tui-widgets", seconds=1.8, name="tui-widgets")


def shot_input(find_bin):
    paste = b"\x1b[200~two pearls, please\x1b[201~"
    steps = [(1.2, None), (0.3, b"a"), (0.3, b"A"), (0.3, b"\xc3\xa9"), (0.3, UP), (0.3, b"\x13"), (0.3, b"\x1b[Z"),
             (0.3, b"\x1bx"), (0.3, b"\x1b[15~"), (0.3, click(40, 6)), (0.3, b"\x1b[<64;41;7M"), (0.3, paste)]
    frames = term.capture([find_bin("5-tui/06-input/tea-stand")], 64, 20, steps, quit_keys=b"\x03")
    return term.render(frames, "tui-input", seconds=1.3, name="tui-input")


def shot_charts(page):
    def shot(find_bin):
        frames = term.capture([find_bin("5-tui/07-charts/tea-stand")], 84, 30, [(1.0, None), (0.4, b"\t" * page)], quit_keys=b"q")
        return term.render(frames[-1:], "tui-charts", name="tui-charts-%d" % (page + 1))
    return shot


def shot_images(find_bin):
    steps = [(1.2, None), (0.3, RIGHT * 4), (0.3, RIGHT * 4), (0.3, b"f"), (0.3, RIGHT * 4 + DOWN), (0.3, RIGHT * 4 + DOWN)]
    frames = term.capture([find_bin("5-tui/08-images/tea-stand")], 60, 14, steps, quit_keys=b"q")
    return term.render(frames, "tui-images", seconds=1.4, name="tui-images")


def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


def loop():
    f = Figure("tui-loop", 960, 470, "The loop of a terminal program: bytes become a message, update changes the "
               "model, view draws a frame from it, and the renderer sends the difference to the terminal")
    f.add(f.text(40, 54, "One key press, once round the loop", 26, weight=700))
    w, h, top, low = 240, 76, 100, 262
    xs = [40, 360, 680]
    boxes = [  # name, sub, x, y
        ("the terminal", "keyboard and screen", xs[0], top),
        ("app.next(msg)", "bytes become a Msg", xs[1], top),
        ("update(model, msg)", "changes the model", xs[2], top),
        ("Model", "cups: %s", xs[2], low),
        ("view(model, frame)", "draws every cell", xs[1], low),
        ("term.end_frame(h)", "sends what changed", xs[0], low),
    ]
    steps = [  # the boxes lit, the arrow lit, the caption
        ([0], 0, "You press +. The terminal sends one byte, 2b."),
        ([1], 1, "wait() returns, and next() returns a Key message."),
        ([2, 3], 2, "update changes the model: cups goes from 2 to 3. It draws nothing."),
        ([4], 3, "view draws the whole screen from the model into a blank Buffer."),
        ([5], 4, "end_frame compares it with the last frame and sends the one cell that differs."),
    ]
    labels = ["2b", "Key '+'", "", "Model", "Buffer", "1 cell"]

    def frame(i):
        lit, arrow_lit, sentence = steps[i]
        out = []
        for k, (name, sub, x, y) in enumerate(boxes):
            if k == 3:
                sub = sub % ("2" if i < 2 else "3")
            mono = k not in (0, 3)
            out.append(f.box(x, y, w, h, name, "berry" if k in lit else None, sub=sub,
                             font="mono" if mono else "sans", size=17))
        ends = [  # the six arrows round the loop
            (xs[0] + w + 6, top + h / 2, xs[1] - 4, top + h / 2),
            (xs[1] + w + 6, top + h / 2, xs[2] - 4, top + h / 2),
            (xs[2] + w / 2, top + h + 8, xs[2] + w / 2, low - 4),
            (xs[2] - 2, low + h / 2, xs[1] + w + 8, low + h / 2),
            (xs[1] - 2, low + h / 2, xs[0] + w + 8, low + h / 2),
            (xs[0] + w / 2, low - 2, xs[0] + w / 2, top + h + 10),
        ]
        for k, (x0, y0, x1, y1) in enumerate(ends):
            on = k == arrow_lit or (arrow_lit == 4 and k == 5) or (arrow_lit == 2 and k == 2)
            vertical = x0 == x1
            out.append(f.arrow(x0, y0, x1, y1, "berry" if on else "ink", labels[k] or None, flow=on,
                               label_dx=42 if vertical else 0, label_dy=5 if vertical else -10,
                               label_color="ink" if on else "tx2"))
        out.append(caption(f, 424, i + 1, sentence))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(5)], 3.2))
    return f


def one_way():
    f = Figure("tui-one-way", 960, 400, "State kept in the program and again in a widget can disagree; "
               "a frame drawn from one model cannot")
    w, h, top, low = 380, 76, 96, 236
    for x, title, a, b, colour, between, under in (
            (40, "State in two places", ("your data", "cups: 4"), ("a label on screen", 'text: "3"'), "peach",
             "copied by a handler", "One handler did not copy it. The screen is wrong."),
            (540, "State in the model", ("Model", "cups: 4"), ("the frame", "Cups sold: 4"), "matcha",
             "view(model, frame)", "Drawn from the model every frame.")):
        f.add(f.text(x, 54, title, 24, weight=700))
        f.add(f.box(x, top, w, h, a[0], "matcha", sub=a[1], size=18))
        f.add(f.box(x, low, w, h, b[0], colour, sub=b[1], size=18))
        ok = colour == "matcha"
        f.add(f.arrow(x + 80, top + h + 8, x + 80, low - 4, "ink" if ok else "peach", dashed=not ok, flow=ok))
        f.add(f.text(x + 100, (top + h + low) / 2 + 6, between, 17, "ink", "mono" if ok else "sans"))
        f.add(f.text(x, low + h + 44, under, 18, "ink"))
    return f


def cells():
    f = Figure("tui-cells", 960, 300, "A row of cells: narrow characters take one cell, a wide character takes "
               "two, the second of which is an empty cell of width 0")
    f.add(f.text(40, 54, "A wide character takes two cells", 26, weight=700),
          f.code(920 - 39 * 9.6, 52, 'frame.put(2, 2, "Special: \u62b9\u8336 latte", s);', 16))
    values = list("Special:") + ["", "\u62b9", "", "\u8336", "", ""] + list("latte")
    states = ["used"] * 8 + ["used", "matcha", "ghost", "matcha", "ghost", "used"] + ["used"] * 5
    row = f.cells(40, 122, values, w=46, h=52, states=states, index=[str(c) for c in range(2, 21)], size=20)
    f.add(row,
          f.brace(row.cell_left(9), row.cell_right(10), row.bottom + 10,
                  "one character, two cells: width 2, then width 0"),
          f.text(40, row.bottom + 44, "column", 16, "tx3"),
          f.text(40, row.bottom + 96, "The text is 21 bytes and 17 characters, and text_width() returns 19 columns.",
                 17, "tx2"))
    return f


def diff():
    f = Figure("tui-diff", 960, 440, "The renderer compares the frame view drew with the frame the terminal "
               "shows and sends only the cells that differ")
    f.add(f.text(40, 54, "Only the difference is sent", 26, weight=700),
          f.code(920 - 23 * 9.6, 52, "app.term.end_frame(h);", 16))
    before, after = list("Cups: 2 "), list("Cups: 3 ")
    seconds = 3.4

    def frame(i):
        out = [f.text(40, 112, "front: what the terminal shows", 16, "tx2"),
               f.text(40, 232, "back: what view just drew", 16, "tx2")]
        same = "ghost" if i >= 1 else "used"
        states = [same] * 6 + ["hi" if i >= 1 else "used", same]
        front = f.cells(40, 126, before, w=52, h=52, states=states, size=20)
        back = f.cells(40, 246, after, w=52, h=52, states=states, size=20)
        out += [front, back]
        if i >= 1:
            out.append(f.arrow(front.cx(6), front.bottom + 8, back.cx(6), back.top - 6, "accent", both=True))
            out.append(f.text(front.cx(6) + 16, front.bottom + 42, "differs", 16, "accent"))
        if i >= 2:
            sent = f.cells(560, 246, ["ESC", "[", "1", ";", "7", "H", "3"], w=46, h=52,
                           states=["sky"] * 6 + ["hi"], size=17,
                           index=["", "", "row", "", "col", "", ""])
            out += [sent, f.arrow(back.right + 12, back.my, sent.left - 6, sent.my, "accent", flow=True),
                    f.text(560, 232 - 34, "sent to the terminal", 16, "tx2"),
                    f.brace(sent.cell_left(0), sent.cell_right(5), sent.bottom + 10, "move the cursor"),
                    f.text(sent.cx(6), sent.bottom + 36, "the cell", 16, "tx2", anchor="middle")]
        out.append(caption(f, 404, i + 1, [
            "view drew a whole new frame. Most of it is what the terminal already shows.",
            "end_frame compares the two buffers cell by cell: text, colours and attributes.",
            "Seven bytes go out, inside the frame's two markers: a cursor move and the new character.",
        ][i]))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(3)], seconds))
    return f


def constraints():
    f = Figure("tui-constraints", 960, 430, "Three constraints, fixed 12, percent 25 and fill, dividing a window "
               "of 60, 40, 20 and then 10 columns")
    f.add(f.text(40, 54, "Constraints share out the columns", 26, weight=700),
          f.code(920 - 42 * 9.6, 52, "split(window, Direction::Horizontal, ...);", 16))
    unit, left, top, h = 14.0, 60, 176, 78
    names = ["fixed(12)", "percent(25)", "fill()"]
    colours = ["honey", "taro", "matcha"]
    plan = [  # window, the three sizes, the caption
        (60, [12, 15, 33], "60 columns: 12 fixed, a quarter is 15, and fill takes the 33 that are left."),
        (40, [12, 10, 18], "40 columns: the fixed piece keeps its 12. The other two get smaller."),
        (20, [12, 5, 3], "20 columns: fill is what is left over, so it shrinks first."),
        (10, [10, 0, 0], "10 columns: not enough for the first piece, which gets all 10; the rest get 0."),
    ]

    def frame(i):
        window, sizes, sentence = plan[i]
        out = [f.rect(left - 8, top - 14, window * unit + 16, h + 28, fill=None, stroke="tx3", dashed=True, r=8),
               f.text(left - 8, top - 30, "the window: %d columns" % window, 16, "tx2")]
        x = left
        for k, size in enumerate(sizes):
            wpx = size * unit
            if size:
                out.append(f.box(x, top, wpx, h, str(size), colours[k], size=22, font="mono", shadow=False))
            x += wpx
        # The legend keeps its place, so the eye can follow one piece through the steps.
        lx = left
        for k, size in enumerate(sizes):
            chip = f.chip(lx, top + h + 44, names[k], colours[k], 16)
            out.append(chip)
            out.append(f.text(chip.right + 10, top + h + 65, "%d" % size, 18, "ink", "mono", 700))
            lx = chip.right + 64
        out.append(caption(f, 394, i + 1, sentence))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(4)], 3.4, rest=0))
    return f


def bytes_to_messages():
    f = Figure("tui-bytes", 960, 500, "The bytes a terminal sends for five kinds of input, and the message "
               "Input makes of each")
    f.add(f.text(40, 54, "Terminal bytes and the messages they become", 26, weight=700),
          f.text(40, 96, "bytes, in hex", 16, "tx2"), f.text(590, 96, "the message", 16, "tx2"))
    rows = [
        (["61"], ["a"], "Key::Char  'a'", None),
        (["13"], ["^S"], "Key::Char  's'  mod::Ctrl", None),
        (["1b", "5b", "41"], ["ESC", "[", "A"], "Key::Up", None),
        (["1b", "5b", "3c", "30", "3b", "34", "31", "3b", "37", "4d"],
         ["ESC", "[", "<", "0", ";", "4", "1", ";", "7", "M"], "Mouse  left press at 40, 6", None),
        (["1b"], ["ESC"], "Key::Esc", "then nothing for 50 ms"),
    ]
    y = 132
    for hexes, chars, message, wait in rows:
        states = ["berry" if h == "1b" else "used" for h in hexes]
        c = f.cells(40, y, hexes, w=46, h=40, states=states, size=16, index=chars, index_below=True, shadow=False)
        box = f.box(590, y - 2, 330, 44, message, None, font="mono", size=16, weight=None, shadow=False)
        f.add(c, box, f.arrow(max(c.right + 12, 300), y + 20, box.left - 6, y + 20, "tx3"))
        if wait:
            f.add(f.text(c.right + 16, y + 26, wait, 16, "berry", italic=True))
        y += 72
    return f


def halfblock():
    f = Figure("tui-halfblock", 960, 400, "Half blocks: each terminal cell shows two pixels of an image, the "
               "upper as the foreground colour of a half-block character and the lower as its background")
    f.add(f.text(40, 54, "Half blocks: two pixels in every cell", 26, weight=700))
    pink, cream, cup, tea, pearl = "#f06acb", "#ffffff", "#a9b3bd", "#d6aa78", "#3c281e"
    image = [[None, None, pink, None], [cream, cream, pink, cream], [cup, tea, tea, cup], [cup, pearl, tea, cup]]
    px, x0, y0 = 52, 60, 128
    f.add(f.text(x0, y0 - 18, "the image: 4 x 4 pixels", 16, "tx2"))
    for r, row in enumerate(image):
        for c, colour in enumerate(row):
            f.add(f.rect(x0 + c * px, y0 + r * px, px, px, fill=colour or "bg", stroke="tx3", width=1, r=0,
                         dashed=colour is None))
    x1, cw, ch = 400, 52, 104
    f.add(f.text(x1, y0 - 18, "on screen: 4 x 2 cells", 16, "tx2"))
    for r in range(2):
        for c in range(4):
            up, lo = image[2 * r][c], image[2 * r + 1][c]
            x, y = x1 + c * cw, y0 + r * ch
            f.add(f.rect(x, y, cw, ch / 2, fill=up or "term", stroke=None, r=0),
                  f.rect(x, y + ch / 2, cw, ch / 2, fill=lo or "term", stroke=None, r=0),
                  f.rect(x, y, cw, ch, fill=None, stroke="tx3", width=1, r=0))
    f.add(f.arrow(x0 + 4 * px + 16, y0 + 2 * px, x1 - 14, y0 + 2 * px, "tx3"))
    # One cell, taken apart.
    nx = x1 + 4 * cw + 60
    f.add(f.note(nx, y0 + ch + 4, 250, ["one cell: the character", "is the upper half block", "fg = upper pixel", "bg = lower pixel"],
                 "sky", title="Cell (2, 1)"),
          f.arrow(nx - 4, y0 + ch + 56, x1 + 3 * cw + 2, y0 + ch + 52, "sky"),
          f.text(nx, y0 + 30, "A transparent pixel leaves", 16, "tx2"),
          f.text(nx, y0 + 52, "what view drew in its half.", 16, "tx2"))
    return f


def pieces():
    f = Figure("tui-pieces", 960, 430, "The pieces of oat::tui without Application: Input turns bytes into "
               "messages, Detect takes the replies, update changes the model, view draws a Buffer, and "
               "Terminal sends the difference to a Sink")
    f.add(f.text(40, 54, "The pieces under Application", 26, weight=700))
    w, h, top, low = 150, 70, 118, 280
    w, xs = 144, [222, 426, 630]
    user = f.box(40, top, 104, h + 162, "the user's", "tan", sub="terminal", dashed=True, shadow=False)
    inp = f.box(xs[0], top, w, h, "Input", "sky", sub="feed, next")
    det = f.box(xs[1], top, w, h, "Detect", "sky", sub="takes the replies")
    upd = f.box(xs[2], top, w, h, "update", None, sub="yours")
    model = f.box(812, top + 81, 108, h, "Model", "honey", sub="yours")
    vw = f.box(xs[2], low, w, h, "view", None, sub="yours")
    buf = f.box(xs[1], low, w, h, "Buffer", "sky", sub="one frame")
    term_ = f.box(xs[0], low, w, h, "Terminal", "sky", sub="end_frame")
    f.add(user, inp, det, upd, model, vw, buf, term_,
          f.arrow(user.right + 4, inp.my, inp.left - 4, inp.my, "ink", "bytes", flow=True),
          f.arrow(inp.right + 6, inp.my, det.left - 4, det.my, "ink", "Msg"),
          f.arrow(det.right + 6, det.my, upd.left - 4, upd.my, "ink", "Msg"),
          f.arrow(upd.right + 6, upd.my, model.mx, model.top - 4, "ink", elbow="hv"),
          f.arrow(model.mx, model.bottom + 8, vw.right + 8, vw.my, "ink", elbow="vh"),
          f.arrow(vw.left - 2, vw.my, buf.right + 8, buf.my, "ink"),
          f.arrow(buf.left - 2, buf.my, term_.right + 8, term_.my, "ink"),
          f.arrow(term_.left - 2, term_.my, user.right + 6, term_.my, "ink", "Sink", flow=True),
          f.text(40, 404, "Blue pieces are the library and do no I/O. Everything else is yours.",
                 17, "tx2"))
    return f


FIGURES = {"tui-loop": loop, "tui-one-way": one_way, "tui-cells": cells, "tui-diff": diff, "tui-constraints": constraints,
           "tui-bytes": bytes_to_messages, "tui-halfblock": halfblock, "tui-pieces": pieces}
SHOTS = {"tui-counter": shot_counter, "tui-drawing": shot_drawing, "tui-layout": shot_layout,
         "tui-layout-sizes": shot_layout_sizes,
         "tui-widgets": shot_widgets, "tui-input": shot_input, "tui-images": shot_images,
         "tui-charts-1": shot_charts(0), "tui-charts-2": shot_charts(1)}
