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

#include "base.h"

namespace oat::tui {

enum class ConstraintKind : u8 { Fixed, Percent, Min, Fill };

struct Constraint {
  ConstraintKind kind = ConstraintKind::Fill;
  u16 value = 1; // cells, percent (0-100), cells, or weight

  static constexpr Constraint fixed(u16 n) { return Constraint{ConstraintKind::Fixed, n}; }
  static constexpr Constraint percent(u16 p) { return Constraint{ConstraintKind::Percent, p}; }
  static constexpr Constraint min(u16 n) { return Constraint{ConstraintKind::Min, n}; }
  static constexpr Constraint fill(u16 weight = 1) { return Constraint{ConstraintKind::Fill, weight}; }
};

enum class Direction : u8 { Horizontal, Vertical };

// Splits `area` along `dir` into out.size() == constraints.size() rects, with
// `spacing` cells between neighbours. Each rect spans the full other axis.
// An area that runs past column or row 65535 is cut there first.
void split(Rect area, Direction dir, Span<const Constraint> constraints, Span<Rect> out,
           u16 spacing = 0);

// `r` shrunk by dx columns on the left and right and dy rows on the top and bottom.
Rect shrink(Rect r, u16 dx, u16 dy);

// A w x h rect centred in `area`, cut to fit.
Rect centered(Rect area, u16 w, u16 h);

} // namespace oat::tui
