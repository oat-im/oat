#include "tui_test.h"

#include <cmath>
#include <vector>

using namespace oat;
using namespace oat::tui;
using tui_test::braille;
using tui_test::look;
using tui_test::row;

#define HALF "\xe2\x96\x84"  // U+2584, the lower half
#define UPPER "\xe2\x96\x80" // U+2580, the upper half
#define V "\xe2\x94\x82"     // U+2502
#define H "\xe2\x94\x80"     // U+2500

namespace {

const f32 NaN = std::nanf("");

// A blank buffer, destroyed at the end of the test.
struct Canvas {
  Allocator h = heap();
  Buffer b;
  Canvas(u16 w, u16 rows) : b(Buffer::create(w, rows, h)) {}
  ~Canvas() { b.destroy(h); }
  std::string operator[](u16 y) const { return look(b, y); }
};

// The dot bits of a cell; 0 if it holds no braille.
u32 bits_of(const Cell& c) {
  Str s = c.str();
  if (s.size() != 3 || static_cast<u8>(s[0]) != 0xe2 || (static_cast<u8>(s[1]) & 0xfc) != 0xa0) return 0;
  return (static_cast<u32>(s[1]) & 3) << 6 | (static_cast<u32>(s[2]) & 0x3f);
}

// Whether dot (x, y) of `area` is set.
bool dot(const Buffer& b, Rect area, u32 x, u32 y) {
  static const u8 BIT[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
  return bits_of(b.at(static_cast<u16>(area.x + x / 2), static_cast<u16>(area.y + y / 4))) & BIT[y % 4][x % 2];
}

u32 dots(const Buffer& b) {
  u32 n = 0;
  for (u32 i = 0; i < b.count(); ++i) n += static_cast<u32>(std::popcount(bits_of(b.cells[i])));
  return n;
}

bool blank(const Buffer& b) {
  for (u32 i = 0; i < b.count(); ++i)
    if (!(b.cells[i] == Cell{})) return false;
  return true;
}

} // namespace

TEST(tui_chart_ramp_color) {
  Color ramp[3] = {Color::rgb(0, 0, 0), Color::rgb(100, 200, 50), Color::indexed(5)};
  CHECK(ramp_color({}, 0.5f) == Color{});
  CHECK(ramp_color(ramp, 0) == ramp[0] && ramp_color(ramp, 0.5f) == ramp[1] && ramp_color(ramp, 1) == ramp[2]);
  CHECK(ramp_color(ramp, 0.25f) == Color::rgb(50, 100, 25)); // RGB neighbours blend
  CHECK(ramp_color(ramp, 0.7f) == ramp[1] && ramp_color(ramp, 0.8f) == ramp[2]); // others step
  CHECK(ramp_color(ramp, -1) == ramp[0] && ramp_color(ramp, 2) == ramp[2] && ramp_color(ramp, NaN) == ramp[0]);
  CHECK(ramp_color(Span<const Color>(ramp, 1), 0.9f) == ramp[0]);
}

TEST(tui_chart_plot_dot) {
  Canvas c(2, 1);
  Rect area = c.b.area();
  Style green{Color::indexed(2), Color{}, 0};
  plot_dot(c.b, area, 0, 0, green);
  CHECK(c[0] == braille(0x01) + " " && c.b.at(0, 0).fg == Color::indexed(2));
  plot_dot(c.b, area, 1, 3, green); // joins the dot that is there
  CHECK(c[0] == braille(0x81) + " ");
  plot_dot(c.b, area, 3, 2, green);
  CHECK(c[0] == braille(0x81) + braille(0x20));
  for (i32 x : {-1, 4, 1000000}) plot_dot(c.b, area, x, 0, green);
  for (i32 y : {-1, 4, 1000000}) plot_dot(c.b, area, 0, y, green);
  CHECK(c[0] == braille(0x81) + braille(0x20));

  // The cell's background stays unless the style brings one; other text goes.
  c.b.fill(area, "x", Style{Color{}, Color::indexed(4), attr::Bold});
  plot_dot(c.b, area, 0, 1, green);
  CHECK(c[0] == braille(0x02) + "x");
  CHECK(c.b.at(0, 0).bg == Color::indexed(4) && c.b.at(0, 0).fg == Color::indexed(2) && c.b.at(0, 0).attrs == 0);
  plot_dot(c.b, area, 0, 2, Style{Color{}, Color::indexed(1), 0});
  CHECK(c[0] == braille(0x06) + "x" && c.b.at(0, 0).bg == Color::indexed(1));

  // Dots count from the area's corner, and an area that leaves the buffer is cut.
  Canvas d(3, 2);
  plot_dot(d.b, Rect{1, 1, 4, 4}, 0, 0, green);
  plot_dot(d.b, Rect{1, 1, 4, 4}, 5, 0, green);
  plot_dot(d.b, Rect{1, 1, 4, 4}, 0, 5, green);
  CHECK(d[0] == "   " && d[1] == " " + braille(0x01) + " ");
}

TEST(tui_chart_plot_line) {
  Canvas c(4, 1);
  Rect area = c.b.area();
  plot_line(c.b, area, 0, 0, 7, 0, Style{});
  CHECK(c[0] == braille(0x09) + braille(0x09) + braille(0x09) + braille(0x09));
  c.b.clear();
  plot_line(c.b, area, 0, 3, 0, 0, Style{});
  CHECK(c[0] == braille(0x47) + "   ");
  c.b.clear();
  plot_line(c.b, area, 3, 3, 0, 0, Style{}); // (0,0) (1,1) (2,2) (3,3)
  CHECK(c[0] == braille(0x11) + braille(0x84) + "  ");
  c.b.clear();
  plot_line(c.b, area, 2, 1, 2, 1, Style{});
  CHECK(c[0] == " " + braille(0x02) + "  ");

  // Lines to far-away points are cut at the edge, not walked dot by dot.
  c.b.clear();
  plot_line(c.b, area, -2000000000, 0, 2000000000, 0, Style{});
  plot_line(c.b, area, 7, -2000000000, 7, 2000000000, Style{});
  CHECK(c[0] == braille(0x09) + braille(0x09) + braille(0x09) + braille(0xb9));
  c.b.clear();
  plot_line(c.b, area, -9, -9, -2, -2, Style{});
  plot_line(c.b, area, 0, 2000000000, 2000000000, 0, Style{}); // crosses far below
  CHECK(blank(c.b));
}

TEST(tui_chart_bar_chart) {
  Canvas c(6, 3);
  f32 values[] = {4, 8, 2};
  Str labels[] = {"a", "b", "c"};
  BarChartData d;
  d.values = values;
  d.labels = labels;
  d.bar_width = 1;
  d.numbers = false;
  d.label_style = Style{Color::indexed(3), Color{}, 0};
  draw_bar_chart(c.b, c.b.area(), d);
  CHECK(c[0] == "  #   " && c[1] == "# # " HALF " " && c[2] == "a b c ");
  CHECK(c.b.at(0, 2).fg == Color::indexed(3));
  CHECK(c.b.at(0, 1).attrs == attr::Reverse && c.b.at(4, 1).attrs == 0); // solid, and a glyph

  // Three columns wide, with the numbers on the bars and a colour per bar.
  Canvas e(8, 3);
  Color colors[] = {Color::indexed(1), Color::indexed(2)};
  BarChartData wide;
  wide.values = Span<const f32>(values, 2);
  wide.colors = colors;
  draw_bar_chart(e.b, e.b.area(), wide);
  CHECK(e[0] == "    ### " && e[1] == HALF HALF HALF " ### " && e[2] == "#4# #8# ");
  CHECK(e.b.at(0, 2).fg == Color::indexed(1) && e.b.at(4, 0).fg == Color::indexed(2));
  CHECK(e.b.at(1, 2).attrs == (attr::Reverse | attr::Bold));
  wide.colors = Span<const Color>(colors, 1); // the colours repeat
  draw_bar_chart(e.b, e.b.area(), wide);
  CHECK(e.b.at(4, 0).fg == Color::indexed(1));

  // max sets the full height; a value too small for a solid foot has its
  // number in the plain style.
  Canvas f(4, 2);
  f32 small[] = {8, 0.25f};
  BarChartData g;
  g.values = small;
  g.max = 16;
  g.bar_width = 1;
  draw_bar_chart(f.b, f.b.area(), g);
  CHECK(f[0] == "    " && f[1] == "8 0 " && f.b.at(0, 1).attrs == (attr::Reverse | attr::Bold));
  CHECK(f.b.at(2, 1).attrs == 0);

  // A number loses decimals until it fits its bar, and is left out if it never does.
  Canvas k(8, 1);
  f32 long_ones[] = {6.59f, 12.34f};
  BarChartData l;
  l.values = long_ones;
  l.bar_width = 3;
  l.gap = 0;
  l.max = 1;
  draw_bar_chart(k.b, k.b.area(), l);
  CHECK(row(k.b, 0) == "6.612   ");
  f32 too_long[] = {1234};
  l.values = too_long;
  draw_bar_chart(k.b, k.b.area(), l);
  CHECK(row(k.b, 0) == "        " && look(k.b, 0) == "###     ");
  l.bar_width = 4;
  l.values = long_ones;
  draw_bar_chart(k.b, k.b.area(), l);
  CHECK(row(k.b, 0) == "6.5912.3");

  // No bar for NaN or a negative value; bars that do not fit are not drawn.
  Canvas n(3, 1);
  f32 odd[] = {NaN, -3, 8, 8};
  BarChartData o;
  o.values = odd;
  o.bar_width = 1;
  o.gap = 0;
  o.numbers = false;
  draw_bar_chart(n.b, n.b.area(), o);
  CHECK(n[0] == "  #");
  o.values = Span<const f32>(odd + 2, 2);
  o.bar_width = 2;
  o.gap = 1;
  draw_bar_chart(n.b, n.b.area(), o);
  CHECK(n[0] == "## ");
  o.values = {};
  draw_bar_chart(n.b, n.b.area(), o);
  CHECK(n[0] == "   ");
}

TEST(tui_chart_bar_chart_horizontal) {
  Canvas c(10, 2);
  f32 values[] = {8, 4};
  Str labels[] = {"ab", "c"};
  BarChartData d;
  d.values = values;
  d.labels = labels;
  d.gap = 0;
  d.horizontal = true;
  draw_bar_chart(c.b, c.b.area(), d);
  // Five columns are left for the bars: 8 fills them, 4 is two and a half.
  CHECK(c[0] == "ab ##### 8" && c[1] == "c  ##\xe2\x96\x8c 4  ");

  d.numbers = false;
  d.labels = {};
  d.gap = 1;
  draw_bar_chart(c.b, c.b.area(), d);
  CHECK(c[0] == "##########" && c[1] == "          "); // the second bar is on row 2
}

TEST(tui_chart_axes) {
  Canvas c(12, 5);
  f32 y[] = {0, 10};
  Series s[1];
  s[0].y = y;
  s[0].color = Color::indexed(6);
  ChartData d;
  d.series = s;
  d.axis_style = Style{Color::indexed(8), Color{}, 0};
  Rect plot = draw_chart(c.b, c.b.area(), d);
  CHECK((plot == Rect{3, 0, 9, 4}));
  CHECK(c[0].substr(0, 5) == "10" V && c[3].substr(0, 5) == " 0" V);
  CHECK(c[4] == "  \xe2\x94\x94" H H H H H H H H H);
  CHECK(c.b.at(2, 0).fg == Color::indexed(8));
  // The line runs from the bottom left dot to the top right one.
  CHECK(dot(c.b, plot, 0, 15) && dot(c.b, plot, 17, 0) && !dot(c.b, plot, 0, 0) && !dot(c.b, plot, 17, 15));
  CHECK(dots(c.b) == 18 && c.b.at(3, 3).fg == Color::indexed(6));

  // With x values there is a row of x numbers; a flat series gets room around it.
  f32 x[] = {0, 5};
  f32 flat[] = {1, 1};
  s[0].x = x;
  s[0].y = flat;
  plot = draw_chart(c.b, c.b.area(), d);
  CHECK((plot == Rect{2, 0, 10, 3}));
  CHECK(c[0].substr(0, 4) == "2" V && c[2].substr(0, 4) == "0" V);
  CHECK(c[3] == " \xe2\x94\x94" H H H H H H H H H H && c[4] == "  0        5");
  std::string flat_row = " " V;
  for (int i = 0; i < 10; ++i) flat_row += braille(0x12); // both dots of one dot row
  CHECK(c[0].substr(4) == std::string(10, ' ') && c[1] == flat_row && c[2].substr(4) == std::string(10, ' '));

  // No axes: the whole area is the plot. Too small for axes: the same.
  d.axes = false;
  CHECK((draw_chart(c.b, c.b.area(), d) == c.b.area()));
  d.axes = true;
  CHECK((draw_chart(c.b, Rect{0, 0, 3, 2}, d) == Rect{0, 0, 3, 2}));
  CHECK(draw_chart(c.b, Rect{}, d).empty());
}

TEST(tui_chart_series) {
  Canvas c(4, 2);
  ChartData d;
  d.axes = false;
  Series s[2];
  d.series = Span<const Series>(s, 1);

  f32 three[] = {0, 5, 10};
  s[0].y = three;
  s[0].plot = Plot::Dots;
  draw_chart(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 3 && dot(c.b, c.b.area(), 0, 7) && dot(c.b, c.b.area(), 3, 3) && dot(c.b, c.b.area(), 7, 0));

  // A NaN is a gap: the points around it are not joined.
  f32 gap[] = {0, NaN, 10};
  s[0].y = gap;
  s[0].plot = Plot::Line;
  draw_chart(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 2);

  // An area fills down to the bottom.
  f32 high[] = {10, 10};
  s[0].y = high;
  s[0].plot = Plot::Area;
  d.y = Range{0, 10};
  draw_chart(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 64);
  f32 slope[] = {0, 10};
  s[0].y = slope;
  draw_chart(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 36 && dot(c.b, c.b.area(), 7, 0) && dot(c.b, c.b.area(), 7, 7) && !dot(c.b, c.b.area(), 0, 0));

  // Points outside the range are cut off at the edge, not moved onto it.
  f32 beyond[] = {5, 25};
  s[0].y = beyond;
  s[0].plot = Plot::Line;
  draw_chart(c.b, c.b.area(), d);
  CHECK(!dot(c.b, c.b.area(), 7, 0) && dot(c.b, c.b.area(), 0, 3) && dots(c.b) == 4);

  // Two series, each in its colour, and their names in the corner.
  Canvas e(8, 3);
  f32 low[] = {0, 0};
  s[0].y = low;
  s[0].color = Color::indexed(1);
  s[0].name = "ab";
  s[1].y = high;
  s[1].color = Color::indexed(2);
  s[1].name = "c";
  d.series = s;
  draw_chart(e.b, e.b.area(), d);
  CHECK(e[0].substr(e[0].size() - 6) == "\xe2\x80\xa2 ab" && e[1].substr(e[1].size() - 6) == "\xe2\x80\xa2 c ");
  CHECK(e.b.at(4, 0).fg == Color::indexed(1) && e.b.at(6, 1).fg == Color::indexed(2));
  CHECK(e.b.at(0, 2).fg == Color::indexed(1) && e.b.at(0, 0).fg == Color::indexed(2));
  d.legend = false;
  draw_chart(e.b, e.b.area(), d);
  CHECK(bits_of(e.b.at(7, 0)) != 0);
}

TEST(tui_chart_waveform) {
  Canvas c(4, 1);
  f32 two[] = {-1, 1};
  WaveformData d;
  d.samples = two;
  draw_waveform(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 8 && dot(c.b, c.b.area(), 0, 3) && dot(c.b, c.b.area(), 7, 0));

  // More samples than dot columns: each column runs from its lowest to its highest.
  f32 square[16];
  for (u32 i = 0; i < 16; ++i) square[i] = i % 2 ? 1.0f : -1.0f;
  d.samples = square;
  draw_waveform(c.b, c.b.area(), d);
  CHECK(c[0] == braille(0xff) + braille(0xff) + braille(0xff) + braille(0xff));

  // Columns are joined to the one before, so a step leaves no hole.
  f32 step[16];
  for (u32 i = 0; i < 16; ++i) step[i] = i < 8 ? -1.0f : 1.0f;
  d.samples = step;
  draw_waveform(c.b, c.b.area(), d);
  CHECK(c[0] == braille(0xc0) + braille(0xc0) + braille(0x4f) + braille(0x09));

  // The range comes from the samples when it is empty; NaN is a gap.
  f32 gap[] = {5, NaN, NaN, 7};
  d.samples = gap;
  d.range = Range{};
  draw_waveform(c.b, c.b.area(), d);
  CHECK(dots(c.b) == 2 && dot(c.b, c.b.area(), 0, 3) && dot(c.b, c.b.area(), 7, 0));
  d.samples = {};
  draw_waveform(c.b, c.b.area(), d);
  CHECK(c[0] == "    ");
}

TEST(tui_chart_spectrum) {
  Canvas c(4, 2);
  f32 levels[] = {1, 0.5f};
  f32 peaks[] = {1, 1};
  SpectrumData d;
  d.levels = levels;
  d.bar_width = 1;
  draw_spectrum(c.b, c.b.area(), d);
  CHECK(c[0] == "#   " && c[1] == "# # ");
  // Coloured by row: green at the bottom, red at the top.
  CHECK(c.b.at(0, 1).fg == Color::rgb(70, 200, 110) && c.b.at(0, 0).fg == Color::rgb(235, 80, 70));

  // A peak mark sits above its bar, not on it.
  d.peaks = peaks;
  d.peak = Color::indexed(7);
  draw_spectrum(c.b, c.b.area(), d);
  CHECK(c[0] == "# \xe2\x94\x81 " && c[1] == "# # " && c.b.at(2, 0).fg == Color::indexed(7));

  Color ramp[] = {Color::indexed(4)};
  d.ramp = ramp;
  d.peaks = {};
  f32 part[] = {0.25f, 2, NaN, -1};
  d.levels = part;
  d.gap = 0;
  draw_spectrum(c.b, c.b.area(), d);
  CHECK(c[0] == " #  " && c[1] == HALF "#  " && c.b.at(1, 0).fg == Color::indexed(4));

  // bar_width 0: as wide as fits, then without gaps, then several bands a column.
  Canvas w(6, 1);
  f32 full[] = {1, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1};
  SpectrumData a;
  a.levels = Span<const f32>(full, 2);
  draw_spectrum(w.b, w.b.area(), a);
  CHECK(w[0] == "## ## ");
  a.levels = Span<const f32>(full, 4);
  draw_spectrum(w.b, w.b.area(), a);
  CHECK(w[0] == "## #  ");
  a.levels = Span<const f32>(full, 6);
  draw_spectrum(w.b, w.b.area(), a);
  CHECK(w[0] == "## #  ");
  a.levels = full;
  draw_spectrum(w.b, w.b.area(), a);
  CHECK(w[0] == "##   #");
  a.levels = {};
  draw_spectrum(w.b, w.b.area(), a);
  CHECK(w[0] == "      ");
}

TEST(tui_chart_heatmap) {
  Canvas c(2, 1);
  Color ramp[] = {Color::rgb(0, 0, 0), Color::rgb(255, 255, 255)};
  f32 values[] = {0, 1, 1, 1};
  HeatmapData d;
  d.values = values;
  d.columns = 2;
  d.ramp = ramp;
  draw_heatmap(c.b, c.b.area(), d);
  // Two rows in one cell row: a half block where they differ, a background where not.
  CHECK(c[0] == UPPER " ");
  CHECK(c.b.at(0, 0).fg == ramp[0] && c.b.at(0, 0).bg == ramp[1] && c.b.at(1, 0).bg == ramp[1]);

  f32 holes[] = {NaN, 0, 1, NaN};
  d.values = holes;
  d.style.bg = Color::indexed(8);
  draw_heatmap(c.b, c.b.area(), d);
  CHECK(c[0] == HALF UPPER);
  CHECK(c.b.at(0, 0).fg == ramp[1] && c.b.at(0, 0).bg == Color::indexed(8) && c.b.at(1, 0).fg == ramp[0]);

  // One value is stretched over everything; a range sets where the ramp starts and ends.
  Canvas e(3, 2);
  f32 one[] = {5};
  d.values = one;
  d.columns = 1;
  d.range = Range{0, 10};
  draw_heatmap(e.b, e.b.area(), d);
  CHECK(e[0] == "   " && e[1] == "   " && e.b.at(2, 1).bg == Color::rgb(128, 128, 128));

  d.ramp = {}; // the built-in ramp: dark for low
  d.range = Range{5, 6};
  draw_heatmap(e.b, e.b.area(), d);
  CHECK(e.b.at(0, 0).bg == Color::rgb(0, 0, 4));
  d.columns = 0;
  draw_heatmap(e.b, e.b.area(), d);
  d.columns = 2; // more columns than values: no row
  draw_heatmap(e.b, e.b.area(), d);
  CHECK(e.b.at(0, 0).bg == Color::indexed(8));
}

TEST(tui_chart_eye) {
  Canvas c(4, 2);
  Color ramp[] = {Color::rgb(0, 0, 0), Color::rgb(255, 255, 255)};
  // Two periods of four samples across the width: a square wave once, then
  // the high level alone, so the top is crossed more often than the bottom.
  f32 samples[] = {1, 1, -1, -1, 1, 1, -1, -1, 1, 1, 1, 1, 1, 1, 1, 1};
  EyeData d;
  d.samples = samples;
  d.period = 4;
  d.ramp = ramp;
  draw_eye(c.b, c.b.area(), d);
  CHECK(dot(c.b, c.b.area(), 0, 0) && dot(c.b, c.b.area(), 2, 7) && dot(c.b, c.b.area(), 7, 0));
  // The square wave looks the same in both halves of the width.
  CHECK(bits_of(c.b.at(1, 1)) == bits_of(c.b.at(3, 1)) && bits_of(c.b.at(1, 1)) != 0);
  // Colour is by how often a cell was crossed, and no counts are left behind.
  CHECK(c.b.at(0, 0).fg == ramp[1] && c.b.at(1, 1).fg.r > 0 && c.b.at(1, 1).fg.r < 255);
  for (u32 i = 0; i < c.b.count(); ++i) CHECK(c.b.cells[i].reserved == 0);

  // One pass of a flat line: everything was crossed equally often.
  d.samples = Span<const f32>(samples + 8, 8);
  d.range = Range{-1, 1};
  draw_eye(c.b, c.b.area(), d);
  CHECK(c[0] == braille(0x09) + braille(0x09) + braille(0x09) + braille(0x09) && c[1] == "    ");
  for (u16 x = 0; x < 4; ++x) CHECK(c.b.at(x, 0).fg == ramp[1]);

  // A period that makes no picture draws nothing.
  for (f32 period : {0.0f, 0.5f, -4.0f, NaN, 1e30f}) {
    d.period = period;
    draw_eye(c.b, c.b.area(), d);
    CHECK(blank(c.b));
  }
}

TEST(tui_chart_histogram) {
  Canvas c(4, 2);
  f32 samples[] = {0, 0.5f, 0.9f, 0, 1, 3, 3.5f, 9, -1, NaN};
  HistogramData d;
  d.samples = samples;
  d.range = Range{0, 4};
  draw_histogram(c.b, c.b.area(), d); // 4, 1, 0 and 2 samples
  CHECK(c[0] == "#   " && c[1] == "#" HALF " #");

  d.bins = 2; // 5 and 2 samples, two columns each
  draw_histogram(c.b, c.b.area(), d);
  CHECK(c[0] == "##  " && c[1] == "##\xe2\x96\x86\xe2\x96\x86"); // 2 of 5 is six eighths of a row

  // The range from the samples: the highest one is in the last bin.
  f32 spread[] = {1, 2, 3, 3};
  d.samples = spread;
  d.range = Range{};
  d.bins = 0;
  draw_histogram(c.b, c.b.area(), d);
  CHECK(c[0] == "   #" && c[1] == "# ##");
  d.bins = 60000; // never more bins than columns
  draw_histogram(c.b, c.b.area(), d);
  CHECK(c[0] == "   #" && c[1] == "# ##");
  d.samples = {};
  draw_histogram(c.b, c.b.area(), d);
  CHECK(c[0] == "    " && c[1] == "    ");
}

TEST(tui_chart_candles) {
  Canvas c(3, 2);
  Candle candles[] = {
      {9, 9, 9, 9},             // older than fits
      {1, 4, 0, 3},             // up: body over three halves, wick below it
      {3.5f, 3.5f, 0.5f, 2.5f}, // down: body in the top row, wick to the bottom
      {0.2f, 1.5f, 0.2f, 0.4f}, // up: body in the lowest half, wick above
  };
  CandleData d;
  d.candles = candles;
  d.range = Range{0, 4};
  draw_candles(c.b, c.b.area(), d);
  CHECK(c[0] == "## " && c[1] == UPPER V HALF);
  CHECK(c.b.at(0, 0).fg == Color::indexed(2) && c.b.at(1, 1).fg == Color::indexed(1));

  // A wick that ends half way up a cell.
  Canvas e(2, 2);
  Candle wicks[] = {{0.1f, 2.5f, 0.1f, 0.1f}, {3.9f, 3.9f, 1.5f, 3.9f}};
  d.candles = wicks;
  d.up = Color::indexed(5);
  draw_candles(e.b, e.b.area(), d);
  CHECK(e[0] == "\xe2\x95\xb7" UPPER && e[1] == HALF "\xe2\x95\xb5" && e.b.at(0, 0).fg == Color::indexed(5));

  // The range from the candles shown; one with a NaN is left out.
  Candle auto_range[] = {{10, 20, 10, 20}, {NaN, 30, 0, 5}};
  d.candles = auto_range;
  d.range = Range{};
  draw_candles(e.b, e.b.area(), d);
  CHECK(e[0] == "# " && e[1] == "# ");
}

// Nothing to draw, nothing sensible to draw, or nowhere to draw it.
TEST(tui_chart_degenerate) {
  Canvas c(5, 4);
  f32 bad[] = {NaN, INFINITY, -INFINITY, NaN};
  Candle bad_candle[] = {{NaN, NaN, NaN, NaN}};
  Series series[1];
  series[0].y = bad;
  series[0].x = bad;
  BarChartData bar;
  ChartData chart;
  WaveformData wave;
  SpectrumData spectrum;
  HeatmapData heat;
  EyeData eye;
  HistogramData hist;
  CandleData candles;
  for (int pass = 0; pass < 2; ++pass) {
    for (Rect area : {Rect{}, Rect{9, 9, 3, 3}, Rect{0, 0, 5, 0}, Rect{4, 3, 65535, 65535}, c.b.area()}) {
      c.b.clear();
      draw_bar_chart(c.b, area, bar);
      bar.horizontal = !bar.horizontal;
      draw_bar_chart(c.b, area, bar);
      chart.axes = false;
      draw_chart(c.b, area, chart);
      draw_waveform(c.b, area, wave);
      draw_spectrum(c.b, area, spectrum);
      draw_heatmap(c.b, area, heat);
      draw_eye(c.b, area, eye);
      draw_histogram(c.b, area, hist);
      draw_candles(c.b, area, candles);
      plot_line(c.b, area, -5, -5, 50, 50, Style{});
      if (area.w != 65535) c.b.clear();
      CHECK(blank(c.b) || area.w == 65535);
    }
    // The second pass: values that are no numbers.
    bar.values = bad;
    chart.series = series;
    wave.samples = bad;
    spectrum.levels = bad;
    spectrum.peaks = bad;
    heat.values = bad;
    heat.columns = 2;
    eye.samples = bad;
    eye.period = 2;
    hist.samples = bad;
    candles.candles = bad_candle;
  }
  c.b.clear();
  chart.axes = true;
  draw_chart(c.b, c.b.area(), chart); // axes for a range nothing set: 0 to 1
  CHECK(c[0].substr(0, 4) == "1" V && c[2].substr(0, 4) == "0" V);
}
