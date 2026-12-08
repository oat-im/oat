# Cells, colours and text

Draw into the frame yourself: put text at a cell, fill rectangles, and style both with colours and attributes.

Everything `oat::tui` shows, from a table to a chart, ends up as calls to `put`, `fill` and `set_style`, the three functions in this chapter. Widgets come later; this chapter starts with the grid they draw on. The chapter assumes you know the loop from [Your first terminal app](01-first-app.md).

<!-- prelude
using namespace oat::tui;
-->

## Mina cannot read the screen

You run a bubble tea stand at a weekend market, and Mina makes the drinks at the far end of it while you take the orders. Between drinks she looks over at the laptop that runs `tea-stand` to see how many cups are sold, and from there the grey text on a black screen is too small to read. She asks you to read it out, and you are in the middle of an order.

You want a screen that she can read from where she stands: a coloured bar across the top, colours that separate one thing from another, and a pearl for each cup, so that she can count without reading a digit. Before you change the stand's screen, you want to see what the terminal can draw. This chapter's program is a test page. It keeps the cup count and its keys, leaves out the stock and the takings for now, and draws one example of each thing the terminal can show.

You will build it in four steps:

1. The colours and the count.
2. A `view` that draws a title bar, the day's special, colour swatches, text attributes, a pearl for each cup and a clipped box.
3. Colours that work on the laptop's terminal, whatever its theme.
4. The special's name in characters that take two columns each.

## The frame is a grid of cells

A frame is one complete picture of the window, and `view` draws it into a `Buffer`. A `Buffer` is `w` columns by `h` rows of cells. Column `x` counts from 0 at the left, row `y` from 0 at the top. Each `Cell` holds one character and how it looks: a foreground colour, a background colour and attributes such as bold.

```cpp
Buffer frame = Buffer::create(40, 6, h); // 40 columns, 6 rows, all blank
frame.put(2, 1, "Cups sold today", Style{});
```

`put(x, y, text, style)` writes `text` on row `y` starting at column `x`. In an application you do not create the buffer: `begin_frame()` hands `view` one that is the size of the window and already blank. Because it is blank every time, `view` draws the whole screen every time, and there is never anything left over from the last frame to erase.

A `Rect` names a block of cells: `Rect{x, y, w, h}`. `frame.area()` is the whole buffer.

## Step 1: the colours and the count

Start with what the program remembers and the colours it uses. Each colour gets a name once, at the top of the file, so that the title bar and the pearls look the same wherever they appear.

<details><summary>The build file</summary>

The build file is the one from the first chapter, unchanged.

```cmake file=tea-stand/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tea-stand LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # nothing here needs the OS layer, or SDL3
set(OAT_BUILD_TUI ON)   # build oat::tui, which is off by default
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(tea-stand src/main.cpp)
oat_use(tea-stand tui LINT src)
```

</details>

This chapter's `src/main.cpp` replaces the one from the chapter before. The model and `update` are a smaller form of the earlier ones: they keep the cup count and the keys `+`, `-` and `q`, and the count stops at 30. The colours and all of `view` are new, and `main` is the loop from the first chapter without ticks. The file is the three blocks that follow, in order. The first block holds the colours, the model and `update`:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

static constexpr Color WHITE = Color::rgb(232, 237, 241);
static constexpr Color TEAL = Color::rgb(11, 111, 140);
static constexpr Color MATCHA = Color::rgb(75, 224, 138);
static constexpr Color TARO = Color::rgb(165, 139, 255);

struct Model {
  u32 cups = 3;
  bool quit = false;
};

void update(Model& m, const Msg& msg) {
  if (msg.kind != MsgKind::Key || msg.key.key != Key::Char) return;
  if (msg.key.codepoint == 'q') m.quit = true;
  if (msg.key.codepoint == '+' && m.cups < 30) ++m.cups;
  if (msg.key.codepoint == '-' && m.cups > 0) --m.cups;
}
```

## Step 2: a screen Mina can read from across the stand

Mina has to find the count from the far end of the stand, so the screen gets a bar across the top, colour, and a pearl for each cup. `view` is the part to read. It draws seven things, each under a comment. The sections after the screenshot explain the calls it makes:

```cpp file=tea-stand/src/main.cpp append
void view(const Model& m, Buffer& frame) {
  // A title bar: fill a row with a background, then write on it.
  Style bar{.fg = WHITE, .bg = TEAL, .attrs = attr::Bold};
  frame.fill(Rect{0, 0, frame.w, 1}, " ", bar);
  frame.put(2, 0, "Oat & Pearl", bar);

  // put returns the column after the text, so pieces chain.
  u16 x = frame.put(2, 2, "Special: ", Style{});
  x = frame.put(x, 2, "\xe6\x8a\xb9\xe8\x8c\xb6",
                Style{.fg = MATCHA, .attrs = attr::Bold});
  frame.put(x, 2, " latte", Style{});

  // The 16 colours every terminal has, then 48 steps of a gradient in RGB.
  x = 2;
  for (u8 i = 0; i < 16; ++i, x += 3)
    frame.fill(Rect{x, 4, 3, 1}, " ", Style{.bg = Color::indexed(i)});
  x = 2;
  for (u8 i = 0; i < 48; ++i, ++x) {
    u8 step = static_cast<u8>(i * 4);
    Color c =
        Color::rgb(static_cast<u8>(60 + step), 120, static_cast<u8>(230 - step));
    frame.put(x, 5, " ", Style{.bg = c});
  }

  // Attributes are bits, so they combine with |.
  x = 2;
  x = frame.put(x, 7, "bold", Style{.attrs = attr::Bold}) + 2;
  x = frame.put(x, 7, "dim", Style{.attrs = attr::Dim}) + 2;
  x = frame.put(x, 7, "italic", Style{.attrs = attr::Italic}) + 2;
  x = frame.put(x, 7, "underline", Style{.attrs = attr::Underline}) + 2;
  x = frame.put(x, 7, "reverse", Style{.attrs = attr::Reverse}) + 2;
  x = frame.put(x, 7, "strike", Style{.attrs = attr::Strike}) + 2;
  frame.put(x, 7, "bold italic",
            Style{.fg = TARO, .attrs = attr::Bold | attr::Italic});

  // One pearl per cup: U+25CF, a black circle.
  x = 2;
  for (u32 i = 0; i < m.cups; ++i, x += 2)
    frame.put(x, 9, "\xe2\x97\x8f", Style{.fg = TARO});

  // A clip rectangle cuts text off; nothing is drawn outside it.
  Rect box{2, 11, 22, 1};
  Style boxed{.bg = Color::indexed(238)};
  frame.fill(box, " ", boxed);
  frame.put(box.x, box.y, "a line that is longer than its box", boxed, box);

  // set_style changes the look of cells and keeps their text.
  frame.set_style(Rect{2, 11, 6, 1}, Style{.fg = WHITE, .bg = TEAL});
}
```

`main` is the loop from the first chapter, without ticks:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({}, h)) return 1;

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

![A terminal with a teal title bar that reads Oat & Pearl, a line with two Chinese characters in green, a row of sixteen colour swatches over a blue to orange gradient, seven words in different text attributes, three purple dots and a grey box with cut-off text.](../../images/guide/tui-drawing.svg "What `tea-stand` shows. Every mark on it is a `put`, a `fill` or a `set_style`.")

### Three calls

| Call | What it does |
| --- | --- |
| `put(x, y, text, style)` | Writes text along a row. Returns the column after the last cell written, so the next piece can start there. |
| `put(x, y, text, style, clip)` | The same, but nothing is written outside the rectangle `clip`. |
| `fill(rect, symbol, style)` | Fills a rectangle with one character. `" "` with a background colour paints a solid block. |
| `set_style(rect, style)` | Changes the style of a rectangle and keeps the text that is there. |

All of them clip to the buffer: text that runs past the right edge is cut off, and a `put` on a row that does not exist does nothing. You never need to check that a coordinate is on screen before drawing.

Coordinates are `u16`, and that is where the first compiler complaint in this chapter usually comes from. Arithmetic on small integers gives an `int` in C++, and an `int` does not go into the braces of a `Rect` unasked:

```console
main.cpp:6:23: warning: narrowing conversion of '(2 + (((int)i) * 3))' from 'int'
to 'oat::u16' {aka 'short unsigned int'} [-Wnarrowing]
    6 |     frame.fill(Rect{2 + i * 3, 4, 3, 1}, " ", on);
```

That is GCC's warning; Clang makes it an error. Either keep a `u16` variable and step it, as the program does with `x += 3`, or write `static_cast<u16>(2 + i * 3)`.

## Step 3: colours that work on any terminal

The laptop's terminal may have a light background or a dark one, and the stand's colours have to stay readable on both. Choosing the right kind of colour for each mark takes care of that.

A `Style` is a foreground, a background and attribute bits. `Style{}` is the terminal's own colours with no attributes. Name the fields you set; the others keep their defaults:

```cpp cont
Color plain;                            // the terminal's default
Color red = Color::indexed(1);          // entry 1 of the terminal's palette
Color taro = Color::rgb(165, 139, 255); // exactly this colour
Style loud{.fg = taro, .bg = red, .attrs = attr::Bold | attr::Underline};
```

| Colour | Use it for |
| --- | --- |
| `Color{}` | Text that should look like the rest of the user's terminal, light or dark. |
| `Color::indexed(0)` to `indexed(15)` | The sixteen colours the user chose for their terminal. They differ from one terminal theme to the next. |
| `Color::indexed(16)` to `indexed(255)` | A fixed palette: a 6 by 6 by 6 colour cube and 24 greys. |
| `Color::rgb(r, g, b)` | Your own colours. On a terminal with only 256 colours the renderer picks the nearest entry of the fixed palette, so you write RGB once and it degrades by itself. |

The attributes are `attr::Bold`, `Dim`, `Italic`, `Underline`, `Reverse` and `Strike`. They are bits, so `attr::Bold | attr::Italic` is both. `Reverse` swaps foreground and background; a reversed space is how the charts draw solid blocks.

## Step 4: the special in its own script

The day's special is matcha, and the screen shows its name in Chinese characters. Those characters are wider than letters, and the program has to count their width when it lines text up.

### Wide and zero-width characters

One character is not always one cell. Chinese, Japanese and Korean characters and most emoji take two columns, and an accent that combines with the letter before it takes none. `put` handles this: it writes one *cluster*, a character with everything attached to it, per step and moves on by its width.

![A row of cells holding the text "Special: " followed by two wide characters and " latte". Each wide character covers two cells: a cell of width 2 that holds the character and an empty cell of width 0 after it.](../../images/guide/tui-cells.svg "Row 2 of the program. A wide character takes two cells: its own, and an empty cell of width 0 after it.")

When you line text up, count columns, not bytes or characters. `text_width` gives the columns:

```cpp cont
Str label = "\xe6\x8a\xb9\xe8\x8c\xb6 latte";    // 12 bytes, 8 characters
u16 width = static_cast<u16>(text_width(label)); // 10 columns
u16 x = static_cast<u16>(frame.w - width);       // it ends at the right edge
frame.put(x, 0, label, Style{});
```

Text you did not write yourself is safe to draw. A control character is shown as a space and bytes that are not valid UTF-8 are shown as `�`, so a file name or a line from a network peer cannot move the cursor or recolour your screen.

### Characters outside ASCII

The program writes its pearl as `"\xe2\x97\x8f"`, the three bytes of `●` in UTF-8, and not as the character itself. A compiler has to guess which encoding a source file is in, and they do not all guess UTF-8; the bytes written out mean the same to every compiler. oat's own sources write such characters as bytes too, with the character named in a comment.

> [!WARNING]
> A hex escape does not stop after two digits. In `"\xe2\x97\x8fboba"` the letters `b` and `a` are hex digits too, and the compiler reads them as part of the escape. Clang refuses it; GCC only warns, `hex escape sequence out of range`, and draws the wrong thing. End the string and start a new one: `"\xe2\x97\x8f" "boba"`.

## What happens to a frame

`end_frame` does not send the screen. The renderer keeps two buffers, the one `view` just drew and the one it sent last time, and sends only the cells that differ. A cell gets a cursor move in front of it only if the cursor is not already there, and a style change only if its colours or attributes differ from the last cell sent.

![Two grids of cells, the last frame and the new one, that differ in one cell. Only that cell, with a cursor move in front of it, is sent to the terminal.](../../images/guide/tui-diff.svg "The renderer compares what `view` drew with what the terminal already shows.")

The test in [the last chapter](09-beyond-the-console.md) measures what the renderer sends on a 64 by 10 window: the first frame takes several hundred bytes, a frame in which one digit changed takes a few dozen, and a frame in which nothing changed takes fewer still. `view` can therefore redraw the whole screen every frame, and a program over a slow connection sends only what changed.

## What the stand has now

The screen has a title bar, colours and a row of pearls that Mina can count from the far end of the stand. Every mark sits at a fixed row and column, so on the small second-hand monitor that you use on some days, part of the screen is cut off. The stock and the takings also have to come back beside the count, and [the next chapter](04-layout.md) makes room for them.

## When to draw by hand

`put` and `fill` are right for a status line, a title, a game board: anything that is a few marks at known places. They are the wrong tool for two jobs. Working out where things go when the window changes size is covered in [Layout](04-layout.md), and boxes, lists and tables are already written in [Widgets](05-widgets.md).

## In short

| You write | It means |
| --- | --- |
| `frame.put(x, y, text, style)` | Text on row `y` from column `x`; returns the next free column. |
| `frame.fill(rect, " ", style)` | A solid rectangle. |
| `frame.set_style(rect, style)` | New colours for what is already drawn. |
| `Style{.fg = ..., .bg = ..., .attrs = ...}` | How cells look; anything left out is the terminal's default. |
| `Color::rgb(r, g, b)`, `Color::indexed(n)` | A colour of your own; a palette entry. |
| `text_width(text)` | The columns text takes, which is not its length in bytes. |
| `"\xe2\x97\x8f"` | A character outside ASCII, written as its UTF-8 bytes. |

---

Next: [Layout](04-layout.md)
