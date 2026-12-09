# Layout

Divide the window into rectangles with constraints, share one layout function between drawing and mouse clicks, and survive a resize.

The last chapter drew at fixed coordinates, which works until the window is a different size from the one you tested in. This chapter replaces the numbers with rules. It assumes you have read [Cells, colours and text](03-drawing.md).

<!-- prelude
using namespace oat::tui;
-->

## The screen gets crowded

Until now the screen of `tea-stand`, the program for your bubble tea stand at a weekend market, has shown its facts one line under the other. You now want the menu on it as well, with the sales so far and the orders that Mina, who makes the drinks, has still to make. One column of text has no room for all of that. On some Saturdays the stand's laptop is not there, and the program runs on a small second-hand monitor instead. On that screen the lines you placed at home are cut off at the right edge.

You want the screen divided into areas that keep their places when the window is a different size: a title row, the menu, the orders, the sales and a status row. You also want to pick an area with a click, because your hands are often on the till and not on the keyboard.

You will get there in three steps:

1. Rules that cut one rectangle into pieces.
2. One function that places every area, used both for drawing and for clicks.
3. A program that follows the window when its size changes, and says so when the window is too small.

## Step 1: cut a rectangle into pieces

Before anything is drawn, the program needs a way to say "a row at the top, the rest below" without naming a column or a row. That is what `split` does.

### Splitting a rectangle

`split` cuts a `Rect` into a row or a column of smaller ones. You say how many pieces there are and how big each wants to be; it works out where each one goes.

```cpp
Rect window{0, 0, 60, 20};
const Constraint parts[] = {Constraint::fixed(12), Constraint::percent(25),
                            Constraint::fill()};
Rect out[3];
split(window, Direction::Horizontal, parts, out);
// out[0] is columns 0 to 11, out[1] columns 12 to 26, out[2] columns 27 to 59
```

`Direction::Horizontal` lays the pieces out from left to right, each as tall as the area. `Direction::Vertical` stacks them from top to bottom, each as wide as the area. `split` allocates nothing: the results go into an array of yours that has one `Rect` per constraint.

### The four constraints

| Constraint | Its size | Use it for |
| --- | --- | --- |
| `Constraint::fixed(n)` | Exactly `n` cells. | A title row, a status row, a sidebar with known content. |
| `Constraint::percent(p)` | `p` percent of the space, rounded down. | A pane that should keep its share as the window grows. |
| `Constraint::min(n)` | `n` cells. If the split has no `fill`, the leftover is shared among the `min` pieces. | A pane that needs at least `n` and may take more. |
| `Constraint::fill(weight)` | A share of whatever is left, in proportion to its weight. `fill()` is weight 1. | The main area: "the rest". |

`split` gives every piece its size from the table first. If space is left over, the `fill` pieces share it by weight. If there is too little space, the pieces are laid out in order and each is cut to what remains, so the earlier ones win and the later ones can end up with a width of 0.

![A bar of 60 cells divided into three pieces of 12, 15 and 33 cells by the constraints fixed 12, percent 25 and fill. As the bar shrinks to 40, 20 and 10 cells the fill piece shrinks first, and at 10 cells only the fixed piece is left.](../../images/guide/tui-constraints.svg "The same three constraints in a window that gets narrower.")

A piece that got no room is a `Rect` with `w` or `h` of 0. Drawing into it draws nothing, because every drawing call clips, so a layout that runs out of space degrades without a special case in `view`.

A fifth argument puts a gap between neighbours: `split(area, dir, parts, out, 1)` leaves one empty cell between each pair, and percentages are then taken of the space without the gaps. Also, when a division leaves a remainder, the earliest pieces get the extra cells: three `fill()` pieces in 20 columns are 7, 7 and 6 wide.

## Step 2: one function for every pane

The stand's screen needs five areas, and a click has to land in the area you see. One function that knows where everything goes meets both needs.

### Put the layout in one function

A real screen is splits inside splits: rows first, then columns inside one of the rows. Put all of it in one function that takes the window size and returns a struct of named rectangles. The program below divides the window into five panes that way, and lets a click or Tab pick one.

<details><summary>The build file</summary>

The build file is unchanged since the first chapter.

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
```

</details>

This chapter's `src/main.cpp` replaces the one from the last chapter. The loop in `main`, the `quit` flag and the `q` key carry over from the earlier chapters. The panes, the `layout` function, the window size in the model and the mouse are new. For now each pane shows only its name and its size. The cup count, its `+` and `-` keys and the pearls from the last chapter are left out, and [the next chapter](05-widgets.md) puts the stand's numbers in the panes.

`src/main.cpp` is the five blocks that follow, in order. The first block holds the smallest window the program draws in, and a name for each pane:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

inline constexpr u16 MIN_COLS = 40;
inline constexpr u16 MIN_ROWS = 10;

enum Pane : u8 { Header, Menu, Orders, Sales, Status, PANES };
```

`layout` is the new part. It splits the window into three bands from top to bottom, the middle band into a menu and a right side, and the right side into orders and sales. The result is one `Rect` per pane:

```cpp file=tea-stand/src/main.cpp append
// Where everything goes for a window size. view draws with it and update
// asks it which pane a click landed in, so the two cannot disagree.
struct Layout {
  bool fits = false;
  Rect pane[PANES];
};

Layout layout(u16 cols, u16 rows) {
  Layout l;
  if (cols < MIN_COLS || rows < MIN_ROWS) return l;
  l.fits = true;

  // Top to bottom: one row, whatever is left, one row.
  const Constraint down[] = {Constraint::fixed(1), Constraint::fill(),
                             Constraint::fixed(1)};
  Rect band[3];
  split(Rect{0, 0, cols, rows}, Direction::Vertical, down, band);
  l.pane[Header] = band[0];
  l.pane[Status] = band[2];

  // The middle, left to right: 30% for the menu, the rest for the right side.
  const Constraint across[] = {Constraint::percent(30), Constraint::fill()};
  Rect side[2];
  split(band[1], Direction::Horizontal, across, side, 1);
  l.pane[Menu] = side[0];

  // The right side, top to bottom: orders get two shares, sales one.
  const Constraint shares[] = {Constraint::fill(2), Constraint::fill(1)};
  Rect right[2];
  split(side[1], Direction::Vertical, shares, right, 1);
  l.pane[Orders] = right[0];
  l.pane[Sales] = right[1];
  return l;
}
```

The model holds the window size and which pane is picked. `update` stores a new size when a `Resize` message arrives, and on a mouse press asks `layout` which pane is under the pointer:

```cpp file=tea-stand/src/main.cpp append
struct Model {
  u16 cols = 80;
  u16 rows = 24;
  u32 picked = Menu;
  bool quit = false;
};

void update(Model& m, const Msg& msg) {
  if (msg.kind == MsgKind::Resize) {
    m.cols = msg.resize.cols;
    m.rows = msg.resize.rows;
  }
  if (msg.kind == MsgKind::Key) {
    if (msg.key.key == Key::Char && msg.key.codepoint == 'q') m.quit = true;
    if (msg.key.key == Key::Tab)
      m.picked = m.picked % 3 + 1; // Menu, Orders, Sales
  }
  if (msg.kind == MsgKind::Mouse && msg.mouse.kind == MouseKind::Press) {
    Layout l = layout(m.cols, m.rows);
    for (u32 i = Menu; l.fits && i <= Sales; ++i)
      if (l.pane[i].contains(msg.mouse.x, msg.mouse.y)) m.picked = i;
  }
}
```

`view` asks `layout` for the same rectangles, fills each with a colour and writes its name and size. In a window that is too small it writes one line instead:

```cpp file=tea-stand/src/main.cpp append
void view(const Model& m, Buffer& frame) {
  static constexpr Str NAMES[PANES] = {"header", "menu", "orders", "sales",
                                       "status"};
  static constexpr Color COLORS[PANES] = {
      Color::rgb(11, 111, 140), Color::rgb(23, 120, 74), Color::rgb(74, 58, 150),
      Color::rgb(160, 44, 56),  Color::rgb(42, 50, 59),
  };
  Layout l = layout(m.cols, m.rows);
  if (!l.fits) {
    Str text = "Make the window larger";
    Rect r = centered(frame.area(), static_cast<u16>(text.size()), 1);
    frame.put(r.x, r.y, text, Style{.attrs = attr::Bold}, r);
    return;
  }
  for (u32 i = 0; i < PANES; ++i) {
    Rect r = l.pane[i];
    Style s{.fg = Color::rgb(232, 237, 241), .bg = COLORS[i]};
    frame.fill(r, " ", s);

    char size[24];
    u16 x = frame.put(static_cast<u16>(r.x + 1), r.y, NAMES[i], s, r);
    x = frame.put(x, r.y, format_into(size, " %ux%u ", r.w, r.h), s, r);
    if (i == m.picked)
      frame.set_style(Rect{r.x, r.y, static_cast<u16>(x - r.x), 1},
                      Style{.fg = COLORS[i], .bg = s.fg, .attrs = attr::Bold});
  }
}
```

`main` is the loop from the first chapter, with the mouse switched on and the starting size copied into the model:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({.mouse = true}, h)) return 1;

  Model model;
  model.cols = app.cols;
  model.rows = app.rows;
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

![A terminal divided into five coloured panes: a header row, a menu on the left, orders and sales stacked on the right, and a status row. Each pane shows its name and size. The highlighted name moves as panes are clicked.](../../images/guide/tui-layout.svg "`tea-stand` in a window of 72 by 18. Clicking a pane picks it.")

Both `view` and `update` call `layout`. `view` asks where to draw each pane. `update` asks which pane the mouse was in, with `Rect::contains`. Because the answer comes from the same function, a click always lands in the pane the user sees, however the window was resized. If `view` and `update` each did their own arithmetic, a change to one and not the other would send clicks to the wrong pane.

`layout` costs a few dozen integer operations, so calling it for every frame and every click is fine. There is nothing to cache and nothing to invalidate.

The mouse needs `{.mouse = true}` in the call to `open`; [Keys, mouse and messages](06-input.md) covers it. Tab picks the next pane for users without a mouse.

## Step 3: a window of any size

The second-hand monitor is smaller than the laptop's screen, and you sometimes make the window smaller to see something else beside it. The program has to notice each change and draw again for the new size.

### When the window changes size

When the user resizes the window, the next message is a `Resize` with the new `cols` and `rows`. The buffers have been resized already. All the program has to do is remember the size in its model, which it does in the first lines of `update`. The first size comes from `app.cols` and `app.rows` after `open`.

Here is the same program in two smaller windows. Nothing in the code assumes a window size: `split` recomputes the panes from the constraints.

![Two smaller windows. At 44 by 11 cells the five panes are still there: the menu is 12 columns wide, orders 31 by 6 and sales 31 by 2. At 34 by 11 the window shows only the centred words "Make the window larger".](../../images/guide/tui-layout-sizes.svg "Left, 44 by 11: the percentages and the fills gave way, the fixed rows did not. Right, 34 by 11: under the minimum of 40 columns.")

### Too small to draw

Below some size no layout makes sense. Decide what that size is, say so in the layout, and draw one line instead. The right-hand window in the figure is 34 columns wide, six short of `MIN_COLS`, so it shows only that line.

`layout` returns `fits = false`, `view` draws the message with `centered`, and `update` ignores clicks. Check `fits` anywhere you use the rectangles: they are all empty when it is false.

Two helpers cover the common cases that are not a split:

```cpp cont
Rect inner = shrink(window, 2, 1);     // 2 columns off each side, 1 row off each
Rect dialog = centered(window, 30, 5); // a 30 by 5 rect in the middle, cut to fit
```

## What the stand has now

The screen is divided into a title row, a menu, the orders, the sales and a status row, and the areas follow the window on the laptop and on the small monitor alike. A click or Tab picks one. The areas still hold nothing but their names. Meanwhile the menu has grown from one drink to several, and [the next chapter](05-widgets.md) fills the areas with a list of drinks, a table of sales and a gauge for the stock.

## Getting it wrong

The array for the results must have as many entries as there are constraints. If it does not, the program stops at the `split`:

```console
build/_deps/oat-src/src/tui/layout.cpp:35: oat assert failed:
out.size() == cs.size()
```

The other mistakes are quieter:

- **Percentages that do not add up.** `percent(30)` twice in 30 columns gives 9 and 9, and the other 12 columns stay empty. Unless you want the gap, end a split with a `fill()`.
- **`min` next to `fill`.** With a `fill` in the same split, the `fill` takes all the leftover and a `min(10)` stays at exactly 10. `min` only grows when there is no `fill`.
- **A layout computed once.** A `Layout` stored in the model at start-up is wrong after the first resize. Compute it from `cols` and `rows` when you need it.

## When not to use it

`split` is for dividing space among neighbours. Something that floats over the rest, such as a dialog, is not a neighbour: place it with `centered` and draw it last. Also, inside a pane with fixed content, such as a form with three labelled rows, plain arithmetic on the pane's `Rect` is shorter than a split.

## In short

| You write | It means |
| --- | --- |
| `split(area, Direction::Vertical, parts, out)` | Cut `area` into `out`, top to bottom, one piece per constraint. |
| `Constraint::fixed(n)` | Exactly `n` cells. |
| `Constraint::percent(p)` | `p` percent of the space. |
| `Constraint::fill(w)` | A share of the leftover, by weight. |
| `split(..., out, 1)` | The same, with a gap of 1 cell between pieces. |
| `shrink(r, dx, dy)`, `centered(area, w, h)` | A margin inside a rect; a rect in the middle of one. |
| `Layout layout(u16 cols, u16 rows)` | One function that both `view` and `update` ask where things are. |
| `MsgKind::Resize` | The window changed; store `msg.resize.cols` and `rows`. |

---

Next: [Widgets](05-widgets.md)
