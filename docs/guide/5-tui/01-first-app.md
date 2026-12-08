# Your first terminal app

Take over the terminal, run a loop of messages and draw a counter that reacts to keys, in the structure every `oat::tui` program uses.

`oat::tui` is oat's library for programs that fill the terminal window: dashboards, tools, games. This chapter explains how such a program works, then builds the smallest one a part at a time. It assumes you have built [your first project](../1-start/03-first-project.md); nothing else from the other guides is needed yet.

## What you are building

![A terminal window that shows the words "Cups sold today" over a number. The number goes from 0 to 3 and back to 2 as keys are pressed.](../../images/guide/tui-counter.svg "The finished program. `+` and `-` change the count.")

A counter for a bubble tea stall. The rest of this guide grows it into a small dashboard, one chapter at a time.

## How a full-screen program works

A terminal window is a grid of **cells**. Each cell shows one character with a foreground colour, a background colour and attributes such as bold. Rows and columns count from 0 at the top left.

A program that prints lines leaves most of the work to the terminal: it shows what you type, hands the program a line when you press Enter, and scrolls. A full-screen program switches that off and does the work itself:

- **Raw mode** makes the terminal pass every key to the program at once, without showing it and without waiting for Enter.
- **The alternate screen** is a second, empty screen with no scrollback. The program draws there, and what the window showed before comes back when the program leaves it.

From then on the program repeats four steps:

1. Wait until something happens.
2. Read what happened as **messages**. A message is a small struct: a key was pressed, the mouse was clicked, the window changed size, a timer went off.
3. Change the program's data to match.
4. Draw a **frame**: the whole window, cell by cell, as it should look now.

![A loop of five boxes: the terminal sends bytes, the application turns them into a message, update changes the model, view draws a frame from the model, and the renderer sends the difference back to the terminal.](../../images/guide/tui-loop.svg "One trip round the loop for one key press.")

You do not draw to the terminal directly. The library hands you a `Buffer`, a grid of cells in memory the size of the window, and you write the frame into it. The library then compares it with the frame before and sends the terminal only the cells that changed. So the program redraws everything on every trip and never works out what to erase.

`oat::tui` splits your side of this into three parts, and every program in this guide has the same three:

| Part | What it is | Rule |
| --- | --- | --- |
| The **model** | A plain struct that holds everything the program knows. | Nothing about the screen is in it. |
| **`update`** | A function that takes the model and one message, and changes the model. | It never draws. |
| **`view`** | A function that takes the model and a `Buffer`, and draws one frame. | It never changes the model. |

These are ordinary functions that you write and that your own loop calls. The library has no base class to derive from and no callbacks to register. The names come from [Bubble Tea](https://github.com/charmbracelet/bubbletea), a Go library with the same convention.

Why keep the three apart:

- The screen cannot get out of step with the data, because every frame is drawn from the model and from nothing else.
- `update` can be called from a test with a made-up message, and `view` can draw into a buffer that no terminal ever sees. [The last chapter](08-beyond-the-console.md) does both.
- When something on screen is wrong, it is wrong either in the model (look in `update`) or in how the model is shown (look in `view`).

## The build file

Make a folder `tui-counter` with a `src` folder in it, as in the first project. `CMakeLists.txt` has two lines that the first project did not:

```cmake file=tui-counter/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tui-counter LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(tui-counter src/main.cpp)
oat_use(tui-counter tui LINT src)
target_precompile_headers(tui-counter PRIVATE <stdio.h>)
```

| Line | What it does |
| --- | --- |
| `set(OAT_BUILD_TUI ON)` | oat builds only its core unless asked. This asks for the terminal library as well. |
| `oat_use(tui-counter tui LINT src)` | The word `tui` links `oat::tui` and puts `<oat/tui.h>` in front of every source file, next to `<oat/oat.h>`. |

The terminal library needs no OS backend and no SDL3, so `OAT_BUILD_OS` stays off. Forget the `set(OAT_BUILD_TUI ON)` line and CMake stops at `oat_use`:

```console
CMake Error at build/_deps/oat-src/cmake/oatUse.cmake:18 (message):
  oat_use(tui-counter tui): this build of oat has no library oat::tui
```

## The program

`src/main.cpp` is the four blocks that follow, in order: the model, `update`, `view` and `main`. Type each one under the last.

### The model

```cpp file=tui-counter/src/main.cpp
using namespace oat;
using namespace oat::tui;

struct Model {
  i32 cups = 0;
  bool pouring = false; // count a cup on every tick
  bool quit = false;
};
```

Three facts: how many cups were sold, whether the count is rising by itself, and whether the user asked to leave. The file has no `#include`, because `oat_use` puts the oat headers in front of it.

### `update`

```cpp file=tui-counter/src/main.cpp append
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
```

`update` is called once for each message. It looks at what the message is and changes the model.

| Expression | What it is |
| --- | --- |
| `msg.kind` | Which kind of message this is. The program handles two: `MsgKind::Tick`, a timer going off, and `MsgKind::Key`, a key press. |
| `msg.key` | The details of a key press. Only meaningful when `kind` is `MsgKind::Key`, which is why the function returns first for anything else. |
| `k.key` | Which key. Keys with a name have their own value: `Key::Esc`, `Key::Up`, `Key::Down`. Every key that types a character is `Key::Char`. |
| `k.codepoint` | For `Key::Char`, the character typed: `'q'`, `'+'`, `' '`. |
| `k.mods` | The modifier keys held down, as bits. `k.mods & mod::Ctrl` is non-zero if Ctrl was. |

`update` does not end the program or draw the new count. It sets `m.quit` and changes `m.cups`, and the loop and `view` act on them.

### `view`

```cpp file=tui-counter/src/main.cpp append
void view(const Model& m, Buffer& frame) {
  char count[16];
  int n = snprintf(count, sizeof(count), "%d", m.cups);

  frame.put(2, 1, "Cups sold today", Style{});
  frame.put(2, 3, Str(count, static_cast<usize>(n)), Style{.attrs = attr::Bold});
  frame.put(2, 5, m.pouring ? "pouring: one more every half second" : "", Style{});
  frame.put(2, 7, "+ / -  count     space  pour     q  quit",
            Style{.attrs = attr::Dim});
}
```

`view` is called once per trip round the loop, with a `Buffer` in which every cell is blank. It draws the frame with one call, used four times:

| Expression | What it is |
| --- | --- |
| `frame.put(x, y, text, style)` | Writes `text` into the cells of row `y`, starting at column `x`. `put(2, 1, ...)` starts in the third column of the second row. |
| `Style{}` | How the cells look. Empty braces are the terminal's own colours with no attributes. |
| `Style{.attrs = attr::Bold}` | The same colours, in bold. `attr::Dim` is fainter text. |
| `Str(count, n)` | `put` takes text, so the number is first formatted into the array `count` with `snprintf`. `Str` is a view of the `n` characters it wrote. |

Row 5 shows a line while the stall is pouring and nothing otherwise. When `pouring` goes back to `false`, `view` writes an empty string there, and the line disappears because this frame's buffer started blank. Nothing has to erase the old text.

[Cells, colours and text](02-drawing.md) covers `put`, styles and colours in full.

### `main`

```cpp file=tui-counter/src/main.cpp append
int main() {
  Allocator h = heap();

  Application app;
  if (!app.open({.tick_ns = 500'000'000}, h)) return 1;

  Model model;
  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) update(model, msg);
    if (model.quit) app.quit();

    view(model, app.term.begin_frame());
    app.term.end_frame(h);
  }

  app.close();
  return 0;
}
```

`main` is the loop, and the only part that touches the real terminal. `Application` is the piece of the library that does it. In the order the calls are made:

| Call | What it does |
| --- | --- |
| `app.open(options, h)` | Switches the terminal to raw mode and the alternate screen. Returns `false` if the program is not attached to a terminal. |
| `app.wait()` | Sleeps until there is something to do: input arrived, the window changed size, or a tick is due. Returns `false` when the program should end. |
| `app.next(msg)` | Fills in `msg` with the next message that arrived and returns `true`, or returns `false` when there are no more. The inner `while` passes each one to `update`. |
| `app.quit()` | Makes the next `wait` return `false`. |
| `app.term.begin_frame()` | Starts a frame: returns the `Buffer` to draw into, cleared to blanks. `view` gets it as its `frame` argument. |
| `app.term.end_frame(h)` | Finishes the frame: compares the buffer with what the terminal shows and sends only the difference. |
| `app.close()` | Leaves the alternate screen and raw mode, and frees what `open` allocated. |

`open` and `end_frame` take the allocator because they may need memory: `open` for the two buffers, `end_frame` for the bytes of the frame. That is the rule from [the first project](../1-start/03-first-project.md) again: a call that can allocate says so in its arguments.

One key press therefore goes like this: `wait` returns, `next` hands out a `Key` message, `update` adds one to `cups`, `view` draws a frame with the new number in it, `end_frame` sends the one digit that changed, and `wait` sleeps again. While it sleeps the program uses no processor time.

## Build and run it

```bash
cmake -S . -B build
cmake --build build
./build/tui-counter
```

On Windows the program is `.\build\Debug\tui-counter.exe`, and `CMakeLists.txt` needs the three lines for Visual Studio from [the first project](../1-start/03-first-project.md).

`open` must be checked. Its result is marked so that ignoring it is a compiler warning, and the program has nothing to draw on if it failed:

```console run=tui-counter exit=1
$ ./build/tui-counter < /dev/null
oat: stdin and stdout must be a terminal
```

## Ticks

A tick is a timer. `{.tick_ns = 500'000'000}` in the call to `open` asks for a `Tick` message every 500 million nanoseconds, twice a second. That is what makes the count rise on its own after you press space. Leave `tick_ns` out and no `Tick` ever arrives.

A tick arrives as a message like any other, so changes over time also happen only in `update`. `msg.tick.now_ns` holds the time of the tick, for animations that need to know how much time went by.

## Keys that would have ended the program

Raw mode means the terminal stops treating any key as special. Ctrl+C no longer interrupts the program: it arrives in `update` as the character `c` with `mod::Ctrl` set, and the program decides what it means. The same goes for `q` and Esc. This is why `update` handles all three, and why a terminal program that forgets to cannot be left with the keyboard.

Ending the program from outside still works. Closing the window, or `kill` from another terminal, makes `wait` return `false`, and the loop ends the ordinary way.

> [!NOTE]
> Esc takes effect a twentieth of a second after you press it. An arrow key starts with the same byte as Esc, so the library waits that long to see whether more bytes follow. [Keys, mouse and messages](05-input.md) has the details.

## The terminal always comes back

A program that dies in raw mode on the alternate screen leaves a terminal that shows nothing you type. `open` makes sure that does not happen. The terminal is put back by `close`, and also when the program calls `exit`, when a signal ends it and when an assert fails, in which case the assert's message is printed after the screen has been restored, so you can read it.

Two things follow from that:

- Do not print with `printf` between `open` and `close`. The text lands in the middle of the frame and the renderer does not know it is there. Print before `open` or after `close`, or draw the text in `view`.
- `close` may not return. If a signal ended the loop, `close` restores the terminal and then ends the process the way that signal would have. Save what must be saved before you call it.

## When not to use it

`Application` is for a program that owns the terminal it was started in. A program that prints lines and exits needs none of this: use `printf`. A program whose user is on the other end of a socket, or a test with no terminal at all, uses the same model, update and view with different plumbing, which is the subject of [the last chapter](08-beyond-the-console.md).

## In short

| You write | It means |
| --- | --- |
| `set(OAT_BUILD_TUI ON)`, `oat_use(app tui ...)` | Build and link the terminal library. |
| `struct Model`, `update(model, msg)`, `view(model, frame)` | The three parts of every program: what it knows, how that changes, how it looks. |
| `if (!app.open({...}, h)) return 1;` | Take the terminal, or stop if there is none. |
| `while (app.wait())` | One trip round the loop per batch of messages. |
| `while (app.next(msg)) update(model, msg);` | Feed every message to `update`. |
| `frame.put(x, y, text, style)` | Text in row `y` from column `x`, both counted from 0. |
| `view(model, app.term.begin_frame()); app.term.end_frame(h);` | Draw one frame and send what changed. |
| `{.tick_ns = n}` | A `Tick` message every `n` nanoseconds. |
| `app.quit()`, then `app.close()` | End the loop, give the terminal back. |

---

Next: [Cells, colours and text](02-drawing.md)
