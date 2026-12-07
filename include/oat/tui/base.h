// oat/tui/base.h - the types every part of oat::tui shares.
//
// Outside app.h and console.h, oat::tui does no I/O. Input arrives as byte
// spans, time as a u64 of nanoseconds, environment hints as strings, and
// output leaves through a Sink.
#pragma once

#include "../base.h"

namespace oat::tui {

// Where output goes. The sink must accept every byte: a caller writing to a
// non-blocking socket queues what the socket refuses.
using Sink = void (*)(void* ctx, Span<const u8> bytes);

// A rectangle of cells. x grows right, y grows down, both from 0.
struct Rect {
  u16 x = 0;
  u16 y = 0;
  u16 w = 0;
  u16 h = 0;

  constexpr u16 right() const { return static_cast<u16>(x + w); }   // one past the last column
  constexpr u16 bottom() const { return static_cast<u16>(y + h); }  // one past the last row
  constexpr bool empty() const { return w == 0 || h == 0; }
  constexpr bool contains(u16 px, u16 py) const {
    return px >= x && px < right() && py >= y && py < bottom();
  }
  friend constexpr bool operator==(const Rect&, const Rect&) = default;
};

// The part of `a` that is also in `b`; empty (w or h of 0) if they do not meet.
// Edges are measured in u32, so a rect that runs past column or row 65535 is
// cut there instead of wrapping.
constexpr Rect intersect(Rect a, Rect b) {
  u32 x0 = a.x > b.x ? a.x : b.x;
  u32 y0 = a.y > b.y ? a.y : b.y;
  u32 x1 = u32{a.x} + a.w < u32{b.x} + b.w ? u32{a.x} + a.w : u32{b.x} + b.w;
  u32 y1 = u32{a.y} + a.h < u32{b.y} + b.h ? u32{a.y} + a.h : u32{b.y} + b.h;
  if (x1 <= x0 || y1 <= y0) return Rect{};
  return Rect{static_cast<u16>(x0), static_cast<u16>(y0), static_cast<u16>(x1 - x0),
              static_cast<u16>(y1 - y0)};
}

enum class ColorKind : u8 { Default, Indexed, Rgb };

// The terminal's default colour, one of the 256 palette entries, or RGB.
struct Color {
  ColorKind kind = ColorKind::Default;
  u8 r = 0; // the palette index when kind is Indexed
  u8 g = 0;
  u8 b = 0;

  static constexpr Color indexed(u8 n) { return Color{ColorKind::Indexed, n, 0, 0}; }
  static constexpr Color rgb(u8 r, u8 g, u8 b) { return Color{ColorKind::Rgb, r, g, b}; }
  friend constexpr bool operator==(const Color&, const Color&) = default;
};

// Attribute bits for Style::attrs and Cell::attrs.
namespace attr {
inline constexpr u8 Bold = 1;
inline constexpr u8 Dim = 2;
inline constexpr u8 Italic = 4;
inline constexpr u8 Underline = 8;
inline constexpr u8 Reverse = 16;
inline constexpr u8 Strike = 32;
} // namespace attr

struct Style {
  Color fg;
  Color bg;
  u8 attrs = 0;

  friend constexpr bool operator==(const Style&, const Style&) = default;
};

enum class Graphics : u8 { None, Sixel, Kitty };
enum class ColorDepth : u8 { Indexed256, TrueColor };

// What the terminal can do. Detect fills this in (see detect.h); a caller that
// already knows its terminal, such as a browser client with its own xterm.js
// configuration, fills it in by hand.
struct Caps {
  // What the renderer uses for images. With None, placed images are drawn as
  // half blocks, about two pixels per cell: an application that wants crisp
  // tiles checks for None and draws its own glyphs instead of placing images.
  Graphics graphics = Graphics::None;
  ColorDepth depth = ColorDepth::Indexed256;
  // What the terminal reported. Kitty is chosen when both are there; set
  // `graphics` yourself to choose differently.
  bool sixel = false;
  bool kitty = false;
  // The size of one cell in pixels; 0 if unknown. Sixel needs it.
  u16 cell_w = 0;
  u16 cell_h = 0;
};

} // namespace oat::tui
