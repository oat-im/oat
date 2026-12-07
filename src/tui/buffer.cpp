// src/tui/buffer.cpp - Buffer drawing primitives and the 256-colour mapping.

namespace oat::tui {

static u32 buffer_cube_index(u8 v) {
  if (v < 48) return 0;
  if (v < 115) return 1;
  return (v - 35u) / 40u;
}

static u32 buffer_dist(u32 r, u32 g, u32 b, u32 r2, u32 g2, u32 b2) {
  i32 dr = static_cast<i32>(r) - static_cast<i32>(r2);
  i32 dg = static_cast<i32>(g) - static_cast<i32>(g2);
  i32 db = static_cast<i32>(b) - static_cast<i32>(b2);
  return static_cast<u32>(dr * dr + dg * dg + db * db);
}

u8 rgb_to_256(u8 r, u8 g, u8 b) {
  static constexpr u32 LEVELS[6] = {0, 95, 135, 175, 215, 255};
  u32 ri = buffer_cube_index(r), gi = buffer_cube_index(g), bi = buffer_cube_index(b);
  u32 cube = buffer_dist(r, g, b, LEVELS[ri], LEVELS[gi], LEVELS[bi]);

  u32 avg = (static_cast<u32>(r) + g + b) / 3;
  u32 gi2 = avg > 238 ? 23 : (avg < 3 ? 0 : (avg - 3) / 10);
  u32 level = 8 + gi2 * 10;
  u32 grey = buffer_dist(r, g, b, level, level, level);

  if (grey < cube) return static_cast<u8>(232 + gi2);
  return static_cast<u8>(16 + ri * 36 + gi * 6 + bi);
}

static void buffer_blank(Cell& c, Style s) {
  c = Cell{};
  c.fg = s.fg;
  c.bg = s.bg;
  c.attrs = s.attrs;
}

Buffer Buffer::create(u16 w, u16 h, Allocator& a) {
  Buffer b;
  b.w = w;
  b.h = h;
  b.cells = alloc_array<Cell>(a, b.count());
  b.clear();
  return b;
}

void Buffer::destroy(Allocator& a) {
  a.free(cells, sizeof(Cell) * count());
  *this = Buffer{};
}

void Buffer::clear(Style s) {
  Cell blank;
  buffer_blank(blank, s);
  for (u32 i = 0, n = count(); i < n; ++i) cells[i] = blank;
}

// Malformed UTF-8 and control characters are never sent to the terminal: a
// cluster with either is stored as U+FFFD.
static bool buffer_drawable(Str s) {
  for (u32 i = 0; i < s.size();) {
    u32 at = i;
    u32 cp = utf8_decode(s, &i);
    if (text_is_control(cp)) return false;
    if (cp == 0xfffd && s.substr(at, i - at) != "\xef\xbf\xbd") return false;
  }
  return true;
}

void Buffer::set(u16 x, u16 y, Cluster c, Style s) {
  OAT_ASSERT(c.width <= 2);
  if (x >= w || y >= h || c.width == 0 || c.text.empty()) return;
  if (c.width == 2 && x + 1 >= w) c = Cluster{Str(" "), 1};
  bool storable = c.text.size() <= Cell::CAPACITY && buffer_drawable(c.text);
  if (!storable && c.width == 2) {
    // Terminals draw U+FFFD one column wide: the second column gets a blank.
    set(x, y, Cluster{Str("\xef\xbf\xbd"), 1}, s);
    set(static_cast<u16>(x + 1), y, Cluster{Str(" "), 1}, s);
    return;
  }

  Cell* row = cells + static_cast<u32>(y) * w;
  // Break up whatever wide glyphs the new cell lands on.
  if (row[x].width == 0 && x > 0) buffer_blank(row[x - 1], row[x - 1].style());
  u16 last = static_cast<u16>(x + c.width - 1);
  if (row[last].width == 2 && last + 1 < w) buffer_blank(row[last + 1], row[last + 1].style());

  Cell& cell = row[x];
  cell = Cell{};
  if (storable) {
    std::memcpy(cell.text, c.text.data(), c.text.size());
    cell.len = static_cast<u8>(c.text.size());
  } else {
    std::memcpy(cell.text, "\xef\xbf\xbd", 3);
    cell.len = 3;
  }
  cell.width = c.width;
  cell.fg = s.fg;
  cell.bg = s.bg;
  cell.attrs = s.attrs;
  if (c.width == 2) {
    Cell& cont = row[x + 1];
    cont = Cell{};
    cont.len = 0;
    cont.text[0] = 0;
    cont.width = 0;
    cont.fg = s.fg;
    cont.bg = s.bg;
    cont.attrs = s.attrs;
  }
}

u16 Buffer::put(u16 x, u16 y, Str text, Style s, Rect clip) {
  clip = intersect(clip, area());
  if (y < clip.y || y >= clip.bottom()) return x;
  u32 col = x;
  for (u32 i = 0; i < text.size() && col < clip.right();) {
    Cluster c = next_cluster(text, &i);
    if (c.width == 0) continue;
    u32 end = col + c.width;
    if (col < clip.x) {
      if (end > clip.x) set(clip.x, y, Cluster{Str(" "), 1}, s);
    } else if (end > clip.right()) {
      set(static_cast<u16>(col), y, Cluster{Str(" "), 1}, s);
      end = col + 1;
    } else {
      set(static_cast<u16>(col), y, c, s);
    }
    col = end;
  }
  return static_cast<u16>(min<u32>(col, 0xffff));
}

void Buffer::fill(Rect r, Str symbol, Style s) {
  r = intersect(r, area());
  if (r.empty() || symbol.empty()) return;
  u32 i = 0;
  Cluster c = next_cluster(symbol, &i);
  if (c.width == 0) return;
  for (u16 y = r.y; y < r.bottom(); ++y) {
    for (u32 x = r.x; x < r.right(); x += c.width) {
      if (x + c.width > r.right()) set(static_cast<u16>(x), y, Cluster{Str(" "), 1}, s);
      else set(static_cast<u16>(x), y, c, s);
    }
  }
}

void Buffer::set_style(Rect r, Style s) {
  r = intersect(r, area());
  for (u16 y = r.y; y < r.bottom(); ++y) {
    for (u16 x = r.x; x < r.right(); ++x) {
      Cell& c = at(x, y);
      c.fg = s.fg;
      c.bg = s.bg;
      c.attrs = s.attrs;
    }
  }
}

} // namespace oat::tui
