"""Figures for guide 4, The operating system."""
from .lib import Figure


def caption(f, y, number, sentence):
    """The line under an animated figure that says what this step shows."""
    chip = f.chip(40, y - 23, str(number), "accent", 16, filled=True)
    return chip + f.text(chip.right + 12, y, sentence, 18, "ink")


def backends():
    f = Figure("os-backends", 960, 510, "A program calls the functions declared in oat/os.h; one of two libraries, "
               "oat::sdl3 or oat::posix, implements them")
    f.add(f.text(40, 54, "One header, two backends", 26, weight=700),
          f.text(920, 52, "a program links exactly one", 16, "tx2", anchor="end"))
    top = f.code_window(210, 80, 540, ["Result<void> ok = os::write_entire_file(path, text);"], "your program", size=16)
    header = f.box(300, 198, 360, 62, "<oat/os.h>", "sky", sub="the declarations: namespace oat::os", font="mono")
    f.add(top, header, f.arrow(top.mx, top.bottom + 5, header.mx, header.top - 3))

    def backend(x, name, colour, lines, on):
        box = f.box(x, 312, 400, 118, color=colour if on else None, dashed=not on)
        out = box + f.text(x + 22, 346, name, 20, "ink" if on else "tx3", "mono", 700)
        for i, line in enumerate(lines):
            out += f.text(x + 22, 374 + i * 24, line, 16, "tx2" if on else "tx3")
        return out, box

    frames = []
    for i in range(2):
        left, lbox = backend(40, "oat::sdl3", "taro", ["calls SDL3: Windows, macOS, Linux", "adds oat::net for networking"], i == 0)
        right, rbox = backend(520, "oat::posix", "matcha", ["calls the system: Linux, macOS", "adds sockets and a Poller"], i == 1)
        out = left + right
        target = lbox if i == 0 else rbox
        colour = "taro" if i == 0 else "matcha"
        out += f.arrow(header.mx, header.bottom + 5, header.mx, 287, colour, head=False, flow=True)
        out += f.arrow(header.mx, 286, target.mx, target.top - 3, colour, elbow="hv", flow=True)
        option = "set(OAT_BUILD_OS ON)" if i == 0 else "set(OAT_BUILD_POSIX ON)"
        chip = f.chip(0, 0, option, colour, 16)
        out += f.chip(500 if i == 0 else 460 - chip.w, 270, option, colour, 16)
        out += caption(f, 476, i + 1, ["A game turns on the sdl3 backend, which calls SDL3.",
                                       "A server turns on posix instead. The call above does not change."][i])
        frames.append(out)
    f.add(f.steps(frames, 4.0, rest=1))
    return f


def atomic_write():
    f = Figure("os-atomic-write", 960, 450, "write_entire_file writes a temporary file, forces it to disk, then renames "
               "it over the target, so the path always names a complete file")
    f.add(f.text(40, 54, "A save that is never half written", 26, weight=700),
          f.code(920 - 39 * 9.6, 52, 'os::write_entire_file(save, "level 4");', 16),
          f.text(60, 112, "names in saves/", 16, "tx2"), f.text(420, 112, "what is on the disk", 16, "tx2"))
    name_a = (60, 136, 250, 52)
    name_b = (60, 256, 250, 52)
    data_a = (420, 132, 220, 60)
    data_b = (420, 252, 220, 60)

    def name(rect, label):
        x, y, w, h = rect
        return f.box(x, y, w, h, label, font="mono", size=17, weight=None)

    def data(rect, label, colour=None, sub=None, dashed=False):
        x, y, w, h = rect
        return f.box(x, y, w, h, label, colour, sub=sub, dashed=dashed, font="mono", size=17, weight=None)

    def link(a, b, colour="ink"):
        return f.arrow(a[0] + a[2] + 4, a[1] + a[3] / 2, b[0] - 4, b[1] + b[3] / 2, colour)

    steps = []
    # 1: only the old save
    steps.append(name(name_a, "slot1.sav") + data(data_a, "level 3", "matcha", "whole") + link(name_a, data_a))
    # 2: the new contents go to a temporary file, still in the system's cache
    steps.append(name(name_a, "slot1.sav") + data(data_a, "level 3", "matcha", "whole") + link(name_a, data_a)
                 + name(name_b, "slot1.sav.tmp") + data(data_b, "level 4", None, "written, not yet on disk", dashed=True)
                 + link(name_b, data_b))
    # 3: forced to disk
    steps.append(name(name_a, "slot1.sav") + data(data_a, "level 3", "matcha", "whole") + link(name_a, data_a)
                 + name(name_b, "slot1.sav.tmp") + data(data_b, "level 4", "honey", "whole, on disk")
                 + link(name_b, data_b, "honey"))
    # 4: the rename swaps the name over
    steps.append(name(name_a, "slot1.sav") + f.cells(data_a[0], data_a[1], ["level 3"], h=60, widths=[220], states=["freed"], size=17, shadow=False)
                 + data(data_b, "level 4", "matcha", "whole")
                 + f.arrow(name_a[0] + name_a[2] + 4, name_a[1] + 26, data_b[0] - 4, data_b[1] + 30, "matcha"))
    sentences = ["Before: the name slot1.sav leads to the old save.",
                 "The new contents go into a second file. The save is not touched.",
                 "That file is forced onto the disk. This is the slow step.",
                 "One rename moves the name across. The old contents are freed."]
    f.add(f.steps([s + caption(f, 404, i + 1, sentences[i]) for i, s in enumerate(steps)], 3.4))
    f.add(f.note(690, 150, 230, ["Before the rename,", "slot1.sav is level 3.", "After it, level 4."],
                 "sky", title="If the power fails"))
    return f


def jobs():
    f = Figure("os-jobs", 960, 540, "A job system: jobs wait in one queue, workers take them from the front, and a "
               "thread that waits for a group runs jobs too")
    f.add(f.text(40, 54, "One queue, a few workers", 26, weight=700),
          f.code(920 - 30 * 9.6, 52, "jobs.submit(fn, &ctx, &group);", 16),
          f.text(40, 122, "the queue", 16, "tx2"), f.text(520, 122, "the threads", 16, "tx2"))
    names = ["worker 1", "worker 2", "worker 3", "main thread"]
    ys = [140, 206, 272, 362]
    # per step: the queue's cells (job number or None), what each thread is doing, the group's count
    plan = [
        ([1, 2, 3, 4, 5, 6], ["asleep", "asleep", "asleep", "submits six jobs"], [None, None, None, "sky"], 6,
         "submit() puts a function and its context in the queue."),
        ([None, None, None, 4, 5, 6], ["runs job 1", "runs job 2", "runs job 3", "calls group.wait()"],
         ["honey", "honey", "honey", None], 6, "Each worker wakes, takes the job at the front, and runs it."),
        ([None] * 6, ["runs job 5", "runs job 6", "runs job 3", "runs job 4"], ["honey", "honey", "honey", "sky"], 4,
         "wait() does not sleep while jobs are queued: it runs one itself."),
        ([None] * 6, ["asleep", "asleep", "asleep", "wait() has returned"], [None, None, None, "sky"], 0,
         "When the group's last job finishes, wait() returns."),
    ]
    frames = []
    for i, (queue, doing, colours, pending, sentence) in enumerate(plan):
        values = [f"job {q}" if q else "" for q in queue]
        states = ["honey" if q else "empty" for q in queue]
        out = f.cells(40, 140, values, w=74, h=52, states=states, size=16, font="sans",
                      index=["front", "", "", "", "", "back"], index_below=True)
        out += f.chip(40, 250, f"group.pending = {pending}", "sky" if pending else "matcha", 17)
        out += f.lines(40, 322, ["Jobs still to finish in the group.", "wait() returns when it reaches 0."], 16, color="tx3")
        for name, y, what, colour in zip(names, ys, doing, colours):
            box = f.box(520, y, 400, 52, color=colour, dashed=what == "asleep")
            out += box + f.text(540, y + 32, name, 17, "ink", weight=600)
            out += f.text(900, y + 32, what, 16, "tx3" if what == "asleep" else "ink", anchor="end")
        out += caption(f, 492, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.4))
    return f


def hot_reload():
    f = Figure("os-hot-reload", 960, 560, "Hot reload: the host loads a private copy of the library, so the linker "
               "can write the next build; when the build settles the host loads a new copy and unloads the old one")
    f.add(f.text(40, 54, "Hot reload of a game library", 26, weight=700),
          f.text(40, 112, "the host: os-reload, still running", 16, "tx2"),
          f.text(500, 112, "the build folder", 16, "tx2"))
    host = f.box(40, 128, 380, 300)
    f.add(host, f.text(62, 164, "GameState", 17, "ink", "mono", 600), f.text(62, 300, "GameUpdate update", 17, "ink", "mono", 600),
          f.text(62, 396, "data stays; the pointer is replaced", 16, "tx3"))
    rows = [(500, 140), (500, 240), (500, 340)]

    def lib(row, name, body, colour=None, sub=None, dashed=False, gone=False):
        x, y = rows[row]
        if gone:
            return f.cells(x, y, [name], h=68, widths=[420], states=["freed"], size=16, shadow=False)
        out = f.box(x, y, 420, 68, color=colour, dashed=dashed)
        out += f.text(x + 18, y + 28, name, 16, "ink", "mono", 600)
        out += f.text(x + 18, y + 52, sub or "", 16, "tx2")
        out += f.text(x + 402, y + 28, body, 16, "ink", "mono", anchor="end")
        return out

    def state(frame, score, hi=False):
        return f.cells(62, 182, [frame, score], w=150, h=50, index=["frame", "score"], index_below=True,
                       states=["hi" if hi else "used"] * 2)

    def pointer(row, colour="ink"):
        x, y = rows[row]
        cell = f.cells(62, 318, ["●"], w=60, h=44)
        return cell + f.arrow(126, 340, x - 4, y + 34, colour, elbow=460)

    v1, v2 = "score += 10", "score += 1000"
    live0, live1 = "libgame.live-…-0.so", "libgame.live-…-1.so"
    steps = [
        state(6, 60) + lib(0, "libgame.so", v1, sub="what the linker writes")
        + lib(1, live0, v1, "matcha", "loaded by the host") + pointer(1),
        state(6, 60) + lib(0, "libgame.so", v2, "honey", "being rewritten by the linker")
        + lib(1, live0, v1, "matcha", "loaded by the host") + pointer(1),
        state(6, 60) + lib(0, "libgame.so", v2, "honey", "unchanged for 250 ms: poll() is true")
        + lib(1, live0, v1, "matcha", "loaded by the host") + pointer(1),
        state(6, 60) + lib(0, "libgame.so", v2, sub="what the linker writes")
        + lib(1, live0, v1, "matcha", "still loaded, still running")
        + lib(2, live1, v2, "sky", "a new copy, loaded") + pointer(1),
        state(7, 1060, hi=True) + lib(0, "libgame.so", v2, sub="what the linker writes")
        + lib(1, live0, "", gone=True)
        + lib(2, live1, v2, "matcha", "loaded by the host") + pointer(2, "matcha"),
    ]
    sentences = ["load_copy() loads a private copy. update points into the copy.",
                 "You rebuild. Nothing holds libgame.so open, so the linker can write it.",
                 "FileChange waits until the file has stopped changing.",
                 "load_copy() again: a second copy. The old code is still there if this fails.",
                 "unload() deletes the old copy; update is looked up again in the new one."]
    f.add(f.steps([s + caption(f, 510, i + 1, sentences[i]) for i, s in enumerate(steps)], 3.6))
    return f


def event_loop():
    f = Figure("os-event-loop", 960, 530, "A poll loop: wait() sleeps until a watched descriptor is ready, the program "
               "reads and writes what it can, adjusts its interest, and waits again")
    f.add(f.text(40, 54, "A poll loop on one thread", 26, weight=700),
          f.text(920, 52, "posix::Poller", 16, "tx2", "mono", anchor="end"))
    lines = ["for (;;) {",
             "  ready = poller.wait(events);",
             "  for (each event) {",
             "    if (readable) read, queue the echo;",
             "    write what is queued;",
             "    set the interest;",
             "  }",
             "}"]
    f.add(f.text(520, 112, "what the poller watches", 16, "tx2"))
    heads = f.text(532, 146, "descriptor", 16, "tx3") + f.text(672, 146, "interest", 16, "tx3") + f.text(802, 146, "ready for", 16, "tx3")
    f.add(heads)
    # per step: marked line, the three rows (interest, ready, state of the row), the out buffer, the caption
    plan = [
        (1, [("Read", "", None), ("Read", "", None), ("Read", "", None)], None,
         "wait() sleeps. Three descriptors are watched and none is ready."),
        (1, [("Read", "", None), ("Read", "", None), ("Read", "reading", "hi")], None,
         "Client 2 sends hello. wait() returns one event: its tag, readable."),
        (5, [("Read", "", None), ("Read", "", None), ("ReadWrite", "", "honey")], 3,
         "read() takes 5 bytes; write() sends 3 back and the socket is full."),
        (4, [("Read", "", None), ("Read", "", None), ("ReadWrite", "writing", "hi")], 3,
         "The next wait() says client 2 is writable. The last 2 bytes go."),
        (1, [("Read", "", None), ("Read", "", None), ("Read", "", None)], None,
         "Nothing is queued, so interest goes back to Read, and wait() sleeps."),
    ]
    names = ["listener", "client 1", "client 2"]
    frames = []
    for i, (line, rows, sent, sentence) in enumerate(plan):
        out = f.code_window(40, 84, 440, lines, "the loop", size=16, mark={line: "honey"})
        for r, (interest, ready, state) in enumerate(rows):
            out += f.cells(520, 158 + r * 56, [names[r], interest, ready], h=46, widths=[140, 130, 130],
                           states=[state or "used"] * 3, size=16, font="mono")
        out += f.text(520, 360, "client 2's Conn::out", 16, "tx2")
        if sent is None:
            out += f.cells(520, 374, [""] * 5, w=52, h=46, states=["empty"] * 5)
            out += f.text(800, 404, "empty", 16, "tx3")
        else:
            states = ["freed" if k < sent else "honey" for k in range(5)]
            out += f.cells(520, 374, list("hello"), w=52, h=46, states=states)
            out += f.text(800, 404, f"sent = {sent}", 16, "ink", "mono")
        out += caption(f, 482, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.6, rest=2))
    return f


def net_queue():
    f = Figure("os-net-queue", 960, 470, "A TcpStream's write() never waits: what cannot be sent at once is queued. The "
               "queue drains as the other side reads, grows without limit if it does not, and is thrown away by close()")
    f.add(f.text(40, 54, "write() never waits", 26, weight=700),
          f.text(920, 52, "net::TcpStream", 16, "tx2", "mono", anchor="end"))
    program = f.box(40, 150, 190, 84, "your program")
    peer = f.box(730, 150, 190, 84, "the other side")
    f.add(program, peer, f.text(300, 132, "the stream's queue", 16, "tx2"))
    plan = [
        (["", "", "", "", "", "2 KB"], "honey", "stream.write(snapshot);", True, True,
         "pending_writes() is 2,048", "write() sends what the system takes at once and queues the rest."),
        (["", "", "", "", "", ""], "honey", "stream.pending_writes()", False, True,
         "pending_writes() is 0", "Your next call on the stream sends more of the queue as the other side makes room."),
        (["2 KB"] * 6, "berry", "stream.write(snapshot);", True, False,
         "pending_writes() keeps growing", "A slow reader: nothing leaves, and the queue has no limit. Stop writing."),
        (["", "", "", "", "", "bye"], "matcha", "stream.drain(1000);", False, True,
         "then stream.close()", "close() discards the queue. drain() first, so the last write arrives."),
    ]
    frames = []
    for i, (cells, colour, code, writing, flowing, label, sentence) in enumerate(plan):
        states = [colour if c else "empty" for c in cells]
        queue = f.cells(300, 150, cells, w=62, h=84, states=states, size=16, font="sans")
        out = queue
        out += f.arrow(program.right + 5, program.my, queue.left - 4, queue.my, "ink" if writing else "tx3", flow=writing,
                       dashed=not writing)
        out += f.arrow(queue.right + 5, queue.my, peer.left - 4, peer.my, "ink" if flowing else "berry", flow=flowing,
                       dashed=not flowing)
        if not flowing:
            out += f.text(peer.mx, peer.bottom + 28, "reads slowly", 16, "berry", anchor="middle")
        if i == 2:
            out += f.text(queue.left + 4, queue.bottom + 28, "... and more behind these", 16, "berry")
        out += f.code(40, 306, code, 17)
        out += f.chip(40, 326, label, colour, 16, font="sans")
        out += caption(f, 424, i + 1, sentence)
        frames.append(out)
    f.add(f.steps(frames, 3.6, rest=2))
    return f


def random_sources():
    f = Figure("os-random", 960, 400, "Rng::seeded(4) gives the same numbers on every run and can be predicted. "
               "OsRng takes its bytes from the operating system through a buffer, gives different numbers "
               "on every run and cannot be predicted")
    f.add(f.text(40, 54, "Two generators for two jobs", 26, weight=700))
    f.add(f.text(40, 112, "Rng::seeded(4)", 18, "ink", "mono", 700),
          f.cells(330, 84, [2, 6, 3, 6, 2, 4], w=64, h=48, states=["matcha"] * 6),
          f.text(40, 164, "The seed decides every number. The same on every run,", 17, "tx2"),
          f.text(40, 188, "so a level or a test can be replayed. Can be predicted.", 17, "tx2"))
    system = f.box(40, 250, 210, 70, "the system", sub="its secure generator")
    buffer = f.box(330, 250, 210, 70, "OsRng", sub="a buffer at a time")
    calls = f.box(620, 250, 300, 70, None)
    f.add(system, buffer, calls,
          f.text(calls.mx, calls.y + 30, "next_u64()  range(1, 7)", 17, "ink", "mono", anchor="middle"),
          f.text(calls.mx, calls.y + 54, "UuidGen::next()", 17, "ink", "mono", anchor="middle"),
          f.arrow(system.right + 5, system.my, buffer.left - 5, buffer.my, "berry"),
          f.arrow(buffer.right + 5, buffer.my, calls.left - 5, calls.my, "berry"),
          f.text(40, 362, "Different on every run, and cannot be predicted: for tokens, keys and ids.", 17, "tx2"))
    return f


FIGURES = {"os-backends": backends, "os-atomic-write": atomic_write, "os-jobs": jobs, "os-hot-reload": hot_reload,
           "os-event-loop": event_loop, "os-net-queue": net_queue, "os-random": random_sources}
