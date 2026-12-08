// oat/tui/buffer.h - Cell and Buffer, the grid that widgets and applications draw into.
#pragma once

/// @header
/// `Buffer` is the grid of styled cells that widgets and applications draw into, and `Cell` is one cell of it. `rgb_to_256` finds the nearest palette colour to an RGB colour.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/buffer.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/buffer.h`](../../../include/oat/tui/buffer.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Cells, colours and text](../../guide/5-tui/03-drawing.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Cell`](buffer/Cell.md) | One terminal cell: a grapheme cluster and its style. |
/// | [`Buffer`](buffer/Buffer.md) | A grid of cells that every drawing call writes into. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`rgb_to_256`](buffer/rgb_to_256.md) | Returns the nearest entry of the xterm 256-colour palette. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/base.h`](base.md) | `Rect`, `Color` and `Style`. |
/// | [`oat/tui/text.h`](text.md) | `Cluster` and `next_cluster`, which split text into the clusters that cells hold. |
/// | [`oat/tui/widgets.h`](widgets.md) | Widgets that draw into a `Buffer`. |
/// | [`oat/tui/charts.h`](charts.md) | Charts that draw into a `Buffer`. |
/// | [`oat/tui/terminal.h`](terminal.md) | Sends a `Buffer` to the terminal. |
/// | [`oat/memory.h`](../memory.md) | `Allocator`, which `create` and `destroy` take. |

#include "../memory.h"
#include "base.h"
#include "text.h"

namespace oat::tui {

/// @page Cell  tui::Cell
/// A `Cell` is one cell of the terminal: one grapheme cluster, stored as UTF-8 bytes inside the cell, with its colours and attributes. A grapheme cluster is the group of code points that a reader sees as one character.
///
/// A wide glyph takes two cells. The left cell holds the text and has a `width` of 2. The right cell is a continuation with a `width` of 0 and no text.
///
/// A `Cell` is 32 bytes in size, which a `static_assert` in the header checks. A default `Cell` is a blank: one space, one column wide, in the default style.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `static constexpr u32 CAPACITY` | The number of bytes of text that a cell can hold: 20. |
/// | `char text[CAPACITY]` | The bytes of the cluster. Only the first `len` bytes count. The default is `{' '}`. |
/// | `u8 len` | The number of bytes in `text`. The default is 1. |
/// | `u8 width` | The number of columns: 1 or 2 for a cell with text, 0 for the right half of a wide glyph. The default is 1. |
/// | `u8 attrs` | The [`attr`](../base.md) bits of the style. The default is 0. |
/// | `u8 reserved` | Scratch space for the drawing functions, not part of the cell's content. Leave it 0. The default is 0. |
/// | `Color fg` | The colour of the text. The default is the terminal's default colour. |
/// | `Color bg` | The colour of the background. The default is the terminal's default colour. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`str`](Cell/str.md) | Returns the text of the cell. |
/// | [`style`](Cell/style.md) | Returns the colours and attributes of the cell as a `Style`. |
/// | [`operator==`](Cell/operators.md) | Compares two cells, leaving out `reserved`. |
///
/// ## Notes
///
/// [`Buffer::set`](Buffer/set.md) stores U+FFFD, one column wide, in place of a cluster that is longer than `CAPACITY` bytes, that is not valid UTF-8, or that contains a C0 or C1 control character. If that cluster was a wide one, a blank cell follows the U+FFFD. A `Cell` therefore never holds bytes that would send a control sequence to the terminal.
///
/// [`draw_eye`](../charts.md) counts traces in `reserved` while it draws and sets `reserved` back to 0 before it returns.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(4, 1, h);
/// buf.put(0, 0, "\xe6\xbc\xa2", Style{.attrs = attr::Bold});   // one wide glyph
///
/// const Cell& left = buf.at(0, 0);
/// const Cell& right = buf.at(1, 0);
/// OAT_ASSERT(left.width == 2 && left.len == 3);
/// OAT_ASSERT(right.width == 0 && right.len == 0);
/// OAT_ASSERT(left.attrs == attr::Bold);
///
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Buffer`](Buffer.md) | The grid of cells. |
/// | [`tui::Cluster`](../text/Cluster.md) | The cluster that a cell stores. |
/// | [`tui::Style`](../base/Style.md) | The colours and attributes of a cell. |
struct Cell {
  static constexpr u32 CAPACITY = 20;

  char text[CAPACITY] = {' '};
  u8 len = 1;
  u8 width = 1; // 0 for the right half of a wide glyph, else 1 or 2
  u8 attrs = 0;
  u8 reserved = 0; // scratch for the drawing functions; not compared by ==, leave it 0
  Color fg;
  Color bg;

  /// @page Cell/str  tui::Cell::str
  /// Returns the text of the [`Cell`](../Cell.md): the first `len` bytes of `text`.
  ///
  /// ## Return value
  ///
  /// A view of the bytes in the cell. The view is valid for as long as the cell is and until the cell is written again. The right half of a wide glyph gives an empty view.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(4, 1, h);
  /// buf.put(0, 0, "a\xe6\xbc\xa2", {});
  ///
  /// OAT_ASSERT(buf.at(0, 0).str() == "a");
  /// OAT_ASSERT(buf.at(1, 0).str() == "\xe6\xbc\xa2");
  /// OAT_ASSERT(buf.at(2, 0).str().empty());     // the right half of the wide glyph
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`style`](style.md) | Returns the style of the cell. |
  /// | [`Buffer::at`](../Buffer/at.md) | Returns the cell at a position. |
  Str str() const { return Str(text, len); }
  /// @page Cell/style  tui::Cell::style
  /// Returns the colours and attributes of the [`Cell`](../Cell.md) as one [`Style`](../../base/Style.md).
  ///
  /// ## Return value
  ///
  /// A `Style` made of `fg`, `bg` and `attrs`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Style warn{Color::rgb(255, 200, 0), Color{}, attr::Bold};
  /// Buffer buf = Buffer::create(8, 1, h);
  /// buf.put(0, 0, "careful", warn);
  ///
  /// OAT_ASSERT(buf.at(3, 0).style() == warn);
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`str`](str.md) | Returns the text of the cell. |
  /// | [`Buffer::set_style`](../Buffer/set_style.md) | Changes the style of cells and keeps their text. |
  Style style() const { return Style{fg, bg, attrs}; }

  /// @page Cell/operators  tui::Cell::operator==
  /// Compares two [`Cell`](../Cell.md)s by `len`, `width`, `attrs`, `fg`, `bg` and the first `len` bytes of `text`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a`, `b` | The cells to compare. |
  ///
  /// ## Return value
  ///
  /// `true` if every compared member is equal.
  ///
  /// ## Notes
  ///
  /// `reserved` is not compared, so two cells that differ only in `reserved` are equal. The bytes of `text` after the first `len` are not compared either.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Cell a;
  /// Cell b;
  /// b.reserved = 3;
  /// OAT_ASSERT(a == b);
  ///
  /// b.attrs = attr::Bold;
  /// OAT_ASSERT(!(a == b));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`str`](str.md) | Returns the text that is compared. |
  /// | [`style`](style.md) | Returns the style that is compared. |
  friend bool operator==(const Cell& a, const Cell& b) {
    return a.len == b.len && a.width == b.width && a.attrs == b.attrs && a.fg == b.fg &&
           a.bg == b.bg && std::memcmp(a.text, b.text, a.len < CAPACITY ? a.len : CAPACITY) == 0;
  }
};
static_assert(sizeof(Cell) == 32);

/// @page rgb_to_256  tui::rgb_to_256
/// Returns the entry of the xterm 256-colour palette that is nearest to the colour (`r`, `g`, `b`). The entry is one of the 6 x 6 x 6 colour cube (16 to 231) or one of the grey ramp (232 to 255), whichever is nearer.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `r` | The red component, 0 to 255. |
/// | `g` | The green component, 0 to 255. |
/// | `b` | The blue component, 0 to 255. |
///
/// ## Return value
///
/// A palette index from 16 to 255.
///
/// ## Notes
///
/// The 16 system colours (0 to 15) are never chosen, since terminals let users redefine them.
///
/// Distance is the sum of the squared differences of the three components. The function compares the nearest cube entry with the nearest grey and returns the cube entry unless the grey is strictly nearer.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// OAT_ASSERT(rgb_to_256(255, 0, 0) == 196);       // red in the cube
/// OAT_ASSERT(rgb_to_256(128, 128, 128) == 244);   // a grey from the ramp
/// OAT_ASSERT(rgb_to_256(0, 0, 0) == 16);          // black in the cube, not system colour 0
///
/// Color c = Color::indexed(rgb_to_256(0, 95, 175));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Color`](../base/Color.md) | `Color::indexed` takes the index that this function returns. |
u8 rgb_to_256(u8 r, u8 g, u8 b);

/// @page Buffer  tui::Buffer
/// A `Buffer` is a grid of `w` by `h` [`Cell`](Cell.md)s, stored row by row. Widgets and applications draw into a `Buffer`, and the terminal code sends it to the screen.
///
/// Every drawing call clips to the buffer, so a call that reaches past an edge draws only the part inside it. A wide glyph is never left half drawn: the drawing calls blank or replace the other half instead.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Cell* cells` | The `w * h` cells, row by row. The default is `nullptr`. |
/// | `u16 w` | The width in columns. The default is 0. |
/// | `u16 h` | The height in rows. The default is 0. |
///
/// ## Member functions
///
/// ### Making and freeing
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Buffer/create.md) | Makes a buffer of blank cells. |
/// | [`destroy`](Buffer/destroy.md) | Gives the cells back to the allocator. |
///
/// ### Size and access
///
/// | Name | Description |
/// | --- | --- |
/// | [`area`](Buffer/area.md) | Returns the rectangle that the buffer covers. |
/// | [`count`](Buffer/count.md) | Returns the number of cells. |
/// | [`at`](Buffer/at.md) | Returns the cell at a column and a row. |
///
/// ### Drawing
///
/// | Name | Description |
/// | --- | --- |
/// | [`clear`](Buffer/clear.md) | Makes every cell a blank in one style. |
/// | [`set`](Buffer/set.md) | Writes one cluster into one cell. |
/// | [`put`](Buffer/put.md) | Writes a string along a row. |
/// | [`fill`](Buffer/fill.md) | Fills a rectangle with one cluster. |
/// | [`set_style`](Buffer/set_style.md) | Changes the style of a rectangle and keeps its text. |
///
/// ## Notes
///
/// [`create`](Buffer/create.md) takes the cells from an allocator, and [`destroy`](Buffer/destroy.md) gives them back to the same allocator. A `Buffer` is a plain struct, so copying one copies the pointer, not the cells.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Buffer buf = Buffer::create(20, 3, h);
/// Style title{Color::rgb(255, 255, 255), Color::indexed(rgb_to_256(0, 95, 175)), attr::Bold};
///
/// buf.fill(Rect{0, 0, 20, 1}, " ", title);
/// u16 end = buf.put(1, 0, "Orders", title);
/// OAT_ASSERT(end == 7);
/// OAT_ASSERT(buf.at(1, 0).str() == "O");
///
/// buf.set_style(Rect{0, 2, 20, 1}, Style{.attrs = attr::Dim});
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Cell`](Cell.md) | One cell of the grid. |
/// | [`tui::Rect`](../base/Rect.md) | The rectangles that the drawing calls take. |
/// | [`oat/tui/widgets.h`](../widgets.md) | Widgets that draw into a `Buffer`. |
/// | [`oat/tui/terminal.h`](../terminal.md) | Sends a `Buffer` to the terminal. |
struct Buffer {
  Cell* cells = nullptr;
  u16 w = 0;
  u16 h = 0;

  /// @page Buffer/create  tui::Buffer::create
  /// Makes a [`Buffer`](../Buffer.md) of `w` by `h` cells, taking the cells from `a`. Every cell is a blank: one space, one column wide, in the default style.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `w` | The width in columns. |
  /// | `h` | The height in rows. |
  /// | `a` | The [`Allocator`](../../../memory/Allocator.md) that the cells come from. |
  ///
  /// ## Return value
  ///
  /// The buffer. If `w` or `h` is 0, the buffer has no cells and `cells` is `nullptr`.
  ///
  /// ## Notes
  ///
  /// Give the cells back with [`destroy`](destroy.md), passing the same allocator.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(80, 24, h);
  /// OAT_ASSERT(buf.count() == 80 * 24);
  /// OAT_ASSERT(buf.at(79, 23).str() == " ");
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Gives the cells back. |
  /// | [`clear`](clear.md) | Makes every cell a blank again. |
  static Buffer create(u16 w, u16 h, Allocator& a);
  /// @page Buffer/destroy  tui::Buffer::destroy
  /// Gives the cells of the [`Buffer`](../Buffer.md) back to `a` and leaves an empty buffer: `cells` is `nullptr`, and `w` and `h` are 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The [`Allocator`](../../../memory/Allocator.md) that [`create`](create.md) took the cells from. The function does not check that it is the same one. |
  ///
  /// ## Notes
  ///
  /// A copy of the buffer still points at the freed cells after `destroy`, and must not be used.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(10, 2, h);
  /// buf.destroy(h);
  /// OAT_ASSERT(buf.cells == nullptr && buf.w == 0 && buf.h == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Takes the cells from an allocator. |
  void destroy(Allocator& a);

  /// @page Buffer/area  tui::Buffer::area
  /// Returns the rectangle that the [`Buffer`](../Buffer.md) covers.
  ///
  /// ## Return value
  ///
  /// `Rect{0, 0, w, h}`.
  ///
  /// ## Notes
  ///
  /// The layout functions of [`oat/tui/layout.h`](../../layout.md) take this rectangle and split it into the areas that widgets draw into.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(40, 10, h);
  /// Rect all = buf.area();
  /// OAT_ASSERT(all.x == 0 && all.y == 0 && all.w == 40 && all.h == 10);
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`count`](count.md) | Returns the number of cells. |
  /// | [`tui::Rect`](../../base/Rect.md) | The type that this function returns. |
  Rect area() const { return Rect{0, 0, w, h}; }
  /// @page Buffer/count  tui::Buffer::count
  /// Returns the number of cells in the [`Buffer`](../Buffer.md).
  ///
  /// ## Return value
  ///
  /// `w * h`, computed in 32 bits.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(6, 2, h);
  /// OAT_ASSERT(buf.count() == 12);
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`area`](area.md) | Returns the rectangle that the buffer covers. |
  u32 count() const { return static_cast<u32>(w) * h; }

  /// @page Buffer/at  tui::Buffer::at
  /// ```cpp nocheck
  /// Cell& at(u16 x, u16 y);               // (1)
  /// const Cell& at(u16 x, u16 y) const;   // (2)
  /// ```
  ///
  /// Returns the [`Cell`](../Cell.md) at column `x` and row `y` of the [`Buffer`](../Buffer.md).
  ///
  /// 1. Returns a cell that can be changed.
  /// 2. Returns a cell that can only be read, for a `const` buffer.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `x` | The column, from 0. |
  /// | `y` | The row, from 0. |
  ///
  /// ## Return value
  ///
  /// A reference to the cell. The reference is valid until the buffer is destroyed.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `x < w` and `y < h`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// Writing to a cell through `at` skips what [`set`](set.md) does for wide glyphs and for text that a cell may not hold. Use `at` to read cells, and use the drawing calls to write text.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(10, 3, h);
  /// buf.put(2, 1, "hi", {});
  ///
  /// OAT_ASSERT(buf.at(2, 1).str() == "h");
  /// buf.at(3, 1).attrs = attr::Underline;
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Writes one cluster into one cell. |
  /// | [`Cell::str`](../Cell/str.md) | Returns the text of a cell. |
  Cell& at(u16 x, u16 y) {
    OAT_ASSERT(x < w && y < h);
    return cells[static_cast<u32>(y) * w + x];
  }
  const Cell& at(u16 x, u16 y) const {
    OAT_ASSERT(x < w && y < h);
    return cells[static_cast<u32>(y) * w + x];
  }

  /// @page Buffer/clear  tui::Buffer::clear
  /// Makes every cell of the [`Buffer`](../Buffer.md) a blank with style `s`: one space, one column wide, with `reserved` set to 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The [`Style`](../../base/Style.md) of every cell. The default is the terminal's default colours with no attributes. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of cells.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(8, 2, h);
  /// buf.put(0, 0, "old text", {});
  ///
  /// Style dark{Color{}, Color::indexed(236), 0};
  /// buf.clear(dark);
  /// OAT_ASSERT(buf.at(0, 0).str() == " ");
  /// OAT_ASSERT(buf.at(7, 1).style() == dark);
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`fill`](fill.md) | Fills one rectangle instead of the whole buffer. |
  /// | [`create`](create.md) | Makes a buffer whose cells are already blank. |
  void clear(Style s = {});

  /// @page Buffer/set  tui::Buffer::set
  /// Writes the cluster `c` with style `s` into the cell at column `x` and row `y` of the [`Buffer`](../Buffer.md). A cluster that is 2 columns wide also fills the cell to its right with a continuation cell of width 0.
  ///
  /// Writing over either half of a wide glyph that is already in the buffer blanks the other half, which keeps its style. A wide cluster that would start in the last column is written as a single space instead.
  ///
  /// A cluster that is longer than [`Cell::CAPACITY`](../Cell.md) bytes, that is not valid UTF-8, or that contains a C0 or C1 control character is stored as U+FFFD, one column wide. If that cluster was 2 columns wide, a blank follows the U+FFFD.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `x` | The column. A position outside the buffer writes nothing. |
  /// | `y` | The row. A position outside the buffer writes nothing. |
  /// | `c` | The [`Cluster`](../../text/Cluster.md) to write. A cluster with a width of 0 or no text writes nothing. |
  /// | `s` | The [`Style`](../../base/Style.md) of the cell. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `c.width` is at most 2.
  ///
  /// ## Notes
  ///
  /// A cluster made by hand is checked for what a cell may hold in the same way as one from [`next_cluster`](../../text/next_cluster.md). Its width is not compared with its text, so a cluster with the wrong width is stored with that width.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(4, 1, h);
  /// buf.set(0, 0, Cluster{"\xe6\xbc\xa2", 2}, {});
  /// OAT_ASSERT(buf.at(1, 0).width == 0);
  ///
  /// buf.set(1, 0, Cluster{"x", 1}, {});      // over the right half of the wide glyph
  /// OAT_ASSERT(buf.at(0, 0).str() == " ");   // the left half became a blank
  ///
  /// buf.set(3, 0, Cluster{"\xe6\xbc\xa2", 2}, {});
  /// OAT_ASSERT(buf.at(3, 0).str() == " ");   // no room for a wide glyph in the last column
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`put`](put.md) | Writes a whole string along a row. |
  /// | [`next_cluster`](../../text/next_cluster.md) | Splits text into the clusters that `set` takes. |
  /// | [`at`](at.md) | Returns the cell at a position. |
  void set(u16 x, u16 y, Cluster c, Style s);

  /// @page Buffer/put  tui::Buffer::put
  /// ```cpp nocheck
  /// u16 put(u16 x, u16 y, Str text, Style s, Rect clip);   // (1)
  /// u16 put(u16 x, u16 y, Str text, Style s);              // (2)
  /// ```
  ///
  /// Writes `text` with style `s` on row `y` of the [`Buffer`](../Buffer.md), starting at column `x`, one cluster per cell. A wide cluster takes two cells, and a cluster of width 0 takes none.
  ///
  /// 1. Writes only inside the part of `clip` that is in the buffer.
  /// 2. Writes inside the whole buffer, as `put(x, y, text, s, area())`.
  ///
  /// A wide cluster that the left or right edge of the clip would cut is written as a single space in the column that is inside the clip. Clusters that start left of the clip still move the column forward, so the text keeps its place and only its visible part is drawn.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `x` | The column of the first cluster. It may be left of the clip. |
  /// | `y` | The row. |
  /// | `text` | The UTF-8 [`Str`](../../../base/Str.md) to write. Each cluster is stored as [`set`](set.md) stores it. |
  /// | `s` | The [`Style`](../../base/Style.md) of every cell written. |
  /// | `clip` | The [`Rect`](../../base/Rect.md) outside which nothing is written. |
  ///
  /// ## Return value
  ///
  /// The column after the last cell written, or `x` if row `y` is outside the clip. A caller can pass this column to the next `put` to continue the line.
  ///
  /// ## Complexity
  ///
  /// Linear in the length of `text` up to the right edge of the clip. The function stops reading at that edge.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(12, 2, h);
  /// u16 end = buf.put(0, 0, "Total:", {});
  /// end = buf.put(end + 1, 0, "42", Style{.attrs = attr::Bold});
  /// OAT_ASSERT(end == 9);
  ///
  /// u16 cut = buf.put(0, 1, "abcdef", {}, Rect{2, 1, 3, 1});   // only c, d and e are drawn
  /// OAT_ASSERT(cut == 5);
  /// OAT_ASSERT(buf.at(1, 1).str() == " " && buf.at(2, 1).str() == "c");
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Writes one cluster into one cell. |
  /// | [`text_width`](../../text/text_width.md) | Returns how many columns `put` will use. |
  /// | [`wrap_next_line`](../../text/wrap_next_line.md) | Splits text into lines that fit a width. |
  u16 put(u16 x, u16 y, Str text, Style s, Rect clip);
  u16 put(u16 x, u16 y, Str text, Style s) { return put(x, y, text, s, area()); }

  /// @page Buffer/fill  tui::Buffer::fill
  /// Fills the part of `r` that is in the [`Buffer`](../Buffer.md) with the first cluster of `symbol`, in style `s`. A wide cluster is written in every second column. Where a wide cluster would not fit at the right edge of `r`, a space is written instead.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `r` | The [`Rect`](../../base/Rect.md) to fill. |
  /// | `symbol` | The text whose first cluster fills the rectangle. Pass `" "` to fill with blanks. An empty string, or one whose first cluster has a width of 0, writes nothing. |
  /// | `s` | The [`Style`](../../base/Style.md) of every cell. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of cells in `r`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(10, 3, h);
  /// buf.fill(Rect{0, 0, 10, 1}, "-", {});
  /// buf.fill(Rect{0, 1, 5, 1}, "\xe6\xbc\xa2", {});   // a wide glyph at columns 0 and 2
  ///
  /// OAT_ASSERT(buf.at(9, 0).str() == "-");
  /// OAT_ASSERT(buf.at(2, 1).width == 2);
  /// OAT_ASSERT(buf.at(4, 1).str() == " ");           // no room for a third wide glyph
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Makes every cell of the buffer a blank. |
  /// | [`set_style`](set_style.md) | Changes the style of a rectangle and keeps its text. |
  void fill(Rect r, Str symbol, Style s);

  /// @page Buffer/set_style  tui::Buffer::set_style
  /// Gives every cell in the part of `r` that is in the [`Buffer`](../Buffer.md) the style `s`. The text and width of each cell stay as they are.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `r` | The [`Rect`](../../base/Rect.md) to restyle. |
  /// | `s` | The new [`Style`](../../base/Style.md): `fg`, `bg` and `attrs` replace those of each cell. |
  ///
  /// ## Complexity
  ///
  /// Linear in the number of cells in `r`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Buffer buf = Buffer::create(10, 2, h);
  /// buf.put(0, 1, "selected", {});
  ///
  /// Style highlight{Color{}, Color{}, attr::Reverse};
  /// buf.set_style(Rect{0, 1, 10, 1}, highlight);
  /// OAT_ASSERT(buf.at(0, 1).str() == "s");
  /// OAT_ASSERT(buf.at(0, 1).style() == highlight);
  ///
  /// buf.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`fill`](fill.md) | Replaces the text as well as the style. |
  /// | [`Cell::style`](../Cell/style.md) | Returns the style of one cell. |
  void set_style(Rect r, Style s);
};

} // namespace oat::tui
