# Other terminals: tests, sockets and sinks

Run the same model, update and view without `Application`: in a test that needs no terminal, or for a user at the far end of a connection.

`Application` is a convenience for one case, the terminal the program was started in. Underneath it are three pieces that do no input or output of their own. This chapter wires them by hand. It assumes you have read the guide so far.

<!-- prelude
using namespace oat::tui;
struct Model { int cups = 0; };
void update(Model& m, const Msg& msg);
void view(const Model& m, Buffer& frame);
-->

## The stand needs tests

At closing time one Saturday, the count on the screen is lower than the number of cups that Mina, who makes the drinks at your bubble tea stand, has taken from the box. You changed the program during the week, and the only place you could try it was the laptop under the counter, between customers. You want a program that presses the keys for you and reads what the screen shows, with no terminal at all, so that you can run it at home before every market. You also want the stand's screen to reach another computer over a connection, so that it does not have to live on the laptop.

This chapter adds two things, in this order:

1. A test that types keys into the counter and reads its screen, with no terminal.
2. A session for each user at the far end of a connection.

## The three pieces under `Application`

![Bytes from the user enter Input and come out as messages. Detect takes the terminal's replies; the other messages go to update, which changes the model. View draws the model into a Buffer. Terminal compares it with the last frame and hands the difference, as bytes, to a Sink function.](../../images/guide/tui-pieces.svg "The pieces. None of them does input or output: you supply the bytes that go in and the Sink that takes the bytes out.")

| Piece | In | Out |
| --- | --- | --- |
| `Input` | The bytes a terminal sent, and the time. | Messages. |
| `Detect` | The terminal's replies. | A `Caps` struct, once it knows. |
| `Terminal` | The frame `view` drew. | The bytes that change the screen, through a `Sink`. |

None of them reads a file descriptor, sleeps or looks at a clock. You hand them bytes and a time in nanoseconds; they hand bytes back through a function you supply:

```cpp decl
// A Sink: where the bytes for the terminal go.
void write_to_peer(void* ctx, Span<const u8> bytes);
```

The `void* ctx` is whatever you passed along with the function: a socket, a buffer, a test's record. oat's callbacks are always a plain function and a context pointer, never a lambda that captures. A capturing lambda does not convert:

```console
error: cannot convert '<lambda(void*, oat::Span<const unsigned char>)>' to
'oat::tui::Sink' {aka 'void (*)(void*, std::span<const unsigned char,
18446744073709551615>)'}
```

## Step 1: a test with no terminal

The test starts with the counter from the first chapter, the smallest version of the stand's program, and never opens a terminal. It types keys by feeding bytes, and reads the screen by looking at cells.

<details><summary>The build file</summary>

Compared with the first chapter's build file, only the last line is new: it precompiles `<string.h>`, which the test needs for `strlen`.

```cmake file=tea-stand/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tea-stand LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(tea-stand src/main.cpp)
oat_use(tea-stand tui LINT src)
target_precompile_headers(tea-stand PRIVATE <string.h>)
```

</details>

### The counter, unchanged

This `src/main.cpp` replaces the one from the chapter before. Its model, `update` and `view` carry over from the first chapter without a change; the test's helpers and its `main` are new. The stock, the menu, the charts and the picture from the chapters in between are left out, so that the test stays short. The file is the three blocks that follow, in order, and the first block holds the counter:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

// The counter from the first chapter: its model, update and view, unchanged.
struct Model {
  i32 cups = 0;
  bool pouring = false; // count a cup on every tick
  bool quit = false;
};

void update(Model& m, const Msg& msg) {
  if (msg.kind == MsgKind::Tick && m.pouring) ++m.cups;
  if (msg.kind != MsgKind::Key) return;

  const KeyMsg& k = msg.key;
  if (k.key == Key::Esc) m.quit = true;
  if (k.key == Key::Up) ++m.cups;
  if (k.key == Key::Down && m.cups > 0) --m.cups;
  if (k.key != Key::Char) return;

  bool ctrl = (k.mods & mod::Ctrl) != 0;
  if (k.codepoint == 'q' || (ctrl && k.codepoint == 'c')) m.quit = true;
  if (k.codepoint == '+') ++m.cups;
  if (k.codepoint == '-' && m.cups > 0) --m.cups;
  if (k.codepoint == ' ') m.pouring = !m.pouring;
}

void view(const Model& m, Buffer& frame) {
  char count[16];

  frame.put(2, 1, "Cups sold today", Style{});
  frame.put(2, 3, format_into(count, "%d", m.cups), Style{.attrs = attr::Bold});
  frame.put(2, 5, m.pouring ? "pouring: one more every half second" : "", Style{});
  frame.put(2, 7, "+ / -  count     space  pour     q  quit",
            Style{.attrs = attr::Dim});
}
```

### The test's helpers

A test needs a way to send keys in and a way to see what came out. The second block holds the test's helpers:

| Helper | What it does |
| --- | --- |
| `Wire`, `to_wire` | The sink: collects the bytes meant for the terminal in an array. |
| `typed(keys)` | The bytes a terminal would send for some keys. |
| `row(term, y, ...)` | The text of one row of what the terminal shows. |
| `frame(...)` | Draws one frame and returns how many bytes it sent. |
| `pump(input, model)` | Passes every waiting message to `update`. |

```cpp file=tea-stand/src/main.cpp append
// Where the bytes for the terminal go. Here: into an array, to be looked at.
struct Wire {
  Array<u8> bytes;
  Allocator* a = nullptr;
};

static void to_wire(void* ctx, Span<const u8> bytes) {
  Wire* w = static_cast<Wire*>(ctx);
  w->bytes.push_many(bytes, *w->a);
}

// The other direction: what the terminal would send for some keys.
static Span<const u8> typed(const char* keys) {
  return Span<const u8>(reinterpret_cast<const u8*>(keys), strlen(keys));
}

// Row y of what the terminal shows, without the blanks around it.
static Str row(const Terminal& term, u16 y, StrBuf& out, Allocator& a) {
  out.clear();
  for (u16 x = 0; x < term.front.w; ++x) out.append(term.front.at(x, y).str(), a);
  return trim(out.view());
}

// One frame, as the loop of an application draws it. Returns the bytes it sent.
static u32 frame(Terminal& term, Wire& wire, const Model& model, Allocator& a) {
  wire.bytes.clear();
  view(model, term.begin_frame());
  term.end_frame(a);
  return wire.bytes.len;
}

static void pump(Input& input, Model& model) {
  Msg msg;
  while (input.next(msg)) update(model, msg);
}
```

### `main`: keys in, cells out

`main` uses the helpers in order and prints a line after each step. The output is below the program, with an explanation of each line:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Wire wire{.a = &h};
  Terminal term = Terminal::create(64, 10, Caps{}, to_wire, &wire, h);
  Input input;
  Model model;
  StrBuf text;
  u64 now = 0; // the clock, in nanoseconds: it moves only when the test says so

  print("first frame:  %u bytes\n", frame(term, wire, model, h));
  Str shown = row(term, 3, text, h);
  print("row 3 shows:  %s\n", shown);

  input.feed(typed("+++\x1b[A-"), now); // + + + Up -
  pump(input, model);
  print("after 5 keys: cups = %d\n", model.cups);
  print("next frame:   %u bytes\n", frame(term, wire, model, h));
  shown = row(term, 3, text, h);
  print("row 3 shows:  %s\n", shown);
  print("no change:    %u bytes\n", frame(term, wire, model, h));

  // update takes any message, so a test can make one up: no keyboard, no timer.
  update(model, Msg::make_char(' '));
  update(model, Msg::make_tick(now));
  update(model, Msg::make_tick(now));
  print("space, ticks: cups = %d\n", model.cups);

  // A lone Esc byte could be the start of an arrow key, so Input waits.
  input.feed(typed("\x1b"), now);
  pump(input, model);
  print("Esc, at once: quit = %d, pending = %d\n", model.quit, input.has_pending());
  now += 60'000'000; // 60 ms later nothing has followed
  input.flush(now);
  pump(input, model);
  print("60 ms later:  quit = %d, pending = %d\n", model.quit, input.has_pending());

  // Detection: ask, then feed what a terminal with Sixel would answer.
  wire.bytes.clear();
  Detect detect =
      Detect::begin(DetectHints{.term = "xterm-256color"}, now, to_wire, &wire);
  print("the queries:  %u bytes\n", wire.bytes.len);
  input.feed(typed("\x1b[6;20;10t\x1b[?62;4c"),
             now); // the cell size, then what it supports
  Msg msg;
  while (input.next(msg))
    if (!detect.on_msg(msg, now)) update(model, msg);
  if (detect.poll(now)) term.set_caps(detect.caps);
  print("detected:     sixel = %d, a cell is %u x %u pixels\n",
        term.caps.graphics == Graphics::Sixel, term.caps.cell_w, term.caps.cell_h);

  text.free(h);
  wire.bytes.free(h);
  term.destroy(h);
  return 0;
}
```

### Run it

```console run=tea-stand
$ ./build/tea-stand
first frame:  733 bytes
row 3 shows:  0
after 5 keys: cups = 3
next frame:   31 bytes
row 3 shows:  3
no change:    16 bytes
space, ticks: cups = 5
Esc, at once: quit = 0, pending = 1
60 ms later:  quit = 1, pending = 0
the queries:  43 bytes
detected:     sixel = 1, a cell is 10 x 20 pixels
```

`Model`, `update` and `view` are the ones from [chapter one](01-first-app.md), character for character.

Read the output from the top:

- **The first three numbers of bytes** come from the diffing renderer. The first frame paints all 640 cells. The second frame sends one changed digit, with the cursor move that reaches it and its bold switched on and off. The third frame, in which nothing changed, sends only the markers that begin and end every frame.
- **`term.front`** is the buffer that holds what the terminal shows after `end_frame`. A test asserts on its cells: their text with `at(x, y).str()`, their colours with `at(x, y).fg`.
- **The line about ticks** is `update` called with messages the test made up: a space to start pouring, then two ticks. No timer ran and no time passed.
- **The Esc lines** show the wait from [the input chapter](06-input.md), with the test's own clock. The byte is held, `has_pending()` says so, and `flush` 60 milliseconds later releases it as a key. Because time is an argument, the test does not sleep.
- **The last two lines** are detection. `Detect::begin` writes its questions to the sink. The test answers as a terminal with Sixel would, and `on_msg` takes the replies. It returns `false` for any message that is not a reply, which then goes to `update` as usual.

## Step 2: the screen over a connection

The stand's screen should also reach a computer at the other end of a connection. The pieces from step 1 work the same way there: the bytes come from a socket instead of a test, and the sink writes to that socket.

A server that gives each connected user a screen keeps one of these per user:

```cpp decl
struct Session {
  Terminal term;
  Input input;
  Detect detect;
  Model model;
  bool ready = false; // detect has finished and term has its caps
};

static void handle(Session& s, u64 now_ns) {
  Msg msg;
  while (s.input.next(msg))
    if (!s.detect.on_msg(msg, now_ns)) update(s.model, msg);
}

// When bytes arrive from the user.
void session_bytes(Session& s, Span<const u8> bytes, u64 now_ns) {
  s.input.feed(bytes, now_ns);
  handle(s, now_ns);
}

// From a timer: often enough for the frame rate you want.
void session_frame(Session& s, u64 now_ns, Allocator& a) {
  s.input.flush(now_ns); // a lone Esc that has waited long enough
  handle(s, now_ns);
  if (!s.ready && s.detect.poll(now_ns)) {
    s.ready = true;
    s.term.set_caps(s.detect.caps);
  }
  view(s.model, s.term.begin_frame());
  s.term.end_frame(a);
}
```

A session starts and ends with a few calls that `Application` otherwise makes for you:

```cpp decl
void session_start(Session& s, u16 cols, u16 rows, void* peer, u64 now_ns,
                   Allocator& a) {
  // The alternate screen, a hidden cursor, bracketed paste; no mouse.
  enter(write_to_peer, peer, false);
  DetectHints hints{.term = "xterm-256color"}; // what the client said its TERM is
  s.detect = Detect::begin(hints, now_ns, write_to_peer, peer);
  s.term = Terminal::create(cols, rows, Caps{}, write_to_peer, peer, a);
}

void session_end(Session& s, void* peer, Allocator& a) {
  leave(write_to_peer, peer, false); // undoes enter
  s.term.destroy(a);
}
```

Five rules apply when the terminal is at the far end of a connection:

- **The sink must take every byte.** `end_frame` calls it once per frame and does not ask whether the socket had room. If the socket is non-blocking, queue what it refuses and send it later. [The sockets chapter](../4-os/05-sockets.md) shows that queue.
- **Raise `input.esc_timeout_ns`.** Over a network the bytes of one arrow key can arrive further apart than the default 50 milliseconds, and would be read as Esc and two letters.
- **Tell the `Terminal` the size.** There is no window to ask. When the user's terminal reports a new size, call `s.term.resize(cols, rows, a)` and pass `Msg::make_resize(cols, rows)` to `update`.
- **Fill `Caps` by hand if you know them.** A browser client with its own terminal emulator has no need to be asked: skip `Detect` and pass the `Caps` you know to `Terminal::create`.
- **Use each session from one thread at a time.** Nothing here locks. Different sessions can run on different threads; one session cannot be shared.

## The rule of `feed` and `next`

`Input` does not copy the bytes you feed it. They must stay where they are until `next` has returned `false`, and you must drain it that far before feeding again. The loop `while (input.next(msg))` does both. If you break out of it early and feed again, the program stops:

```console
build/_deps/oat-src/src/tui/input.cpp:371: oat assert failed:
Input::feed before next() returned false
```

## What the stand has now

The program under the counter started as one number that a key could change. Chapter by chapter it learned what the stand has left, drew the menu, the day's sales and the busy hours where Mina can read them, and showed pictures on any terminal. A test now checks the first chapter's counter at home with no terminal, and the same screen can be sent to anyone at the far end of a connection.

## When to stay with `Application`

For a program run from a shell, always use `Application`. It also restores the terminal on every exit, handles the window-size signal and reads the environment for hints, and you would write all of that again. Go below it for the two cases in this chapter: tests, and terminals that are not your own. A test built on the pieces checks the cells on screen, and feeds `update` the same key bytes a terminal sends.

## In short

| You write | It means |
| --- | --- |
| `void sink(void* ctx, Span<const u8> bytes)` | Where output goes: a plain function and a context pointer. |
| `Terminal::create(cols, rows, caps, sink, ctx, a)` | A renderer that writes to your sink. |
| `input.feed(bytes, now_ns); while (input.next(msg)) ...` | Bytes to messages. Always drain. |
| `input.flush(now_ns)`, `input.has_pending()` | Release a lone Esc; whether one is waiting. |
| `Detect::begin`, `detect.on_msg`, `detect.poll` | Ask the terminal, take its replies, know when the answer is final. |
| `enter(sink, ctx, mouse)`, `leave(sink, ctx, mouse)` | Start and end a full-screen session. |
| `term.front.at(x, y)` | A cell of what the terminal shows now: the thing a test asserts on. |

---

Next: [Signal math](../6-math/README.md)
