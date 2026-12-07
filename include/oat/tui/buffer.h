// oat/tui/buffer.h - Cell and Buffer, the grid that widgets and applications draw into.
#pragma once

#include "../memory.h"
#include "base.h"
#include "text.h"

namespace oat::tui {

// One terminal cell: a grapheme cluster as inline UTF-8 and its style. A wide
// glyph takes two cells; the right one is a continuation with width 0 and no
// text. A cluster longer than the inline capacity, one that is not valid
// UTF-8, or one with a C0 or C1 control character in it is stored as U+FFFD,
// one column wide; if the cluster was a wide one, a blank follows it.
struct Cell {
  static constexpr u32 CAPACITY = 20;

  char text[CAPACITY] = {' '};
  u8 len = 1;
  u8 width = 1; // 0 for the right half of a wide glyph, else 1 or 2
  u8 attrs = 0;
  u8 reserved = 0;
  Color fg;
  Color bg;

  Str str() const { return Str(text, len); }
  Style style() const { return Style{fg, bg, attrs}; }

  friend bool operator==(const Cell& a, const Cell& b) {
    return a.len == b.len && a.width == b.width && a.attrs == b.attrs && a.fg == b.fg &&
           a.bg == b.bg && std::memcmp(a.text, b.text, a.len < CAPACITY ? a.len : CAPACITY) == 0;
  }
};
static_assert(sizeof(Cell) == 32);

// The nearest entry of the xterm 256-colour palette: the 6x6x6 cube (16-231)
// or the grey ramp (232-255). The 16 system colours are never chosen, since
// terminals let users redefine them.
u8 rgb_to_256(u8 r, u8 g, u8 b);

// A w x h grid of cells, row-major. Every drawing call clips to the buffer.
struct Buffer {
  Cell* cells = nullptr;
  u16 w = 0;
  u16 h = 0;

  // Filled with blank default-style cells.
  static Buffer create(u16 w, u16 h, Allocator& a);
  void destroy(Allocator& a);

  Rect area() const { return Rect{0, 0, w, h}; }
  u32 count() const { return static_cast<u32>(w) * h; }

  Cell& at(u16 x, u16 y) {
    OAT_ASSERT(x < w && y < h);
    return cells[static_cast<u32>(y) * w + x];
  }
  const Cell& at(u16 x, u16 y) const {
    OAT_ASSERT(x < w && y < h);
    return cells[static_cast<u32>(y) * w + x];
  }

  // Every cell blank with style s.
  void clear(Style s = {});

  // Writes one cluster (see next_cluster; width 0 or no text writes nothing)
  // at (x, y). Writing over either half of a wide glyph blanks the other
  // half; a wide cluster in the last column becomes a space. Outside the
  // buffer: nothing. A cluster made by hand is checked like any other for
  // what it may hold (see Cell), but its width, at most 2, is taken on trust.
  void set(u16 x, u16 y, Cluster c, Style s);

  // Writes `text` on row y from column x, one cluster per cell, clipped to
  // `clip`. A wide cluster cut by either edge of the clip leaves a space.
  // Returns the column after the last cell written, or x if the row is
  // outside the clip.
  u16 put(u16 x, u16 y, Str text, Style s, Rect clip);
  u16 put(u16 x, u16 y, Str text, Style s) { return put(x, y, text, s, area()); }

  // Fills r with one cluster (" " for blanks), every second column if it is wide.
  void fill(Rect r, Str symbol, Style s);

  // Restyles the cells of r and keeps their text.
  void set_style(Rect r, Style s);
};

} // namespace oat::tui
