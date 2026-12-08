// oat/tui/widgets.h - widgets as free functions over plain structs.
//
// Each draw_* writes into a Buffer, clipped to its Rect, and allocates
// nothing. Widgets keep no state between frames: what to show (selection,
// scroll offset) is in the data, and a widget that has to adjust it returns
// the value it used so the application can store it.
#pragma once

#include "buffer.h"
#include "layout.h"

namespace oat::tui {

namespace border {
inline constexpr u8 Top = 1;
inline constexpr u8 Right = 2;
inline constexpr u8 Bottom = 4;
inline constexpr u8 Left = 8;
inline constexpr u8 All = 15;
} // namespace border

enum class BorderType : u8 { Plain, Rounded, Double, Thick };

struct BlockData {
  Str title;           // drawn on the top border, from the second column
  u8 borders = border::All;
  BorderType type = BorderType::Plain;
  Style style;         // fills the whole rect
  Style border_style;
  Style title_style;
};

// Fills the rect, draws the borders and title, and returns the area inside.
Rect draw_block(Buffer& buf, Rect area, const BlockData& block);

struct ParagraphData {
  Str text;            // '\n' starts a new line
  Style style;
  bool wrap = true;    // word wrap; otherwise each line is cut at the right edge
  u32 scroll = 0;      // lines (after wrapping) skipped at the top
};

void draw_paragraph(Buffer& buf, Rect area, const ParagraphData& p);

// The number of rows `text` takes when wrapped to `width` columns.
u32 wrapped_height(Str text, u16 width);

// The scroll offset that shows `selected` in `rows` rows: `offset`, moved just
// far enough. draw_list and draw_table apply it; an application that draws its
// own rows, or needs the offset before it draws, calls it directly.
u32 scroll_to_show(u32 offset, Option<u32> selected, u32 rows);

struct ListData {
  Span<const Str> items;
  Option<u32> selected;
  u32 offset = 0;      // first item shown
  Style style;
  Style selected_style; // the whole selected row
  Str highlight;       // drawn before the selected item; others are indented by its width
};

// Returns the offset used: `offset`, moved just enough to show the selection.
u32 draw_list(Buffer& buf, Rect area, const ListData& list);

struct TableData {
  Span<const Constraint> widths; // one per column, at most 64
  Span<const Str> header;        // one per column, or empty for no header row
  Span<const Str> cells;         // row-major, widths.size() per row
  Option<u32> selected;
  u32 offset = 0;
  u16 spacing = 1;               // columns between neighbouring columns
  Style style;
  Style header_style;
  Style selected_style;
};

// Returns the row offset used, as draw_list does.
u32 draw_table(Buffer& buf, Rect area, const TableData& table);

struct TabsData {
  Span<const Str> titles;
  u32 selected = 0;
  Str divider = "\xe2\x94\x82"; // U+2502
  Style style;
  Style selected_style;
};

// One row: " a │ b │ c ", the selected title in selected_style.
void draw_tabs(Buffer& buf, Rect area, const TabsData& tabs);
// The tab draw_tabs shows at (x, y), for mouse clicks; none on a divider.
Option<u32> tab_at(Rect area, const TabsData& tabs, u16 x, u16 y);

struct GaugeData {
  f64 ratio = 0;       // clamped to 0..1
  Str label;           // centred on the middle row; empty shows the percentage
  Color bar;           // the filled part's colour
  Style style;         // the empty part, and the label's colour and attributes
};

// A horizontal bar with eighth-cell precision.
void draw_gauge(Buffer& buf, Rect area, const GaugeData& gauge);

struct LogData {
  Span<const Str> lines; // oldest first
  Style style;
  bool wrap = false;
};

// The tail of `lines`, as many as fit. Like a terminal, the log starts at the
// top row until it is full; from then on the newest line is on the bottom row.
void draw_log(Buffer& buf, Rect area, const LogData& log);

struct SparklineData {
  Span<const u32> values; // oldest first; the newest that fit are shown
  u32 max = 0;            // the value of a full column; 0 means the largest value
  Style style;
  bool braille = false;   // two values per cell, four dots high; else one per cell in eighths
};

// In eighths, a full cell is a reversed space and only the top of a column is
// a block glyph (see charts.h for why).
void draw_sparkline(Buffer& buf, Rect area, const SparklineData& spark);

} // namespace oat::tui
