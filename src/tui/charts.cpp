// src/tui/charts.cpp - charts drawn from numbers.

namespace oat::tui {

#define OAT_CHART_VLINE "\xe2\x94\x82" // U+2502
#define OAT_CHART_HLINE "\xe2\x94\x80" // U+2500

static bool chart_finite(f32 v) { return v - v == 0; } // false for NaN and the infinities

static i64 chart_round(f64 v) {
  return v < 0 ? -static_cast<i64>(-v + 0.5) : static_cast<i64>(v + 0.5);
}

// a * num / den, rounded: how far along one axis for a step along the other.
static i64 chart_scale(i64 a, i64 num, i64 den) {
  return chart_round(static_cast<f64>(a) * static_cast<f64>(num) / static_cast<f64>(den));
}

// Where v lies in r as 0 to 1, clamped. NaN is 0.
static f64 chart_unit(f32 v, Range r) {
  f64 t = (static_cast<f64>(v) - r.lo) / (static_cast<f64>(r.hi) - r.lo);
  return t > 0 ? (t < 1 ? t : 1) : 0;
}

// The lowest and highest finite value seen.
struct ChartExtent {
  f32 lo = 0;
  f32 hi = 0;
  bool any = false;

  void add(f32 v) {
    if (!chart_finite(v)) return;
    if (!any || v < lo) lo = v;
    if (!any || v > hi) hi = v;
    any = true;
  }
};

// The range to draw with: `given`, or what the data spans. Never zero wide.
static Range chart_range(Range given, ChartExtent seen) {
  if (given.lo != given.hi && chart_finite(given.lo) && chart_finite(given.hi)) return given;
  if (!seen.any) return Range{0, 1};
  if (seen.lo == seen.hi) return Range{seen.lo - 1, seen.hi + 1};
  return Range{seen.lo, seen.hi};
}

// v as short text: a whole number as it is, others with up to `decimals`
// decimals (at most 2), and none from 100 up.
static Str chart_number(f32 v, char (&out)[16], u32 decimals = 2) {
  if (!chart_finite(v)) return Str("-");
  f64 a = v < 0 ? -static_cast<f64>(v) : v;
  if (a >= 1e9) return Str(v < 0 ? "-1e9" : "1e9");
  u32 scale = a >= 100 || decimals == 0 ? 1 : decimals == 1 ? 10 : 100;
  u64 scaled = static_cast<u64>(a * scale + 0.5);
  u64 whole = scaled / scale;
  u32 frac = static_cast<u32>(scaled % scale);
  char digits[12];
  u32 nd = 0;
  do digits[nd++] = static_cast<char>('0' + whole % 10);
  while ((whole /= 10) > 0);
  u32 n = 0;
  if (v < 0 && scaled > 0) out[n++] = '-';
  while (nd > 0) out[n++] = digits[--nd];
  if (frac > 0) {
    out[n++] = '.';
    if (scale == 100) out[n++] = static_cast<char>('0' + frac / 10);
    if (scale == 10 || frac % 10 > 0) out[n++] = static_cast<char>('0' + frac % 10);
  }
  return Str(out, n);
}

// The number for a bar `width` columns wide: as many decimals as fit.
static Str chart_bar_number(f32 v, char (&out)[16], u32 width) {
  Str number;
  for (u32 decimals = 3; decimals-- > 0;) {
    number = chart_number(v, out, decimals);
    if (number.size() <= width) break;
  }
  return number;
}

Color ramp_color(Span<const Color> ramp, f32 t) {
  if (ramp.empty()) return Color{};
  f64 at = (t > 0 ? (t < 1 ? t : 1) : 0) * static_cast<f64>(ramp.size() - 1); // NaN is 0
  usize i = static_cast<usize>(at);
  if (i + 1 >= ramp.size()) return ramp[ramp.size() - 1];
  f64 f = at - static_cast<f64>(i);
  Color a = ramp[i];
  Color b = ramp[i + 1];
  if (a.kind != ColorKind::Rgb || b.kind != ColorKind::Rgb) return f < 0.5 ? a : b;
  auto mix = [f](u8 p, u8 q) { return static_cast<u8>(p + (q - p) * f + 0.5); };
  return Color::rgb(mix(a.r, b.r), mix(a.g, b.g), mix(a.b, b.b));
}

// With `count`, the cell also counts its dots in Cell::reserved, up to 255,
// for draw_eye; the caller sets the counts back to 0.
static void chart_dot(Buffer& buf, Rect area, i64 x, i64 y, Style s, bool count) {
  static constexpr u8 BIT[4][2] = {{0x01, 0x08}, {0x02, 0x10}, {0x04, 0x20}, {0x40, 0x80}};
  if (x < 0 || y < 0 || x >= i64{area.w} * 2 || y >= i64{area.h} * 4) return;
  u32 cx = area.x + static_cast<u32>(x / 2);
  u32 cy = area.y + static_cast<u32>(y / 4);
  if (cx >= buf.w || cy >= buf.h) return;
  Cell& cell = buf.at(static_cast<u16>(cx), static_cast<u16>(cy));
  Str old = cell.str();
  u32 bits = 0; // braille is U+2800 plus one bit per dot: e2 a0 80 to e2 a3 bf
  if (old.size() == 3 && static_cast<u8>(old[0]) == 0xe2 && (static_cast<u8>(old[1]) & 0xfc) == 0xa0)
    bits = (static_cast<u32>(old[1]) & 3) << 6 | (static_cast<u32>(old[2]) & 0x3f);
  u8 hits = cell.reserved;
  if (s.bg.kind == ColorKind::Default) s.bg = cell.bg;
  char bytes[4];
  Cluster glyph = widget_glyph(0x2800 + (bits | BIT[y % 4][x % 2]), bytes);
  buf.set(static_cast<u16>(cx), static_cast<u16>(cy), glyph, s);
  if (count) cell.reserved = hits < 255 ? static_cast<u8>(hits + 1) : hits;
}

// Walks the longer axis, and only the part of it inside the area, so a line
// to a far-away point costs no more than one across the area. With `count`
// the line is one stretch of a longer trace and leaves out its first dot,
// which the stretch before it has drawn and counted.
static void chart_line(Buffer& buf, Rect area, i64 x0, i64 y0, i64 x1, i64 y1, Style s, bool count) {
  i64 dx = x1 - x0;
  i64 dy = y1 - y0;
  if (dx == 0 && dy == 0) return chart_dot(buf, area, x0, y0, s, count);
  if ((dx < 0 ? -dx : dx) >= (dy < 0 ? -dy : dy)) {
    i64 to = min<i64>(max(x0, x1), i64{area.w} * 2 - 1);
    for (i64 x = max<i64>(min(x0, x1), 0); x <= to; ++x)
      if (!count || x != x0) chart_dot(buf, area, x, y0 + chart_scale(x - x0, dy, dx), s, count);
  } else {
    i64 to = min<i64>(max(y0, y1), i64{area.h} * 4 - 1);
    for (i64 y = max<i64>(min(y0, y1), 0); y <= to; ++y)
      if (!count || y != y0) chart_dot(buf, area, x0 + chart_scale(y - y0, dx, dy), y, s, count);
  }
}

void plot_dot(Buffer& buf, Rect area, i32 x, i32 y, Style s) { chart_dot(buf, area, x, y, s, false); }

void plot_line(Buffer& buf, Rect area, i32 x0, i32 y0, i32 x1, i32 y1, Style s) {
  chart_line(buf, area, x0, y0, x1, y1, s, false);
}

static Rect chart_row(Rect area, u16 y) { return Rect{area.x, y, area.w, 1}; }

static Style chart_color(Style s, Span<const Color> colors, usize i) {
  if (!colors.empty()) s.fg = colors[i % colors.size()];
  return s;
}

static void chart_bars_across(Buffer& buf, Rect area, const BarChartData& chart, f32 top) {
  u32 label_w = 0;
  u32 number_w = 0;
  usize rows = min<usize>(chart.values.size(), area.h);
  for (usize i = 0; i < rows; ++i) {
    char num[16];
    if (i < chart.labels.size()) label_w = max(label_w, text_width(chart.labels[i]));
    Str number = chart_number(chart.values[i], num);
    if (chart.numbers) number_w = max(number_w, static_cast<u32>(number.size()));
  }
  label_w = min<u32>(label_w, area.w / 2);
  Rect bars = area;
  if (label_w > 0) {
    bars.x = static_cast<u16>(area.x + label_w + 1);
    bars.w = static_cast<u16>(area.w - label_w - 1);
  }
  if (number_w > 0 && bars.w > number_w + 1) bars.w = static_cast<u16>(bars.w - number_w - 1);
  else number_w = 0;

  for (usize i = 0; i < chart.values.size(); ++i) {
    usize y = area.y + i * (1u + chart.gap);
    if (y >= area.bottom()) break;
    u16 row = static_cast<u16>(y);
    Style s = chart_color(chart.style, chart.colors, i);
    Rect label{area.x, row, static_cast<u16>(label_w), 1};
    if (i < chart.labels.size()) buf.put(area.x, row, chart.labels[i], chart.label_style, label);
    f32 v = chart.values[i];
    u32 eighths = static_cast<u32>(chart_unit(v, Range{0, top}) * bars.w * 8 + 0.5);
    u16 full = static_cast<u16>(eighths / 8);
    buf.fill(Rect{bars.x, row, full, 1}, " ", Style{s.fg, s.bg, static_cast<u8>(s.attrs ^ attr::Reverse)});
    u16 end = static_cast<u16>(bars.x + full);
    if (eighths % 8 > 0 && full < bars.w) {
      char bytes[4]; // U+258F is one eighth, U+2589 seven
      buf.set(end++, row, widget_glyph(0x2590 - eighths % 8, bytes), s);
    }
    char num[16];
    if (number_w > 0 && chart_finite(v))
      buf.put(static_cast<u16>(end + 1), row, chart_number(v, num), chart.style, area);
  }
}

void draw_bar_chart(Buffer& buf, Rect area, const BarChartData& chart) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", chart.style);
  f32 top = chart.max;
  if (!(top > 0)) {
    top = 0;
    for (f32 v : chart.values)
      if (chart_finite(v) && v > top) top = v;
  }
  if (!(top > 0)) top = 1;
  if (chart.horizontal) return chart_bars_across(buf, area, chart, top);

  u32 bw = max<u32>(chart.bar_width, 1);
  bool labelled = !chart.labels.empty() && area.h > 1;
  Rect bars = area;
  if (labelled) --bars.h;
  for (usize i = 0; i < chart.values.size(); ++i) {
    usize at = area.x + i * (bw + chart.gap);
    if (at + bw > area.right()) break;
    u16 x = static_cast<u16>(at);
    Style s = chart_color(chart.style, chart.colors, i);
    f32 v = chart.values[i];
    u32 eighths = static_cast<u32>(chart_unit(v, Range{0, top}) * bars.h * 8 + 0.5);
    widget_bar(buf, bars, x, bw, eighths, s);
    Rect column{x, area.y, static_cast<u16>(bw), area.h};
    char num[16];
    Str number = chart_bar_number(v, num, bw);
    if (chart.numbers && chart_finite(v) && number.size() <= bw) {
      // On the bar where the foot of it is solid, in the bar's own colours.
      Style on = s;
      if (eighths >= 8) on.attrs = static_cast<u8>((s.attrs ^ attr::Reverse) | attr::Bold);
      u16 at_x = static_cast<u16>(x + (bw - number.size()) / 2);
      buf.put(at_x, static_cast<u16>(bars.bottom() - 1), number, on, column);
    }
    if (labelled && i < chart.labels.size())
      buf.put(x, static_cast<u16>(area.bottom() - 1), chart.labels[i], chart.label_style, column);
  }
}

// A value's dot along an axis of n dots. Values outside the range land
// outside the plot, a bounded way off, so that lines to them are cut at the
// edge instead of bent to it.
static i64 chart_dot_at(f32 v, Range r, i64 n) {
  f64 t = (static_cast<f64>(v) - r.lo) / (static_cast<f64>(r.hi) - r.lo);
  t = t > -8 ? (t < 9 ? t : 9) : -8;
  return chart_round(t * static_cast<f64>(n - 1));
}

Rect draw_chart(Buffer& buf, Rect area, const ChartData& chart) {
  area = intersect(area, buf.area());
  if (area.empty()) return Rect{};
  buf.fill(area, " ", chart.style);
  ChartExtent seen_x;
  ChartExtent seen_y;
  for (const Series& s : chart.series) {
    for (f32 v : s.y) seen_y.add(v);
    for (f32 v : s.x) seen_x.add(v);
  }
  Range rx = chart_range(chart.x, seen_x);
  Range ry = chart_range(chart.y, seen_y);

  Rect plot = area;
  char lo[16];
  char hi[16];
  Str y_lo = chart_number(ry.lo, lo);
  Str y_hi = chart_number(ry.hi, hi);
  u16 label_w = static_cast<u16>(max(y_lo.size(), y_hi.size()));
  u16 below = seen_x.any ? 2 : 1; // x numbers only mean something when there are x values
  if (chart.axes && area.w >= label_w + 3 && area.h >= below + 2) {
    u16 axis_x = static_cast<u16>(area.x + label_w);
    plot = Rect{static_cast<u16>(axis_x + 1), area.y, static_cast<u16>(area.w - label_w - 1),
                static_cast<u16>(area.h - below)};
    u16 axis_y = plot.bottom();
    buf.fill(Rect{axis_x, plot.y, 1, plot.h}, OAT_CHART_VLINE, chart.axis_style);
    buf.fill(Rect{plot.x, axis_y, plot.w, 1}, OAT_CHART_HLINE, chart.axis_style);
    buf.put(axis_x, axis_y, "\xe2\x94\x94", chart.axis_style); // U+2514
    buf.put(static_cast<u16>(axis_x - y_hi.size()), plot.y, y_hi, chart.axis_style);
    buf.put(static_cast<u16>(axis_x - y_lo.size()), static_cast<u16>(axis_y - 1), y_lo, chart.axis_style);
    if (seen_x.any) {
      Str x_lo = chart_number(rx.lo, lo);
      Str x_hi = chart_number(rx.hi, hi);
      u16 row = static_cast<u16>(axis_y + 1);
      // The low end from the left, as far as the high end leaves room.
      u16 hi_w = static_cast<u16>(min<usize>(x_hi.size(), plot.w));
      Rect left{plot.x, row, static_cast<u16>(plot.w - hi_w > 0 ? plot.w - hi_w - 1 : 0), 1};
      buf.put(plot.x, row, x_lo, chart.axis_style, left);
      buf.put(static_cast<u16>(plot.right() - hi_w), row, x_hi, chart.axis_style, chart_row(plot, row));
    }
  }

  i64 w = i64{plot.w} * 2;
  i64 h = i64{plot.h} * 4;
  for (const Series& ser : chart.series) {
    Style s{ser.color, chart.style.bg, 0};
    usize n = ser.x.empty() ? ser.y.size() : min(ser.x.size(), ser.y.size());
    bool joined = false; // the point before this one was drawn
    i64 px = 0;
    i64 py = 0;
    for (usize i = 0; i < n; ++i) {
      if (!chart_finite(ser.y[i]) || (!ser.x.empty() && !chart_finite(ser.x[i]))) {
        joined = false;
        continue;
      }
      i64 x = 0; // without x values, the points are spread evenly over the width
      if (!ser.x.empty()) x = chart_dot_at(ser.x[i], rx, w);
      else if (n > 1) x = static_cast<i64>(i * static_cast<usize>(w - 1) / (n - 1));
      i64 y = h - 1 - chart_dot_at(ser.y[i], ry, h);
      if (ser.plot == Plot::Dots || !joined) chart_dot(buf, plot, x, y, s, false);
      else chart_line(buf, plot, px, py, x, y, s, false);
      if (ser.plot == Plot::Area) {
        // Everything under the line: a column of dots under each of its dots.
        i64 from = joined ? px : x;
        for (i64 c = max<i64>(min(from, x), 0); c <= min(max(from, x), w - 1); ++c) {
          i64 top = from == x ? y : py + chart_scale(c - px, y - py, x - px);
          chart_line(buf, plot, c, top, c, h - 1, s, false);
        }
      }
      px = x;
      py = y;
      joined = true;
    }
  }

  if (!chart.legend) return plot;
  u32 name_w = 0;
  u32 names = 0;
  for (const Series& ser : chart.series) {
    name_w = max(name_w, text_width(ser.name));
    if (!ser.name.empty()) ++names;
  }
  if (names == 0 || name_w + 2 > plot.w || names > plot.h) return plot;
  Rect box{static_cast<u16>(plot.right() - name_w - 2), plot.y, static_cast<u16>(name_w + 2),
           static_cast<u16>(names)};
  buf.fill(box, " ", chart.style);
  u16 row = box.y;
  for (const Series& ser : chart.series) {
    if (ser.name.empty()) continue;
    Style s{ser.color, chart.style.bg, 0};
    buf.put(box.x, row, "\xe2\x80\xa2", s); // U+2022
    buf.put(static_cast<u16>(box.x + 2), row++, ser.name, s, box);
  }
  return plot;
}

void draw_waveform(Buffer& buf, Rect area, const WaveformData& wave) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", wave.style);
  ChartExtent seen;
  for (f32 v : wave.samples) seen.add(v);
  Range r = chart_range(wave.range, seen);
  u64 n = wave.samples.size();
  u64 w = u64{area.w} * 2;
  i64 h = i64{area.h} * 4;
  auto dot_y = [&](f32 v) { return h - 1 - chart_round(chart_unit(v, r) * static_cast<f64>(h - 1)); };

  bool joined = false;
  i64 px = 0;
  i64 py = 0;
  if (n <= w) { // fewer samples than dot columns: join them
    for (u64 i = 0; i < n; ++i) {
      f32 v = wave.samples[i];
      if (!chart_finite(v)) {
        joined = false;
        continue;
      }
      i64 x = n > 1 ? static_cast<i64>(i * (w - 1) / (n - 1)) : 0;
      i64 y = dot_y(v);
      chart_line(buf, area, joined ? px : x, joined ? py : y, x, y, wave.style, false);
      px = x;
      py = y;
      joined = true;
    }
    return;
  }
  for (u64 c = 0; c < w; ++c) {
    // From the last sample of the column before, so that the trace has no gaps.
    i64 top = joined ? py : h;
    i64 bottom = joined ? py : -1;
    joined = false;
    for (u64 i = c * n / w; i < (c + 1) * n / w; ++i) {
      if (!chart_finite(wave.samples[i])) continue;
      py = dot_y(wave.samples[i]);
      top = min(top, py);
      bottom = max(bottom, py);
      joined = true;
    }
    i64 x = static_cast<i64>(c);
    if (joined) chart_line(buf, area, x, top, x, bottom, wave.style, false);
  }
}

void draw_spectrum(Buffer& buf, Rect area, const SpectrumData& spectrum) {
  static constexpr Color RAMP[3] = {Color::rgb(70, 200, 110), Color::rgb(240, 215, 80),
                                    Color::rgb(235, 80, 70)};
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", spectrum.style);
  u64 n = spectrum.levels.size();
  if (n == 0) return;
  Span<const Color> ramp = spectrum.ramp.empty() ? Span<const Color>(RAMP) : spectrum.ramp;

  u64 w = area.w;
  u64 gap = spectrum.gap;
  u64 bw = spectrum.bar_width;
  bool merged = false; // each column shows several bands
  if (bw == 0) {
    bw = (w + gap) / n > gap ? (w + gap) / n - gap : 0;
    if (bw == 0) {
      gap = 0;
      bw = w / n;
    }
    if (bw == 0) {
      bw = 1;
      merged = true;
    }
  }
  u64 bars = merged ? w : min(n, (w + gap) / (bw + gap));
  for (u64 k = 0; k < bars; ++k) {
    u64 first = merged ? k * n / w : k;
    u64 end = merged ? (k + 1) * n / w : k + 1;
    f32 level = 0;
    f32 peak = 0;
    for (u64 i = first; i < end; ++i) {
      if (spectrum.levels[i] > level) level = spectrum.levels[i];
      if (i < spectrum.peaks.size() && spectrum.peaks[i] > peak) peak = spectrum.peaks[i];
    }
    Range unit{0, 1};
    u32 eighths = static_cast<u32>(chart_unit(level, unit) * area.h * 8 + 0.5);
    u16 x = static_cast<u16>(area.x + k * (bw + gap));
    for (u32 r = 0; r < area.h && eighths > r * 8; ++r) {
      Color c = ramp_color(ramp, area.h > 1 ? static_cast<f32>(r) / static_cast<f32>(area.h - 1) : 0);
      Rect row{x, static_cast<u16>(area.bottom() - 1 - r), static_cast<u16>(bw), 1};
      Style s{c, spectrum.style.bg, 0};
      widget_bar(buf, row, x, static_cast<u32>(bw), min(eighths - r * 8, 8u), s);
    }
    u32 held = static_cast<u32>(chart_unit(peak, unit) * area.h * 8 + 0.5);
    u32 row = held > 0 ? (held - 1) / 8 : 0;
    if (held > eighths && eighths <= row * 8) // only in a cell the bar has not reached
      buf.fill(Rect{x, static_cast<u16>(area.bottom() - 1 - row), static_cast<u16>(bw), 1},
               "\xe2\x94\x81", Style{spectrum.peak, spectrum.style.bg, 0}); // U+2501
  }
}

void draw_heatmap(Buffer& buf, Rect area, const HeatmapData& heat) {
  static constexpr Color RAMP[5] = {Color::rgb(0, 0, 4), Color::rgb(87, 16, 110), Color::rgb(188, 55, 84),
                                    Color::rgb(249, 142, 9), Color::rgb(252, 255, 164)};
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", heat.style);
  u64 rows = heat.columns > 0 ? heat.values.size() / heat.columns : 0;
  if (rows == 0) return;
  ChartExtent seen;
  for (f32 v : heat.values) seen.add(v);
  Range r = chart_range(heat.range, seen);
  Span<const Color> ramp = heat.ramp.empty() ? Span<const Color>(RAMP) : heat.ramp;

  for (u32 cy = 0; cy < area.h; ++cy) {
    u64 upper = u64{cy} * 2 * rows / (u64{area.h} * 2) * heat.columns;
    u64 lower = (u64{cy} * 2 + 1) * rows / (u64{area.h} * 2) * heat.columns;
    for (u32 cx = 0; cx < area.w; ++cx) {
      u64 col = u64{cx} * heat.columns / area.w;
      f32 a = heat.values[upper + col];
      f32 b = heat.values[lower + col];
      bool has_a = chart_finite(a);
      bool has_b = chart_finite(b);
      Color ca = ramp_color(ramp, static_cast<f32>(chart_unit(a, r)));
      Color cb = ramp_color(ramp, static_cast<f32>(chart_unit(b, r)));
      u16 x = static_cast<u16>(area.x + cx);
      u16 y = static_cast<u16>(area.y + cy);
      // One colour is a background; two are a half block over a background.
      if (has_a && has_b && ca == cb) buf.put(x, y, " ", Style{heat.style.fg, ca, 0});
      else if (has_a && has_b) buf.put(x, y, "\xe2\x96\x80", Style{ca, cb, 0}); // U+2580, the upper half
      else if (has_a) buf.put(x, y, "\xe2\x96\x80", Style{ca, heat.style.bg, 0});
      else if (has_b) buf.put(x, y, "\xe2\x96\x84", Style{cb, heat.style.bg, 0}); // U+2584, the lower half
    }
  }
}

void draw_eye(Buffer& buf, Rect area, const EyeData& eye) {
  static constexpr Color RAMP[4] = {Color::rgb(35, 70, 150), Color::rgb(40, 170, 220),
                                    Color::rgb(250, 230, 90), Color::rgb(255, 255, 255)};
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", eye.style);
  f64 span = static_cast<f64>(eye.period) * static_cast<f64>(eye.symbols); // samples across the width
  if (!(span >= 2) || !(span < 1e9)) return;
  ChartExtent seen;
  for (f32 v : eye.samples) seen.add(v);
  Range r = chart_range(eye.range, seen);
  Span<const Color> ramp = eye.ramp.empty() ? Span<const Color>(RAMP) : eye.ramp;

  i64 w = i64{area.w} * 2;
  i64 h = i64{area.h} * 4;
  Style s{Color{}, eye.style.bg, 0};
  bool joined = false;
  i64 px = 0;
  i64 py = 0;
  for (usize i = 0; i < eye.samples.size(); ++i) {
    f32 v = eye.samples[i];
    if (!chart_finite(v)) {
      joined = false;
      continue;
    }
    f64 turns = static_cast<f64>(i) / span;
    f64 phase = turns - static_cast<f64>(static_cast<u64>(turns)); // 0 to 1 across the width
    i64 x = min(static_cast<i64>(phase * static_cast<f64>(w)), w - 1);
    i64 y = h - 1 - chart_round(chart_unit(v, r) * static_cast<f64>(h - 1));
    if (!joined) {
      chart_dot(buf, area, x, y, s, true);
    } else if (x >= px) {
      chart_line(buf, area, px, py, x, y, s, true);
    } else { // the trace left on the right and comes back in on the left
      chart_line(buf, area, px, py, x + w, y, s, true);
      chart_line(buf, area, px - w, py, x, y, s, true);
    }
    px = x;
    py = y;
    joined = true;
  }

  // The counts become colours.
  u32 most = 1;
  for (u16 y = area.y; y < area.bottom(); ++y)
    for (u16 x = area.x; x < area.right(); ++x) most = max<u32>(most, buf.at(x, y).reserved);
  for (u16 y = area.y; y < area.bottom(); ++y) {
    for (u16 x = area.x; x < area.right(); ++x) {
      Cell& cell = buf.at(x, y);
      if (cell.reserved == 0) continue;
      f32 t = most > 1 ? static_cast<f32>(cell.reserved - 1) / static_cast<f32>(most - 1) : 1;
      cell.fg = ramp_color(ramp, t * (2 - t)); // lifts the low counts, which are most of the picture
      cell.reserved = 0;
    }
  }
}

void draw_histogram(Buffer& buf, Rect area, const HistogramData& hist) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", hist.style);
  u32 counts[512];
  u32 bins = min<u32>(min<u32>(hist.bins > 0 ? hist.bins : area.w, area.w), 512);
  for (u32 b = 0; b < bins; ++b) counts[b] = 0;
  ChartExtent seen;
  for (f32 v : hist.samples) seen.add(v);
  Range r = chart_range(hist.range, seen);

  u32 most = 0;
  for (f32 v : hist.samples) {
    f64 t = (static_cast<f64>(v) - r.lo) / (static_cast<f64>(r.hi) - r.lo);
    if (!(t >= 0 && t <= 1)) continue;
    u32 b = min(static_cast<u32>(t * bins), bins - 1);
    most = max(most, ++counts[b]);
  }
  if (most == 0) return;
  for (u32 b = 0; b < bins; ++b) {
    u32 x = area.x + b * area.w / bins;
    u32 end = area.x + (b + 1) * area.w / bins;
    u64 eighths = (static_cast<u64>(counts[b]) * area.h * 8 + most / 2) / most;
    widget_bar(buf, area, x, end - x, static_cast<u32>(eighths), hist.style);
  }
}

static bool chart_candle_ok(const Candle& k) {
  return chart_finite(k.open) && chart_finite(k.close) && chart_finite(k.low) && chart_finite(k.high);
}

void draw_candles(Buffer& buf, Rect area, const CandleData& data) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", data.style);
  usize n = data.candles.size();
  Span<const Candle> shown = data.candles.subspan(n > area.w ? n - area.w : 0);
  ChartExtent seen;
  for (const Candle& k : shown) {
    if (!chart_candle_ok(k)) continue;
    seen.add(k.low);
    seen.add(k.high);
  }
  Range r = chart_range(data.range, seen);
  u32 halves = u32{area.h} * 2;
  auto half = [&](f32 v) { return min(static_cast<u32>(chart_unit(v, r) * halves), halves - 1); };

  for (usize c = 0; c < shown.size(); ++c) {
    const Candle& k = shown[c];
    if (!chart_candle_ok(k)) continue;
    u32 body_lo = half(min(k.open, k.close));
    u32 body_hi = half(max(k.open, k.close));
    u32 wick_lo = min(half(k.low), body_lo);
    u32 wick_hi = max(half(k.high), body_hi);
    Style s{k.close >= k.open ? data.up : data.down, data.style.bg, 0};
    for (u32 row = wick_lo / 2; row <= wick_hi / 2; ++row) {
      bool body_below = row * 2 >= body_lo && row * 2 <= body_hi;
      bool body_above = row * 2 + 1 >= body_lo && row * 2 + 1 <= body_hi;
      bool wick_below = row * 2 >= wick_lo;
      bool wick_above = row * 2 + 1 <= wick_hi;
      u16 x = static_cast<u16>(area.x + c);
      u16 y = static_cast<u16>(area.bottom() - 1 - row);
      if (body_below && body_above) buf.put(x, y, " ", Style{s.fg, s.bg, attr::Reverse});
      else if (body_above) buf.put(x, y, "\xe2\x96\x80", s);                 // U+2580, the upper half
      else if (body_below) buf.put(x, y, "\xe2\x96\x84", s);                 // U+2584, the lower half
      else if (wick_below && wick_above) buf.put(x, y, OAT_CHART_VLINE, s);
      else if (wick_above) buf.put(x, y, "\xe2\x95\xb5", s);                 // U+2575, up from the middle
      else if (wick_below) buf.put(x, y, "\xe2\x95\xb7", s);                 // U+2577, down from the middle
    }
  }
}

#undef OAT_CHART_VLINE
#undef OAT_CHART_HLINE

} // namespace oat::tui
