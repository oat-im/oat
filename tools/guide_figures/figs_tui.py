"""Figures and screenshots for the Terminal UI guide."""
from . import term
from .lib import Figure

UP, DOWN, RIGHT, LEFT = b"\x1b[A", b"\x1b[B", b"\x1b[C", b"\x1b[D"
# pyte spells the bright magenta background (SGR 105) this way; without this it would be lost.
term.ANSI.setdefault("bfightmagenta", term.ANSI["brightmagenta"])


def shot_counter(find_bin):
    frames = term.capture([find_bin("tui-counter")], 64, 10,
                          [(1.2, None), (0.3, b"+"), (0.3, b"+"), (0.3, b"+"), (0.3, b"-")], quit_keys=b"q")
    return term.render(frames, "tui-counter", seconds=1.6, name="tui-counter")


def click(col, row):
    """A left click at a cell, counted from 0, as a terminal reports it."""
    at = b"%d;%d" % (col + 1, row + 1)
    return b"\x1b[<0;" + at + b"M\x1b[<0;" + at + b"m"


def shot_drawing(find_bin):
    frames = term.capture([find_bin("tui-drawing")], 64, 13, [(1.2, None)], quit_keys=b"q")
    return term.render(frames, "tui-drawing", name="tui-drawing")


def shot_layout(find_bin):
    frames = term.capture([find_bin("tui-layout")], 72, 18,
                          [(1.2, None), (0.3, click(40, 5)), (0.3, click(40, 14)), (0.3, click(8, 8))], quit_keys=b"q")
    return term.render(frames, "tui-layout, 72 x 18", seconds=1.8, name="tui-layout")


def shot_layout_small(find_bin):
    frames = term.capture([find_bin("tui-layout")], 44, 11, [(1.2, None)], quit_keys=b"q")
    return term.render(frames, "tui-layout, 44 x 11", name="tui-layout-small")


def shot_layout_tiny(find_bin):
    frames = term.capture([find_bin("tui-layout")], 36, 7, [(1.2, None)], quit_keys=b"q")
    return term.render(frames, "tui-layout, 36 x 7", name="tui-layout-tiny")


def shot_widgets(find_bin):
    sell = b"\r"
    steps = [(1.2, None), (0.3, sell + DOWN + sell + sell), (0.3, DOWN + sell), (0.3, DOWN + DOWN + sell),
             (0.3, DOWN + DOWN + sell), (0.3, DOWN + sell + sell), (0.3, b"\t")]
    frames = term.capture([find_bin("tui-widgets")], 76, 22, steps, quit_keys=b"q")
    return term.render(frames, "tui-widgets", seconds=1.8, name="tui-widgets")


def shot_input(find_bin):
    paste = b"\x1b[200~two pearls, please\x1b[201~"
    steps = [(1.2, None), (0.3, b"a"), (0.3, b"A"), (0.3, b"\xc3\xa9"), (0.3, UP), (0.3, b"\x13"), (0.3, b"\x1b[Z"),
             (0.3, b"\x1bx"), (0.3, b"\x1b[15~"), (0.3, click(40, 6)), (0.3, b"\x1b[<64;41;7M"), (0.3, paste)]
    frames = term.capture([find_bin("tui-input")], 64, 20, steps, quit_keys=b"\x03")
    return term.render(frames, "tui-input", seconds=1.3, name="tui-input")


def shot_charts(page):
    def shot(find_bin):
        frames = term.capture([find_bin("tui-charts")], 84, 30, [(1.0, None), (0.4, b"\t" * page)], quit_keys=b"q")
        return term.render(frames[-1:], "tui-charts", name="tui-charts-%d" % (page + 1))
    return shot


def shot_images(find_bin):
    steps = [(1.2, None), (0.3, RIGHT * 4), (0.3, RIGHT * 4), (0.3, b"f"), (0.3, RIGHT * 4 + DOWN), (0.3, RIGHT * 4 + DOWN)]
    frames = term.capture([find_bin("tui-images")], 60, 14, steps, quit_keys=b"q")
    return term.render(frames, "tui-images", seconds=1.4, name="tui-images")


FIGURES = {}
SHOTS = {"tui-counter": shot_counter, "tui-drawing": shot_drawing, "tui-layout": shot_layout,
         "tui-layout-small": shot_layout_small, "tui-layout-tiny": shot_layout_tiny, "tui-widgets": shot_widgets, "tui-input": shot_input, "tui-images": shot_images,
         "tui-charts-1": shot_charts(0), "tui-charts-2": shot_charts(1)}
