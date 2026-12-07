"""Figures shared by several chapters, and the two example programs as screenshots."""
from . import term
from .lib import Figure


def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


def array_growth():
    f = Figure("array-growth", 960, 500, "Array growth: a push past capacity moves the elements to a new block, "
               "and a pointer into the old block is left dangling")
    f.add(f.text(40, 54, "push() on a full Array", 26, weight=700),
          f.code(920 - 14 * 10.8, 52, "a.push(50, h);", 18),
          f.text(40, 104, "the Array itself: 16 bytes", 16, "tx2"),
          f.text(400, 104, "the heap", 16, "tx2"))
    seconds = 3.2

    def frame(i):
        grown = i >= 3
        out = []
        # The struct: a pointer and two 32-bit counts.
        struct = f.cells(40, 140, ["●", 5 if grown else 4, 8 if grown else 4], widths=[110, 65, 65],
                         index=["data", "len", "cap"], states=["used", "hi" if grown else "used", "hi" if grown else "used"])
        out.append(struct)
        old = f.cells(400, 140, [10, 20, 30, 40], w=60, index=True, states=["freed"] * 4 if grown else None)
        out.append(old)
        if not grown:
            out.append(f.arrow(struct.right + 4, struct.my, old.left - 2, old.my))
        if i >= 1:
            values = ["", "", "", "", "", "", "", ""]
            states = ["empty"] * 8
            if i >= 2:
                values[:4] = [10, 20, 30, 40]
                states[:4] = ["matcha"] * 4
            if grown:
                values[4], states[4] = 50, "hi"
            new = f.cells(400, 336, values, w=60, states=states, index=True, index_below=True)
            out.append(new)
            if i == 2:
                out.append(f.arrow(old.mx, old.bottom + 8, old.mx, new.top - 6, "matcha", "memcpy", flow=True,
                                   label_dx=44, label_dy=5, label_color="ink"))
            if grown:
                out.append(f.arrow(struct.right + 4, struct.my, new.left - 2, new.my, elbow=340))
        # A pointer someone took before the push.
        danger = i == 4
        out.append(f.box(700, 144, 210, 40, "u32* p = &a[3];", "berry" if danger else None, font="mono", size=16,
                         weight=None, shadow=False))
        out.append(f.arrow(698, 164, old.right + 3, 164, "berry" if danger else "ink", dashed=danger))
        if danger:
            out.append(f.note(676, 208, 246, ["p points into the freed", "block. Keep the index 3."],
                              "berry", title="Dangling", tail="up"))
        out.append(caption(f, 452, i + 1, [
            "The block is full: len equals cap.",
            "Growth asks the allocator for a block twice the size.",
            "The elements move with memcpy, which is why they must be relocatable.",
            "The old block goes back to the allocator; 50 lands in the new one.",
            "Anything that pointed into the old block now points at freed memory.",
        ][i]))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(5)], seconds))
    return f


def arena_bump():
    f = Figure("arena-bump", 960, 540, "An arena: three allocations move one pointer forward, and reset() "
               "gives all of the memory back at once")
    f.add(f.text(40, 54, "An arena moves one pointer", 26, weight=700),
          f.text(920, 52, "Arena frame = Arena::create(h);", 16, "tx2", "mono", anchor="end"))
    lines = ["Allocator temp = frame.allocator();",
             'Str path = os::join(dir, "1.txt", temp);',
             "Result<Span<u8>> file = os::read_entire_file(path, temp);",
             "names.push(path, temp);",
             "frame.reset();"]
    seconds = 3.2
    left, top, width = 40, 356, 880
    plan = [  # what the block holds, the marked line, and the caption, per step
        ([], 0, "A new arena has one block and nothing in it. An Allocator made from it is `temp`."),
        ([("path", 110, "matcha")], 1, "An allocation is the next free bytes. The pointer moves past them."),
        ([("path", 110, "matcha"), ("file", 330, "taro")], 2, "The next one starts where the last one ended. Nothing is searched."),
        ([("path", 110, "matcha"), ("file", 330, "taro"), ("names", 150, "honey")], 3, "A container that grows takes its storage from the arena too."),
        ([], 4, "reset() moves the pointer back. Everything from `temp` is gone at once."),
    ]
    frames, stops = [], []
    for i, (parts, line, sentence) in enumerate(plan):
        used = sum(w for _, w, _ in parts)
        values = [name for name, _, _ in parts] + ["free"]
        widths = [w for _, w, _ in parts] + [width - used]
        states = [colour for _, _, colour in parts] + ["empty"]
        out = f.code_window(40, 84, 640, lines, "frame.cpp", size=16, mark={line: "honey"})
        out += f.cells(left, top, values, h=56, widths=widths, states=states, size=17, font="sans")
        out += caption(f, 490, i + 1, sentence.replace("`", ""))
        frames.append(out)
        stops.append((used, 0))
    f.add(f.text(left, top - 42, "one 64 KB block from the backing allocator", 16, "tx2"))
    f.add(f.steps(frames, seconds, rest=3))
    # The bump pointer rides along the top of the block.
    marker = (f'<path d="M{left - 8},{top - 20} h16 l-8,12 z" class="f-accent"/>'
              + f.text(left + 14, top - 10, "used", 16, "accent", "mono", 600))
    f.used.add(("f", "accent"))
    f.add(f.slide(marker, stops, seconds, rest=3))
    f.add(f.note(704, 100, 216, ["No free() per object,", "no destructors: one", "lifetime for the lot."], "sky", title="Why"))
    return f


def result_flow():
    f = Figure("result-flow", 960, 470, "A Result holds a value or an error: test it, then read the value with *r "
               "or the error with r.error(); OAT_TRY does both in one line")
    f.add(f.text(40, 54, "A Result is a value or an error", 26, weight=700))
    top = f.code_window(240, 84, 480, ["Result<i64> r = parse_int(text);"], "a function that can fail")
    ok = f.box(40, 236, 420, 122, color="matcha")
    bad = f.box(500, 236, 420, 122, color="berry")
    f.add(top, ok, bad,
          f.arrow(top.left + 120, top.bottom + 4, ok.mx, ok.top - 3, "matcha", flow=True),
          f.arrow(top.right - 120, top.bottom + 4, bad.mx, bad.top - 3, "berry", flow=True),
          f.chip(ok.x + 18, ok.y + 16, "if (r)", "matcha"),
          f.text(ok.x + 118, ok.y + 38, "there is a value", 17, "tx2"),
          f.code(ok.x + 22, ok.y + 78, "i64 n = *r;", 18),
          f.text(ok.x + 22, ok.y + 106, "read it with " + f.tt("*r") + " or " + f.tt("r->"), 16, "tx2", raw=True),
          f.chip(bad.x + 18, bad.y + 16, "if (!r)", "berry"),
          f.text(bad.x + 128, bad.y + 38, "there is an error", 17, "tx2"),
          f.code(bad.x + 22, bad.y + 78, "return err(r.error());", 18),
          f.text(bad.x + 22, bad.y + 106, f.tt("r.error()") + " says why; hand it to the caller", 16, "tx2", raw=True))
    both = f.box(40, 392, 880, 52, color="honey")
    f.add(both, f.code(both.x + 22, both.y + 33, "OAT_TRY(n, parse_int(text));", 18),
          f.text(both.right - 22, both.y + 32, "both in one line: n is the value, or this function returns the error",
                 16, "tx2", anchor="end"))
    return f


def shot_sdr(find_bin):
    frames = term.capture([find_bin("oat_sdr")], 110, 34, [(2.0, None)], quit_keys=b"q")
    return term.render(frames, "oat_sdr", name="shot-sdr")


def shot_dashboard(find_bin):
    down = b"\x1b[B"
    frames = term.capture([find_bin("oat_tui_dashboard")], 110, 34, [(2.0, None), (0.5, down), (0.5, down)],
                          quit_keys=b"q")
    return term.render(frames, "oat_tui_dashboard", seconds=2.0, name="shot-dashboard")


FIGURES = {"array-growth": array_growth, "arena-bump": arena_bump, "result-flow": result_flow}
SHOTS = {"shot-sdr": shot_sdr, "shot-dashboard": shot_dashboard}
