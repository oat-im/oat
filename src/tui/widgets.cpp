// src/tui/widgets.cpp - the starter widgets.

namespace oat::tui {

static Cluster widget_glyph(u32 cp, char (&bytes)[4]) {
  u32 n = utf8_encode(cp, bytes);
  return Cluster{Str(bytes, n), 1};
}

static Rect widget_row(Rect area, u32 row) {
  return Rect{area.x, static_cast<u16>(area.y + row), area.w, 1};
}

u32 scroll_to_show(u32 offset, Option<u32> selected, u32 rows) {
  if (!selected || rows == 0) return offset;
  if (*selected < offset) return *selected;
  if (*selected - offset >= rows) return *selected - rows + 1;
  return offset;
}

Rect draw_block(Buffer& buf, Rect area, const BlockData& block) {
  static constexpr Str GLYPHS[4][6] = {
      {"\xe2\x94\x80", "\xe2\x94\x82", "\xe2\x94\x8c", "\xe2\x94\x90", "\xe2\x94\x94", "\xe2\x94\x98"},
      {"\xe2\x94\x80", "\xe2\x94\x82", "\xe2\x95\xad", "\xe2\x95\xae", "\xe2\x95\xb0", "\xe2\x95\xaf"},
      {"\xe2\x95\x90", "\xe2\x95\x91", "\xe2\x95\x94", "\xe2\x95\x97", "\xe2\x95\x9a", "\xe2\x95\x9d"},
      {"\xe2\x94\x81", "\xe2\x94\x83", "\xe2\x94\x8f", "\xe2\x94\x93", "\xe2\x94\x97", "\xe2\x94\x9b"},
  };
  area = layout_clamp(area);
  if (area.empty()) return Rect{};
  const Str* g = GLYPHS[static_cast<u8>(block.type)];
  u8 b = block.borders;
  Style bs = block.border_style;
  buf.fill(area, " ", block.style);

  u16 right = static_cast<u16>(area.right() - 1);
  u16 bottom = static_cast<u16>(area.bottom() - 1);
  if (b & border::Top) buf.fill(Rect{area.x, area.y, area.w, 1}, g[0], bs);
  if (b & border::Bottom) buf.fill(Rect{area.x, bottom, area.w, 1}, g[0], bs);
  if (b & border::Left) buf.fill(Rect{area.x, area.y, 1, area.h}, g[1], bs);
  if (b & border::Right) buf.fill(Rect{right, area.y, 1, area.h}, g[1], bs);
  if ((b & border::Top) && (b & border::Left)) buf.put(area.x, area.y, g[2], bs);
  if ((b & border::Top) && (b & border::Right)) buf.put(right, area.y, g[3], bs);
  if ((b & border::Bottom) && (b & border::Left)) buf.put(area.x, bottom, g[4], bs);
  if ((b & border::Bottom) && (b & border::Right)) buf.put(right, bottom, g[5], bs);

  u16 l = (b & border::Left) ? 1 : 0;
  u16 r = (b & border::Right) ? 1 : 0;
  u16 t = (b & border::Top) ? 1 : 0;
  u16 d = (b & border::Bottom) ? 1 : 0;
  u16 iw = area.w > l + r ? static_cast<u16>(area.w - l - r) : 0;
  u16 ih = area.h > t + d ? static_cast<u16>(area.h - t - d) : 0;
  if (!block.title.empty() && iw > 0) {
    u16 tx = static_cast<u16>(area.x + l);
    buf.put(tx, area.y, block.title, block.title_style, Rect{tx, area.y, iw, 1});
  }
  if (iw == 0 || ih == 0) return Rect{};
  return intersect(Rect{static_cast<u16>(area.x + l), static_cast<u16>(area.y + t), iw, ih},
                   buf.area());
}

u32 wrapped_height(Str text, u16 width) {
  u32 rows = 0;
  for (u32 i = 0; i < text.size(); ++rows) wrap_next_line(text, &i, width);
  return rows;
}

void draw_paragraph(Buffer& buf, Rect area, const ParagraphData& p) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", p.style);
  u32 row = 0;
  for (u32 i = 0; i < p.text.size();) {
    Str line;
    if (p.wrap) {
      line = wrap_next_line(p.text, &i, area.w);
    } else {
      usize nl = p.text.find('\n', i);
      if (nl == Str::npos) nl = p.text.size();
      line = p.text.substr(i, nl - i);
      i = static_cast<u32>(nl < p.text.size() ? nl + 1 : nl);
    }
    if (row >= p.scroll) {
      u32 y = row - p.scroll;
      if (y >= area.h) break;
      buf.put(area.x, static_cast<u16>(area.y + y), line, p.style, area);
    }
    ++row;
  }
}

u32 draw_list(Buffer& buf, Rect area, const ListData& list) {
  u32 offset = scroll_to_show(list.offset, list.selected, area.h);
  area = intersect(area, buf.area());
  if (area.empty()) return offset;
  buf.fill(area, " ", list.style);
  u16 indent = static_cast<u16>(min<u32>(text_width(list.highlight), area.w));
  for (u32 r = 0; r < area.h; ++r) {
    u32 i = offset + r;
    if (i >= list.items.size()) break;
    Rect row = widget_row(area, r);
    bool sel = list.selected && *list.selected == i;
    Style s = sel ? list.selected_style : list.style;
    if (sel) {
      buf.fill(row, " ", s);
      buf.put(row.x, row.y, list.highlight, s, row);
    }
    buf.put(static_cast<u16>(row.x + indent), row.y, list.items[i], s, row);
  }
  return offset;
}

u32 draw_table(Buffer& buf, Rect area, const TableData& t) {
  usize ncols = t.widths.size();
  OAT_ASSERT(ncols <= 64);
  OAT_ASSERT(t.header.empty() || t.header.size() == ncols);
  bool has_header = !t.header.empty();
  u32 body = area.h > (has_header ? 1u : 0u) ? area.h - (has_header ? 1u : 0u) : 0;
  u32 offset = scroll_to_show(t.offset, t.selected, body);
  area = intersect(area, buf.area());
  if (area.empty() || ncols == 0) return offset;
  buf.fill(area, " ", t.style);

  Rect cols[64];
  split(area, Direction::Horizontal, t.widths, Span<Rect>(cols, ncols), t.spacing);
  u32 nrows = static_cast<u32>(t.cells.size() / ncols);
  u32 y = 0;
  if (has_header) {
    Rect row = widget_row(area, y++);
    buf.fill(row, " ", t.header_style);
    for (usize c = 0; c < ncols; ++c)
      buf.put(cols[c].x, row.y, t.header[c], t.header_style, intersect(cols[c], row));
  }
  for (u32 r = offset; r < nrows && y < area.h; ++r, ++y) {
    Rect row = widget_row(area, y);
    Style s = t.selected && *t.selected == r ? t.selected_style : t.style;
    buf.fill(row, " ", s);
    for (usize c = 0; c < ncols; ++c)
      buf.put(cols[c].x, row.y, t.cells[r * ncols + c], s, intersect(cols[c], row));
  }
  return offset;
}

void draw_tabs(Buffer& buf, Rect area, const TabsData& tabs) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  Rect row = widget_row(area, 0);
  buf.fill(row, " ", tabs.style);
  u16 x = row.x;
  for (u32 i = 0; i < tabs.titles.size() && x < row.right(); ++i) {
    x = buf.put(x, row.y, " ", tabs.style, row);
    x = buf.put(x, row.y, tabs.titles[i], i == tabs.selected ? tabs.selected_style : tabs.style, row);
    x = buf.put(x, row.y, " ", tabs.style, row);
    if (i + 1 < tabs.titles.size()) x = buf.put(x, row.y, tabs.divider, tabs.style, row);
  }
}

Option<u32> tab_at(Rect area, const TabsData& tabs, u16 x, u16 y) {
  if (area.empty() || y != area.y || x < area.x || x >= area.right()) return none;
  u32 at = area.x;
  for (u32 i = 0; i < tabs.titles.size() && at <= x; ++i) {
    u32 end = at + 2 + text_width(tabs.titles[i]);
    if (x < end) return i;
    at = end + text_width(tabs.divider);
  }
  return none;
}

void draw_gauge(Buffer& buf, Rect area, const GaugeData& gauge) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  f64 ratio = gauge.ratio > 0 ? (gauge.ratio < 1 ? gauge.ratio : 1) : 0; // NaN is 0
  u32 eighths = static_cast<u32>(ratio * area.w * 8 + 0.5);
  u32 full = eighths / 8;
  u32 part = eighths % 8;
  Style filled{gauge.style.fg, gauge.bar, gauge.style.attrs};
  Style edge{gauge.bar, gauge.style.bg, 0};

  buf.fill(area, " ", gauge.style);
  buf.fill(Rect{area.x, area.y, static_cast<u16>(full), area.h}, " ", filled);
  if (part > 0 && full < area.w) {
    char bytes[4];
    Cluster g = widget_glyph(0x2590 - part, bytes); // U+258F is one eighth, U+2589 seven
    for (u16 y = area.y; y < area.bottom(); ++y) buf.set(static_cast<u16>(area.x + full), y, g, edge);
  }

  char pct[5];
  Str label = gauge.label;
  if (label.empty()) {
    u32 v = static_cast<u32>(ratio * 100 + 0.5);
    u32 n = 0;
    if (v >= 100) pct[n++] = '1';
    if (v >= 10) pct[n++] = static_cast<char>('0' + v / 10 % 10);
    pct[n++] = static_cast<char>('0' + v % 10);
    pct[n++] = '%';
    label = Str(pct, n);
  }
  u32 lw = text_width(label);
  u32 col = area.x + (lw < area.w ? (area.w - lw) / 2 : 0);
  u16 y = static_cast<u16>(area.y + area.h / 2);
  for (u32 i = 0; i < label.size();) {
    Cluster c = next_cluster(label, &i);
    if (c.width == 0) continue;
    if (col + c.width > area.right()) break;
    Style s = col - area.x < full ? filled : gauge.style;
    buf.set(static_cast<u16>(col), y, c, s);
    col += c.width;
  }
}

void draw_log(Buffer& buf, Rect area, const LogData& log) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", log.style);
  usize n = log.lines.size();
  usize first = n > area.h ? n - area.h : 0;
  u32 skip = 0; // rows of the first line that are scrolled off the top
  if (log.wrap) {
    u32 rows = 0;
    first = n;
    while (first > 0 && rows < area.h) {
      --first;
      rows += max<u32>(1, wrapped_height(log.lines[first], area.w));
    }
    skip = rows > area.h ? rows - area.h : 0;
  }
  u32 y = 0;
  for (usize k = first; k < n && y < area.h; ++k) {
    Str text = log.lines[k];
    if (!log.wrap || text.empty()) {
      buf.put(area.x, static_cast<u16>(area.y + y++), text, log.style, area);
      continue;
    }
    for (u32 i = 0; i < text.size() && y < area.h;) {
      Str line = wrap_next_line(text, &i, area.w);
      if (skip > 0) {
        --skip;
        continue;
      }
      buf.put(area.x, static_cast<u16>(area.y + y++), line, log.style, area);
    }
  }
}

// A bar w columns wide that rises `eighths` eighths of a row from the bottom
// of area. Whole cells are reversed spaces, which a terminal fills from edge
// to edge; a block glyph is only used for the part of a cell at the top.
static void widget_bar(Buffer& buf, Rect area, u32 x, u32 w, u32 eighths, Style s) {
  u32 full = min<u32>(eighths / 8, area.h);
  u16 top = static_cast<u16>(area.bottom() - full);
  Rect solid{static_cast<u16>(x), top, static_cast<u16>(w), static_cast<u16>(full)};
  buf.fill(solid, " ", Style{s.fg, s.bg, static_cast<u8>(s.attrs ^ attr::Reverse)});
  if (eighths % 8 == 0 || full >= area.h) return;
  char bytes[4]; // U+2581 is one eighth, U+2587 seven
  Rect part{solid.x, static_cast<u16>(top - 1), solid.w, 1};
  buf.fill(part, widget_glyph(0x2580 + eighths % 8, bytes).text, s);
}

static u32 spark_level(u32 v, u32 max, u32 levels) {
  if (max == 0) return 0;
  u64 l = (static_cast<u64>(min(v, max)) * levels + max / 2) / max;
  return static_cast<u32>(l);
}

void draw_sparkline(Buffer& buf, Rect area, const SparklineData& spark) {
  area = intersect(area, buf.area());
  if (area.empty()) return;
  buf.fill(area, " ", spark.style);
  usize per_cell = spark.braille ? 2 : 1;
  usize cap = static_cast<usize>(area.w) * per_cell;
  usize n = spark.values.size();
  Span<const u32> shown = spark.values.subspan(n > cap ? n - cap : 0);
  u32 top = spark.max;
  if (top == 0)
    for (u32 v : shown) top = max(top, v);
  u32 dots = spark.braille ? 4 : 8;
  u32 levels = static_cast<u32>(area.h) * dots;

  for (usize c = 0; c * per_cell < shown.size(); ++c) {
    u32 left = spark_level(shown[c * per_cell], top, levels);
    if (!spark.braille) {
      widget_bar(buf, area, static_cast<u32>(area.x + c), 1, left, spark.style);
      continue;
    }
    u32 right = 0;
    if (c * 2 + 1 < shown.size()) right = spark_level(shown[c * 2 + 1], top, levels);
    for (u32 r = 0; r < area.h; ++r) {
      static constexpr u8 LEFT[5] = {0, 0x40, 0x44, 0x46, 0x47};
      static constexpr u8 RIGHT[5] = {0, 0x80, 0xa0, 0xb0, 0xb8};
      u32 base = r * dots;
      u32 l = left > base ? min(left - base, dots) : 0;
      u32 rr = right > base ? min(right - base, dots) : 0;
      u32 bits = static_cast<u32>(LEFT[l]) | RIGHT[rr];
      if (bits == 0) continue;
      char bytes[4];
      buf.set(static_cast<u16>(area.x + c), static_cast<u16>(area.bottom() - 1 - r),
              widget_glyph(0x2800 + bits, bytes), spark.style);
    }
  }
}

} // namespace oat::tui
