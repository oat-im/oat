"""Figures for guide 2, Thinking in oat."""
from .figs_sample import caption
from .lib import Figure

DATA = "●"


def struct_cells(f, x, y, length, cap, hi=(), pointer=True, widths=(100, 62, 62)):
    """An Array as its three fields."""
    states = ["used", "hi" if "len" in hi else "used", "hi" if "cap" in hi else "used"]
    return f.cells(x, y, [DATA if pointer else "null", length, cap], widths=list(widths),
                   index=["data", "len", "cap"], states=states)


def allocator():
    f = Figure("thinking-allocator", 960, 500, "The same push is given two allocators: with h the array's block "
               "comes from the heap, with temp it comes from an arena's block; the Array is the same 16 bytes")
    f.add(f.text(40, 54, "The allocator is an argument of the call", 26, weight=700),
          f.text(40, 104, "the Array itself: 16 bytes", 16, "tx2"))
    seconds = 4.0
    heap_box = (400, 96, 520, 136)
    arena_box = (400, 262, 520, 136)

    def frame(i):
        arena = i == 1
        out = []
        struct = struct_cells(f, 40, 140, 2, 8)
        out.append(struct)
        line = "scores.push(85, temp);" if arena else "scores.push(85, h);"
        out.append(f.code_window(40, 250, 300, [line], "main.cpp", size=17,
                                 mark={0: "taro" if arena else "honey"}))
        out.append(f.text(40, 372, "temp = frame.allocator()" if arena else "h = heap()", 16, "tx2", "mono"))
        # Where blocks can come from.
        for box, label, sub, active, colour in ((heap_box, "the heap", "malloc", not arena, "honey"),
                                                (arena_box, "an arena's block", "64 KB, allocated front to back",
                                                 arena, "taro")):
            x, y, w, h = box
            out.append(f.rect(x, y, w, h, fill="panel" if active else "bg", stroke=colour if active else "tx3",
                              width=2 if active else 1.5, r=8, dashed=not active,
                              tint=(colour, 0.1) if active else None))
            out.append(f.text(x + 18, y + 30, label, 17, "ink" if active else "tx3", weight=700))
            out.append(f.text(x + w - 18, y + 30, sub, 16, "tx2" if active else "tx3", anchor="end"))
        values = [70, 85, "", "", "", "", "", ""]
        states = ["matcha", "matcha"] + ["empty"] * 6
        if arena:
            x, y, _, _ = arena_box
            row = f.cells(x + 18, y + 58, values + ["label", "free"], h=48, widths=[40] * 8 + [76, 88],
                          states=states + ["taro", "empty"], size=16)
            out.append(row)
            out.append(f.arrow(struct.right + 4, struct.my, row.left - 3, row.my, elbow=370))
        else:
            x, y, _, _ = heap_box
            row = f.cells(x + 18, y + 58, values, w=52, h=48, states=states, size=17)
            out.append(row)
            out.append(f.arrow(struct.right + 4, struct.my, row.left - 3, struct.my))
        out.append(caption(f, 452, i + 1, [
            "Given h, push gets the array's block from the heap.",
            "Given temp, the same push gets it from the arena. Nothing else changes.",
        ][i]))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(2)], seconds, rest=0))
    return f


def defer():
    f = Figure("thinking-defer", 960, 470, "OAT_DEFER: each deferred free runs when the function's scope ends, "
               "newest first, and the count of live heap blocks goes from two to zero")
    f.add(f.text(40, 54, "Deferred frees run when the scope ends", 26, weight=700))
    lines = ["static void report(Allocator& h) {",
             "  Array<u32> scores;",
             "  OAT_DEFER(scores.free(h));",
             "  StrBuf line;",
             "  OAT_DEFER(line.free(h));",
             "  // ... push, appendf, printf ...",
             "}"]
    plan = [  # marked lines, the state of (scores, line), the caption
        ({2: "honey", 4: "honey"}, ("matcha", "taro"), "Each OAT_DEFER notes a statement to run later. Nothing is freed yet."),
        ({6: "honey"}, ("matcha", "taro"), "The function reaches its closing brace, or any return."),
        ({4: "berry"}, ("matcha", "freed"), "The newest deferred statement runs first: line is freed."),
        ({2: "berry"}, ("freed", "freed"), "Then the one before it: scores is freed. Nothing is left."),
    ]
    frames = []
    for i, (mark, (scores, line), sentence) in enumerate(plan):
        out = f.code_window(40, 84, 520, lines, "main.cpp", size=17, mark=mark)
        out += f.text(604, 112, "blocks out on the heap", 16, "tx2")
        out += f.cells(604, 136, ["scores: 512 bytes"], h=52, widths=[316], states=[scores], size=16, font="sans")
        out += f.cells(604, 212, ["line: 28 bytes"], h=52, widths=[200], states=[line], size=16, font="sans")
        live = (scores != "freed") + (line != "freed")
        out += f.text(604, 318, "heap_stats().live_count", 16, "tx2", "mono")
        out += f.chip(604, 332, str(live), "berry" if live else "matcha", 18, filled=True)
        out += caption(f, 424, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.4))
    return f


def frame_loop():
    f = Figure("thinking-frame-loop", 960, 470, "A frame loop on an arena: each frame allocates from the same "
               "block, uses the results and resets, so the heap is asked for memory only once")
    f.add(f.text(40, 54, "One block, filled again every frame", 26, weight=700),
          f.text(920, 52, "heap blocks: 1", 16, "tx2", "mono", anchor="end"))
    stages = [("begin the frame", "the arena is empty"), ("allocate from temp", "lists, strings, scratch"),
              ("use the results", "draw, send, print"), ("frame.reset()", "all of it is gone")]
    width, gap, top, height = 196, 32, 92, 76
    xs = [40 + i * (width + gap) for i in range(4)]
    left, bar_top, bar_w = 40, 300, 880
    # The loop: forward arrows, and one back from the last stage to the first.
    for i in range(3):
        f.add(f.arrow(xs[i] + width + 3, top + height / 2, xs[i + 1] - 3, top + height / 2))
    back_y = top + height + 34
    f.add(f.arrow(xs[3] + width / 2, top + height + 6, xs[3] + width / 2, back_y, head=False),
          f.arrow(xs[3] + width / 2, back_y, xs[0] + width / 2, back_y, head=False, label="next frame",
                  label_dy=22),
          f.arrow(xs[0] + width / 2, back_y, xs[0] + width / 2, top + height + 7))
    f.add(f.text(left, bar_top - 44, "the arena's block", 16, "tx2"))
    pieces = [("visible", 300, "matcha"), ("label", 96, "taro"), ("scratch", 180, "honey")]
    plan = [
        ([], "A frame starts with the whole block free."),
        (pieces, "Everything the frame needs comes from the arena: no malloc, no free."),
        (pieces, "The results are used while the frame lasts."),
        ([], "reset() moves the pointer back. The block is kept for the next frame."),
    ]
    frames, stops = [], []
    for i, (parts, sentence) in enumerate(plan):
        out = ""
        for j, (label, sub) in enumerate(stages):
            out += f.box(xs[j], top, width, height, label, "accent" if i == j else None, sub, size=17,
                         shadow=i == j)
        used = sum(w for _, w, _ in parts)
        out += f.cells(left, bar_top, [name for name, _, _ in parts] + ["free"], h=56,
                       widths=[w for _, w, _ in parts] + [bar_w - used],
                       states=[c for _, _, c in parts] + ["empty"], size=17, font="sans")
        out += caption(f, 424, i + 1, sentence)
        frames.append(out)
        stops.append((used, 0))
    f.add(f.steps(frames, 3.0, rest=1))
    marker = (f'<path d="M{left - 8},{bar_top - 20} h16 l-8,12 z" class="f-accent"/>'
              + f.text(left + 14, bar_top - 10, "used", 16, "accent", "mono", 600))
    f.used.add(("f", "accent"))
    f.add(f.slide(marker, stops, 3.0, rest=1))
    return f


def struct_copy():
    f = Figure("thinking-struct-copy", 960, 550, "Copying an Array struct copies its three fields, so two structs "
               "share one block; push_many makes a real copy with a block of its own")
    f.add(f.text(40, 54, "Copying the struct does not copy the elements", 26, weight=700))
    codes = ["Array<u32> a;  // 1, 2, 3", "Array<u32> b = a;", "b[0] = 99;  b.push(4, h);", "c.push_many(a.span(), h);"]
    sentences = [
        "a is three fields. Its elements are in a block on the heap.",
        "b = a copies the three fields: 16 bytes. Two structs now point at one block.",
        "A write through b is seen by a. The push changed b.len, and a.len is still 3.",
        "push_many copies the elements. c has a block of its own.",
    ]
    sx, bx = 96, 440
    ya, yb, yc, y1 = 124, 250, 380, 187

    def frame(i):
        out = [f.text(920, 52, codes[i], 17, "ink", "mono", anchor="end")]
        changed = i >= 2
        a = struct_cells(f, sx, ya, 3, 8)
        out += [f.text(40, ya + 32, "a", 22, "ink", "mono", 700), a]
        values = [99 if changed else 1, 2, 3, 4 if changed else "", "", "", "", ""]
        states = ["hi" if i == 2 else "matcha", "matcha", "matcha", ("hi" if i == 2 else "matcha") if changed else "empty"]
        block = f.cells(bx, y1, values, w=58, states=states + ["empty"] * 4, index=True, index_below=True)
        out.append(block)
        out.append(f.arrow(a.right + 4, a.my, block.left - 3, block.my - 10, elbow=350))
        if i >= 1:
            b = struct_cells(f, sx, yb, 4 if changed else 3, 8, hi=("len",) if i == 2 else ())
            out += [f.text(40, yb + 32, "b", 22, "ink", "mono", 700), b]
            out.append(f.arrow(b.right + 4, b.my, block.left - 3, block.my + 10, "berry", elbow=390))
            if i == 1:
                out.append(f.note(bx + 150, yb + 62, 330, ["Free one of them, not both."], "berry",
                                  title="Both point at one block"))
        if i >= 3:
            c = struct_cells(f, sx, yc, 3, 8)
            copy = f.cells(bx, yc, [99, 2, 3, "", "", "", "", ""], w=58, states=["sky"] * 3 + ["empty"] * 5)
            out += [f.text(40, yc + 32, "c", 22, "ink", "mono", 700), c, copy,
                    f.arrow(c.right + 4, c.my, copy.left - 3, copy.my, "sky")]
        out.append(caption(f, 502, i + 1, sentences[i]))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(4)], 3.6))
    return f


def keep_index():
    f = Figure("thinking-keep-index", 960, 500, "After growth a saved pointer aims at the freed block, while the "
               "index 3 is looked up in the new block and finds the right element")
    f.add(f.text(40, 54, "After growth: a saved pointer and a saved index", 26, weight=700))
    old = f.cells(40, 196, ["", "", "", "boss", "", "", "", ""], w=62, states=["freed"] * 8, size=16, font="sans")
    pointer = f.box(40, 88, 320, 44, "Enemy* boss = &enemies[3];", "berry", font="mono", size=16, weight=None,
                    shadow=False)
    f.add(old, pointer,
          f.arrow(old.cx(3), pointer.bottom + 3, old.cx(3), old.top - 4, "berry", dashed=True),
          f.text(old.right + 28, old.my - 6, "the old block: freed by the push", 16, "tx2"),
          f.text(old.right + 28, old.my + 18, "the pointer still points here", 16, "berry", weight=600))
    values = [""] * 16
    values[3] = "boss"
    states = ["matcha"] * 9 + ["empty"] * 7
    states[3] = "hi"
    new = f.cells(40, 392, values, w=55, states=states, index=True, index_below=True, size=16, font="sans")
    index = f.box(40, 290, 320, 44, "u32 boss = 3;", "matcha", font="mono", size=16, weight=None, shadow=False)
    f.add(new, index,
          f.arrow(new.cx(3), index.bottom + 3, new.cx(3), new.top - 4, "matcha"),
          f.text(index.right + 28, index.my - 6, "enemies[boss] is looked up in the block as it is now", 16, "tx2"),
          f.text(index.right + 28, index.my + 18, "the new block: nine elements, room for sixteen", 16, "matcha",
                 weight=600))
    return f


def try_chain():
    f = Figure("thinking-try-chain", 960, 560, "An error from parse_int is returned through OAT_TRY in pixel_count "
               "to main, which tests the result and prints it")
    f.add(f.text(40, 54, "An error returned through OAT_TRY", 26, weight=700))
    main_lines = ['Result<u32> pixels = pixel_count("640xabc");',
                  'if (!pixels) printf("error: %s", error_name(pixels.error()));']
    count_lines = ["OAT_TRY(width, parse_int(left));     // \"640\"",
                   "OAT_TRY(height, parse_int(right));   // \"abc\"",
                   "return static_cast<u32>(width * height);"]
    parse_lines = ["return err(Error::InvalidArgument);"]
    plan = [  # marks for (main, pixel_count, parse_int), which boxes are live, extras, caption
        ({0: "honey"}, {}, {}, "main calls pixel_count to get a number of pixels."),
        ({}, {0: "matcha"}, {}, "The first OAT_TRY gets a value: width is 640, and the function goes on."),
        ({}, {1: "honey"}, {0: "berry"}, "parse_int cannot read \"abc\". It returns an error."),
        ({}, {1: "berry"}, {}, "The second OAT_TRY returns that error from pixel_count. The last line never runs."),
        ({1: "berry"}, {}, {}, "main tests the result, finds the error and reports it."),
    ]
    boxes = [(40, 88, 880, 104), (100, 216, 820, 134), (160, 374, 760, 76)]
    names = ["int main()", "Result<u32> pixel_count(Str text)", "Result<i64> parse_int(Str s)"]
    frames = []
    for i, (m_main, m_count, m_parse, sentence) in enumerate(plan):
        out = ""
        live = [True, 1 <= i <= 3, i == 2]
        for (x, y, w, h), name, active, lines, mark in zip(boxes, names, live, (main_lines, count_lines, parse_lines),
                                                         (m_main, m_count, m_parse)):
            box = f.rect(x, y, w, h, fill="panel" if active else "bg", stroke="ink" if active else "tx3",
                         width=2 if active else 1.5, r=8, dashed=not active)
            box += f.text(x + 20, y + 27, name, 16, "tx2", "mono")
            box += f.code(x + 20, y + 58, lines, 16, 26, mark=mark, mark_w=w - 40)
            out += box if active else f.group(box, opacity=0.55)
        # What moves between the functions.
        if i == 1:
            out += f.chip(700, 236, "width = 640", "matcha")
        if i == 2:
            out += f.arrow(130, 352, 157, 412, "ink", elbow="vh")
            out += f.chip(660, 394, "InvalidArgument", "berry", filled=True)
        if i == 3:
            out += f.arrow(70, 330, 70, 196, "berry", flow=True)
            out += f.chip(700, 236, "InvalidArgument", "berry", filled=True)
            out += (f'<line x1="118" y1="{boxes[1][1] + 104}" x2="506" y2="{boxes[1][1] + 104}" '
                    f'{f._cls(stroke="berry")} stroke-width="2"/>')
        if i == 4:
            out += f.chip(720, 104, "InvalidArgument", "berry", filled=True)
        if i == 0:
            out += f.arrow(70, 194, 97, 283, "ink", elbow="vh")
        out += caption(f, 510, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.6))
    return f


def thin_templates():
    f = Figure("thinking-thin-templates", 960, 560, "oat's Array has a small typed push that calls one array_grow "
               "compiled once in the library; std::vector carries its growth code in every instantiation; compiling "
               "the same containers takes about a tenth of the time with oat")
    f.add(f.text(40, 54, "Typed push in your code, array_grow in the library", 26, weight=700),
          f.text(40, 100, "oat", 18, "ink", weight=700), f.text(86, 100, "in your code, per element type", 16, "tx2"),
          f.text(510, 100, "std", 18, "ink", weight=700), f.text(552, 100, "all of it, per type, in every file", 16, "tx2"))
    types = ["u32", "Mesh", "Str"]
    grow = f.box(40, 268, 430, 70, "array_grow(data, elem_size, ...)", "accent",
                 "in the oat library: compiled once, optimized", font="mono", size=16)
    for i, name in enumerate(types):
        box = f.box(40 + i * 150, 118, 130, 70, f"Array<{name}>", "matcha", "push: 4 lines", font="mono", size=16)
        f.add(box, f.arrow(box.mx, box.bottom + 6, box.mx, grow.top - 4, flow=True))
    f.add(grow)
    for i, name in enumerate(types):
        x = 510 + i * 140
        f.add(f.box(x, 118, 126, 220, color="berry"),
              f.text(x + 63, 146, f"vector<{name}>", 16, "ink", "mono", 600, "middle"),
              f.lines(x + 63, 184, ["push_back", "grow", "move each", "destroy each"], 16, 30,
                      color="tx2", anchor="middle"))
    # Compile time, from the README's measurement.
    f.add(f.text(40, 394, "Time to compile every container for many element types, one file, -O0", 16, "tx2"))
    scale = 640 / 3190
    for y, label, ms, note, colour in ((414, "oat", 324, "", "matcha"), (462, "std", 3190, "about 10 times as long", "berry")):
        bar = f.rect(100, y, ms * scale, 30, stroke=colour, r=4, tint=(colour, 0.45))
        f.add(f.text(40, y + 21, label, 17, "ink", weight=700), bar,
              f.text(bar.right + 12, y + 21, note, 17, "ink"))
    return f


FIGURES = {
    "thinking-allocator": allocator,
    "thinking-defer": defer,
    "thinking-frame-loop": frame_loop,
    "thinking-struct-copy": struct_copy,
    "thinking-keep-index": keep_index,
    "thinking-try-chain": try_chain,
    "thinking-thin-templates": thin_templates,
}
