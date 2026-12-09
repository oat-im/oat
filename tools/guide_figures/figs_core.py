"""Figures for guide 3, The core library."""
from .lib import Figure, text_w


def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


# ----------------------------------------------------------------- chapter 1

def choose():
    f = Figure("core-choose", 960, 668, "Which container: a list leads to Array, FixedArray or RingBuffer; lookup by key "
               "to Map, Set or BitSet; things others refer to, to Pool and IntrusiveList; text to Str, StrBuf or StrTable")
    f.add(f.text(40, 54, "Which container?", 26, weight=700),
          f.text(920, 52, "start from what you have", 16, "tx2", anchor="end"))
    rows = [
        ("honey", "A list of things", "walked, or read by position",
         [("Array", "grows: the default"), ("FixedArray", "a known small limit"), ("RingBuffer", "a queue, the last N")]),
        ("sky", "Find by key", "a name, an id, a position",
         [("Map", "a value for each key"), ("Set", "seen this key?"), ("BitSet", "keys are 0 to N")]),
        ("berry", "Others refer to it", "and it can go away",
         [("Pool + Handle", "detects stale handles"), ("IntrusiveList", "an order or a group")]),
        ("matcha", "Text", "to read, build or compare",
         [("Str", "reading: a view"), ("StrBuf", "building: a buffer"), ("StrTable + Sym", "names as numbers")]),
    ]
    top, step, height = 92, 128, 100
    for r, (colour, question, sub, answers) in enumerate(rows):
        y = top + r * step
        q = f.box(40, y, 250, height, question, colour, sub=sub, size=20)
        f.add(q)
        x = 330
        f.add(f.arrow(q.right + 4, q.my, x - 4, q.my, colour, width=2.5))
        for name, when in answers:
            f.add(f.box(x, y + 8, 186, height - 16, name, sub=when, font="mono", size=17, shadow=False))
            x += 200
    f.add(f.note(40, top + 4 * step - 4, 880, ["When unsure, use an Array, and change it once you know which row you are in."],
                 "honey"))
    return f


# ----------------------------------------------------------------- chapter 2

def remove():
    f = Figure("core-remove", 960, 450, "remove_ordered moves every later element down one place and keeps the order; "
               "remove_swap moves the last element into the hole and does not")
    f.add(f.text(40, 54, "Two ways to remove element 1", 26, weight=700))
    seconds, left, cw = 3.4, 330, 84
    rows = [(140, "a.remove_ordered(1);"), (280, "a.remove_swap(1);")]

    def frame(i):
        out = []
        for row, (y, code) in enumerate(rows):
            out.append(f.code(40, y + 31, code, 18))
            if i == 0:
                values, states = [10, 20, 30, 40, 50], ["used", "berry", "used", "used", "used"]
            elif i == 1:
                values = [10, "", 30, 40, 50]
                states = ["used", "empty", "honey", "honey", "honey"] if row == 0 else ["used", "empty", "used", "used", "honey"]
            elif row == 0:
                values, states = [10, 30, 40, 50, ""], ["used", "matcha", "matcha", "matcha", "empty"]
            else:
                values, states = [10, 50, 30, 40, ""], ["used", "matcha", "used", "used", "empty"]
            cells = f.cells(left, y, values, w=cw, states=states, index=True)
            out.append(cells)
            if i == 1 and row == 0:
                for k in (2, 3, 4):
                    out.append(f.arrow(cells.cx(k) - 12, y + 62, cells.cx(k - 1) + 12, y + 62, "honey", bend=22))
            if i == 1 and row == 1:
                out.append(f.arrow(cells.cx(4), y + 62, cells.cx(1), y + 62, "honey", bend=40))
            note = [["", ""], ["three copies", "one copy"], ["order kept", "order changed"]][i][row]
            if note:
                out.append(f.text(left + 5 * cw + 30, y + 31, note, 18, "tx2"))
        out.append(caption(f, 412, i + 1, [
            "Both calls start from the same array. Element 1 is removed.",
            "remove_ordered shifts every later element; remove_swap moves only the last.",
            "len is now 4 for both. Only remove_ordered kept 30 before 50.",
        ][i]))
        return "".join(out)

    f.add(f.steps([frame(i) for i in range(3)], seconds))
    return f


def ring():
    f = Figure("core-ring", 960, 404, "A ring buffer of four slots: pushes fill it, and push_back_overwrite on a full "
               "ring drops the oldest element and writes over its slot, wrapping round")
    f.add(f.text(40, 54, "A ring buffer wraps", 26, weight=700),
          f.text(920, 52, "RingBuffer<u32>::create(4, h)", 16, "tx2", "mono", anchor="end"))
    seconds, left, cw, top = 3.4, 400, 110, 170
    plan = [  # values, head, len, newest slot, the call, in order, caption
        ([1, 2, 3, ""], 0, 3, 2, "r.push_back(3);", "1 2 3", "push_back writes in the slot after the newest element."),
        ([1, 2, 3, 4], 0, 4, 3, "r.push_back(4);", "1 2 3 4", "Full: len equals cap. Another push_back stores nothing and returns false."),
        ([5, 2, 3, 4], 1, 4, 0, "r.push_back_overwrite(5);", "2 3 4 5", "push_back_overwrite drops the oldest, 1, and writes in its slot."),
        ([5, 6, 3, 4], 2, 4, 1, "r.push_back_overwrite(6);", "3 4 5 6", "head moved on again. Reading starts at head and wraps round."),
    ]
    frames, stops = [], []
    for i, (values, head, length, newest, call, order, sentence) in enumerate(plan):
        states = ["empty" if v == "" else "used" for v in values]
        states[newest] = "hi"
        out = f.code(40, 120, call, 18)
        out += f.cells(40, top, [head, length, 4], widths=[90, 80, 80], index=["head", "len", "cap"])
        out += f.cells(left, top, values, w=cw, h=56, states=states, index=True, index_below=True)
        out += f.text(left, top + 124, "oldest to newest:", 16, "tx2")
        out += f.text(left + 150, top + 124, order, 18, "ink", "mono", 600)
        out += caption(f, 366, i + 1, sentence)
        frames.append(out)
        stops.append((head * cw, 0))
    f.add(f.steps(frames, seconds))
    marker = (f'<path d="M{left + cw / 2 - 8},{top - 20} h16 l-8,12 z" class="f-accent"/>'
              + f.text(left + cw / 2 + 14, top - 10, "head", 16, "accent", "mono", 600))
    f.used.add(("f", "accent"))
    f.add(f.slide(marker, stops, seconds))
    return f


# ----------------------------------------------------------------- chapter 3

def map_probe():
    f = Figure("core-map-probe", 960, 440, "Linear probing: a key goes to its home slot or the next free one after it, "
               "a lookup walks the same way, and removing a key shifts the ones after it back")
    f.add(f.text(40, 54, "Where a key goes", 26, weight=700),
          f.text(920, 52, "Map<Str, u32> with 8 slots", 16, "tx2", "mono", anchor="end"))
    seconds, left, cw, top, h = 3.6, 80, 100, 222, 60
    empty = [""] * 8
    plan = [
        # call, key, home, slot values, slot states, hops (from, to), caption
        ('m.insert("key", 1, h);', "key", 2, {2: "key"}, {2: "hi"}, [],
         "The hash of \"key\" picks slot 2, its home. It is free: the pair goes there."),
        ('m.insert("axe", 1, h);', "axe", 2, {2: "key", 3: "axe"}, {2: "honey", 3: "hi"}, [(2, 3, "taken: next")],
         "\"axe\" has the same home. It is taken, so the pair goes in the next slot."),
        ('m.insert("arrow", 1, h);', "arrow", 3, {2: "key", 3: "axe", 4: "arrow"}, {3: "honey", 4: "hi"},
         [(3, 4, "taken: next")], "The home of \"arrow\" is slot 3, which \"axe\" is using. Next slot again."),
        ('m.find("arrow");', "arrow", 3, {2: "key", 3: "axe", 4: "arrow"}, {3: "honey", 4: "hi"},
         [(3, 4, "not it: next")], "A lookup walks the same way. An empty slot would mean: not in the map."),
        ('m.remove("axe");', "axe", 2, {2: "key", 3: "axe", 4: "arrow"}, {3: "freed"}, [(2, 3, "found")],
         "Removing \"axe\" would leave a hole in the walk from slot 3 to \"arrow\"."),
        ('m.remove("axe");', None, None, {2: "key", 3: "arrow"}, {3: "matcha"}, [(4, 3, "moves back")],
         "So \"arrow\" moves back into the hole. A remove can move other pairs."),
    ]
    frames = []
    for i, (call, key, home, values, states, hops, sentence) in enumerate(plan):
        row = list(empty)
        st = ["empty"] * 8
        for k, v in values.items():
            row[k] = v
            st[k] = states.get(k, "used")
        out = f.code(40, 104, call, 18)
        cells = f.cells(left, top, row, w=cw, h=h, states=st, index=True, size=17)
        if key is not None:
            chip = f.chip(0, 0, f'"{key}"', "accent")
            cx = cells.cx(home)
            out += f.chip(cx - chip.w / 2, 122, f'"{key}"', "accent")
            out += f.arrow(cx, 122 + chip.h + 4, cx, top - 28, "accent")
            out += f.text(cx + 12, 180, "home", 16, "tx2")
        out += cells
        for a, b, label in hops:
            back = b < a
            out += f.arrow(cells.cx(a), top + h + 8, cells.cx(b), top + h + 8, "matcha" if back else "honey",
                           bend=30 if back else -30, label=label, label_dy=34, label_color="tx2")
        assert len(sentence) <= 76, sentence
        out += caption(f, 402, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, seconds, rest=2))
    return f


# ----------------------------------------------------------------- chapter 4

def str_split():
    f = Figure("core-str-split", 960, 396, "split_once and trim return shorter views of the same bytes: the line "
               "title = Bubble Run becomes a key view and a value view, and nothing is copied")
    f.add(f.text(40, 54, "Views into one line", 26, weight=700))
    text = "title  = Bubble Run"
    seconds, cw, top, h = 3.6, 44, 176, 50
    left = (960 - cw * len(text)) / 2
    shown = ["·" if c == " " else c for c in text]

    def x(i):
        return left + i * cw

    plan = [
        ("Str line = ...;", [(0, 19, "tan", "line: 19 bytes")],
         "A Str is a pointer to the first byte and a length. It owns nothing."),
        ("split_once(line, '=', &key, &value);", [(0, 7, "matcha", "key: 7 bytes"), (8, 19, "sky", "value: 11 bytes")],
         "split_once finds the first '=' and returns the views on either side of it."),
        ("key = trim(key);  value = trim(value);", [(0, 5, "matcha", "key: 5 bytes"), (9, 19, "sky", "value: 10 bytes")],
         "trim returns a view without the spaces at its ends."),
        ("out->title = value;", [(9, 19, "sky", "title: 10 bytes")],
         "The setting keeps the view. It is valid for as long as these bytes are."),
    ]
    frames = []
    for i, (call, views, sentence) in enumerate(plan):
        states = ["used"] * len(text)
        for a, b, colour, _ in views:
            for k in range(a, b):
                states[k] = colour
        if i == 1:
            states[7] = "berry"
        out = f.code(40, 112, call, 18)
        out += f.cells(left, top, shown, w=cw, h=h, states=states, size=19)
        for a, b, colour, label in views:
            out += f.brace(x(a) + 3, x(b) - 3, top + h + 10, label, color="ink", size=17)
            out += f.arrow(x(a) + cw / 2, top - 34, x(a) + cw / 2, top - 6, colour, width=2.5)
            out += f.text(x(a) + cw / 2 + 12, top - 16, "data", 16, "tx2", "mono")
        out += caption(f, 358, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, seconds, rest=2))
    f.add(f.text(920, 112, "· is a space", 16, "tx3", anchor="end"))
    return f


# ----------------------------------------------------------------- chapter 5

def intern():
    f = Figure("core-intern", 960, 470, "Interning: the first intern of a string copies it into the table and numbers "
               "it; a later intern of the same string returns the same number")
    f.add(f.text(40, 54, "Each name stored once, with a number", 26, weight=700))
    lines = ['Sym a = names.intern("potion");',
             'Sym b = names.intern("arrow");',
             'Sym c = names.intern("potion");',
             "bool same = a == c;"]
    seconds = 3.6
    tx, ty = 560, 150
    plan = [
        (1, {0: "hi"}, ["a  Sym{1}"], "A new string is copied into the table's memory and gets the next number."),
        (2, {1: "hi"}, ["a  Sym{1}", "b  Sym{2}"], "Another new string, another row. Numbers start at 1."),
        (2, {0: "honey"}, ["a  Sym{1}", "b  Sym{2}", "c  Sym{1}"], "\"potion\" is already there: the same number comes back. Nothing is copied."),
        (2, {}, ["a  Sym{1}", "b  Sym{2}", "c  Sym{1}"], "Comparing two Syms compares two integers, however long the names are."),
    ]
    names = ["potion", "arrow"]
    frames = []
    for i, (rows, marks, syms, sentence) in enumerate(plan):
        out = f.code_window(40, 84, 480, lines, "names.cpp", size=16, mark={i: "honey"})
        out += f.text(tx, ty - 34, "StrTable names", 16, "tx2", "mono")
        out += f.text(tx + 30, ty - 9, "id", 16, "tx3", "mono", anchor="middle")
        out += f.text(tx + 60 + 12, ty - 9, "characters, kept until destroy()", 16, "tx3")
        for r in range(2):
            y = ty + r * 54
            if r < rows:
                state = marks.get(r, "used")
                out += f.cells(tx, y, [r + 1, names[r], "\\0"], widths=[60, 200, 60], states=[state, state, "used"])
            else:
                out += f.cells(tx, y, ["", "", ""], widths=[60, 200, 60], states=["empty"] * 3)
        cx = 60
        for k, sym in enumerate(syms):
            colour = "accent" if (i == 3 and k in (0, 2)) or (i < 3 and k == len(syms) - 1) else "tan"
            chip = f.chip(cx, 306, sym, colour)
            out += chip
            cx = chip.right + 14
        if i == 3:
            out += f.text(560, 328, "1 == 1: true", 20, "ink", "mono", 600)
        out += caption(f, 408, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, seconds, rest=2))
    return f


# ----------------------------------------------------------------- chapter 6

def pool_generation():
    f = Figure("core-pool-generation", 960, 524, "A pool slot counts how often it has been emptied; a handle resolves "
               "only while its generation matches the slot's, so a handle to a removed element stops working")
    f.add(f.text(40, 54, "How a handle goes stale", 26, weight=700),
          f.text(920, 52, "Pool<Enemy> enemies", 16, "tx2", "mono", anchor="end"))
    seconds, left, cw, top, hy = 4.0, 255, 150, 152, 356
    plan = [
        ("enemies.get(m.target)", ["bat", "slime", ""], ["used", "matcha", "empty"], [1, 1, 1], None, False,
         "The handle says slot 1, generation 1. The slot agrees: get() returns the slime."),
        ("enemies.remove(m.target)", ["bat", "", ""], ["used", "freed", "empty"], [1, 2, 1], 1, False,
         "remove() empties the slot and raises its generation to 2."),
        ("enemies.get(m.target)", ["bat", "", ""], ["used", "freed", "empty"], [1, 2, 1], None, False,
         "The handle still says generation 1. 1 is not 2: get() returns nullptr."),
        ("enemies.add(ghost, h)", ["bat", "ghost", ""], ["used", "hi", "empty"], [1, 2, 1], None, True,
         "A new enemy takes slot 1. Its handle says generation 2; the old one stays stale."),
    ]
    frames = []
    for i, (call, values, states, gens, bumped, ghost, sentence) in enumerate(plan):
        assert len(sentence) <= 80, sentence
        out = f.code(40, 102, call + ";", 18)
        slots = f.cells(left, top, values, w=cw, h=56, states=states, index=["slot 0", "slot 1", "slot 2"], font="sans")
        gen_states = ["used"] * 3
        if bumped is not None:
            gen_states[bumped] = "hi"
        gen = f.cells(left, top + 56, [f"generation {g}" for g in gens], w=cw, h=40, states=gen_states, size=16,
                      font="sans", shadow=False)
        out += slots + gen
        live = i == 0
        colour = "matcha" if live else "berry"
        old = f.cells(110, hy, [1, 1], widths=[90, 130], index=["index", "generation"],
                      states=["used", "matcha" if live else "berry"])
        out += old + f.text(old.mx, hy + 48 + 28, "the missile's handle", 16, "tx2", anchor="middle")
        if i != 1:
            out += f.arrow(old.x + 155, hy - 30, slots.cx(1) - 24, top + 102, colour, dashed=not live,
                           label="match" if live else "1 is not 2: nullptr", label_dx=-64 if live else -112,
                           label_dy=10, label_color="ink")
        if ghost:
            new = f.cells(640, hy, [1, 2], widths=[90, 130], index=["index", "generation"], states=["used", "matcha"])
            out += new + f.text(new.mx, hy + 48 + 28, "the ghost's handle", 16, "tx2", anchor="middle")
            out += f.arrow(new.x + 115, hy - 30, slots.cx(1) + 24, top + 102, "matcha", label="match",
                           label_dx=72, label_dy=10, label_color="ink")
        out += caption(f, 486, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, seconds))
    return f


# ----------------------------------------------------------------- chapter 7

def radix_order():
    f = Figure("core-radix-order", 960, 480, "radix_sort sorts the keys in place and fills order with the position "
               "each key came from, so a second array can be read in sorted order without moving it")
    f.add(f.text(40, 54, "Sort the keys, read the rest through order", 26, weight=700))
    colours = ["matcha", "taro", "sky", "honey", "berry"]
    depth = [300, 120, 900, 120, 45]
    sprite = ["tree", "player", "cloud", "coin", "rock"]
    order = [4, 1, 3, 0, 2]
    cw, lx, rx = 76, 40, 540

    def row(x, y, label, values, states, index=False, **kw):
        return (f.text(x, y - 12 - (18 if index else 0), label, 16, "tx2", "mono")
                + f.cells(x, y, values, w=cw, states=states, index=index, size=16, **kw))

    f.add(f.text(lx, 100, "before", 18, "ink", weight=700),
          row(lx, 160, "depth", depth, colours, index=True),
          row(lx, 270, "sprite", sprite, colours, font="sans"),
          f.text(lx, 356, "sprite is never touched.", 16, "tx2"))
    f.add(f.text(rx, 100, "after", 18, "ink", weight=700),
          row(rx, 160, "depth", [depth[k] for k in order], [colours[k] for k in order], index=True),
          row(rx, 270, "order", order, [colours[k] for k in order]),
          row(rx, 380, "sprite[order[i]]", [sprite[k] for k in order], ["ghost"] * 5, font="sans", shadow=False))
    mid = (lx + 5 * cw + rx) / 2
    f.add(f.arrow(lx + 5 * cw + 14, 184, rx - 14, 184, "accent", width=3),
          f.text(mid, 166, "radix_sort", 16, "ink", "mono", 600, anchor="middle"))
    f.add(f.text(rx, 452, "order[i]: where the key now at i came from", 16, "tx2"))
    return f


def bounds():
    f = Figure("core-bounds", 960, 424, "lower_bound returns the first position whose element is not before the key, "
               "upper_bound the first whose element is after it; for 30 in 10 20 30 30 30 40 they are 2 and 5")
    f.add(f.text(40, 54, "Two positions in a sorted array", 26, weight=700))
    cw, left, top = 96, 192, 150
    cells = f.cells(left, top, [10, 20, 30, 30, 30, 40], w=cw, h=54, states=["used", "used", "honey", "honey", "honey", "used"],
                    index=True, index_below=True)
    f.add(cells,
          f.brace(cells.cell_left(2) + 4, cells.cell_right(4) - 4, top - 12, "upper - lower = 3 elements equal to 30",
                  below=False, color="ink"))
    base = top + 54 + 34
    f.add(f.arrow(cells.cx(2), base + 46, cells.cx(2), base, "accent", width=2.5),
          f.text(cells.cx(2), base + 70, "lower_bound(a, 30) is 2", 17, "ink", "mono", anchor="middle"),
          f.text(cells.cx(2), base + 94, "the first 30", 16, "tx2", anchor="middle"),
          f.arrow(cells.cx(5), base + 46, cells.cx(5), base, "accent", width=2.5),
          f.text(cells.cx(5), base + 70, "upper_bound(a, 30) is 5", 17, "ink", "mono", anchor="middle"),
          f.text(cells.cx(5), base + 94, "one past the last 30", 16, "tx2", anchor="middle"))
    f.add(f.note(250, 358, 460, ["For 25, which is absent, both return 2: where it would go."], "sky"))
    return f


def linked_list():
    f = Figure("core-list", 960, 380, "An intrusive list: the prev and next pointers are fields of the pool's elements, "
               "and the list itself is a head and a tail pointer")
    f.add(f.text(40, 54, "The links are inside the elements", 26, weight=700))
    w, h, top, xs = 220, 132, 150, [80, 370, 660]
    for x, name, hp in zip(xs, ("knight", "archer", "mage"), (30, 20, 12)):
        f.add(f.box(x, top, w, h, None, "matcha"),
              f.text(x + 16, top + 30, "name: " + name, 17, "ink", "mono"),
              f.text(x + 16, top + 56, "hp: %d" % hp, 17, "ink", "mono"),
              f.text(x + 16, top + 90, "prev", 17, "taro", "mono", 700),
              f.text(x + w - 16, top + 90, "next", 17, "berry", "mono", 700, anchor="end"),
              f.text(x + w / 2, top + 118, "from ListNode<>", 16, "tx2", anchor="middle"))
    for a, b in zip(xs, xs[1:]):
        f.add(f.arrow(a + w + 4, top + 74, b - 6, top + 74, "berry", width=2),
              f.arrow(b - 4, top + 98, a + w + 6, top + 98, "taro", width=2))
    f.add(f.chip(xs[0] + 60, 88, "list.head", "accent"), f.arrow(xs[0] + 110, 118, xs[0] + 110, top - 6, "accent"),
          f.chip(xs[2] + 66, 88, "list.tail", "accent"), f.arrow(xs[2] + 110, 118, xs[2] + 110, top - 6, "accent"),
          f.text(40, 340, "Three elements of a Pool<Unit>. The list allocates nothing of its own.", 18, "ink"))
    return f


def seed():
    f = Figure("core-seed", 960, 330, "Two generators with seed 4 give the same six rolls, 2 6 3 6 2 4; "
               "one with seed 5 gives 2 4 4 5 4 5")
    f.add(f.text(40, 54, "The seed selects the sequence", 26, weight=700))
    rows = [("Rng::seeded(4)", [2, 6, 3, 6, 2, 4], "matcha"), ("Rng::seeded(4)", [2, 6, 3, 6, 2, 4], "matcha"),
            ("Rng::seeded(5)", [2, 4, 4, 5, 4, 5], "honey")]
    for i, (label, rolls, colour) in enumerate(rows):
        y = 96 + i * 72
        f.add(f.text(40, y + 32, label, 18, "ink", "mono"),
              f.cells(330, y, rolls, w=64, h=48, states=[colour] * 6))
    f.add(f.text(760, 96 + 32, "the same", 17, "tx2"), f.text(760, 168 + 32, "the same", 17, "tx2"),
          f.text(760, 240 + 32, "different", 17, "tx2"))
    return f


def print_types():
    f = Figure("core-print", 960, 360, "print with the format %s scored %u in %.1f s and the arguments name, score, "
               "seconds: each directive takes the next argument, and the argument's type decides how much is read")
    f.add(f.text(40, 54, "Each directive takes the next argument", 26, weight=700))
    f.add(f.code(40, 104, ['print("%s scored %u in %.1f s\\n", name, score, seconds);'], size=20))
    rows = [("%s", "name", "Str", "exactly size() bytes, no zero byte needed", "matcha"),
            ("%u", "score", "u64", "an integer of any width, no ll or z", "honey"),
            ("%.1f", "seconds", "f32", "one digit after the point, as in printf", "berry")]
    for i, (directive, arg, kind, what, colour) in enumerate(rows):
        y = 150 + i * 62
        f.add(f.chip(40, y, directive, colour, size=18, filled=True),
              f.arrow(128, y + 16, 190, y + 16, colour),
              f.text(206, y + 22, arg, 18, "ink", "mono", 700),
              f.text(330, y + 22, kind, 18, "tx2", "mono"),
              f.text(430, y + 22, what, 18, "ink"))
    return f


def uuid_layout():
    f = Figure("core-uuid", 960, 380, "A version 7 Uuid as one 128-bit number: 48 bits of time in milliseconds, "
               "4 bits holding the version 7, 12 random bits, 2 variant bits and 62 random bits. "
               "Written out it is 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23")
    f.add(f.text(40, 54, "A version 7 id starts with the time", 26, weight=700))
    widths = [330, 70, 130, 70, 280]
    c = f.cells(40, 110, ["time, 48 bits", "7", "random, 12", "10", "random, 62 bits"], h=56, widths=widths,
                states=["matcha", "honey", "berry", "honey", "berry"])
    f.add(c, f.brace(40, 570, 184, "value.hi", color="tx2"), f.brace(570, 920, 184, "value.lo", color="tx2"))
    f.add(f.text(40, 262, "0190a5c8-7b1e", 24, "matcha", "mono", 700),
          f.text(40 + text_w("0190a5c8-7b1e", 24, "mono"), 262, "-7c3a-9d2f-4b6a8c0e1f23", 24, "ink", "mono"),
          f.text(40, 304, "The time comes first, so a later id is a larger number,", 18, "ink"),
          f.text(40, 330, "and sorting ids sorts them by when they were made.", 18, "ink"))
    return f


# ---------------------------------------------------------------- chapter 12

def buddy():
    f = Figure("core-buddy", 960, 300, "A buddy allocator serves a request for 100 bytes from a free pool of 512: it "
               "splits the pool into two blocks of 256, splits the first of them into two of 128 and hands out the "
               "first 128. When that block is freed it merges with the free block beside it into 256, and "
               "that block merges with its neighbour into the whole pool again")
    f.add(f.text(40, 54, "A request for 100 bytes, then its free", 26, weight=700))
    unit = 880 / 512
    frames = [
        ([(512, "512 free", "empty")],
         "The pool starts as one free block of 512 bytes."),
        ([(256, "256 free", "honey"), (256, "256 free", "honey")],
         "No block of 128 is free, so the pool is split into two buddies."),
        ([(128, "128 in use", "used"), (128, "128 free", "empty"), (256, "256 free", "empty")],
         "The first half is split again, and the request gets the first 128 bytes."),
        ([(256, "256 free", "matcha"), (256, "256 free", "empty")],
         "On free, the block's buddy is free too, so the two become one block."),
        ([(512, "512 free", "matcha")],
         "That block's buddy is free as well, and the pool is whole again."),
    ]

    def frame(i):
        blocks, sentence = frames[i]
        cells = f.cells(40, 110, [b[1] for b in blocks], h=64, widths=[b[0] * unit for b in blocks],
                        states=[b[2] for b in blocks])
        return cells + caption(f, 244, i + 1, sentence)

    f.add(f.steps([frame(i) for i in range(len(frames))], 3.4, rest=2))
    return f


FIGURES = {
    "core-choose": choose,
    "core-remove": remove,
    "core-ring": ring,
    "core-map-probe": map_probe,
    "core-str-split": str_split,
    "core-intern": intern,
    "core-pool-generation": pool_generation,
    "core-radix-order": radix_order,
    "core-bounds": bounds,
    "core-list": linked_list,
    "core-seed": seed,
    "core-print": print_types,
    "core-uuid": uuid_layout,
    "core-buddy": buddy,
}
