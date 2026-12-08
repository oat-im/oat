# Keys, mouse and messages

Tell every kind of message apart, react to keys, clicks and pastes, and let `update` ask the loop for side effects with commands.

Everything that happens to a terminal program arrives as a `Msg`. The earlier chapters used keys and little else; this one covers the rest, and the pattern that keeps `update` free of side effects as a program grows. It assumes [Your first terminal app](01-first-app.md).

<!-- prelude
using namespace oat::tui;
struct Model;
enum class Command : u8 { Quit, Redraw };
-->

## One struct for every kind of message

A `Msg` is a small struct with a `kind` and, depending on the kind, one of these payloads in the same memory:

| `msg.kind` | Payload | It arrives when |
| --- | --- | --- |
| `MsgKind::Key` | `msg.key` | A key was pressed. |
| `MsgKind::Mouse` | `msg.mouse` | A button, a drag or the wheel, if the mouse is on. |
| `MsgKind::Paste` | `msg.paste` | Text was pasted into the terminal. |
| `MsgKind::Resize` | `msg.resize` | The window changed size. |
| `MsgKind::Tick` | `msg.tick` | The interval in `tick_ns` passed. |
| `MsgKind::User` | `msg.user` | Your own loop made one. |
| `MsgKind::Reply` | `msg.reply` | The terminal answered a question. `Application` keeps these for itself. |

Only the payload that matches `kind` means anything. Reading `msg.mouse` of a key message gives you the bytes of the key under another name, and the compiler will not object. Check `kind` first, always: a `switch` on it is the usual shape of `update`.

## A program that shows what arrives

The program lists every message it gets, so you can press a key and read what it sent.

```cmake file=tui-input/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tui-input LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(tui-input src/main.cpp)
oat_use(tui-input tui LINT src)
target_precompile_headers(tui-input PRIVATE <stdio.h>)
```

`src/main.cpp` is the six blocks that follow, in order. First two lists of names: what `update` can ask the loop to do, which a later section explains, and the messages the loop makes itself:

```cpp file=tui-input/src/main.cpp
using namespace oat;
using namespace oat::tui;

// What update asks the loop to do. update itself only changes the model.
enum class Command : u8 { Quit, Redraw };

// Messages the loop makes up itself.
enum UserMsgId : u32 { READY = 1 };
```

The model holds the last 64 messages, the number of bytes pasted and where the mouse last clicked:

```cpp file=tui-input/src/main.cpp append
struct Model {
  RingBuffer<Msg> seen; // the last messages, oldest first
  u32 pasted = 0;       // bytes pasted so far
  bool clicked = false;
  u16 click_x = 0;
  u16 click_y = 0;
};
```

`update` stores the message, then handles it by kind in a `switch`. To quit or repaint it pushes a `Command`:

```cpp file=tui-input/src/main.cpp append
void update(Model& m, const Msg& msg, Array<Command>& commands, Allocator& a) {
  m.seen.push_back_overwrite(msg);
  switch (msg.kind) {
  case MsgKind::Key: {
    const KeyMsg& k = msg.key;
    bool ctrl = (k.mods & mod::Ctrl) != 0;
    if (k.key == Key::Esc) commands.push(Command::Quit, a);
    if (k.key == Key::Char && ctrl && k.codepoint == 'c')
      commands.push(Command::Quit, a);
    if (k.key == Key::Char && ctrl && k.codepoint == 'l')
      commands.push(Command::Redraw, a);
    break;
  }
  case MsgKind::Mouse:
    if (msg.mouse.kind == MouseKind::Press) {
      m.clicked = true;
      m.click_x = msg.mouse.x;
      m.click_y = msg.mouse.y;
    }
    break;
  case MsgKind::Paste: m.pasted += msg.paste.len; break;
  default: break;
  }
}
```

`describe` turns one message into a line of text. It is long because it names every key. Skim it:

```cpp file=tui-input/src/main.cpp append
// One message as a line of text.
static Str describe(const Msg& msg, char* out, usize size) {
  static constexpr const char* KEYS[] = {
      "",       "Enter", "Tab",  "Backspace", "Esc",    "Up",       "Down",
      "Left",   "Right", "Home", "End",       "PageUp", "PageDown", "Insert",
      "Delete", "F1",    "F2",   "F3",        "F4",     "F5",       "F6",
      "F7",     "F8",    "F9",   "F10",       "F11",    "F12"};
  static constexpr const char* MOUSE[] = {"press", "release", "motion", "wheel up",
                                          "wheel down"};
  static constexpr const char* BUTTONS[] = {"left ", "middle ", "right ", ""};
  int n = 0;
  switch (msg.kind) {
  case MsgKind::Key: {
    const KeyMsg& k = msg.key;
    char name[8] = {};
    if (k.key == Key::Char) utf8_encode(k.codepoint, name);
    n = snprintf(
        out, size, "Key    %s%s%s%s%s", (k.mods & mod::Ctrl) ? "Ctrl+" : "",
        (k.mods & mod::Alt) ? "Alt+" : "", (k.mods & mod::Shift) ? "Shift+" : "",
        KEYS[static_cast<u32>(k.key)], name);
    break;
  }
  case MsgKind::Mouse:
    n = snprintf(out, size, "Mouse  %s%s at %u,%u",
                 BUTTONS[static_cast<u32>(msg.mouse.button)],
                 MOUSE[static_cast<u32>(msg.mouse.kind)], unsigned{msg.mouse.x},
                 unsigned{msg.mouse.y});
    break;
  case MsgKind::Paste:
    n = snprintf(out, size, "Paste  %u bytes%s", msg.paste.len,
                 msg.paste.last ? ", the end" : "");
    break;
  case MsgKind::Resize:
    n = snprintf(out, size, "Resize %u x %u", unsigned{msg.resize.cols},
                 unsigned{msg.resize.rows});
    break;
  case MsgKind::User: n = snprintf(out, size, "User   id %u", msg.user.id); break;
  default: n = snprintf(out, size, "Tick"); break;
  }
  return Str(out, static_cast<usize>(n));
}
```

`view` draws a box with the newest messages, a mark where the mouse clicked and a status row:

```cpp file=tui-input/src/main.cpp append
void view(const Model& m, Buffer& frame) {
  const Constraint down[] = {Constraint::fill(), Constraint::fixed(1)};
  Rect band[2];
  split(frame.area(), Direction::Vertical, down, band);
  Rect inner =
      draw_block(frame, band[0], BlockData{.title = " Messages, newest last "});

  // The newest messages that fit, one row each.
  u32 first = m.seen.len > inner.h ? m.seen.len - inner.h : 0;
  for (u32 i = first; i < m.seen.len; ++i) {
    char text[80];
    u16 y = static_cast<u16>(inner.y + i - first);
    frame.put(static_cast<u16>(inner.x + 1), y,
              describe(m.seen[i], text, sizeof(text)), Style{}, inner);
  }
  if (m.clicked)
    frame.put(m.click_x, m.click_y, "\xe2\x97\x86",
              Style{.fg = Color::rgb(240, 106, 203)});

  char status[80];
  int n = snprintf(status, sizeof(status),
                   " %u bytes pasted   Ctrl+L redraws   Esc quits", m.pasted);
  frame.put(0, band[1].y, Str(status, static_cast<usize>(n)),
            Style{.attrs = attr::Dim});
}
```

`main` is the loop, with the mouse switched on. After the messages it carries out the commands that `update` pushed:

```cpp file=tui-input/src/main.cpp append
int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({.mouse = true}, h)) return 1;

  Model model;
  model.seen = RingBuffer<Msg>::create(64, h);
  Array<Command> commands;
  bool told = false;

  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) update(model, msg, commands, h);
    if (app.ready && !told) {
      update(model, Msg::make_user(READY, 0), commands, h);
      told = true;
    }
    for (Command c : commands) {
      if (c == Command::Quit) app.quit();
      if (c == Command::Redraw) app.term.invalidate();
    }
    commands.clear();

    view(model, app.term.begin_frame());
    app.term.end_frame(h);
  }
  commands.free(h);
  model.seen.free(h);
  app.close();
  return 0;
}
```

![A terminal with a box titled "Messages, newest last". Lines appear one by one as keys are pressed: a, A, é, Up, Ctrl+s, Shift+Tab, Alt+x, F5, then a mouse press and release, a wheel step and an 18-byte paste. A small diamond marks where the mouse clicked.](../../images/guide/tui-input.svg "`tui-input` while someone types, clicks and pastes. Run it and try your own keys.")

The program stores the messages themselves, which are at most 24 bytes each, in a `RingBuffer` and lets `view` put them into words. Run it when you are not sure what a key sends: the answer is on screen.

## Keys

A `KeyMsg` has three fields: `key`, `mods` and `codepoint`.

| You press | `key` | `codepoint` | `mods` |
| --- | --- | --- | --- |
| `a` | `Key::Char` | `'a'` | 0 |
| Shift+`a` | `Key::Char` | `'A'` | 0 |
| `é`, `世` | `Key::Char` | the character's code point | 0 |
| Ctrl+`s` | `Key::Char` | `'s'` | `mod::Ctrl` |
| Alt+`x` | `Key::Char` | `'x'` | `mod::Alt` |
| Enter, Tab, Backspace, Esc | `Key::Enter`, ... | 0 | 0 |
| Shift+Tab | `Key::Tab` | 0 | `mod::Shift` |
| Arrows, Home, End, PageUp, PageDown, Insert, Delete, F1 to F12 | `Key::Up`, ... | 0 | what the terminal reports |

Three rules explain the table:

- **Shift+letter arrives as the shifted character.** Shift+`a` is `'A'` with no `mod::Shift`, because that is all the terminal sends. Compare with `'A'`, or with `'?'`, and do not look for the modifier.
- **Ctrl+letter is the lower-case letter with `mod::Ctrl`.** So Ctrl+C is `key == Key::Char && codepoint == 'c' && (mods & mod::Ctrl)`.
- **`codepoint` is 0 unless `key` is `Key::Char`.** Test `key` before you compare `codepoint`.

```cpp decl
bool wants_to_save(const KeyMsg& k) {
  return k.key == Key::Char && k.codepoint == 's' && (k.mods & mod::Ctrl);
}
```

Some keys cannot be told apart, and no library can fix that: terminals send the same byte for Ctrl+I and Tab, for Ctrl+M and Enter, and for Ctrl+H and Backspace. Do not bind those three Ctrl combinations.

![Rows of bytes on the left and the message each row becomes on the right: byte 61 becomes the character a, byte 13 becomes Ctrl+s, the three bytes 1b 5b 41 become the Up key, a longer sequence becomes a mouse press, and a single byte 1b becomes Esc after a wait.](../../images/guide/tui-bytes.svg "What the terminal really sends, and what `Input` makes of it.")

The last row of the figure is why Esc is slow. The byte for Esc also starts every arrow and function key, so a lone Esc byte is held for `Input::esc_timeout_ns`, 50 milliseconds by default, in case more follow. You will not notice it when you press Esc; you would notice an arrow key that sometimes quit the program.

## The mouse

Mouse messages arrive only if you ask for them: `app.open({.mouse = true}, h)`. A `MouseMsg` has a `kind` (`Press`, `Release`, `Motion`, `WheelUp`, `WheelDown`), a `button`, `mods`, and the cell `x`, `y` under the pointer, counted from 0 like everything else. `Motion` is reported while a button is held, so a drag is a `Press`, some `Motion` and a `Release`.

To find out what was clicked, ask the layout, as [the layout chapter](04-layout.md) did:

```cpp decl
struct Panes {
  Rect list;
  Rect detail;
};

void on_mouse(const MouseMsg& mm, const Panes& panes, u32 offset, u32& selected) {
  if (mm.kind != MouseKind::Press || mm.button != MouseButton::Left) return;
  if (panes.list.contains(mm.x, mm.y)) selected = offset + (mm.y - panes.list.y);
}
```

Turning the mouse on has a cost for the user: the terminal stops handling the mouse itself, so selecting text to copy it no longer works the usual way. The dashboard example has a `--no-mouse` flag for that reason. A program that can be used with keys alone should work without the mouse.

## Paste

When the user pastes, the text does not arrive as key messages. It arrives as `Paste` messages, so a pasted `q` does not quit your program and a pasted newline does not press Enter.

A paste comes in chunks. Each `PasteMsg` has `str()` for its bytes, and the final one has `last` set. The bytes belong to the input buffer and are gone after the next `app.wait()`, so copy what you want to keep:

```cpp decl
struct Note {
  StrBuf text;
  bool complete = false;
};

void on_paste(Note& n, const PasteMsg& p, Allocator& a) {
  n.text.append(p.str(), a); // a copy: p's bytes are gone after this turn
  if (p.last) n.complete = true;
}
```

A paste longer than `Input::paste_cap`, 64 KB by default, is cut there and its last chunk has `truncated` set.

## Messages of your own

`Msg::make_user(id, payload)` makes a message with a number and 64 bits of your choosing. The loop of `tui-input` uses one to tell `update` that the terminal has finished saying what it can draw. So the model still changes only in `update`, even for events the loop detects.

`app.wait()` wakes for input, a resize, a tick or a signal, and not for anything another thread does. If another thread finishes a download, the loop does not see it until one of those happens. Give such a program a tick and have the loop look for finished work on each trip.

## Commands: side effects requested by `update`

`update` in this chapter has two more parameters than before:

```cpp decl
void update(Model& m, const Msg& msg, Array<Command>& commands, Allocator& a);
```

`update` must not quit the application, redraw the screen or write a file. It has no `Application` to call, so it only changes a struct and can be tested by comparing structs. So when it wants something done, it says so by pushing a `Command`, and the loop does it after all the messages are handled:

| In `update` | In the loop |
| --- | --- |
| `commands.push(Command::Quit, a);` | `app.quit();` |
| `commands.push(Command::Redraw, a);` | `app.term.invalidate();` |

`invalidate` makes the next frame a full repaint. Bind it to Ctrl+L, as terminal programs traditionally do, so that a user whose screen was scribbled on by another program can get a clean one.

In a larger program a command would carry data, such as a file name to save to. The loop is then the one place where anything outside the model happens.

## When not to bother

A program with one side effect does not need a command list. The earlier chapters set `model.quit` and let the loop look at it, and that is fine. Reach for commands when there are several effects, or when you want `update` under test.

## In short

| You write | It means |
| --- | --- |
| `switch (msg.kind)` | Find out which payload is valid before reading one. |
| `k.key == Key::Char && k.codepoint == 'q'` | A character key. |
| `k.mods & mod::Ctrl` | A modifier was held. Shift does not show up on characters. |
| `{.mouse = true}`, `msg.mouse.x`, `rect.contains(x, y)` | Ask for mouse messages; see where one happened. |
| `msg.paste.str()`, `msg.paste.last` | A chunk of pasted text, to be copied; whether it was the last. |
| `Msg::make_user(id, payload)` | A message from your own loop. |
| `commands.push(Command::Quit, a)` | `update` asking the loop to do something it must not do itself. |
| `app.term.invalidate()` | Repaint everything on the next frame. |

---

Next: [Charts](07-charts.md)
