// src/tui/layout.cpp - the constraint splitter.

namespace oat::tui {

// `r` cut at column and row 65535, so its right() and bottom() do not wrap.
static Rect layout_clamp(Rect r) {
  r.w = min<u16>(r.w, static_cast<u16>(0xffff - r.x));
  r.h = min<u16>(r.h, static_cast<u16>(0xffff - r.y));
  return r;
}

// Shares `amount` among the constraints of `kind` by weight (or equally),
// remainders to the earliest.
static void layout_share(Span<const Constraint> cs, Span<Rect> sizes, ConstraintKind kind,
                         bool weighted, u32 amount) {
  u64 total = 0;
  for (const Constraint& c : cs)
    if (c.kind == kind) total += weighted ? c.value : 1;
  if (total == 0) return;
  u32 given = 0;
  for (usize i = 0; i < cs.size(); ++i) {
    if (cs[i].kind != kind) continue;
    u32 share = static_cast<u32>(amount * static_cast<u64>(weighted ? cs[i].value : 1) / total);
    sizes[i].w = static_cast<u16>(sizes[i].w + share);
    given += share;
  }
  for (usize i = 0; i < cs.size() && given < amount; ++i) {
    if (cs[i].kind != kind || (weighted && cs[i].value == 0)) continue;
    ++sizes[i].w;
    ++given;
  }
}

void split(Rect area, Direction dir, Span<const Constraint> cs, Span<Rect> out, u16 spacing) {
  OAT_ASSERT(out.size() == cs.size());
  if (cs.empty()) return;
  area = layout_clamp(area);
  bool horizontal = dir == Direction::Horizontal;
  u32 length = horizontal ? area.w : area.h;
  u32 gaps = static_cast<u32>(spacing) * static_cast<u32>(cs.size() - 1);
  u32 space = length > gaps ? length - gaps : 0;

  // out[i].w holds the size until the rects are placed. Every value fits a
  // u16: constraint values are u16 and shares only hand out `space`.
  u64 wanted = 0;
  for (usize i = 0; i < cs.size(); ++i) {
    const Constraint& c = cs[i];
    u32 v = c.value;
    if (c.kind == ConstraintKind::Percent) v = space * min<u32>(v, 100) / 100;
    if (c.kind == ConstraintKind::Fill) v = 0;
    out[i].w = static_cast<u16>(v);
    wanted += v;
  }
  if (wanted < space) {
    u32 leftover = static_cast<u32>(space - wanted);
    bool fills = false, mins = false;
    for (const Constraint& c : cs) {
      fills |= c.kind == ConstraintKind::Fill && c.value > 0;
      mins |= c.kind == ConstraintKind::Min;
    }
    if (fills) layout_share(cs, out, ConstraintKind::Fill, true, leftover);
    else if (mins) layout_share(cs, out, ConstraintKind::Min, false, leftover);
  }

  u32 pos = 0;
  for (usize i = 0; i < cs.size(); ++i) {
    u32 start = min(pos, length);
    u32 size = min<u32>(out[i].w, length - start);
    u16 at = static_cast<u16>((horizontal ? area.x : area.y) + start);
    out[i] = horizontal ? Rect{at, area.y, static_cast<u16>(size), area.h}
                        : Rect{area.x, at, area.w, static_cast<u16>(size)};
    pos = start + size + spacing;
  }
}

Rect shrink(Rect r, u16 dx, u16 dy) {
  u32 w = r.w > 2u * dx ? r.w - 2u * dx : 0;
  u32 h = r.h > 2u * dy ? r.h - 2u * dy : 0;
  return Rect{static_cast<u16>(r.x + min<u32>(dx, r.w)), static_cast<u16>(r.y + min<u32>(dy, r.h)),
              static_cast<u16>(w), static_cast<u16>(h)};
}

Rect centered(Rect area, u16 w, u16 h) {
  u16 cw = min(w, area.w);
  u16 ch = min(h, area.h);
  return Rect{static_cast<u16>(area.x + (area.w - cw) / 2), static_cast<u16>(area.y + (area.h - ch) / 2),
              cw, ch};
}

} // namespace oat::tui
