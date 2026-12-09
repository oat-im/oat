# Widgets

Draw boxes, lists, tables, tabs, gauges, logs and sparklines from plain structs, and keep selection and scrolling in your model.

Each widget in `oat::tui` is a `draw_` function: you fill in a struct that says what to show, and call it with the frame and a rectangle. This chapter covers the ones that come with the library. It assumes you have read [Layout](04-layout.md).

<!-- prelude
using namespace oat::tui;
-->

## The menu grows

The menu at your bubble tea stand has grown to eight drinks, from matcha latte to strawberry milk, and each one takes a different number of pearl portions. Honey lemon takes none. A count of cups no longer tells you what sold or how many pearls are left.

You want to pick the drink from a list and sell it with one key. On the same screen you want to see what each drink has sold, how many pearls are left and what was sold last. When a drink needs more pearls than are left, the program should refuse to sell it.

You will get there in three steps:

1. The menu as constant data, and a model that remembers the sales.
2. Keys that choose a drink, sell it and change the page.
3. A `view` that draws the screen from widgets: tabs, a menu list, a gauge, a table, a sparkline and a log.

## How a widget is called

```cpp
Buffer frame = Buffer::create(40, 12, h);
Rect inner = draw_block(frame, frame.area(), BlockData{.title = " Menu "});

static constexpr Str DRINKS[] = {"Matcha latte", "Taro milk tea", "Peach oolong"};
ListData list{.items = DRINKS, .selected = 1, .highlight = "> "};
draw_list(frame, inner, list);
```

Every widget is called the same way:

- **A struct of data.** `BlockData`, `ListData` and the rest are plain structs with defaults, so you name the fields you care about and leave the others out.
- **A `draw_` function** that takes the frame, the rectangle to draw in and the data. It clips to the rectangle, allocates nothing, and is done when it returns.
- **No memory between frames.** Which row is selected and how far a list has scrolled are in your model, and you pass them in every frame.

Keeping no memory between frames is what sets these widgets apart from those of most UI libraries. Widgets are called from `view`, which does not change the model, so all state stays in the model.

## Step 1: the menu and what the model remembers

The program has to know the menu before it can sell from it, and it has to remember every sale, because the table, the gauge and the log are drawn from that record.

<details><summary>The build file</summary>

The build file is unchanged since the first chapter:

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

This chapter's `src/main.cpp` replaces the one from [Layout](04-layout.md). The loop in `main`, the colours and `split` carry over from earlier chapters. The menu, the record of sales and the widgets are new. The `layout` function, the mouse and the "Make the window larger" message from [Layout](04-layout.md) are left out: this `view` calls `split` on the frame itself, and a click does nothing.

`src/main.cpp` is the five blocks in this chapter's steps, in order. The first block holds the menu, which is constant data:

```cpp file=tea-stand/src/main.cpp
using namespace oat;
using namespace oat::tui;

inline constexpr u32 DRINKS = 8;
inline constexpr u32 MENU_ROWS = 5; // rows of the menu list
inline constexpr u32 STOCK = 40;    // portions of pearls at opening time

static constexpr Str NAMES[DRINKS] = {
    "Matcha latte", "Taro milk tea", "Brown sugar boba", "Peach oolong",
    "Honey lemon",  "Oat milk chai", "Thai tea",         "Strawberry milk"};
static constexpr Str PRICES[DRINKS] = {"4.50", "4.80", "5.20", "4.20",
                                       "3.90", "4.60", "4.40", "4.90"};
static constexpr u32 PEARLS[DRINKS] = {1, 2, 4, 1,
                                       0, 1, 2, 3}; // portions in one cup
static constexpr Str TABS[] = {"Counter", "About"};
static constexpr Color TEAL = Color::rgb(11, 111, 140);
static constexpr Color WHITE = Color::rgb(232, 237, 241);
static constexpr Color TARO = Color::rgb(165, 139, 255);
```

The model holds which tab and which drink are selected, how far the menu has scrolled, and what was sold:

```cpp file=tea-stand/src/main.cpp append
struct Model {
  u32 tab = 0;
  u32 selected = 0; // which drink
  u32 offset = 0;   // the first drink the menu shows
  u32 sold[DRINKS] = {};
  u32 pearls = STOCK; // portions left
  Array<Str> log;     // one line per sale, oldest first
  Array<u32> used;    // portions each sale took, oldest first
  bool quit = false;
};
```

## Step 2: choose a drink and sell it

At the counter you move down the menu to the customer's drink and press Enter to sell it, and the program must not sell a drink the pearls cannot cover.

`update` moves the selection with Up and Down, records a sale on Enter and changes the page on Tab. It takes an allocator because a sale adds to two arrays:

```cpp file=tea-stand/src/main.cpp append
void update(Model& m, const Msg& msg, Allocator& a) {
  if (msg.kind != MsgKind::Key) return;
  const KeyMsg& k = msg.key;
  if (k.key == Key::Char && k.codepoint == 'q') m.quit = true;
  if (k.key == Key::Tab) m.tab = (m.tab + 1) % 2;
  if (k.key == Key::Up && m.selected > 0) --m.selected;
  if (k.key == Key::Down && m.selected + 1 < DRINKS) ++m.selected;
  m.offset = scroll_to_show(m.offset, m.selected, MENU_ROWS);

  if (k.key == Key::Enter && m.pearls >= PEARLS[m.selected]) {
    ++m.sold[m.selected];
    m.pearls -= PEARLS[m.selected];
    m.log.push(NAMES[m.selected], a);
    m.used.push(PEARLS[m.selected], a);
  }
}
```

The check `m.pearls >= PEARLS[m.selected]` refuses a sale that needs more pearls than are left.

### Selection and scrolling live in the model

The menu has eight drinks and five rows. Which rows it shows is set by the list's `offset`, the index of the first item drawn, and it is the model that holds it:

```cpp decl
struct Menu {
  u32 selected = 0; // which item
  u32 offset = 0;   // the first item shown
};

void move_down(Menu& m, u32 count, u32 rows) {
  if (m.selected + 1 < count) ++m.selected;
  m.offset = scroll_to_show(m.offset, m.selected, rows);
}
```

`scroll_to_show` returns `offset` moved only as far as it must be so that `selected` is one of `rows` visible rows. It moves nothing if the selection is already in view, so the list scrolls only when the selection reaches an edge.

`draw_list` and `draw_table` call `scroll_to_show` themselves and return the offset they used. If you would rather not compute it in `update`, keep what they return:

```cpp
Buffer frame = Buffer::create(40, 12, h);
static constexpr Str DRINKS[] = {"Matcha latte", "Taro milk tea", "Peach oolong"};
u32 offset = 0; // from the model
ListData list{.items = DRINKS, .selected = 2, .offset = offset};
offset = draw_list(frame, frame.area(), list); // what it used: store it
```

Either way works. What does not work is leaving `offset` at 0 forever: the list then jumps to show the selection but forgets where it was, and scrolling back up looks wrong.

## Step 3: a screen made of widgets

Everything the stand wants to see is now in the model, and `view` puts it on one screen.

`view` splits the window into rectangles, then calls one `draw_` function per rectangle. Read it next to the screenshot below. The section after the screenshot describes each widget:

```cpp file=tea-stand/src/main.cpp append
void view(const Model& m, Buffer& frame) {
  Style on{.fg = WHITE, .bg = TEAL, .attrs = attr::Bold};
  const Constraint down[] = {Constraint::fixed(1), Constraint::fill(),
                             Constraint::fixed(5)};
  Rect band[3];
  split(frame.area(), Direction::Vertical, down, band);
  draw_tabs(frame, band[0],
            TabsData{.titles = TABS, .selected = m.tab, .selected_style = on});

  Rect log = draw_block(frame, band[2],
                        BlockData{.title = " Sold ", .borders = border::Top});
  draw_log(frame, shrink(log, 2, 0),
           LogData{.lines = m.log.span(), .style = Style{.attrs = attr::Dim}});

  if (m.tab == 1) {
    Rect inner =
        draw_block(frame, band[1],
                   BlockData{.title = " About ", .type = BorderType::Rounded});
    draw_paragraph(
        frame, shrink(inner, 1, 0),
        ParagraphData{
            .text = "Oat & Pearl keeps count of what the stall sells.\n\n"
                    "Up and Down choose a drink, Enter sells one, Tab changes "
                    "the page and q quits. Long text wraps at spaces."});
    return;
  }

  const Constraint across[] = {Constraint::fixed(24), Constraint::fill()};
  Rect side[2];
  split(band[1], Direction::Horizontal, across, side, 1);
  const Constraint left[] = {Constraint::fixed(MENU_ROWS + 2),
                             Constraint::fixed(3), Constraint::fill()};
  Rect l[3];
  split(side[0], Direction::Vertical, left, l);
  const Constraint right[] = {Constraint::fill(), Constraint::fixed(4)};
  Rect r[2];
  split(side[1], Direction::Vertical, right, r);

  Rect menu = draw_block(frame, l[0], BlockData{.title = " Menu "});
  draw_list(frame, menu,
            ListData{.items = NAMES,
                     .selected = m.selected,
                     .offset = m.offset,
                     .selected_style = on,
                     .highlight = "> "});

  Rect gauge = draw_block(frame, l[1], BlockData{.title = " Pearls left "});
  draw_gauge(frame, gauge,
             GaugeData{.ratio = static_cast<f64>(m.pearls) / STOCK, .bar = TEAL});

  char counts[DRINKS][12];
  Str cells[DRINKS * 3];
  for (u32 i = 0; i < DRINKS; ++i) {
    cells[i * 3] = NAMES[i];
    cells[i * 3 + 1] = PRICES[i];
    cells[i * 3 + 2] = format_into(counts[i], "%u", m.sold[i]);
  }
  static constexpr Str HEADER[] = {"Drink", "Price", "Sold"};
  const Constraint widths[] = {Constraint::fill(), Constraint::fixed(6),
                               Constraint::fixed(5)};
  Rect table = draw_block(frame, r[0], BlockData{.title = " Today "});
  draw_table(
      frame, table,
      TableData{.widths = widths,
                .header = HEADER,
                .cells = cells,
                .selected = m.selected,
                .header_style = Style{.attrs = attr::Bold | attr::Underline},
                .selected_style = Style{.fg = TARO, .attrs = attr::Bold}});

  Rect spark =
      draw_block(frame, r[1], BlockData{.title = " Pearls in each cup sold "});
  draw_sparkline(frame, spark,
                 SparklineData{.values = m.used.span(),
                               .max = 4,
                               .style = Style{.fg = TARO}});
}
```

### `main` and the finished screen

`main` is the loop from the first chapter. It also frees the model's two arrays:

```cpp file=tea-stand/src/main.cpp append
int main() {
  Allocator h = heap();
  Application app;
  if (!app.open({}, h)) return 1;

  Model model;
  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) update(model, msg, h);
    if (model.quit) app.quit();
    view(model, app.term.begin_frame());
    app.term.end_frame(h);
  }
  model.log.free(h);
  model.used.free(h);
  app.close();
  return 0;
}
```

![A terminal with two tabs, Counter and About. The Counter page has a menu list with one drink selected, a gauge of pearls left, a table of drinks with prices and counts, a sparkline and a log of drinks sold. Drinks are sold one after another and the gauge falls; the last frame shows the About page with a paragraph in a rounded box.](../../images/guide/tui-widgets.svg "`tea-stand`: Up and Down choose, Enter sells, Tab changes the page.")

### The widgets

**`draw_block`** draws a border with a title and returns the rectangle inside it, which is where the next widget goes. `borders` chooses the sides (`border::Top`, `border::All`, ...), and `type` chooses the line style: `Plain`, `Rounded`, `Double` or `Thick`. The title is drawn on the top border; the program puts a space on each side of it so it does not touch the line.

**`draw_paragraph`** draws text with word wrap. `'\n'` starts a new line, `wrap = false` cuts long lines off instead, and `scroll` skips lines at the top. `wrapped_height(text, width)` tells you how many rows a text needs, for sizing a box around it.

**`draw_list`** draws one item per row. `selected` is an `Option<u32>`: an index, or nothing. The selected row is drawn in `selected_style` with `highlight` in front of it, and the others are indented to match.

**`draw_table`** draws rows of cells in columns. `widths` are [constraints](04-layout.md), one per column. `cells` is one flat array, row after row, so a table with three columns takes cells 0 to 2 as its first row. `header` is optional.

**`draw_tabs`** draws titles in a row with a divider between them. `tab_at(area, tabs, x, y)` answers which tab a mouse click hit, from the same data.

**`draw_gauge`** draws a bar filled to `ratio`, from 0 to 1, with the percentage in the middle or a `label` of your own. The edge of the bar moves in eighths of a cell.

**`draw_log`** draws the last lines that fit, the way a terminal scrolls: from the top row until the area is full, then with the newest line on the bottom row.

**`draw_sparkline`** draws a small bar per value, newest at the right. `max` is the value of a full bar; leave it 0 and the largest value shown is used. `braille = true` packs two values into each cell.

### Keep the data alive until `draw_` returns

`ListData::items` is a `Span<const Str>`: it points at your strings and copies nothing. Every other field that is a `Span` or a `Str` points at your data in the same way. Whatever these fields point at has to exist until `draw_` returns. After that the widget no longer looks at it.

That makes arrays on the stack the natural place for text you build each frame. The table's "Sold" column is made that way: `view` formats the counts into `counts`, a local array of small character buffers, and points the cells at them. Nothing is allocated and nothing needs freeing.

The mistake to avoid is a `Str` that points at something already gone, such as a buffer that was local to a helper function that has returned. The compiler does not catch that. The symptom is a row of garbage where the text should be.

## Getting it wrong

A table's `header`, when it has one, must have one entry per column. A mismatch stops the program:

```console
build/_deps/oat-src/src/tui/widgets.cpp:115: oat assert failed:
t.header.empty() || t.header.size() == ncols
```

`cells` is not checked the same way: a last row with too few cells is not drawn at all. If a table is missing its last row, count the cells.

A widget drawn into an empty rectangle draws nothing and reports nothing. When a widget does not appear, print the `Rect` you gave it before you suspect the widget.

## Writing your own

A widget of your own is a function that takes the same arguments, built from `put` and `fill`:

```cpp decl
struct BadgeData {
  Str text;
  Color color;
};

// A label on a coloured background, one space of padding on each side.
u16 draw_badge(Buffer& frame, u16 x, u16 y, const BadgeData& badge) {
  Style s{.fg = Color::rgb(6, 8, 11), .bg = badge.color, .attrs = attr::Bold};
  x = frame.put(x, y, " ", s);
  x = frame.put(x, y, badge.text, s);
  return frame.put(x, y, " ", s);
}
```

The widgets in [`src/tui/widgets.cpp`](../../../src/tui/widgets.cpp) are written the same way.

## What the stand has now

The stand sells any drink on the menu, shows what each has sold and how many pearls are left, and refuses a drink it cannot make. However, it listens only to the arrow keys, Enter, Tab and `q`, so a mouse click or a pasted line does nothing. [The next chapter](06-input.md) covers every kind of message the terminal can send.

## When not to use them

A widget draws one thing in one rectangle. It does not take input: there is no "text field" that reads keys, because keys go to `update`. For a form, keep the text in the model, change it in `update`, and draw it with `put`. Also, numbers that should become a picture belong to [Charts](07-charts.md), not to a table.

## In short

| You write | It means |
| --- | --- |
| `Rect inner = draw_block(frame, area, BlockData{.title = "..."})` | A box; the next widget goes in `inner`. |
| `draw_list(frame, area, ListData{.items = ..., .selected = i, .offset = o})` | One row per item, row `i` highlighted, starting at item `o`. |
| `draw_table(frame, area, TableData{.widths = ..., .header = ..., .cells = ...})` | Columns sized by constraints; `cells` row after row. |
| `draw_tabs`, `tab_at` | A row of titles; which one a click hit. |
| `draw_gauge`, `draw_sparkline`, `draw_log`, `draw_paragraph` | A ratio as a bar; values as small bars; the tail of some lines; wrapped text. |
| `scroll_to_show(offset, selected, rows)` | The offset that keeps the selection in view. Store it in the model. |
| `Span` and `Str` fields | Views of your data: keep it alive until `draw_` returns. |

---

Next: [Keys, mouse and messages](06-input.md)
