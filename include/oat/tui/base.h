// oat/tui/base.h - the types every part of oat::tui shares.
//
// Outside app.h and console.h, oat::tui does no I/O. Input arrives as byte
// spans, time as a u64 of nanoseconds, environment hints as strings, and
// output leaves through a Sink.
#pragma once

/// @header
/// This header declares the types that every part of `oat::tui` shares: rectangles of cells, colours, styles, the description of what a terminal can do, and `Sink`, the function that output is written through.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/base.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/base.h`](../../../include/oat/tui/base.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Cells, colours and text](../../guide/5-tui/03-drawing.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::Sink`](base/Sink.md) | A function that receives the bytes to send to the terminal. |
/// | [`tui::Rect`](base/Rect.md) | A rectangle of terminal cells. |
/// | [`tui::Color`](base/Color.md) | The terminal's default colour, a palette entry or an RGB colour. |
/// | [`tui::Style`](base/Style.md) | A text colour, a background colour and attributes. |
/// | [`tui::Caps`](base/Caps.md) | What the terminal can draw. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::intersect`](base/intersect.md) | Returns the part of one rectangle that is also in another. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::attr::Bold`, `Dim`, `Italic`, `Underline`, `Reverse`, `Strike`](base/Bold.md) | The attribute bits of a `Style` and a `Cell`. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::ColorKind`](base/ColorKind.md) | Says which of the three kinds a `Color` is. |
/// | [`tui::Graphics`](base/Graphics.md) | Says how images are drawn. |
/// | [`tui::ColorDepth`](base/ColorDepth.md) | Says how many colours the terminal shows. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/buffer.h`](buffer.md) | `Cell` and `Buffer`, which hold a colour and a style in each cell. |
/// | [`oat/tui/layout.h`](layout.md) | `split`, `shrink` and `centered`, which divide a `Rect`. |
/// | [`oat/tui/detect.h`](detect.md) | Fills in `Caps` from what the terminal reports. |
/// | [`oat/tui/terminal.h`](terminal.md) | Writes frames to a `Sink`. |
/// | [`oat/tui/image.h`](image.md) | Places images, drawn as `Caps::graphics` says. |

#include "../base.h"

namespace oat::tui {

/// @page Sink  tui::Sink
/// A `Sink` is a plain function pointer that receives the bytes to send to the terminal. Every function that writes output takes a `Sink` together with a `void*`, and passes that pointer back to the sink as `ctx` on each call.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `ctx` | The pointer that the caller gave together with the sink. |
/// | `bytes` | The bytes to send, in order. |
///
/// ## Notes
///
/// Outside [`oat/tui/app.h`](../app.md) and [`oat/tui/console.h`](../console.md), `oat::tui` does no input or output of its own. Input arrives as spans of bytes, time as a `u64` count of nanoseconds, hints about the environment as strings, and output leaves through a `Sink`.
///
/// The sink must accept every byte that it is given. A caller that writes to a non-blocking socket keeps the bytes that the socket refuses in a queue of its own and sends them later.
///
/// ## Example
///
/// ```cpp decl
/// static void sink_count_bytes(void* ctx, Span<const u8> bytes) {
///   *static_cast<usize*>(ctx) += bytes.size();
/// }
/// ```
///
/// ```cpp
/// tui::Sink sink = sink_count_bytes;
/// usize sent = 0;
///
/// const u8 hello[] = {'h', 'i'};
/// sink(&sent, Span<const u8>(hello));
/// OAT_ASSERT(sent == 2);
///
/// tui::enter(sink, &sent, false);   // switches to the alternate screen through the sink
/// OAT_ASSERT(sent > 2);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Terminal`](../terminal/Terminal.md) | Writes each frame to a `Sink`. |
/// | [`tui::Detect`](../detect/Detect.md) | Writes its queries to a `Sink`. |
/// | [`Span`](../../base/Span.md) | The type of `bytes`. |
using Sink = void (*)(void* ctx, Span<const u8> bytes);

/// @page Rect  tui::Rect
/// A `Rect` is a rectangle of terminal cells. Columns are counted from 0 at the left and grow to the right. Rows are counted from 0 at the top and grow downwards. A `Rect` with a width or a height of 0 is empty, and a default-constructed `Rect` is empty at column 0 and row 0.
///
/// A `Rect` is an aggregate, so `Rect{x, y, w, h}` sets its four members in order.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u16 x` | The leftmost column. The default is 0. |
/// | `u16 y` | The top row. The default is 0. |
/// | `u16 w` | The width in columns. The default is 0. |
/// | `u16 h` | The height in rows. The default is 0. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`right`](Rect/right.md) | Returns the column one past the last column. |
/// | [`bottom`](Rect/bottom.md) | Returns the row one past the last row. |
/// | [`empty`](Rect/empty.md) | Tests whether the width or the height is 0. |
/// | [`contains`](Rect/contains.md) | Tests whether a cell lies inside the rectangle. |
/// | [`operator==`](Rect/operators.md) | Compares two rectangles member by member. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::intersect`](intersect.md) | Returns the part of one rectangle that is also in another. |
/// | [`tui::split`](../layout/split.md) | Divides a rectangle by constraints. |
/// | [`tui::shrink`](../layout/shrink.md) | Takes a margin off each side of a rectangle. |
/// | [`tui::centered`](../layout/centered.md) | Returns a rectangle of a given size in the middle of another. |
///
/// ## Example
///
/// ```cpp
/// tui::Rect screen{0, 0, 80, 24};
/// tui::Rect panel{70, 20, 20, 10};
/// tui::Rect shown = tui::intersect(panel, screen);
///
/// OAT_ASSERT((shown == tui::Rect{70, 20, 10, 4}));
/// OAT_ASSERT(shown.right() == 80 && shown.bottom() == 24);
/// OAT_ASSERT(shown.contains(75, 22) && !shown.empty());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Buffer`](../buffer/Buffer.md) | The grid of cells that rectangles describe parts of. |
/// | [`oat/tui/layout.h`](../layout.md) | Functions that make one rectangle from another. |
struct Rect {
  u16 x = 0;
  u16 y = 0;
  u16 w = 0;
  u16 h = 0;

  /// @page Rect/right  tui::Rect::right
  /// Returns `x + w`, the column one past the last column of the [`Rect`](../Rect.md).
  ///
  /// ## Return value
  ///
  /// The first column to the right of the rectangle.
  ///
  /// ## Notes
  ///
  /// The sum is cast to `u16`, so a rectangle that runs past column 65535 gets a `right` that has wrapped round to a small number. [`tui::intersect`](../intersect.md) and [`tui::split`](../../layout/split.md) cut such a rectangle at column 65535 instead.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Rect r{10, 2, 30, 5};
  /// OAT_ASSERT(r.right() == 40);
  /// OAT_ASSERT(r.contains(39, 2) && !r.contains(r.right(), 2));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`bottom`](bottom.md) | Returns the row one past the last row. |
  /// | [`contains`](contains.md) | Tests whether a cell lies inside the rectangle. |
  constexpr u16 right() const { return static_cast<u16>(x + w); }   // one past the last column
  /// @page Rect/bottom  tui::Rect::bottom
  /// Returns `y + h`, the row one past the last row of the [`Rect`](../Rect.md).
  ///
  /// ## Return value
  ///
  /// The first row below the rectangle.
  ///
  /// ## Notes
  ///
  /// The sum is cast to `u16`, so a rectangle that runs past row 65535 gets a `bottom` that has wrapped round to a small number. [`tui::intersect`](../intersect.md) and [`tui::split`](../../layout/split.md) cut such a rectangle at row 65535 instead.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Rect status{0, 23, 80, 1};
  /// OAT_ASSERT(status.bottom() == 24);
  ///
  /// tui::Rect below{0, status.bottom(), 80, 3};   // starts on the row after the status line
  /// OAT_ASSERT(below.y == 24);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`right`](right.md) | Returns the column one past the last column. |
  /// | [`contains`](contains.md) | Tests whether a cell lies inside the rectangle. |
  constexpr u16 bottom() const { return static_cast<u16>(y + h); }  // one past the last row
  /// @page Rect/empty  tui::Rect::empty
  /// Tests whether the [`Rect`](../Rect.md) holds no cells, which is the case when `w` or `h` is 0.
  ///
  /// ## Return value
  ///
  /// `true` if `w` is 0 or `h` is 0.
  ///
  /// ## Notes
  ///
  /// [`tui::intersect`](../intersect.md) returns an empty `Rect{}` for two rectangles that do not meet, so `empty` is the test for whether they overlap.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Rect a{0, 0, 10, 5};
  /// tui::Rect b{20, 0, 10, 5};
  ///
  /// OAT_ASSERT(!a.empty());
  /// OAT_ASSERT(tui::intersect(a, b).empty());   // the two do not meet
  /// OAT_ASSERT((tui::Rect{3, 3, 0, 8}.empty()));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`tui::intersect`](../intersect.md) | Returns an empty rectangle when two rectangles do not meet. |
  /// | [`contains`](contains.md) | Tests whether one cell lies inside the rectangle. |
  constexpr bool empty() const { return w == 0 || h == 0; }
  /// @page Rect/contains  tui::Rect::contains
  /// Tests whether the cell at column `px` and row `py` lies inside the [`Rect`](../Rect.md). The left column and the top row are inside. The columns from [`right`](right.md) on and the rows from [`bottom`](bottom.md) on are outside.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `px` | The column of the cell. |
  /// | `py` | The row of the cell. |
  ///
  /// ## Return value
  ///
  /// `true` if `x <= px < right()` and `y <= py < bottom()`.
  ///
  /// ## Notes
  ///
  /// An empty rectangle contains no cell. A rectangle that runs past column or row 65535 has a `right` or `bottom` that wraps round, and then `contains` returns `false` for every cell.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Rect button{10, 4, 8, 1};
  ///
  /// OAT_ASSERT(button.contains(10, 4));    // the first cell
  /// OAT_ASSERT(button.contains(17, 4));    // the last cell
  /// OAT_ASSERT(!button.contains(18, 4));   // one past the right edge
  /// OAT_ASSERT(!button.contains(12, 5));   // the row below
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`right`](right.md) | Returns the first column outside the rectangle. |
  /// | [`bottom`](bottom.md) | Returns the first row outside the rectangle. |
  constexpr bool contains(u16 px, u16 py) const {
    return px >= x && px < right() && py >= y && py < bottom();
  }
  /// @page Rect/operators  tui::Rect::operator==
  /// Compares two [`Rect`](../Rect.md) values member by member: `x`, `y`, `w` and `h`. The compiler writes `!=` from this operator.
  ///
  /// ## Return value
  ///
  /// `true` if all four members are equal.
  ///
  /// ## Notes
  ///
  /// Two empty rectangles at different places are not equal. To test whether a rectangle holds no cells, use [`empty`](empty.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Rect a{0, 0, 80, 24};
  /// tui::Rect b{0, 0, 80, 24};
  /// OAT_ASSERT(a == b);
  ///
  /// b.h = 23;
  /// OAT_ASSERT(a != b);
  /// OAT_ASSERT((tui::Rect{5, 5, 0, 3} != tui::Rect{}));   // both empty, but not equal
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`empty`](empty.md) | Tests whether a rectangle holds no cells. |
  friend constexpr bool operator==(const Rect&, const Rect&) = default;
};

/// @page intersect  tui::intersect
/// Returns the part of [`Rect`](Rect.md) `a` that is also in `b`. If the two do not meet, returns `Rect{}`, the empty rectangle at column 0 and row 0.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a`, `b` | The two rectangles. The order does not change the result. |
///
/// ## Return value
///
/// The overlap of `a` and `b`, or `Rect{}` if they share no cell.
///
/// ## Notes
///
/// The edges are measured in `u32`, so a rectangle that runs past column or row 65535 is cut at that column or row instead of wrapping round.
///
/// Two rectangles that only touch along an edge, such as `{0, 0, 10, 5}` and `{10, 0, 10, 5}`, share no cell, and the result is `Rect{}`.
///
/// ## Example
///
/// ```cpp
/// tui::Rect screen{0, 0, 80, 24};
/// tui::Rect popup{60, 20, 30, 10};   // runs off the right and the bottom
///
/// tui::Rect visible = tui::intersect(popup, screen);
/// OAT_ASSERT((visible == tui::Rect{60, 20, 20, 4}));
///
/// tui::Rect apart = tui::intersect(screen, tui::Rect{100, 0, 5, 5});
/// OAT_ASSERT(apart.empty() && apart == tui::Rect{});
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Rect::empty`](Rect/empty.md) | Tests whether the result holds any cell. |
/// | [`tui::shrink`](../layout/shrink.md) | Takes a margin off each side of a rectangle. |
constexpr Rect intersect(Rect a, Rect b) {
  u32 x0 = a.x > b.x ? a.x : b.x;
  u32 y0 = a.y > b.y ? a.y : b.y;
  u32 x1 = u32{a.x} + a.w < u32{b.x} + b.w ? u32{a.x} + a.w : u32{b.x} + b.w;
  u32 y1 = u32{a.y} + a.h < u32{b.y} + b.h ? u32{a.y} + a.h : u32{b.y} + b.h;
  if (x1 <= x0 || y1 <= y0) return Rect{};
  return Rect{static_cast<u16>(x0), static_cast<u16>(y0), static_cast<u16>(x1 - x0),
              static_cast<u16>(y1 - y0)};
}

/// @page ColorKind  tui::ColorKind
/// Says which of three kinds of colour a [`Color`](Color.md) holds.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Default` | The terminal's default colour. |
/// | `Indexed` | An entry of the 256-colour palette, whose index is held in `Color::r`. |
/// | `Rgb` | An RGB colour, held in `r`, `g` and `b`. |
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(tui::Color{}.kind == tui::ColorKind::Default);
/// OAT_ASSERT(tui::Color::indexed(9).kind == tui::ColorKind::Indexed);
/// OAT_ASSERT(tui::Color::rgb(0, 128, 255).kind == tui::ColorKind::Rgb);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Color`](Color.md) | The colour whose kind this is. |
/// | [`tui::ColorDepth`](ColorDepth.md) | Says whether the terminal shows RGB colours. |
enum class ColorKind : u8 { Default, Indexed, Rgb };

/// @page Color  tui::Color
/// A `Color` is the terminal's default colour, one of the 256 entries of the terminal's palette, or an RGB colour. `kind` says which. A default-constructed `Color` is the terminal's default colour.
///
/// Make a palette colour with [`indexed`](Color/indexed.md) and an RGB colour with [`rgb`](Color/rgb.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ColorKind kind` | Which kind of colour this is. The default is `ColorKind::Default`. |
/// | `u8 r` | The red component, or the palette index when `kind` is `ColorKind::Indexed`. The default is 0. |
/// | `u8 g` | The green component. The default is 0. |
/// | `u8 b` | The blue component. The default is 0. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`indexed`](Color/indexed.md) | Makes a colour from an entry of the 256-colour palette. |
/// | [`rgb`](Color/rgb.md) | Makes an RGB colour. |
/// | [`operator==`](Color/operators.md) | Compares two colours member by member. |
///
/// ## Notes
///
/// To find the palette entry nearest to an RGB colour, call `rgb_to_256` in [`oat/tui/buffer.h`](../buffer.md).
///
/// ## Example
///
/// ```cpp
/// tui::Color text = tui::Color::rgb(255, 200, 0);
/// tui::Color back = tui::Color::indexed(236);
/// tui::Color plain;
///
/// OAT_ASSERT(plain.kind == tui::ColorKind::Default);
/// OAT_ASSERT(back.kind == tui::ColorKind::Indexed && back.r == 236);
/// OAT_ASSERT(text != back);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::ColorKind`](ColorKind.md) | The kinds of colour. |
/// | [`tui::Style`](Style.md) | Holds a text colour and a background colour. |
/// | [`tui::ColorDepth`](ColorDepth.md) | Says whether the terminal shows RGB colours. |
struct Color {
  ColorKind kind = ColorKind::Default;
  u8 r = 0; // the palette index when kind is Indexed
  u8 g = 0;
  u8 b = 0;

  /// @page Color/indexed  tui::Color::indexed
  /// Makes a [`Color`](../Color.md) that is entry `n` of the terminal's 256-colour palette.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The palette entry, from 0 to 255. |
  ///
  /// ## Return value
  ///
  /// A `Color` with `kind` set to `ColorKind::Indexed`, `r` set to `n`, and `g` and `b` set to 0.
  ///
  /// ## Notes
  ///
  /// The terminal decides what each entry looks like, and users can change the first 16 entries in its settings.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Color grey = tui::Color::indexed(244);
  /// OAT_ASSERT(grey.kind == tui::ColorKind::Indexed);
  /// OAT_ASSERT(grey.r == 244);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`rgb`](rgb.md) | Makes an RGB colour. |
  /// | [`oat/tui/buffer.h`](../../buffer.md) | `rgb_to_256`, which finds the palette entry nearest to an RGB colour. |
  static constexpr Color indexed(u8 n) { return Color{ColorKind::Indexed, n, 0, 0}; }
  /// @page Color/rgb  tui::Color::rgb
  /// Makes a [`Color`](../Color.md) from its red, green and blue components.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `r` | The red component, from 0 to 255. |
  /// | `g` | The green component, from 0 to 255. |
  /// | `b` | The blue component, from 0 to 255. |
  ///
  /// ## Return value
  ///
  /// A `Color` with `kind` set to `ColorKind::Rgb` and the three components set.
  ///
  /// ## Notes
  ///
  /// [`tui::Terminal`](../../terminal/Terminal.md) sends an RGB colour as it is only when [`Caps::depth`](../Caps.md) is `ColorDepth::TrueColor`. With `ColorDepth::Indexed256`, the terminal is sent the nearest palette entry instead, as `rgb_to_256` in [`oat/tui/buffer.h`](../../buffer.md) finds it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Color orange = tui::Color::rgb(255, 165, 0);
  /// OAT_ASSERT(orange.kind == tui::ColorKind::Rgb);
  /// OAT_ASSERT(orange.r == 255 && orange.g == 165 && orange.b == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`indexed`](indexed.md) | Makes a colour from a palette entry. |
  /// | [`tui::ColorDepth`](../ColorDepth.md) | Says whether the terminal shows RGB colours. |
  static constexpr Color rgb(u8 r, u8 g, u8 b) { return Color{ColorKind::Rgb, r, g, b}; }
  /// @page Color/operators  tui::Color::operator==
  /// Compares two [`Color`](../Color.md) values member by member: `kind`, `r`, `g` and `b`. The compiler writes `!=` from this operator.
  ///
  /// ## Return value
  ///
  /// `true` if all four members are equal.
  ///
  /// ## Notes
  ///
  /// A palette entry and an RGB colour are never equal, even when the terminal shows them the same.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(tui::Color::rgb(0, 0, 0) == tui::Color::rgb(0, 0, 0));
  /// OAT_ASSERT(tui::Color::indexed(16) != tui::Color::rgb(0, 0, 0));
  /// OAT_ASSERT(tui::Color{} != tui::Color::indexed(0));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Style::operator==`](../Style/operators.md) | Compares two styles, colours included. |
  friend constexpr bool operator==(const Color&, const Color&) = default;
};

// Attribute bits for Style::attrs and Cell::attrs.
namespace attr {
/// @page Bold  tui::attr::Bold, tui::attr::Dim, tui::attr::Italic, tui::attr::Underline, tui::attr::Reverse, tui::attr::Strike
/// ```cpp nocheck
/// namespace attr {
/// inline constexpr u8 Bold = 1;
/// inline constexpr u8 Dim = 2;
/// inline constexpr u8 Italic = 4;
/// inline constexpr u8 Underline = 8;
/// inline constexpr u8 Reverse = 16;
/// inline constexpr u8 Strike = 32;
/// } // namespace attr
/// ```
///
/// The attribute bits of [`Style::attrs`](Style.md) and [`Cell::attrs`](../buffer/Cell.md). Each constant is one bit, so several are combined with `|` and tested with `&`.
///
/// | Constant | Description |
/// | --- | --- |
/// | `Bold` | Bold text. |
/// | `Dim` | Dim text. |
/// | `Italic` | Italic text. |
/// | `Underline` | Underlined text. |
/// | `Reverse` | The text colour and the background colour swapped. |
/// | `Strike` | Text with a line through it. |
///
/// ## Notes
///
/// The constants live in the namespace `oat::tui::attr`, so code names them `tui::attr::Bold`, or `attr::Bold` after `using namespace oat::tui;`.
///
/// ## Example
///
/// ```cpp
/// u8 attrs = tui::attr::Bold | tui::attr::Italic;
/// OAT_ASSERT(attrs == 5);
///
/// attrs &= static_cast<u8>(~tui::attr::Italic);   // turns italic off
/// OAT_ASSERT(attrs == tui::attr::Bold);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Style`](Style.md) | Holds the attributes together with two colours. |
inline constexpr u8 Bold = 1;
inline constexpr u8 Dim = 2;
inline constexpr u8 Italic = 4;
inline constexpr u8 Underline = 8;
inline constexpr u8 Reverse = 16;
inline constexpr u8 Strike = 32;
} // namespace attr

/// @page Style  tui::Style
/// A `Style` is the look of a cell: its text colour, its background colour and its attributes. A default-constructed `Style` uses the terminal's default colours and no attributes.
///
/// A `Style` is an aggregate, so `Style{fg, bg, attrs}` sets its three members in order.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Color fg` | The colour of the text. The default is `Color{}`, the terminal's default colour. |
/// | `Color bg` | The colour of the background. The default is `Color{}`, the terminal's default colour. |
/// | `u8 attrs` | The attributes: the [`attr`](Bold.md) constants combined with `\|`. The default is 0, no attributes. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](Style/operators.md) | Compares two styles member by member. |
///
/// ## Example
///
/// ```cpp
/// tui::Style warning{tui::Color::rgb(255, 200, 0), tui::Color::indexed(0),
///                    tui::attr::Bold | tui::attr::Underline};
///
/// OAT_ASSERT(warning.attrs & tui::attr::Bold);
/// OAT_ASSERT(!(warning.attrs & tui::attr::Italic));
/// OAT_ASSERT(tui::Style{}.fg.kind == tui::ColorKind::Default);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Color`](Color.md) | The type of `fg` and `bg`. |
/// | [`tui::attr::Bold`](Bold.md) | The attribute bits. |
/// | [`tui::Cell`](../buffer/Cell.md) | Holds the same three members for one cell, and returns them as a `Style`. |
struct Style {
  Color fg;
  Color bg;
  u8 attrs = 0;

  /// @page Style/operators  tui::Style::operator==
  /// Compares two [`Style`](../Style.md) values member by member: `fg`, `bg` and `attrs`. The colours are compared with [`Color::operator==`](../Color/operators.md). The compiler writes `!=` from this operator.
  ///
  /// ## Return value
  ///
  /// `true` if all three members are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Style a{tui::Color::indexed(2), tui::Color{}, tui::attr::Bold};
  /// tui::Style b = a;
  /// OAT_ASSERT(a == b);
  ///
  /// b.attrs |= tui::attr::Reverse;
  /// OAT_ASSERT(a != b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Color::operator==`](../Color/operators.md) | Compares two colours. |
  friend constexpr bool operator==(const Style&, const Style&) = default;
};

/// @page Graphics  tui::Graphics
/// Says how the renderer draws images. [`Caps::graphics`](Caps.md) holds one.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `None` | No image protocol. Placed images are drawn with half blocks, at about two pixels per cell. |
/// | `Sixel` | Images are sent as Sixel graphics. The cell size in `Caps` must be known. |
/// | `Kitty` | Images are sent with the Kitty graphics protocol. |
///
/// ## Example
///
/// ```cpp
/// tui::Caps caps;
/// bool crisp = caps.graphics != tui::Graphics::None;
/// OAT_ASSERT(!crisp);   // a default Caps has no image protocol
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Caps`](Caps.md) | Holds the protocol in use. |
/// | [`oat/tui/image.h`](../image.md) | Places images, drawn as `Caps::graphics` says. |
enum class Graphics : u8 { None, Sixel, Kitty };
/// @page ColorDepth  tui::ColorDepth
/// Says how many colours the terminal shows. [`Caps::depth`](Caps.md) holds one.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Indexed256` | The terminal shows the 256-colour palette. An RGB colour is sent as the nearest palette entry. |
/// | `TrueColor` | The terminal shows RGB colours, which are sent as they are. |
///
/// ## Notes
///
/// [`tui::Detect`](../detect/Detect.md) chooses `TrueColor` when `COLORTERM` is `truecolor` or `24bit`, or when the terminal reports Sixel or Kitty graphics. It chooses `Indexed256` otherwise.
///
/// ## Example
///
/// ```cpp
/// tui::Caps caps;
/// OAT_ASSERT(caps.depth == tui::ColorDepth::Indexed256);
/// caps.depth = tui::ColorDepth::TrueColor;   // Color::rgb values are now sent as they are
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Caps`](Caps.md) | Holds the depth. |
/// | [`tui::Color::rgb`](Color/rgb.md) | Makes an RGB colour. |
/// | [`tui::ColorKind`](ColorKind.md) | The kinds of colour. |
enum class ColorDepth : u8 { Indexed256, TrueColor };

/// @page Caps  tui::Caps
/// `Caps` says what the terminal can draw: how images are sent, how many colours it shows, and the size of one cell in pixels. [`tui::Detect`](../detect/Detect.md) fills it in from what the terminal reports. A caller that already knows its terminal, such as a browser client with its own xterm.js configuration, fills it in by hand.
///
/// A default-constructed `Caps` describes a terminal with the 256-colour palette, no image protocol and an unknown cell size.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Graphics graphics` | What the renderer uses to draw images. The default is `Graphics::None`. |
/// | `ColorDepth depth` | How many colours the terminal shows. The default is `ColorDepth::Indexed256`. |
/// | `bool sixel` | `true` if the terminal reported that it supports Sixel graphics. The default is `false`. |
/// | `bool kitty` | `true` if the terminal reported that it supports the Kitty graphics protocol. The default is `false`. |
/// | `u16 cell_w` | The width of one cell in pixels, or 0 if it is not known. The default is 0. |
/// | `u16 cell_h` | The height of one cell in pixels, or 0 if it is not known. The default is 0. |
///
/// ## Notes
///
/// The renderer reads `graphics` to decide how to draw images, not `sixel` or `kitty`. When the terminal reports both protocols, `Detect` chooses Kitty. To choose differently, set `graphics` yourself.
///
/// With `graphics` set to `Graphics::None`, placed images are drawn with half blocks, at about two pixels per cell. An application that needs sharp tiles checks for `Graphics::None` and then draws its own glyphs instead of placing images.
///
/// Sixel needs the cell size in `cell_w` and `cell_h`. With `graphics` set to `Graphics::Sixel` and either size 0, placed images are drawn with half blocks.
///
/// ## Example
///
/// ```cpp
/// tui::Caps caps;                        // what a plain terminal can do
/// OAT_ASSERT(caps.graphics == tui::Graphics::None);
///
/// caps.depth = tui::ColorDepth::TrueColor;
/// caps.kitty = true;
/// caps.graphics = tui::Graphics::Kitty;  // filled in by hand for a known terminal
/// caps.cell_w = 9;
/// caps.cell_h = 18;
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Detect`](../detect/Detect.md) | Fills in `Caps` from the terminal's replies. |
/// | [`tui::Terminal`](../terminal/Terminal.md) | Draws frames as `Caps` says. |
/// | [`tui::Graphics`](Graphics.md) | The image protocols. |
/// | [`tui::ColorDepth`](ColorDepth.md) | The colour depths. |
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
