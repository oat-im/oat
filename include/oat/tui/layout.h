// oat/tui/layout.h - splitting a Rect by constraints.
//
// split() first gives every constraint its base size: Fixed and Min their
// value, Percent that share of the space (rounded down), Fill nothing.
//   - Leftover space goes to the Fill constraints in proportion to their
//     weights; if there are none, to the Min constraints in equal shares; if
//     there are none either, it stays unused after the last rect. Remainders
//     of a division go one cell each to the earliest constraints.
//   - On a shortage the earlier constraints win: the rects are laid out in
//     order and each is cut to the space that is left, down to 0.
#pragma once

/// @header
/// `split` divides a `Rect` into smaller rectangles by constraints. `shrink` and `centered` make one rectangle from another.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/layout.h>`, or `<oat/tui.h>` for all of the terminal UI |
/// | Source | [`include/oat/tui/layout.h`](../../../include/oat/tui/layout.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Layout](../../guide/5-tui/04-layout.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::Constraint`](layout/Constraint.md) | Says how much space one rectangle of a split asks for. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::split`](layout/split.md) | Divides a rectangle into a row or a column of rectangles by constraints. |
/// | [`tui::shrink`](layout/shrink.md) | Takes a margin off each side of a rectangle. |
/// | [`tui::centered`](layout/centered.md) | Returns a rectangle of a given size in the middle of another. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::ConstraintKind`](layout/ConstraintKind.md) | Says whether a constraint is fixed, a percentage, a minimum or a fill. |
/// | [`tui::Direction`](layout/Direction.md) | Says whether a split makes columns or rows. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/base.h`](base.md) | `Rect`. |
/// | [`oat/tui/widgets.h`](widgets.md) | `TableData`, whose column widths are constraints. |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer`, which the rectangles are drawn into. |

#include "base.h"

namespace oat::tui {

/// @page ConstraintKind  tui::ConstraintKind
/// Says how [`tui::split`](split.md) reads the `value` of a [`Constraint`](Constraint.md).
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Fixed` | Exactly `value` cells, unless the space runs out. |
/// | `Percent` | `value` per cent of the space, rounded down. A value above 100 counts as 100. |
/// | `Min` | At least `value` cells, unless the space runs out, and an equal share of the space that is left over when no constraint is a `Fill` with a weight above 0. |
/// | `Fill` | A share of the space that is left over, with `value` as its weight. |
///
/// ## Example
///
/// ```cpp
/// tui::Constraint c = tui::Constraint::percent(30);
/// OAT_ASSERT(c.kind == tui::ConstraintKind::Percent && c.value == 30);
/// OAT_ASSERT(tui::Constraint{}.kind == tui::ConstraintKind::Fill);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Constraint`](Constraint.md) | Holds a kind and a value. |
/// | [`tui::split`](split.md) | Sizes rectangles by constraints. |
enum class ConstraintKind : u8 { Fixed, Percent, Min, Fill };

/// @page Constraint  tui::Constraint
/// A `Constraint` says how much of the space one rectangle of a [`tui::split`](split.md) asks for. Make one with the static member functions. A default-constructed `Constraint` is `fill(1)`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ConstraintKind kind` | The kind of constraint. The default is `ConstraintKind::Fill`. |
/// | `u16 value` | A number of cells for `Fixed` and `Min`, a percentage from 0 to 100 for `Percent`, or a weight for `Fill`. The default is 1. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`fixed`](Constraint/fixed.md) | Asks for exactly a number of cells. |
/// | [`percent`](Constraint/percent.md) | Asks for a percentage of the space. |
/// | [`min`](Constraint/min.md) | Asks for at least a number of cells. |
/// | [`fill`](Constraint/fill.md) | Asks for a weighted share of the space that is left over. |
///
/// ## Example
///
/// ```cpp
/// const tui::Constraint cols[] = {
///     tui::Constraint::fixed(20),    // a sidebar
///     tui::Constraint::fill(),       // the rest
/// };
/// tui::Rect panes[2];
/// tui::split(tui::Rect{0, 0, 100, 30}, tui::Direction::Horizontal, cols, panes);
/// OAT_ASSERT(panes[0].w == 20 && panes[1].w == 80);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::ConstraintKind`](ConstraintKind.md) | The kinds of constraint. |
/// | [`tui::split`](split.md) | Sizes rectangles by constraints. |
/// | [`tui::TableData`](../widgets/TableData.md) | A table whose column widths are constraints. |
struct Constraint {
  ConstraintKind kind = ConstraintKind::Fill;
  u16 value = 1; // cells, percent (0-100), cells, or weight

  /// @page Constraint/fixed  tui::Constraint::fixed
  /// Makes a [`Constraint`](../Constraint.md) that asks for exactly `n` cells. A fixed rectangle never gets a share of the space that is left over.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The number of cells. |
  ///
  /// ## Return value
  ///
  /// A `Constraint` with `kind` set to `ConstraintKind::Fixed` and `value` set to `n`.
  ///
  /// ## Notes
  ///
  /// When the space runs out, [`tui::split`](../split.md) cuts a fixed rectangle to the space that is left after the rectangles before it, down to 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// const tui::Constraint rows[] = {tui::Constraint::fixed(1), tui::Constraint::fill()};
  /// tui::Rect parts[2];
  /// tui::split(tui::Rect{0, 0, 80, 24}, tui::Direction::Vertical, rows, parts);
  /// OAT_ASSERT(parts[0].h == 1 && parts[1].h == 23);   // a title row and the body
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`min`](min.md) | Asks for at least a number of cells. |
  /// | [`percent`](percent.md) | Asks for a share of the space instead of a count. |
  static constexpr Constraint fixed(u16 n) { return Constraint{ConstraintKind::Fixed, n}; }
  /// @page Constraint/percent  tui::Constraint::percent
  /// Makes a [`Constraint`](../Constraint.md) that asks for `p` per cent of the space. The space is the length of the area along the direction of the split, less the spacing between the rectangles. The share is rounded down.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `p` | The percentage, from 0 to 100. A value above 100 counts as 100. The function does not check it. |
  ///
  /// ## Return value
  ///
  /// A `Constraint` with `kind` set to `ConstraintKind::Percent` and `value` set to `p`.
  ///
  /// ## Notes
  ///
  /// A percentage rectangle never gets a share of the space that is left over. Two constraints of `percent(50)` over an odd length leave one cell unused unless another constraint is a `fill` or a `min`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// const tui::Constraint cols[] = {tui::Constraint::percent(25), tui::Constraint::fill()};
  /// tui::Rect panes[2];
  /// tui::split(tui::Rect{0, 0, 81, 10}, tui::Direction::Horizontal, cols, panes, 1);
  /// // the space is 80 columns after the one-column gap
  /// OAT_ASSERT(panes[0].w == 20 && panes[1].x == 21 && panes[1].w == 60);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`fixed`](fixed.md) | Asks for a count of cells instead of a share. |
  /// | [`fill`](fill.md) | Asks for a share of what is left over. |
  static constexpr Constraint percent(u16 p) { return Constraint{ConstraintKind::Percent, p}; }
  /// @page Constraint/min  tui::Constraint::min
  /// Makes a [`Constraint`](../Constraint.md) that asks for at least `n` cells. When no constraint of the split is a `fill` with a weight above 0, the `min` constraints share the space that is left over in equal parts.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The smallest number of cells. |
  ///
  /// ## Return value
  ///
  /// A `Constraint` with `kind` set to `ConstraintKind::Min` and `value` set to `n`.
  ///
  /// ## Notes
  ///
  /// When the space runs out, [`tui::split`](../split.md) cuts a `min` rectangle to the space that is left after the rectangles before it, down to 0, so the minimum is not kept.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// const tui::Constraint cols[] = {tui::Constraint::fixed(10), tui::Constraint::min(5),
  ///                                 tui::Constraint::min(5)};
  /// tui::Rect panes[3];
  /// tui::split(tui::Rect{0, 0, 40, 10}, tui::Direction::Horizontal, cols, panes);
  /// // 20 columns are left over, 10 to each min
  /// OAT_ASSERT(panes[1].w == 15 && panes[2].w == 15);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`fill`](fill.md) | Takes the space that is left over before any `min` does. |
  /// | [`fixed`](fixed.md) | Asks for exactly a number of cells. |
  static constexpr Constraint min(u16 n) { return Constraint{ConstraintKind::Min, n}; }
  /// @page Constraint/fill  tui::Constraint::fill
  /// Makes a [`Constraint`](../Constraint.md) that asks for a share of the space that is left over after the other constraints have their sizes. The `fill` constraints of a split share that space in proportion to their weights.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `weight` | The size of the share relative to the other `fill` constraints. A weight of 0 gets nothing. |
  ///
  /// ## Return value
  ///
  /// A `Constraint` with `kind` set to `ConstraintKind::Fill` and `value` set to `weight`.
  ///
  /// ## Notes
  ///
  /// A `fill` asks for no cells of its own. When the other constraints ask for all of the space or more, a `fill` rectangle has a size of 0. The cells that remain after the division by weight go one at a time to the earliest `fill` constraints with a weight above 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// const tui::Constraint cols[] = {tui::Constraint::fill(2), tui::Constraint::fill(1)};
  /// tui::Rect panes[2];
  /// tui::split(tui::Rect{0, 0, 80, 10}, tui::Direction::Horizontal, cols, panes);
  /// // 80 * 2 / 3 is 53 and 80 / 3 is 26; the remaining column goes to the first
  /// OAT_ASSERT(panes[0].w == 54 && panes[1].w == 26);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`min`](min.md) | Shares the space that is left over when there is no `fill`. |
  /// | [`percent`](percent.md) | Asks for a share of the whole space. |
  static constexpr Constraint fill(u16 weight = 1) { return Constraint{ConstraintKind::Fill, weight}; }
};

/// @page Direction  tui::Direction
/// Says along which axis [`tui::split`](split.md) divides a rectangle.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Horizontal` | Side by side, from left to right. Each rectangle is a group of columns with the full height of the area. |
/// | `Vertical` | One above the other, from top to bottom. Each rectangle is a group of rows with the full width of the area. |
///
/// ## Example
///
/// ```cpp
/// const tui::Constraint halves[] = {tui::Constraint::fill(), tui::Constraint::fill()};
/// tui::Rect parts[2];
///
/// tui::split(tui::Rect{0, 0, 80, 24}, tui::Direction::Horizontal, halves, parts);
/// OAT_ASSERT(parts[1].x == 40 && parts[1].w == 40 && parts[1].h == 24);
///
/// tui::split(tui::Rect{0, 0, 80, 24}, tui::Direction::Vertical, halves, parts);
/// OAT_ASSERT(parts[1].y == 12 && parts[1].h == 12 && parts[1].w == 80);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::split`](split.md) | Divides a rectangle along a direction. |
enum class Direction : u8 { Horizontal, Vertical };

/// @page split  tui::split
/// Divides `area` along `dir` into one [`Rect`](../base/Rect.md) per [`Constraint`](Constraint.md), in order, with `spacing` cells between neighbours. Each rectangle spans the whole of `area` along the other axis.
///
/// `split` first gives every constraint its base size. `Fixed` and `Min` get their value, `Percent` gets that share of the space after the spacing (rounded down), and `Fill` gets nothing.
///
/// When the base sizes add up to less than the space, the space that is left over goes to the `Fill` constraints in proportion to their weights. If no `Fill` constraint has a weight above 0, the space goes in equal shares to the `Min` constraints. If there are none of those either, the space stays unused after the last rectangle. The cells that remain after a division go one at a time to the earliest constraints that share. When the base sizes add up to more than the space, the earlier constraints win: the rectangles are laid out in order, and each one is cut to the space that is left, down to a size of 0.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `area` | The rectangle to divide. A rectangle that runs past column or row 65535 is first cut at that column or row. |
/// | `dir` | `Direction::Horizontal` makes columns from left to right. `Direction::Vertical` makes rows from top to bottom. |
/// | `constraints` | One constraint for each rectangle. |
/// | `out` | Receives the rectangles, in the order of `constraints`. |
/// | `spacing` | The number of cells left empty between two neighbouring rectangles. |
///
/// ## Preconditions
///
/// Asserts that `out.size() == constraints.size()`.
///
/// ## Complexity
///
/// Linear in the number of constraints.
///
/// ## Notes
///
/// With no constraints, `split` returns at once and writes nothing.
///
/// A rectangle that is cut to nothing still has its place in `out`, with a width or height of 0. A rectangle that starts past the end of `area` is placed at the end of `area`.
///
/// ## Example
///
/// ```cpp
/// tui::Rect screen{0, 0, 80, 24};
/// const tui::Constraint rows[] = {tui::Constraint::fixed(1), tui::Constraint::fill(),
///                                 tui::Constraint::fixed(1)};
/// tui::Rect parts[3];
/// tui::split(screen, tui::Direction::Vertical, rows, parts);
/// // parts: the title row, the body (22 rows) and the status row
/// OAT_ASSERT((parts[1] == tui::Rect{0, 1, 80, 22}));
///
/// const tui::Constraint cols[] = {tui::Constraint::percent(25), tui::Constraint::fill(2),
///                                 tui::Constraint::fill(1)};
/// tui::Rect panes[3];
/// tui::split(parts[1], tui::Direction::Horizontal, cols, panes, 1);
/// // panes: 19, 40 and 19 columns, with one column between them
/// OAT_ASSERT(panes[0].w == 19 && panes[1].x == 20 && panes[1].w == 40 && panes[2].x == 61);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::Constraint`](Constraint.md) | Says how much space each rectangle asks for. |
/// | [`tui::Direction`](Direction.md) | The two directions. |
/// | [`tui::shrink`](shrink.md) | Takes a margin off a rectangle before or after a split. |
void split(Rect area, Direction dir, Span<const Constraint> constraints, Span<Rect> out,
           u16 spacing = 0);

/// @page shrink  tui::shrink
/// Returns [`Rect`](../base/Rect.md) `r` with `dx` columns taken off the left and the right and `dy` rows taken off the top and the bottom.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `r` | The rectangle to shrink. |
/// | `dx` | The number of columns to take off each side. |
/// | `dy` | The number of rows to take off the top and off the bottom. |
///
/// ## Return value
///
/// The rectangle inside the margins. When `2 * dx` is at least `r.w`, the width is 0. When `2 * dy` is at least `r.h`, the height is 0.
///
/// ## Notes
///
/// The top-left corner of the result moves by `dx` and `dy`, but by no more than the width and the height of `r`.
///
/// ## Example
///
/// ```cpp
/// tui::Rect box{10, 5, 20, 10};
/// tui::Rect inside = tui::shrink(box, 2, 1);
/// OAT_ASSERT((inside == tui::Rect{12, 6, 16, 8}));
///
/// OAT_ASSERT(tui::shrink(tui::Rect{0, 0, 4, 4}, 3, 0).empty());   // the margin is wider than the box
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::centered`](centered.md) | Returns a rectangle of a given size in the middle of another. |
/// | [`tui::intersect`](../base/intersect.md) | Returns the overlap of two rectangles. |
Rect shrink(Rect r, u16 dx, u16 dy);

/// @page centered  tui::centered
/// Returns a [`Rect`](../base/Rect.md) of `w` by `h` cells in the middle of `area`. A width or height larger than that of `area` is cut to the size of `area`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `area` | The rectangle to centre in. |
/// | `w` | The width of the result in columns. |
/// | `h` | The height of the result in rows. |
///
/// ## Return value
///
/// The centred rectangle. When the space on the two sides is an odd number of cells, the extra cell is on the right or at the bottom.
///
/// ## Example
///
/// ```cpp
/// tui::Rect screen{0, 0, 80, 24};
/// tui::Rect dialog = tui::centered(screen, 40, 8);
/// OAT_ASSERT((dialog == tui::Rect{20, 8, 40, 8}));
///
/// tui::Rect wide = tui::centered(tui::Rect{10, 10, 20, 5}, 30, 3);   // too wide, so cut to 20
/// OAT_ASSERT((wide == tui::Rect{10, 11, 20, 3}));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`tui::shrink`](shrink.md) | Takes a margin off each side of a rectangle. |
/// | [`tui::split`](split.md) | Divides a rectangle by constraints. |
Rect centered(Rect area, u16 w, u16 h);

} // namespace oat::tui
