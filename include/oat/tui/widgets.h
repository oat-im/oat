// oat/tui/widgets.h - widgets as free functions over plain structs.
//
// Each draw_* writes into a Buffer, clipped to its Rect, and allocates
// nothing. Widgets keep no state between frames: what to show (selection,
// scroll offset) is in the data, and a widget that has to adjust it returns
// the value it used so the application can store it.
#pragma once

/// @header
/// This header declares widgets as free functions over plain structs: boxes with borders, paragraphs, lists, tables, tabs, gauges, logs and sparklines. Each `draw_` function writes into a [`Buffer`](buffer/Buffer.md), clipped to the [`Rect`](base/Rect.md) that it is given, allocates no memory and keeps no state from one frame to the next. A widget that moves a scroll offset returns the offset it used, so that the application can store it.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/widgets.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/widgets.h`](../../../include/oat/tui/widgets.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Widgets](../../guide/5-tui/05-widgets.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`BlockData`](widgets/BlockData.md) | A box with borders and a title. |
/// | [`ParagraphData`](widgets/ParagraphData.md) | Text drawn over several rows. |
/// | [`ListData`](widgets/ListData.md) | A list of items, one of which may be selected. |
/// | [`TableData`](widgets/TableData.md) | Rows of cells in columns, with an optional header row. |
/// | [`TabsData`](widgets/TabsData.md) | A row of tab titles, one of them selected. |
/// | [`GaugeData`](widgets/GaugeData.md) | A horizontal bar that shows a ratio. |
/// | [`LogData`](widgets/LogData.md) | The newest lines of a log. |
/// | [`SparklineData`](widgets/SparklineData.md) | A small chart of recent values. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_block`](widgets/draw_block.md) | Draws a box and returns the area inside it. |
/// | [`draw_paragraph`](widgets/draw_paragraph.md) | Draws text, wrapped or cut, from a scroll offset. |
/// | [`wrapped_height`](widgets/wrapped_height.md) | Returns the number of rows that wrapped text takes. |
/// | [`scroll_to_show`](widgets/scroll_to_show.md) | Returns the scroll offset that shows a selected row. |
/// | [`draw_list`](widgets/draw_list.md) | Draws a list and returns the scroll offset it used. |
/// | [`draw_table`](widgets/draw_table.md) | Draws a table and returns the scroll offset it used. |
/// | [`draw_tabs`](widgets/draw_tabs.md) | Draws a row of tabs. |
/// | [`tab_at`](widgets/tab_at.md) | Returns the tab at a position, for mouse clicks. |
/// | [`draw_gauge`](widgets/draw_gauge.md) | Draws a gauge to an eighth of a cell. |
/// | [`draw_log`](widgets/draw_log.md) | Draws the newest lines of a log. |
/// | [`draw_sparkline`](widgets/draw_sparkline.md) | Draws a sparkline in eighths of a cell or in braille dots. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`border::Top`, `Right`, `Bottom`, `Left`, `All`](widgets/Top.md) | Bits that choose which sides of a box have a border. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`BorderType`](widgets/BorderType.md) | Plain, rounded, double or thick lines for the borders of a box. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer`, which widgets draw into. |
/// | [`oat/tui/layout.h`](layout.md) | `split`, which divides the screen into areas for widgets, and `Constraint`. |
/// | [`oat/tui/text.h`](text.md) | `wrap_next_line` and `text_width`, which paragraphs and lists use. |
/// | [`oat/tui/charts.h`](charts.md) | Charts, which follow the same rules as widgets. |
/// | [`oat/tui/msg.h`](msg.md) | The mouse messages whose positions `tab_at` takes. |

#include "buffer.h"
#include "layout.h"

namespace oat::tui {

namespace border {
/// @page Top  tui::border::Top, Right, Bottom, Left, All
/// ```cpp nocheck
/// namespace border {
/// inline constexpr u8 Top = 1;
/// inline constexpr u8 Right = 2;
/// inline constexpr u8 Bottom = 4;
/// inline constexpr u8 Left = 8;
/// inline constexpr u8 All = 15;
/// }
/// ```
///
/// These bits choose which sides of a box have a border. They live in the namespace `oat::tui::border` and are combined with `|` in [`BlockData::borders`](BlockData.md).
///
/// | Name | Description |
/// | --- | --- |
/// | `Top` | The top border. |
/// | `Right` | The right border. |
/// | `Bottom` | The bottom border. |
/// | `Left` | The left border. |
/// | `All` | All four borders, the value of `Top \| Right \| Bottom \| Left`. |
///
/// ## Notes
///
/// A corner is drawn only where both of its sides have a border. Each side with a border takes one row or column from the area that [`draw_block`](draw_block.md) returns.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 4, h);
/// Rect inside = draw_block(buf, buf.area(), BlockData{.borders = border::Left | border::Bottom});
/// OAT_ASSERT(inside == (Rect{1, 0, 9, 3}));
/// OAT_ASSERT(buf.at(0, 3).str() == "\xe2\x94\x94");   // U+2514, the bottom left corner
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::BlockData`](BlockData.md) | The struct whose `borders` takes these bits. |
/// | [`tui::BorderType`](BorderType.md) | The kind of line the borders are drawn with. |
inline constexpr u8 Top = 1;
inline constexpr u8 Right = 2;
inline constexpr u8 Bottom = 4;
inline constexpr u8 Left = 8;
inline constexpr u8 All = 15;
} // namespace border

/// @page BorderType  tui::BorderType
/// `BorderType` chooses the box-drawing characters that [`draw_block`](draw_block.md) draws the borders with. It is the type of [`BlockData::type`](BlockData.md).
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Plain` | Thin lines with square corners: `─`, `│`, `┌`, `┐`, `└`, `┘`. |
/// | `Rounded` | Thin lines with rounded corners: `─`, `│`, `╭`, `╮`, `╰`, `╯`. |
/// | `Double` | Double lines: `═`, `║`, `╔`, `╗`, `╚`, `╝`. |
/// | `Thick` | Thick lines: `━`, `┃`, `┏`, `┓`, `┗`, `┛`. |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 3, h);
/// draw_block(buf, buf.area(), BlockData{.type = BorderType::Rounded});
/// OAT_ASSERT(buf.at(0, 0).str() == "\xe2\x95\xad");   // U+256D, a rounded corner
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::BlockData`](BlockData.md) | The struct that holds a `BorderType`. |
/// | [`tui::border::Top`](Top.md) | The bits that choose which sides have a border. |
enum class BorderType : u8 { Plain, Rounded, Double, Thick };

/// @page BlockData  tui::BlockData
/// ```cpp nocheck
/// struct BlockData {
///   Str title;
///   u8 borders = border::All;
///   BorderType type = BorderType::Plain;
///   Style style;
///   Style border_style;
///   Style title_style;
/// };
/// ```
///
/// `BlockData` describes a box for [`draw_block`](draw_block.md): a filled rectangle with borders on some or all of its sides and a title on its top row.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Str title` | `{}` | The title, drawn on the top row from the first column inside the left border. An empty title draws nothing. |
/// | `u8 borders` | `border::All` | Which sides have a border: the [`border`](Top.md) bits combined with `\|`. |
/// | `BorderType type` | `BorderType::Plain` | The kind of line that the borders are drawn with. |
/// | `Style style` | `{}` | The style that fills the whole rectangle. |
/// | `Style border_style` | `{}` | The style of the borders. |
/// | `Style title_style` | `{}` | The style of the title. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_block`](draw_block.md) | Draws the box and returns the area inside it. |
///
/// ## Notes
///
/// The title is not padded. To leave a space between the title and the border line on each side, put the spaces in `title`.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(20, 5, h);
/// BlockData block{.title = " Log ", .borders = border::Top | border::Bottom};
/// Rect inside = draw_block(buf, buf.area(), block);
/// OAT_ASSERT(inside == (Rect{0, 1, 20, 3}));   // no columns are taken on the sides
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::border::Top`](Top.md) | The bits for `borders`. |
/// | [`tui::BorderType`](BorderType.md) | The kinds of line for `type`. |
struct BlockData {
  Str title;           // drawn on the top border, from the second column
  u8 borders = border::All;
  BorderType type = BorderType::Plain;
  Style style;         // fills the whole rect
  Style border_style;
  Style title_style;
};

/// @page draw_block  tui::draw_block
/// Fills `area` with `block.style`, draws the borders that `block.borders` chooses and the title, and returns the area inside the borders. A widget is then drawn into the returned area.
///
/// The corners are drawn where two borders meet. The title is written on the top row of `area`, from the column after the left border (or from the first column if there is no left border), and is cut at the right border.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. Every cell outside it is skipped. |
/// | `area` | The rectangle of the box, borders included. |
/// | `block` | The title, the borders and the styles. See [`BlockData`](BlockData.md). |
///
/// ## Return value
///
/// The area inside the borders, cut to the buffer. Each side with a border takes one row or column. If `area` is empty, or if no row or no column is left inside the borders, the return value is an empty `Rect{}`.
///
/// ## Notes
///
/// A `Rect` that runs past column or row 65535 is cut there before the box is drawn.
///
/// The title is drawn on the top row whether or not the top border is set. Without a top border, that row is also the first row of the area inside.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(20, 5, h);
/// Rect inside = draw_block(buf, buf.area(), BlockData{.title = " Box "});
///
/// OAT_ASSERT(inside == (Rect{1, 1, 18, 3}));
/// OAT_ASSERT(buf.at(0, 0).str() == "\xe2\x94\x8c");   // U+250C, the top left corner
/// OAT_ASSERT(buf.at(2, 0).str() == "B");               // the title starts after its space
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::BlockData`](BlockData.md) | What the box looks like. |
/// | [`oat/tui/layout.h`](../layout.md) | `shrink`, which takes space off the sides of a `Rect` without drawing. |
Rect draw_block(Buffer& buf, Rect area, const BlockData& block);

/// @page ParagraphData  tui::ParagraphData
/// ```cpp nocheck
/// struct ParagraphData {
///   Str text;
///   Style style;
///   bool wrap = true;
///   u32 scroll = 0;
/// };
/// ```
///
/// `ParagraphData` describes text for [`draw_paragraph`](draw_paragraph.md), drawn over several rows and either wrapped at words or cut at the right edge.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Str text` | `{}` | The text. A `'\n'` starts a new line. |
/// | `Style style` | `{}` | The style of the text and of the whole area. |
/// | `bool wrap` | `true` | With `true`, lines are wrapped at words. With `false`, each line is cut at the right edge. |
/// | `u32 scroll` | `0` | The number of lines, counted after wrapping, that are skipped at the top. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_paragraph`](draw_paragraph.md) | Draws the paragraph. |
/// | [`wrapped_height`](wrapped_height.md) | Returns the number of rows that wrapped text takes. |
///
/// ## Notes
///
/// The paragraph keeps no scroll position of its own. The application stores `scroll` and changes it, for example on a key press. [`wrapped_height`](wrapped_height.md) gives the number of lines, from which the largest useful `scroll` follows.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 2, h);
/// Str text = "one\ntwo\nthree";
/// ParagraphData p{.text = text, .scroll = wrapped_height(text, 10) - 2};
/// draw_paragraph(buf, buf.area(), p);   // shows the last two lines
/// OAT_ASSERT(buf.at(0, 0).str() == "t" && buf.at(1, 0).str() == "w");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::LogData`](LogData.md) | Lines that are shown from the newest back. |
/// | [`oat/tui/text.h`](../text.md) | `wrap_next_line`, which wraps the text. |
struct ParagraphData {
  Str text;            // '\n' starts a new line
  Style style;
  bool wrap = true;    // word wrap; otherwise each line is cut at the right edge
  u32 scroll = 0;      // lines (after wrapping) skipped at the top
};

/// @page draw_paragraph  tui::draw_paragraph
/// Fills `area` with `p.style` and draws the lines of `p.text` that fit, one per row, starting with line `p.scroll`. With `p.wrap` set, the lines are made by [`wrap_next_line`](../text.md), which breaks after spaces, at `'\n'`, or inside a word that is wider than the area. Without `p.wrap`, a line ends only at `'\n'`, and the part of it past the right edge is not drawn.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle to draw in. The part of it outside `buf` is skipped. |
/// | `p` | The text, the style, whether to wrap and how far to scroll. See [`ParagraphData`](ParagraphData.md). |
///
/// ## Notes
///
/// A `'\n'` at the very end of `p.text` does not add an empty line.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 3, h);
/// draw_paragraph(buf, buf.area(), ParagraphData{.text = "one two three four"});
/// // one two
/// // three four
/// OAT_ASSERT(buf.at(0, 1).str() == "t");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::wrapped_height`](wrapped_height.md) | Counts the rows that the wrapped text takes. |
/// | [`tui::draw_log`](draw_log.md) | Draws the newest lines of a log. |
void draw_paragraph(Buffer& buf, Rect area, const ParagraphData& p);

/// @page wrapped_height  tui::wrapped_height
/// Returns the number of rows that `text` takes when it is wrapped to `width` columns, as [`draw_paragraph`](draw_paragraph.md) wraps it with `wrap` set.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `text` | The text. A `'\n'` starts a new line. |
/// | `width` | The number of columns to wrap to. |
///
/// ## Return value
///
/// The number of lines after wrapping. An empty `text` takes 0 rows.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// OAT_ASSERT(wrapped_height("aaa bbb ccc", 3) == 3);
/// OAT_ASSERT(wrapped_height("aaa bbb ccc", 20) == 1);
/// OAT_ASSERT(wrapped_height("a\nb", 20) == 2);
/// OAT_ASSERT(wrapped_height("", 20) == 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::draw_paragraph`](draw_paragraph.md) | Draws the wrapped text. |
/// | [`tui::ParagraphData`](ParagraphData.md) | Its `scroll` counts the same lines. |
u32 wrapped_height(Str text, u16 width);

/// @page scroll_to_show  tui::scroll_to_show
/// Returns the scroll offset that shows the row `selected` in a view of `rows` rows. The offset is moved no further than it must be: up to `selected` if the selection is above the view, or down until `selected` is the last row shown if the selection is below the view.
///
/// A widget keeps no scroll offset of its own. The offset is in the data struct, and [`draw_list`](draw_list.md) and [`draw_table`](draw_table.md) call `scroll_to_show` and return the offset that they used, so that the application can store it. An application that draws its own rows, or that needs the offset before it draws, calls `scroll_to_show` directly.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `offset` | The index of the first row shown now. |
/// | `selected` | The index of the selected row, or `none`. |
/// | `rows` | The number of rows that the view has. |
///
/// ## Return value
///
/// The index of the first row to show. With no selection, with `rows` of 0, or with `selected` already in view, the return value is `offset`.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// OAT_ASSERT(scroll_to_show(0, 5, 3) == 3);      // 5 becomes the last of rows 3, 4, 5
/// OAT_ASSERT(scroll_to_show(4, 2, 3) == 2);      // 2 becomes the first row
/// OAT_ASSERT(scroll_to_show(1, 2, 3) == 1);      // 2 is already in view
/// OAT_ASSERT(scroll_to_show(7, none, 3) == 7);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::draw_list`](draw_list.md) | Applies the offset to a list. |
/// | [`tui::draw_table`](draw_table.md) | Applies the offset to the rows of a table. |
u32 scroll_to_show(u32 offset, Option<u32> selected, u32 rows);

/// @page ListData  tui::ListData
/// ```cpp nocheck
/// struct ListData {
///   Span<const Str> items;
///   Option<u32> selected;
///   u32 offset = 0;
///   Style style;
///   Style selected_style;
///   Str highlight;
/// };
/// ```
///
/// `ListData` describes a list for [`draw_list`](draw_list.md): items one per row, of which one may be selected.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Str> items` | `{}` | The items, from the top. |
/// | `Option<u32> selected` | `none` | The index of the selected item, or `none`. |
/// | `u32 offset` | `0` | The index of the first item shown. |
/// | `Style style` | `{}` | The style of the items that are not selected, and of the whole area. |
/// | `Style selected_style` | `{}` | The style of the whole row of the selected item. |
/// | `Str highlight` | `{}` | Text drawn before the selected item. The other items are indented by its width. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_list`](draw_list.md) | Draws the list and returns the offset it used. |
/// | [`scroll_to_show`](scroll_to_show.md) | Returns the offset that shows the selected item. |
///
/// ## Notes
///
/// A list keeps no state between frames. The application keeps `selected` and `offset` from one frame to the next, and stores in `offset` the value that `draw_list` returns.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str items[] = {"Red", "Green", "Blue"};
/// ListData list{.items = items, .selected = 1, .highlight = "* "};
///
/// Buffer buf = Buffer::create(12, 3, h);
/// draw_list(buf, buf.area(), list);
/// OAT_ASSERT(buf.at(0, 1).str() == "*");   // * Green
/// OAT_ASSERT(buf.at(2, 0).str() == "R");   // the other items are indented
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::TableData`](TableData.md) | Rows with several columns. |
/// | [`tui::TabsData`](TabsData.md) | Choices in one row. |
struct ListData {
  Span<const Str> items;
  Option<u32> selected;
  u32 offset = 0;      // first item shown
  Style style;
  Style selected_style; // the whole selected row
  Str highlight;       // drawn before the selected item; others are indented by its width
};

/// @page draw_list  tui::draw_list
/// Fills `area` with `list.style` and draws the items that fit, one per row, from the offset on. The row of the selected item is filled with `list.selected_style`, and `list.highlight` is drawn at its left. Every other item is indented by the width of `list.highlight`. An item that is wider than its row is cut at the right edge.
///
/// Before it draws, `draw_list` moves `list.offset` with [`scroll_to_show`](scroll_to_show.md), so that the selected item is in view.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle to draw in. Its height is the number of rows of the view. The part of it outside `buf` is skipped. |
/// | `list` | The items, the selection, the offset and the styles. See [`ListData`](ListData.md). |
///
/// ## Return value
///
/// The offset used: `list.offset`, moved no further than it must be to show the selected item. Store it in `list.offset` for the next frame.
///
/// ## Notes
///
/// The offset is computed from the height of `area` as it is given, before `area` is cut to the buffer.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str items[] = {"Apple", "Banana", "Cherry", "Date"};
/// ListData list{.items = items, .selected = 3, .highlight = "> "};
///
/// Buffer buf = Buffer::create(10, 2, h);
/// list.offset = draw_list(buf, buf.area(), list);
/// OAT_ASSERT(list.offset == 2);              // Cherry and Date are shown
/// OAT_ASSERT(buf.at(2, 0).str() == "C");
/// OAT_ASSERT(buf.at(0, 1).str() == ">");     // > Date
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::scroll_to_show`](scroll_to_show.md) | Computes the offset without drawing. |
/// | [`tui::draw_table`](draw_table.md) | Draws rows with several columns. |
u32 draw_list(Buffer& buf, Rect area, const ListData& list);

/// @page TableData  tui::TableData
/// ```cpp nocheck
/// struct TableData {
///   Span<const Constraint> widths;
///   Span<const Str> header;
///   Span<const Str> cells;
///   Option<u32> selected;
///   u32 offset = 0;
///   u16 spacing = 1;
///   Style style;
///   Style header_style;
///   Style selected_style;
/// };
/// ```
///
/// `TableData` describes a table for [`draw_table`](draw_table.md): rows of text in columns, with an optional header row. The column widths are [`Constraint`](../layout/Constraint.md) values, which `draw_table` passes to [`split`](../layout.md).
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Constraint> widths` | `{}` | The width of each column. There may be at most 64 columns. |
/// | `Span<const Str> header` | `{}` | One title per column, or empty for no header row. |
/// | `Span<const Str> cells` | `{}` | The cells, row by row, with `widths.size()` cells in each row. |
/// | `Option<u32> selected` | `none` | The index of the selected row, or `none`. The header row is not counted. |
/// | `u32 offset` | `0` | The index of the first row shown under the header. |
/// | `u16 spacing` | `1` | The number of columns between neighbouring columns. |
/// | `Style style` | `{}` | The style of the rows that are not selected, and of the whole area. |
/// | `Style header_style` | `{}` | The style of the header row. |
/// | `Style selected_style` | `{}` | The style of the selected row. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_table`](draw_table.md) | Draws the table and returns the row offset it used. |
/// | [`scroll_to_show`](scroll_to_show.md) | Returns the offset that shows the selected row. |
///
/// ## Notes
///
/// The number of rows is `cells.size() / widths.size()`. Cells left over after the last whole row are not drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Constraint widths[] = {Constraint::fill(), Constraint::fixed(3)};
/// const Str header[] = {"Item", "Qty"};
/// const Str cells[] = {"Tea", "2", "Milk", "1", "Bread", "4"};
/// TableData table{.widths = widths, .header = header, .cells = cells, .selected = 2};
///
/// Buffer buf = Buffer::create(16, 3, h);       // a header row and two rows of cells
/// table.offset = draw_table(buf, buf.area(), table);
/// OAT_ASSERT(table.offset == 1);               // Milk and Bread are shown
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::ListData`](ListData.md) | Rows with one column. |
/// | [`tui::Constraint`](../layout/Constraint.md) | The type of the column widths. |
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

/// @page draw_table  tui::draw_table
/// Fills `area` with `table.style`, draws the header row on the top row of `area` if `table.header` is not empty, and draws the rows of cells that fit under it, from the offset on. The columns are laid out across `area` by [`split`](../layout.md) with `table.widths` and `table.spacing`. Each cell is cut at the right edge of its column. The header row is filled with `table.header_style`, the selected row with `table.selected_style`, and every other row with `table.style`.
///
/// Before it draws, `draw_table` moves `table.offset` with [`scroll_to_show`](scroll_to_show.md), so that the selected row is in view. The view is the rows of `area` under the header row.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle to draw in, header row included. The part of it outside `buf` is skipped. |
/// | `table` | The columns, the header, the cells, the selection, the offset and the styles. See [`TableData`](TableData.md). |
///
/// ## Return value
///
/// The row offset used: `table.offset`, moved no further than it must be to show the selected row. Store it in `table.offset` for the next frame.
///
/// ## Preconditions
///
/// Asserts that `table.widths` has at most 64 columns, and that `table.header` is empty or has one title per column.
///
/// ## Notes
///
/// With no columns, nothing is drawn, not even the fill. The offset is computed from the height of `area` as it is given, before `area` is cut to the buffer.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Constraint widths[] = {Constraint::fixed(5), Constraint::fill()};
/// const Str header[] = {"Name", "Qty"};
/// const Str cells[] = {"tea", "2", "milk", "1"};
///
/// Buffer buf = Buffer::create(12, 3, h);
/// draw_table(buf, buf.area(), TableData{.widths = widths, .header = header, .cells = cells});
/// // Name  Qty
/// // tea   2
/// // milk  1
/// OAT_ASSERT(buf.at(6, 0).str() == "Q");   // the second column starts after one space
/// OAT_ASSERT(buf.at(0, 2).str() == "m");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::draw_list`](draw_list.md) | Draws rows with one column. |
/// | [`oat/tui/layout.h`](../layout.md) | `split`, which lays out the columns. |
u32 draw_table(Buffer& buf, Rect area, const TableData& table);

/// @page TabsData  tui::TabsData
/// ```cpp nocheck
/// struct TabsData {
///   Span<const Str> titles;
///   u32 selected = 0;
///   Str divider = "\xe2\x94\x82"; // U+2502
///   Style style;
///   Style selected_style;
/// };
/// ```
///
/// `TabsData` describes a row of tab titles for [`draw_tabs`](draw_tabs.md), with a divider between two titles and one title selected.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Str> titles` | `{}` | The titles, from the left. |
/// | `u32 selected` | `0` | The index of the selected title. An index past the last title selects none. |
/// | `Str divider` | `"\xe2\x94\x82"` | The text between two titles. The default is U+2502, a vertical line. |
/// | `Style style` | `{}` | The style of the row, the dividers and the titles that are not selected. |
/// | `Style selected_style` | `{}` | The style of the selected title. The spaces on both sides of it keep `style`. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_tabs`](draw_tabs.md) | Draws the row of tabs. |
/// | [`tab_at`](tab_at.md) | Returns the tab at a position, for mouse clicks. |
///
/// ## Notes
///
/// The same `TabsData` must be passed to `draw_tabs` and to `tab_at`, so that both measure the titles and the divider in the same way.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str titles[] = {"Files", "Search"};
/// TabsData tabs{.titles = titles, .selected = 1, .divider = "|",
///               .selected_style = Style{.attrs = attr::Bold}};
///
/// Buffer buf = Buffer::create(20, 1, h);
/// draw_tabs(buf, buf.area(), tabs);        // " Files | Search "
/// OAT_ASSERT(buf.at(7, 0).str() == "|");
/// OAT_ASSERT(buf.at(9, 0).attrs == attr::Bold);   // the S of Search
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::ListData`](ListData.md) | Choices one per row. |
/// | [`oat/tui/msg.h`](../msg.md) | The mouse messages whose positions `tab_at` takes. |
struct TabsData {
  Span<const Str> titles;
  u32 selected = 0;
  Str divider = "\xe2\x94\x82"; // U+2502
  Style style;
  Style selected_style;
};

/// @page draw_tabs  tui::draw_tabs
/// Draws the titles on the top row of `area`, each with a space on both sides and `tabs.divider` between two titles, as in ` a │ b │ c `. The row is first filled with `tabs.style`. The selected title is drawn in `tabs.selected_style`, and everything else in `tabs.style`. The titles that do not fit are cut at the right edge of `area`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle to draw in. Only its top row is used. The part of it outside `buf` is skipped. |
/// | `tabs` | The titles, the selection, the divider and the styles. See [`TabsData`](TabsData.md). |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str titles[] = {"One", "Two"};
/// Buffer buf = Buffer::create(12, 1, h);
/// draw_tabs(buf, buf.area(), TabsData{.titles = titles});
/// // " One │ Two "
/// OAT_ASSERT(buf.at(1, 0).str() == "O");
/// OAT_ASSERT(buf.at(5, 0).str() == "\xe2\x94\x82");
/// OAT_ASSERT(buf.at(7, 0).str() == "T");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::tab_at`](tab_at.md) | Finds the tab at a position in the row that `draw_tabs` draws. |
/// | [`tui::TabsData`](TabsData.md) | What the row shows. |
void draw_tabs(Buffer& buf, Rect area, const TabsData& tabs);
/// @page tab_at  tui::tab_at
/// Returns the index of the tab that [`draw_tabs`](draw_tabs.md) draws at the cell (`x`, `y`). A tab covers its title and the space on both sides of it. An application passes the position of a mouse click to find the tab that was clicked.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `area` | The rectangle that was passed to `draw_tabs`. |
/// | `tabs` | The data that was passed to `draw_tabs`. |
/// | `x`, `y` | The column and the row of the cell, counted from the top left of the screen. |
///
/// ## Return value
///
/// The index of the tab at (`x`, `y`), or `none` if the cell is on a divider, past the last tab, outside `area`, or on a row other than the top row of `area`.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str titles[] = {"One", "Two"};
/// TabsData tabs{.titles = titles};
/// Rect area{0, 0, 20, 1};                     // " One │ Two "
///
/// Option<u32> t = tab_at(area, tabs, 7, 0);
/// OAT_ASSERT(t && *t == 1);
/// OAT_ASSERT(!tab_at(area, tabs, 5, 0));      // the divider
/// OAT_ASSERT(!tab_at(area, tabs, 15, 0));     // past the last tab
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::draw_tabs`](draw_tabs.md) | Draws the row that `tab_at` measures. |
/// | [`oat/tui/msg.h`](../msg.md) | The mouse messages that carry `x` and `y`. |
Option<u32> tab_at(Rect area, const TabsData& tabs, u16 x, u16 y);

/// @page GaugeData  tui::GaugeData
/// ```cpp nocheck
/// struct GaugeData {
///   f64 ratio = 0;
///   Str label;
///   Color bar;
///   Style style;
/// };
/// ```
///
/// `GaugeData` describes a gauge for [`draw_gauge`](draw_gauge.md): a horizontal bar that is filled from the left in proportion to a ratio, with a label on top of it.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `f64 ratio` | `0` | How much of the bar is filled, from 0 to 1. Values outside that range are clamped to it, and NaN counts as 0. |
/// | `Str label` | `{}` | The label, centred on the middle row. An empty label shows the ratio as a percentage, rounded to a whole number. |
/// | `Color bar` | `Color{}` | The colour of the filled part. |
/// | `Style style` | `{}` | The style of the empty part, and the colour and attributes of the label. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_gauge`](draw_gauge.md) | Draws the gauge. |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 1, h);
/// draw_gauge(buf, buf.area(), GaugeData{.ratio = 1.5, .bar = Color::indexed(4)});
/// OAT_ASSERT(buf.at(3, 0).str() == "1");             // the label is 100%
/// OAT_ASSERT(buf.at(9, 0).bg == Color::indexed(4));  // the bar is full
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::SparklineData`](SparklineData.md) | A chart of several values. |
/// | [`tui::Color`](../base/Color.md) | The type of `bar`. |
struct GaugeData {
  f64 ratio = 0;       // clamped to 0..1
  Str label;           // centred on the middle row; empty shows the percentage
  Color bar;           // the filled part's colour
  Style style;         // the empty part, and the label's colour and attributes
};

/// @page draw_gauge  tui::draw_gauge
/// Draws a horizontal bar over all of `area`, filled from the left to `gauge.ratio` of its width, to an eighth of a cell. The label is drawn centred on the middle row of `area`.
///
/// The filled cells are spaces with `gauge.bar` as their background. The cell where the bar ends is a left block glyph, one to seven eighths wide, in `gauge.bar` on the background of `gauge.style`. The empty part has `gauge.style`. Each cell of the label keeps the background of the part of the bar it is on, and takes its foreground colour and attributes from `gauge.style`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle of the bar. Every row of it is filled. The part of it outside `buf` is skipped. |
/// | `gauge` | The ratio, the label, the colour of the bar and the style. See [`GaugeData`](GaugeData.md). |
///
/// ## Notes
///
/// A label that is wider than `area` starts at its left edge and is cut at its right edge.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// Buffer buf = Buffer::create(10, 1, h);
/// draw_gauge(buf, buf.area(), GaugeData{.ratio = 0.5, .bar = Color::indexed(2)});
/// // five filled cells, and the label 50% from the fourth column
/// OAT_ASSERT(buf.at(4, 0).bg == Color::indexed(2));
/// OAT_ASSERT(buf.at(5, 0).bg == Color{});
/// OAT_ASSERT(buf.at(3, 0).str() == "5");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::GaugeData`](GaugeData.md) | What the gauge shows. |
/// | [`tui::draw_sparkline`](draw_sparkline.md) | Draws a row of small bars. |
void draw_gauge(Buffer& buf, Rect area, const GaugeData& gauge);

/// @page LogData  tui::LogData
/// ```cpp nocheck
/// struct LogData {
///   Span<const Str> lines;
///   Style style;
///   bool wrap = false;
/// };
/// ```
///
/// `LogData` describes the lines of a log for [`draw_log`](draw_log.md), of which the newest that fit are shown.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const Str> lines` | `{}` | The lines, the oldest first. |
/// | `Style style` | `{}` | The style of the text and of the whole area. |
/// | `bool wrap` | `false` | With `true`, long lines are wrapped at words. With `false`, they are cut at the right edge. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_log`](draw_log.md) | Draws the newest lines that fit. |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str lines[] = {"one two", "x"};
/// Buffer buf = Buffer::create(3, 2, h);
/// draw_log(buf, buf.area(), LogData{.lines = lines, .wrap = true});
/// // two      (the row "one" is left off at the top)
/// // x
/// OAT_ASSERT(buf.at(0, 0).str() == "t");
/// OAT_ASSERT(buf.at(0, 1).str() == "x");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::ParagraphData`](ParagraphData.md) | Text shown from the top, with a scroll offset. |
struct LogData {
  Span<const Str> lines; // oldest first
  Style style;
  bool wrap = false;
};

/// @page draw_log  tui::draw_log
/// Fills `area` with `log.style` and draws the last lines of `log.lines`, as many as fit. As on a terminal, the log starts at the top row while it has fewer lines than `area` has rows. Once the area is full, the newest line is on the bottom row.
///
/// With `log.wrap` set, each line takes as many rows as [`wrapped_height`](wrapped_height.md) gives for it, and at least one. If the oldest line shown does not fit whole, its first rows are left off at the top. Without `log.wrap`, each line takes one row and is cut at the right edge.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle to draw in. The part of it outside `buf` is skipped. |
/// | `log` | The lines, the style and whether to wrap. See [`LogData`](LogData.md). |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const Str lines[] = {"started", "loaded 3 files", "ready"};
/// Buffer buf = Buffer::create(20, 2, h);
/// draw_log(buf, buf.area(), LogData{.lines = lines});
/// // loaded 3 files
/// // ready
/// OAT_ASSERT(buf.at(0, 0).str() == "l");
/// OAT_ASSERT(buf.at(0, 1).str() == "r");
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::LogData`](LogData.md) | What the log shows. |
/// | [`tui::draw_paragraph`](draw_paragraph.md) | Draws text from the top, with a scroll offset. |
void draw_log(Buffer& buf, Rect area, const LogData& log);

/// @page SparklineData  tui::SparklineData
/// ```cpp nocheck
/// struct SparklineData {
///   Span<const u32> values;
///   u32 max = 0;
///   Style style;
///   bool braille = false;
/// };
/// ```
///
/// `SparklineData` describes a small chart of whole numbers for [`draw_sparkline`](draw_sparkline.md), with one column of the chart per value or per two values.
///
/// ## Data members
///
/// | Member | Default | Description |
/// | --- | --- | --- |
/// | `Span<const u32> values` | `{}` | The values, the oldest first. The newest values that fit are shown. |
/// | `u32 max` | `0` | The value of a full column. Larger values are drawn as full columns. 0 means the largest value shown. |
/// | `Style style` | `{}` | The style of the columns and of the whole area. |
/// | `bool braille` | `false` | With `true`, each cell shows two values in braille dots, four dots high. With `false`, each cell shows one value to an eighth of a cell. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`draw_sparkline`](draw_sparkline.md) | Draws the newest values that fit. |
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const u32 values[] = {4, 4};
/// Buffer buf = Buffer::create(1, 1, h);
/// draw_sparkline(buf, buf.area(), SparklineData{.values = values, .braille = true});
/// OAT_ASSERT(buf.at(0, 0).str() == "\xe2\xa3\xbf");   // U+28FF, both columns of dots full
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::GaugeData`](GaugeData.md) | A bar for one value. |
/// | [`oat/tui/charts.h`](../charts.md) | Bar charts and line charts with axes. |
struct SparklineData {
  Span<const u32> values; // oldest first; the newest that fit are shown
  u32 max = 0;            // the value of a full column; 0 means the largest value
  Style style;
  bool braille = false;   // two values per cell, four dots high; else one per cell in eighths
};

/// @page draw_sparkline  tui::draw_sparkline
/// Fills `area` with `spark.style` and draws the newest values of `spark.values` that fit, as columns that rise from the bottom of `area`. A column of `spark.max` fills the whole height of `area`. Each value is scaled to the height and rounded to the nearest eighth of a cell, or to the nearest dot with `spark.braille` set.
///
/// In eighths, a full cell is a space in reverse video, and only the top of a column is a block glyph. The notes on [`BarChartData`](../charts/BarChartData.md) explain why.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | The [`Buffer`](../buffer/Buffer.md) to draw into. |
/// | `area` | The rectangle of the chart. Its width sets how many values are shown: one per column, or two with `spark.braille` set. The part of it outside `buf` is skipped. |
/// | `spark` | The values, the scale, the style and the kind of glyph. See [`SparklineData`](SparklineData.md). |
///
/// ## Notes
///
/// If `spark.max` is 0 and every value shown is 0, nothing but the fill is drawn.
///
/// ## Example
///
/// ```cpp
/// using namespace tui;
///
/// const u32 values[] = {0, 4, 8};
/// Buffer buf = Buffer::create(3, 1, h);
/// draw_sparkline(buf, buf.area(), SparklineData{.values = values});
///
/// OAT_ASSERT(buf.at(0, 0).str() == " ");                    // 0 draws nothing
/// OAT_ASSERT(buf.at(1, 0).str() == "\xe2\x96\x84");         // U+2584, half a cell
/// OAT_ASSERT(buf.at(2, 0).attrs == attr::Reverse);          // 8 is a full cell
/// buf.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::SparklineData`](SparklineData.md) | What the chart shows. |
/// | [`tui::draw_gauge`](draw_gauge.md) | Draws one value as a horizontal bar. |
void draw_sparkline(Buffer& buf, Rect area, const SparklineData& spark);

} // namespace oat::tui
