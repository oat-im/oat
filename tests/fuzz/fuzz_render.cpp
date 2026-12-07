// A script of frames for tui::Terminal: text, every widget, every chart and
// split with rects chosen by the input, cursor moves, resizes and invalidates.
//
// Checks one sink call per frame inside the synchronized-update wrapper, that
// redrawing the same frame sends only the wrapper, that widgets draw inside
// their rect, that split's rects lie inside the parent without overlapping,
// and that a model terminal fed the output shows exactly what was drawn.
#include "fuzz.h"

#include <string>
#include <vector>

using namespace oat;
using namespace oat::tui;

namespace {

constexpr Str SYNC_ON = "\x1b[?2026h";
constexpr Str SYNC_OFF = "\x1b[?2026l";

struct Capture {
  std::string bytes;
  u32 calls = 0;
  static void sink(void* ctx, Span<const u8> b) {
    Capture* c = static_cast<Capture*>(ctx);
    c->bytes.assign(reinterpret_cast<const char*>(b.data()), b.size());
    ++c->calls;
  }
};

// ---------------------------------------------------------------------------
// The model terminal: CUP, SGR, the sync and cursor modes, APC and DCS
// skipped, and text printed one cluster at a time as next_cluster reads it.
// ---------------------------------------------------------------------------

constexpr u8 UNKNOWN = 0xff; // a cell whose content the model cannot know

struct ModelCell {
  std::string text;
  u8 width = UNKNOWN;
  Style style;
};

struct Model {
  u16 w = 0, h = 0;
  std::vector<ModelCell> cells;
  u16 cx = 0, cy = 0;
  bool cursor_known = false; // set by CUP inside the screen
  bool wrap_pending = false; // printed into the last column
  bool cursor_visible = false;
  bool sync = false;
  Style pen;

  void reset(u16 cols, u16 rows) {
    w = cols;
    h = rows;
    cells.assign(static_cast<usize>(w) * h, ModelCell{});
    cursor_known = false;
  }

  ModelCell& at(u32 x, u32 y) { return cells[y * w + x]; }

  static u32 number(Str p, u32 dflt) {
    if (p.empty()) return dflt;
    u32 v = 0;
    for (char c : p) {
      FUZZ_CHECK(c >= '0' && c <= '9');
      v = min(v * 10 + static_cast<u32>(c - '0'), 1000000u);
    }
    return v;
  }

  void sgr(Str params) {
    std::vector<u32> v;
    usize start = 0;
    for (usize i = 0; i <= params.size(); ++i) {
      if (i < params.size() && params[i] != ';') continue;
      v.push_back(number(params.substr(start, i - start), 0));
      start = i + 1;
    }
    static constexpr u8 ATTR_CODES[10] = {0, attr::Bold, attr::Dim, attr::Italic, attr::Underline,
                                          0, 0,          attr::Reverse, 0,         attr::Strike};
    for (usize i = 0; i < v.size(); ++i) {
      u32 p = v[i];
      if (p == 0) {
        pen = Style{};
      } else if (p < 10 && ATTR_CODES[p]) {
        pen.attrs |= ATTR_CODES[p];
      } else if ((p >= 30 && p <= 39) || (p >= 40 && p <= 49)) {
        Color& c = p < 40 ? pen.fg : pen.bg;
        u32 n = p % 10;
        if (n < 8) {
          c = Color::indexed(static_cast<u8>(n));
        } else if (n == 9) {
          c = Color{};
        } else {
          FUZZ_CHECK(i + 1 < v.size());
          if (v[i + 1] == 5) {
            FUZZ_CHECK(i + 2 < v.size() && v[i + 2] < 256);
            c = Color::indexed(static_cast<u8>(v[i + 2]));
            i += 2;
          } else {
            FUZZ_CHECK(v[i + 1] == 2 && i + 4 < v.size());
            FUZZ_CHECK(v[i + 2] < 256 && v[i + 3] < 256 && v[i + 4] < 256);
            c = Color::rgb(static_cast<u8>(v[i + 2]), static_cast<u8>(v[i + 3]), static_cast<u8>(v[i + 4]));
            i += 4;
          }
        }
      } else if ((p >= 90 && p <= 97) || (p >= 100 && p <= 107)) {
        (p < 100 ? pen.fg : pen.bg) = Color::indexed(static_cast<u8>(8 + p % 10));
      } else {
        FUZZ_CHECK(false); // not something the renderer sends
      }
    }
  }

  // Printing over half of a wide glyph breaks the other half.
  void overwrite(u32 x) {
    ModelCell& c = at(x, cy);
    if (c.width == 0 && x > 0) at(x - 1, cy).width = UNKNOWN;
    if (c.width == 2 && x + 1 < w) at(x + 1, cy).width = UNKNOWN;
  }

  void print(Str run) {
    for (u32 i = 0; i < run.size();) {
      Cluster c = next_cluster(run, &i);
      FUZZ_CHECK(c.width > 0);
      FUZZ_CHECK(cursor_known && !wrap_pending && cx + c.width <= w);
      for (u32 k = 0; k < c.width; ++k) overwrite(cx + k);
      ModelCell& cell = at(cx, cy);
      cell.text.assign(c.text);
      cell.width = c.width;
      cell.style = pen;
      if (c.width == 2) at(cx + 1u, cy) = ModelCell{"", 0, pen};
      if (cx + c.width == w) wrap_pending = true;
      else cx = static_cast<u16>(cx + c.width);
    }
  }

  // Bytes up to and including the string terminator ESC '\'.
  static usize skip_string(Str s, usize i) {
    usize end = s.find("\x1b\\", i);
    FUZZ_CHECK(end != Str::npos);
    return end + 2;
  }

  void feed(Str s) {
    usize i = 0;
    while (i < s.size()) {
      u8 b = static_cast<u8>(s[i]);
      if (b != 0x1b) {
        FUZZ_CHECK(b >= 0x20 && b != 0x7f); // no C0 control or DEL in the output
        usize end = s.find('\x1b', i);
        if (end == Str::npos) end = s.size();
        print(s.substr(i, end - i));
        i = end;
        continue;
      }
      FUZZ_CHECK(i + 1 < s.size());
      char intro = s[i + 1];
      if (intro == '_' || intro == 'P') {
        i = skip_string(s, i + 2);
        continue;
      }
      FUZZ_CHECK(intro == '[');
      usize j = i + 2;
      bool priv = j < s.size() && s[j] == '?';
      if (priv) ++j;
      usize start = j;
      while (j < s.size() && ((s[j] >= '0' && s[j] <= '9') || s[j] == ';')) ++j;
      FUZZ_CHECK(j < s.size());
      Str params = s.substr(start, j - start);
      char final = s[j];
      i = j + 1;
      if (priv) {
        FUZZ_CHECK(final == 'h' || final == 'l');
        bool on = final == 'h';
        if (params == "2026") {
          FUZZ_CHECK(sync != on);
          sync = on;
        } else {
          FUZZ_CHECK(params == "25");
          cursor_visible = on;
        }
      } else if (final == 'H') {
        usize semi = params.find(';');
        FUZZ_CHECK(semi != Str::npos);
        u32 row = number(params.substr(0, semi), 1), col = number(params.substr(semi + 1), 1);
        FUZZ_CHECK(row >= 1 && col >= 1);
        cursor_known = row <= h && col <= w;
        cx = static_cast<u16>(min<u32>(col, w ? w : 1) - 1);
        cy = static_cast<u16>(min<u32>(row, h ? h : 1) - 1);
        wrap_pending = false;
      } else {
        FUZZ_CHECK(final == 'm');
        sgr(params);
      }
    }
  }
};

Color shown_color(Color c, ColorDepth depth) {
  if (c.kind == ColorKind::Default) return Color{};
  if (c.kind == ColorKind::Rgb && depth == ColorDepth::Indexed256) return Color::indexed(rgb_to_256(c.r, c.g, c.b));
  return c;
}

void compare(Model& m, const Terminal& t) {
  FUZZ_CHECK(m.w == t.front.w && m.h == t.front.h);
  for (u16 y = 0; y < m.h; ++y) {
    for (u16 x = 0; x < m.w; ++x) {
      const Cell& want = t.front.at(x, y);
      const ModelCell& got = m.at(x, y);
      FUZZ_CHECK(got.width == want.width);
      if (want.width == 0) continue;
      FUZZ_CHECK(got.text == want.str());
      Style s = want.style();
      FUZZ_CHECK(got.style.attrs == (s.attrs & 63));
      FUZZ_CHECK(got.style.fg == shown_color(s.fg, t.caps.depth));
      FUZZ_CHECK(got.style.bg == shown_color(s.bg, t.caps.depth));
    }
  }
  FUZZ_CHECK(!m.sync);
  FUZZ_CHECK(m.pen == Style{});
  FUZZ_CHECK(m.cursor_visible == t.cursor_wanted);
  if (t.cursor_wanted && t.cursor_x < m.w && t.cursor_y < m.h)
    FUZZ_CHECK(m.cx == t.cursor_x && m.cy == t.cursor_y && !m.wrap_pending);
}

// ---------------------------------------------------------------------------
// The script
// ---------------------------------------------------------------------------

Rect rect(fuzz::Reader& r) {
  Rect out;
  out.x = fuzz::coord(r);
  out.y = fuzz::coord(r);
  out.w = fuzz::coord(r);
  out.h = fuzz::coord(r);
  return out;
}

Color color(fuzz::Reader& r) {
  u8 k = r.byte();
  switch (k % 4) {
  case 0: return Color{};
  case 1: return Color::indexed(r.byte());
  default: return Color::rgb(r.byte(), r.byte(), r.byte());
  }
}

Style style(fuzz::Reader& r) {
  Style s;
  s.fg = color(r);
  s.bg = color(r);
  s.attrs = r.byte();
  return s;
}

// Short strings, often with wide, combining and emoji clusters.
Str text(fuzz::Reader& r) { return r.str(r.byte() % 48); }

// Numbers for the charts: small ones mostly, and the ones that are no numbers.
std::vector<f32> numbers(fuzz::Reader& r, u32 max_count) {
  std::vector<f32> out(r.byte() % (max_count + 1));
  for (f32& v : out) {
    u8 b = r.byte();
    if (b == 0xff) v = __builtin_nanf("");
    else if (b == 0xfe) v = __builtin_inff();
    else if (b == 0xfd) v = -__builtin_inff();
    else if (b == 0xfc) v = 3e38f;
    else if (b == 0xfb) v = -3e38f;
    else v = static_cast<f32>(static_cast<i8>(b)) / 16;
  }
  return out;
}

Range range(fuzz::Reader& r) {
  std::vector<f32> v = numbers(r, 2);
  return v.size() == 2 ? Range{v[0], v[1]} : Range{};
}

std::vector<Color> colors(fuzz::Reader& r) {
  std::vector<Color> out(r.byte() % 4);
  for (Color& c : out) c = color(r);
  return out;
}

std::vector<Str> texts(fuzz::Reader& r, u32 max_count) {
  std::vector<Str> v(r.byte() % (max_count + 1));
  for (Str& s : v) s = text(r);
  return v;
}

Option<u32> selection(fuzz::Reader& r) {
  u8 b = r.byte();
  if (b & 1) return none;
  return (b & 2) ? r.u32le() : static_cast<u32>(b >> 2);
}

Constraint constraint(fuzz::Reader& r) {
  u8 k = r.byte();
  u16 v = (k & 4) ? fuzz::coord(r) : static_cast<u16>(r.byte());
  return Constraint{static_cast<ConstraintKind>(k % 4), v};
}

void check_split(fuzz::Reader& r) {
  Rect parent = rect(r);
  Direction dir = (r.byte() & 1) ? Direction::Vertical : Direction::Horizontal;
  u16 spacing = static_cast<u16>(r.byte() % 4);
  Constraint cs[8];
  Rect out[8];
  u32 n = r.byte() % 9;
  for (u32 i = 0; i < n; ++i) cs[i] = constraint(r);
  split(parent, dir, Span<const Constraint>(cs, n), Span<Rect>(out, n), spacing);
  for (u32 i = 0; i < n; ++i) {
    FUZZ_CHECK(fuzz::inside(out[i], parent));
    // The other axis is spanned whole, up to column or row 65535.
    u16 full_w = min<u16>(parent.w, static_cast<u16>(0xffff - parent.x));
    u16 full_h = min<u16>(parent.h, static_cast<u16>(0xffff - parent.y));
    if (dir == Direction::Horizontal) FUZZ_CHECK(out[i].y == parent.y && out[i].h == full_h);
    else FUZZ_CHECK(out[i].x == parent.x && out[i].w == full_w);
    for (u32 k = 0; k < i; ++k) FUZZ_CHECK(intersect(out[i], out[k]).empty() || out[i].empty() || out[k].empty());
  }
}

// What a widget may change outside its rect: the other half of a wide glyph
// it broke, which becomes a blank.
void check_drawn_inside(const std::vector<Cell>& before, const Buffer& b, Rect area) {
  for (u16 y = 0; y < b.h; ++y) {
    for (u16 x = 0; x < b.w; ++x) {
      if (fuzz::inside(Rect{x, y, 1, 1}, area)) continue;
      const Cell& old = before[static_cast<u32>(y) * b.w + x];
      const Cell& now = b.at(x, y);
      if (old == now) continue;
      FUZZ_CHECK(old.width != 1 && now.width == 1 && now.str() == " ");
    }
  }
}

struct Script {
  Terminal* t;

  void op(fuzz::Reader& r) {
    Buffer& b = t->back;
    u8 kind = r.byte();
    if (kind % 21 == 9) return check_split(r);
    if (kind % 21 == 10) {
      if (kind & 16) t->hide_cursor();
      else t->show_cursor(fuzz::coord(r), fuzz::coord(r));
      return;
    }
    Rect area = rect(r);
    std::vector<Cell> before(b.cells, b.cells + b.count());
    switch (kind % 21) {
    case 0: {
      Style s = style(r);
      Str str = text(r);
      if (kind & 16) {
        area = Rect{area.x, area.y, 1, 1};
        b.put(area.x, area.y, str, s);
        area.w = 0xffff;
      } else {
        Rect clip = rect(r);
        b.put(area.x, area.y, str, s, clip);
        area = clip;
      }
      break;
    }
    case 1: {
      BlockData d;
      d.title = text(r);
      d.borders = r.byte();
      d.type = static_cast<BorderType>(r.byte() % 4);
      d.style = style(r);
      d.border_style = style(r);
      d.title_style = style(r);
      Rect inner = draw_block(b, area, d);
      FUZZ_CHECK(fuzz::inside(inner, area) && fuzz::inside(inner, b.area()));
      break;
    }
    case 2: {
      ParagraphData p;
      p.text = r.str(r.byte());
      p.style = style(r);
      p.wrap = r.byte() & 1;
      p.scroll = r.byte();
      draw_paragraph(b, area, p);
      break;
    }
    case 3: {
      std::vector<Str> items = texts(r, 12);
      ListData l;
      l.items = Span<const Str>(items.data(), items.size());
      l.selected = selection(r);
      l.offset = (r.byte() & 1) ? r.u32le() : r.byte();
      l.style = style(r);
      l.selected_style = style(r);
      l.highlight = text(r);
      draw_list(b, area, l);
      break;
    }
    case 4: {
      u32 ncols = r.byte() % 6;
      Constraint widths[5];
      for (u32 i = 0; i < ncols; ++i) widths[i] = constraint(r);
      std::vector<Str> header;
      if (ncols > 0 && (r.byte() & 1)) {
        header.resize(ncols);
        for (Str& s : header) s = text(r);
      }
      std::vector<Str> cells = texts(r, 20);
      TableData td;
      td.widths = Span<const Constraint>(widths, ncols);
      td.header = Span<const Str>(header.data(), header.size());
      td.cells = Span<const Str>(cells.data(), cells.size());
      td.selected = selection(r);
      td.offset = r.byte();
      td.spacing = static_cast<u16>((r.byte() & 1) ? fuzz::coord(r) : r.byte() % 3);
      td.style = style(r);
      td.header_style = style(r);
      td.selected_style = style(r);
      draw_table(b, area, td);
      break;
    }
    case 5: {
      std::vector<Str> titles = texts(r, 8);
      TabsData td;
      td.titles = Span<const Str>(titles.data(), titles.size());
      td.selected = r.byte();
      if (r.byte() & 1) td.divider = text(r);
      td.style = style(r);
      td.selected_style = style(r);
      draw_tabs(b, area, td);
      break;
    }
    case 6: {
      static constexpr f64 SPECIAL[] = {0, 1, -1, 2, 0.5, 0.0625, 0.999, __builtin_nan(""),
                                        __builtin_inf(), -__builtin_inf(), 1e300};
      GaugeData g;
      u8 k = r.byte();
      g.ratio = (k & 1) ? SPECIAL[(k >> 1) % array_count(SPECIAL)] : r.u16le() / 65535.0;
      if (r.byte() & 1) g.label = text(r);
      g.bar = color(r);
      g.style = style(r);
      draw_gauge(b, area, g);
      break;
    }
    case 7: {
      std::vector<Str> lines = texts(r, 16);
      LogData l;
      l.lines = Span<const Str>(lines.data(), lines.size());
      l.style = style(r);
      l.wrap = r.byte() & 1;
      draw_log(b, area, l);
      break;
    }
    case 8: {
      std::vector<u32> values(r.byte() % 64);
      bool big = r.byte() & 1;
      for (u32& v : values) v = big ? r.u32le() : r.byte();
      SparklineData s;
      s.values = Span<const u32>(values.data(), values.size());
      s.max = (r.byte() & 1) ? r.u32le() : 0;
      s.style = style(r);
      s.braille = r.byte() & 1;
      draw_sparkline(b, area, s);
      break;
    }
    case 11: {
      std::vector<f32> values = numbers(r, 24);
      std::vector<Str> labels = texts(r, 8);
      std::vector<Color> cs = colors(r);
      BarChartData d;
      d.values = Span<const f32>(values.data(), values.size());
      d.labels = Span<const Str>(labels.data(), labels.size());
      d.colors = Span<const Color>(cs.data(), cs.size());
      d.max = range(r).hi;
      d.bar_width = r.byte() % 6;
      d.gap = r.byte() % 4;
      u8 flags = r.byte();
      d.numbers = flags & 1;
      d.horizontal = flags & 2;
      d.style = style(r);
      draw_bar_chart(b, area, d);
      break;
    }
    case 12: {
      std::vector<f32> ys[2] = {numbers(r, 32), numbers(r, 32)};
      std::vector<f32> xs = numbers(r, 32);
      Series series[2];
      for (u32 i = 0; i < 2; ++i) {
        series[i].y = Span<const f32>(ys[i].data(), ys[i].size());
        if (r.byte() & 1) series[i].x = Span<const f32>(xs.data(), xs.size());
        series[i].name = text(r);
        series[i].color = color(r);
        series[i].plot = static_cast<Plot>(r.byte() % 3);
      }
      ChartData d;
      d.series = Span<const Series>(series, r.byte() % 3);
      d.x = range(r);
      d.y = range(r);
      u8 flags = r.byte();
      d.axes = flags & 1;
      d.legend = flags & 2;
      d.style = style(r);
      Rect plot = draw_chart(b, area, d);
      FUZZ_CHECK(plot.empty() || fuzz::inside(plot, area));
      break;
    }
    case 13: {
      std::vector<f32> samples = numbers(r, 200);
      WaveformData d;
      d.samples = Span<const f32>(samples.data(), samples.size());
      d.range = range(r);
      d.style = style(r);
      draw_waveform(b, area, d);
      break;
    }
    case 14: {
      std::vector<f32> levels = numbers(r, 100);
      std::vector<f32> peaks = numbers(r, 100);
      std::vector<Color> ramp = colors(r);
      SpectrumData d;
      d.levels = Span<const f32>(levels.data(), levels.size());
      d.peaks = Span<const f32>(peaks.data(), peaks.size());
      d.ramp = Span<const Color>(ramp.data(), ramp.size());
      d.bar_width = r.byte() % 5;
      d.gap = r.byte() % 3;
      d.peak = color(r);
      d.style = style(r);
      draw_spectrum(b, area, d);
      break;
    }
    case 15: {
      std::vector<f32> values = numbers(r, 120);
      std::vector<Color> ramp = colors(r);
      HeatmapData d;
      d.values = Span<const f32>(values.data(), values.size());
      d.columns = (r.byte() & 1) ? r.u32le() : r.byte() % 16;
      d.range = range(r);
      d.ramp = Span<const Color>(ramp.data(), ramp.size());
      d.style = style(r);
      draw_heatmap(b, area, d);
      break;
    }
    case 16: {
      std::vector<f32> samples = numbers(r, 200);
      std::vector<f32> shape = numbers(r, 2);
      std::vector<Color> ramp = colors(r);
      EyeData d;
      d.samples = Span<const f32>(samples.data(), samples.size());
      if (shape.size() > 0) d.period = shape[0];
      if (shape.size() > 1) d.symbols = shape[1];
      d.range = range(r);
      d.ramp = Span<const Color>(ramp.data(), ramp.size());
      d.style = style(r);
      draw_eye(b, area, d);
      for (u32 i = 0; i < b.count(); ++i) FUZZ_CHECK(b.cells[i].reserved == 0);
      break;
    }
    case 17: {
      std::vector<f32> samples = numbers(r, 200);
      HistogramData d;
      d.samples = Span<const f32>(samples.data(), samples.size());
      d.range = range(r);
      d.bins = (r.byte() & 1) ? r.u16le() : 0;
      d.style = style(r);
      draw_histogram(b, area, d);
      break;
    }
    case 18: {
      std::vector<f32> values = numbers(r, 120);
      std::vector<Candle> candles(values.size() / 4);
      for (usize i = 0; i < candles.size(); ++i)
        candles[i] = Candle{values[i * 4], values[i * 4 + 1], values[i * 4 + 2], values[i * 4 + 3]};
      CandleData d;
      d.candles = Span<const Candle>(candles.data(), candles.size());
      d.range = range(r);
      d.up = color(r);
      d.down = color(r);
      d.style = style(r);
      draw_candles(b, area, d);
      break;
    }
    case 19: {
      Style s = style(r);
      i32 p[4];
      for (i32& v : p) v = (r.byte() & 1) ? static_cast<i32>(r.u32le()) : static_cast<i8>(r.byte());
      if (r.byte() & 1) plot_dot(b, area, p[0], p[1], s);
      else plot_line(b, area, p[0], p[1], p[2], p[3], s);
      break;
    }
    default: {
      Style s = style(r);
      if (kind & 16) b.set_style(area, s);
      else b.fill(area, text(r), s);
      break;
    }
    }
    check_drawn_inside(before, b, area);
  }
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  fuzz::Reader r{data, size};
  Allocator a = heap();
  Capture cap;
  Caps caps;
  u8 c = r.byte();
  caps.graphics = static_cast<Graphics>(c % 3);
  caps.depth = (c & 4) ? ColorDepth::TrueColor : ColorDepth::Indexed256;
  u16 cols = r.byte() % 41, rows = r.byte() % 25;
  Terminal t = Terminal::create(cols, rows, caps, Capture::sink, &cap, a);
  Model model;
  model.reset(cols, rows);
  Script script{&t};

  for (u32 frame = 0; frame < 64 && !r.done(); ++frame) {
    u8 f = r.byte();
    if ((f & 7) == 1) {
      cols = r.byte() % 41;
      rows = r.byte() % 25;
      t.resize(cols, rows, a);
      model.reset(cols, rows);
    } else if ((f & 7) == 2) {
      t.invalidate();
    }
    usize start = r.pos;
    u32 nops = (f >> 3) % 9;
    for (u32 pass = 0; pass < 2; ++pass) {
      r.pos = start;
      t.begin_frame();
      for (u32 i = 0; i < nops; ++i) script.op(r);
      u32 calls = cap.calls;
      t.end_frame(a);
      FUZZ_CHECK(cap.calls == calls + 1);
      Str out = cap.bytes;
      FUZZ_CHECK(out.starts_with(SYNC_ON) && out.ends_with(SYNC_OFF));
      if (pass == 1) FUZZ_CHECK(out.size() == SYNC_ON.size() + SYNC_OFF.size());
      model.feed(out);
      compare(model, t);
    }
  }
  t.destroy(a);
  return 0;
}
