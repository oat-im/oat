#include "tui_test.h"

using namespace oat;
using namespace oat::tui;
using tui_test::look;
using tui_test::row;

#define H "\xe2\x94\x80"  // ─
#define V "\xe2\x94\x82"  // │
#define TL "\xe2\x94\x8c" // ┌
#define TR "\xe2\x94\x90" // ┐
#define BL "\xe2\x94\x94" // └
#define BR "\xe2\x94\x98" // ┘

namespace {

// A blank buffer, destroyed at the end of the test.
struct Canvas {
  Allocator h = heap();
  Buffer b;
  Canvas(u16 w, u16 rows) : b(Buffer::create(w, rows, h)) {}
  ~Canvas() { b.destroy(h); }
  std::string operator[](u16 y) const { return row(b, y); }
};

} // namespace

TEST(tui_widget_block) {
  Canvas c(8, 4);
  BlockData block;
  block.title = "ab";
  block.border_style = Style{Color::indexed(2), Color{}, 0};
  Rect inner = draw_block(c.b, Rect{0, 0, 6, 3}, block);
  CHECK((inner == Rect{1, 1, 4, 1}));
  CHECK(c[0] == TL "ab" H H TR "  ");
  CHECK(c[1] == V "    " V "  ");
  CHECK(c[2] == BL H H H H BR "  ");
  CHECK(c[3] == "        ");
  CHECK(c.b.at(0, 0).fg == Color::indexed(2) && c.b.at(1, 0).fg == Color{});

  // Clipped by the buffer: the right border is outside.
  Canvas d(5, 3);
  block.title = "a long title";
  block.type = BorderType::Rounded;
  inner = draw_block(d.b, Rect{2, 1, 6, 3}, block);
  CHECK((inner == Rect{3, 2, 2, 1}));
  CHECK(d[1] == "  \xe2\x95\xad" "a " && d[2] == "  " V "  ");

  // Some borders only; a title wider than the space is cut.
  Canvas e(4, 2);
  BlockData top;
  top.borders = border::Top | border::Left;
  top.title = "xyz12";
  inner = draw_block(e.b, Rect{0, 0, 4, 2}, top);
  CHECK((inner == Rect{1, 1, 3, 1}));
  CHECK(e[0] == TL "xyz" && e[1] == V "   ");

  CHECK(draw_block(e.b, Rect{}, top).empty());
  CHECK(draw_block(e.b, Rect{0, 0, 2, 2}, BlockData{}).empty());
  CHECK(draw_block(e.b, Rect{9, 9, 4, 4}, BlockData{}).empty());
}

TEST(tui_widget_paragraph) {
  Canvas c(5, 3);
  ParagraphData p;
  p.text = "hello world foo bar";
  draw_paragraph(c.b, Rect{0, 0, 5, 3}, p);
  CHECK(c[0] == "hello" && c[1] == "world" && c[2] == "foo  ");
  CHECK(wrapped_height(p.text, 5) == 4);
  CHECK(wrapped_height(p.text, 19) == 1);

  p.scroll = 2;
  draw_paragraph(c.b, Rect{0, 0, 5, 3}, p);
  CHECK(c[0] == "foo  " && c[1] == "bar  " && c[2] == "     ");

  Canvas d(4, 2);
  ParagraphData q;
  q.text = "abcdef\n" SHI "x";
  q.wrap = false;
  draw_paragraph(d.b, Rect{1, 0, 3, 2}, q);
  CHECK(d[0] == " abc" && d[1] == " " SHI "x");
  draw_paragraph(d.b, Rect{}, q);
  draw_paragraph(d.b, Rect{4, 0, 3, 3}, q);
}

TEST(tui_widget_list) {
  Canvas c(5, 3);
  Str items[] = {"a", "b", "c", "d"};
  ListData list;
  list.items = items;
  list.selected = 3u;
  list.highlight = "> ";
  list.selected_style = Style{Color{}, Color{}, attr::Reverse};
  u32 offset = draw_list(c.b, Rect{0, 0, 5, 2}, list);
  CHECK(offset == 2);
  CHECK(c[0] == "  c  " && c[1] == "> d  " && c[2] == "     ");
  CHECK(c.b.at(4, 1).attrs == attr::Reverse && c.b.at(4, 0).attrs == 0);

  list.offset = 3;
  list.selected = 1u;
  CHECK(draw_list(c.b, Rect{0, 0, 5, 3}, list) == 1);
  CHECK(c[0] == "> b  " && c[1] == "  c  " && c[2] == "  d  ");

  list.selected = none;
  list.offset = 0;
  list.highlight = "";
  CHECK(draw_list(c.b, Rect{0, 0, 5, 3}, list) == 0);
  CHECK(c[0] == "a    " && c[2] == "c    ");
  CHECK(draw_list(c.b, Rect{0, 0, 0, 3}, list) == 0);
}

TEST(tui_widget_table) {
  Canvas c(7, 3);
  Constraint widths[] = {Constraint::fixed(2), Constraint::fill()};
  Str header[] = {"A", "Bee"};
  Str cells[] = {"1", "x", "22", "yyyyyy", "333", "z"};
  TableData t;
  t.widths = widths;
  t.header = header;
  t.cells = cells;
  t.selected = 2u;
  t.header_style = Style{Color{}, Color{}, attr::Bold};
  t.selected_style = Style{Color{}, Color{}, attr::Reverse};
  CHECK(draw_table(c.b, Rect{0, 0, 7, 3}, t) == 1);
  CHECK(c[0] == "A  Bee " && c[1] == "22 yyyy" && c[2] == "33 z   ");
  CHECK(c.b.at(6, 0).attrs == attr::Bold && c.b.at(2, 2).attrs == attr::Reverse);

  t.header = {};
  t.selected = none;
  CHECK(draw_table(c.b, Rect{0, 0, 7, 3}, t) == 0);
  CHECK(c[0] == "1  x   " && c[2] == "33 z   ");
  CHECK(draw_table(c.b, Rect{0, 0, 7, 0}, t) == 0);
  t.widths = {};
  draw_table(c.b, Rect{0, 0, 7, 3}, t);
}

TEST(tui_widget_tabs) {
  Canvas c(9, 1);
  Str titles[] = {"a", "bc"};
  TabsData tabs;
  tabs.titles = titles;
  tabs.selected = 1;
  tabs.selected_style = Style{Color::indexed(3), Color{}, 0};
  draw_tabs(c.b, Rect{0, 0, 9, 1}, tabs);
  CHECK(c[0] == " a " V " bc  ");
  CHECK(c.b.at(5, 0).fg == Color::indexed(3) && c.b.at(1, 0).fg == Color{});
  draw_tabs(c.b, Rect{0, 0, 5, 1}, tabs);
  CHECK(c[0] == " a " V " " "bc  "); // the rest was outside the rect
  draw_tabs(c.b, Rect{}, tabs);
}

TEST(tui_widget_tab_at) {
  Str titles[] = {"a", "bc"};
  TabsData tabs;
  tabs.titles = titles;
  Rect area{2, 1, 9, 1}; // "   a | bc  " from column 2
  for (u16 x = 2; x <= 4; ++x) CHECK(tab_at(area, tabs, x, 1) == 0u);
  CHECK(!tab_at(area, tabs, 5, 1)); // the divider
  for (u16 x = 6; x <= 9; ++x) CHECK(tab_at(area, tabs, x, 1) == 1u);
  CHECK(!tab_at(area, tabs, 10, 1) && !tab_at(area, tabs, 1, 1) && !tab_at(area, tabs, 11, 1));
  CHECK(!tab_at(area, tabs, 3, 0) && !tab_at(area, tabs, 3, 2));
  CHECK(tab_at(Rect{2, 1, 5, 1}, tabs, 6, 1) == 1u && !tab_at(Rect{2, 1, 5, 1}, tabs, 7, 1));
  CHECK(!tab_at(Rect{}, tabs, 0, 0));
  tabs.titles = {};
  CHECK(!tab_at(area, tabs, 3, 1));
}

TEST(tui_widget_scroll_to_show) {
  CHECK(scroll_to_show(4, none, 3) == 4);
  CHECK(scroll_to_show(4, 2u, 3) == 2);  // above: the selection becomes the first row
  CHECK(scroll_to_show(4, 6u, 3) == 4);  // already shown
  CHECK(scroll_to_show(4, 7u, 3) == 5);  // below: it becomes the last row
  CHECK(scroll_to_show(4, 9u, 0) == 4);  // no rows to show it in
}

TEST(tui_widget_gauge) {
  Canvas c(4, 2);
  GaugeData g;
  g.ratio = 0.5;
  g.bar = Color::indexed(4);
  draw_gauge(c.b, Rect{0, 0, 4, 1}, g);
  CHECK(c[0] == "50% ");
  CHECK(c.b.at(0, 0).bg == Color::indexed(4) && c.b.at(1, 0).bg == Color::indexed(4));
  CHECK(c.b.at(2, 0).bg == Color{});

  g.ratio = 10.0 / 32.0; // ten eighths of four cells
  g.label = "x";
  draw_gauge(c.b, Rect{0, 0, 4, 2}, g);
  CHECK(c[0] == " \xe2\x96\x8e  " && c[1] == " x  ");
  CHECK(c.b.at(1, 0).fg == Color::indexed(4) && c.b.at(0, 0).bg == Color::indexed(4));
  CHECK(c.b.at(1, 1).bg == Color{}); // the label replaces the partial cell

  g.ratio = 7;
  g.label = "";
  draw_gauge(c.b, Rect{0, 0, 4, 1}, g);
  CHECK(c[0] == "100%" && c.b.at(3, 0).bg == Color::indexed(4));
  g.ratio = -1;
  draw_gauge(c.b, Rect{0, 0, 4, 1}, g);
  CHECK(c[0] == " 0% " && c.b.at(0, 0).bg == Color{});
  draw_gauge(c.b, Rect{2, 1, 0, 1}, g);
}

TEST(tui_widget_log) {
  Canvas c(5, 2);
  Str lines[] = {"one", "two", "three"};
  LogData log;
  log.lines = lines;
  draw_log(c.b, Rect{0, 0, 5, 2}, log);
  CHECK(c[0] == "two  " && c[1] == "three");
  log.lines = Span<const Str>(lines, 1);
  draw_log(c.b, Rect{0, 0, 5, 2}, log);
  CHECK(c[0] == "one  " && c[1] == "     ");

  Canvas d(2, 3);
  Str wrapped[] = {"x", "aa bb cc", "", "dd"};
  log.lines = wrapped;
  log.wrap = true;
  draw_log(d.b, Rect{0, 0, 2, 3}, log);
  CHECK(d[0] == "cc" && d[1] == "  " && d[2] == "dd");
  draw_log(d.b, Rect{0, 0, 2, 2}, log);
  CHECK(d[0] == "  " && d[1] == "dd");
  log.lines = {};
  draw_log(d.b, Rect{0, 0, 2, 3}, log);
  CHECK(d[0] == "  ");
  draw_log(d.b, Rect{}, log);
}

TEST(tui_widget_sparkline) {
  Canvas c(4, 2);
  u32 values[] = {0, 4, 8, 16};
  SparklineData s;
  s.values = Span<const u32>(values, 3);
  s.max = 8;
  draw_sparkline(c.b, Rect{0, 0, 4, 1}, s);
  CHECK(look(c.b, 0) == " \xe2\x96\x84# "); // a half, then a solid cell: a reversed space
  CHECK(c.b.at(2, 0).str() == " " && c.b.at(2, 0).attrs == attr::Reverse && c.b.at(1, 0).attrs == 0);

  // Two rows; the newest values that fit; max from the values shown.
  Canvas d(2, 2);
  s.values = values;
  s.max = 0;
  draw_sparkline(d.b, Rect{0, 0, 2, 2}, s);
  CHECK(look(d.b, 0) == " #" && look(d.b, 1) == "##");
  Canvas e(1, 2);
  s.values = Span<const u32>(values + 2, 2);
  draw_sparkline(e.b, Rect{0, 0, 1, 2}, s);
  CHECK(look(e.b, 0) == "#" && look(e.b, 1) == "#");

  // A style that is already reversed: the solid cells are the plain ones.
  s.style.attrs = attr::Reverse;
  draw_sparkline(e.b, Rect{0, 0, 1, 2}, s);
  CHECK(e[0] == " " && e.b.at(0, 0).attrs == 0);
  s.style.attrs = 0;

  s.values = values;
  s.max = 8;
  s.braille = true;
  draw_sparkline(c.b, Rect{0, 0, 2, 1}, s);
  CHECK(look(c.b, 0) == "\xe2\xa2\xa0\xe2\xa3\xbf" "# "); // cells 2-3 are left from before
  draw_sparkline(c.b, Rect{0, 0, 0, 0}, s);
  s.values = {};
  draw_sparkline(c.b, Rect{0, 0, 4, 2}, s);
  CHECK(c[0] == "    " && c[1] == "    ");
}

// Found by fuzz_render: a block running past column 65535 put its right
// corner at the wrapped column, inside the buffer.
TEST(tui_widget_block_past_u16) {
  Canvas c(30, 10);
  CHECK(draw_block(c.b, Rect{32, 2, 65531, 32}, BlockData{}).empty());
  for (u16 y = 0; y < 10; ++y) CHECK(c[y] == std::string(30, ' '));

  Canvas d(30, 3);
  Rect inner = draw_block(d.b, Rect{25, 0, 65531, 3}, BlockData{});
  CHECK((inner == Rect{26, 1, 4, 1}));
  CHECK(d[0] == std::string(25, ' ') + TL H H H H);
  CHECK(d[1] == std::string(25, ' ') + V "    ");
  CHECK(d[2] == std::string(25, ' ') + BL H H H H);
}
