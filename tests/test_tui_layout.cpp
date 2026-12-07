#include "tui_test.h"

#include <initializer_list>

using namespace oat;
using namespace oat::tui;

// Splits a w-wide row and returns "x:w" pairs, e.g. "0:3 3:7".
static std::string widths(u16 w, std::initializer_list<Constraint> cs, u16 spacing = 0) {
  Rect out[8];
  split(Rect{0, 0, w, 1}, Direction::Horizontal, Span<const Constraint>(cs.begin(), cs.size()),
        Span<Rect>(out, cs.size()), spacing);
  std::string s;
  for (usize i = 0; i < cs.size(); ++i) {
    if (i) s += ' ';
    s += std::to_string(out[i].x) + ":" + std::to_string(out[i].w);
  }
  return s;
}

TEST(tui_layout_kinds) {
  using C = Constraint;
  CHECK(widths(10, {C::fixed(3), C::fixed(4)}) == "0:3 3:4");
  CHECK(widths(10, {C::fixed(3), C::fill()}) == "0:3 3:7");
  CHECK(widths(10, {C::percent(50), C::percent(25)}) == "0:5 5:2");
  CHECK(widths(10, {C::percent(250)}) == "0:10");
  CHECK(widths(10, {C::percent(50), C::fill()}) == "0:5 5:5");
  CHECK(widths(10, {C::min(2), C::fixed(3)}) == "0:7 7:3");
  CHECK(widths(10, {C::min(2), C::min(1)}) == "0:6 6:4");
  CHECK(widths(10, {C::min(2), C::fill(), C::fixed(1)}) == "0:2 2:7 9:1");
  CHECK(widths(10, {C::fill(1), C::fill(2)}) == "0:4 4:6");
  CHECK(widths(10, {C::fill(), C::fill(), C::fill()}) == "0:4 4:3 7:3");
  CHECK(widths(10, {C::fill(0), C::fill(1)}) == "0:0 0:10");
  CHECK(widths(10, {C::fill(0), C::min(1)}) == "0:0 0:10");
  CHECK(widths(11, {C::fill(), C::fill()}, 1) == "0:5 6:5");
  CHECK(widths(10, {C::fixed(2), C::fixed(2)}, 3) == "0:2 5:2");
}

TEST(tui_layout_shortage) {
  using C = Constraint;
  CHECK(widths(10, {C::fixed(6), C::fixed(6)}) == "0:6 6:4");
  CHECK(widths(10, {C::fixed(6), C::fixed(6), C::fixed(6)}) == "0:6 6:4 10:0");
  CHECK(widths(10, {C::min(8), C::fill(), C::min(4)}) == "0:8 8:0 8:2");
  CHECK(widths(10, {C::percent(80), C::fixed(5)}) == "0:8 8:2");
  CHECK(widths(4, {C::fixed(2), C::fixed(2)}, 3) == "0:2 4:0");
  CHECK(widths(0, {C::fixed(2), C::fill()}) == "0:0 0:0");
}

TEST(tui_layout_vertical_and_helpers) {
  Constraint cs[] = {Constraint::fixed(1), Constraint::fill(), Constraint::fixed(1)};
  Rect out[3];
  split(Rect{2, 3, 5, 10}, Direction::Vertical, cs, out);
  CHECK((out[0] == Rect{2, 3, 5, 1}));
  CHECK((out[1] == Rect{2, 4, 5, 8}));
  CHECK((out[2] == Rect{2, 12, 5, 1}));
  split(Rect{2, 3, 5, 10}, Direction::Vertical, Span<const Constraint>(), Span<Rect>());

  CHECK((shrink(Rect{1, 1, 10, 4}, 1, 1) == Rect{2, 2, 8, 2}));
  CHECK(shrink(Rect{1, 1, 2, 2}, 2, 2).empty());
  CHECK((centered(Rect{0, 0, 10, 5}, 4, 1) == Rect{3, 2, 4, 1}));
  CHECK((centered(Rect{2, 2, 3, 3}, 9, 9) == Rect{2, 2, 3, 3}));
}

// Found by fuzz_render: an area running past column 65535 gave rects that
// wrapped to the left edge, outside the area.
TEST(tui_layout_area_past_u16) {
  Constraint cs[3] = {Constraint::fixed(22), Constraint::min(0), Constraint::fixed(0)};
  Rect out[3];
  Rect area{65534, 33, 31, 19};
  split(area, Direction::Horizontal, Span<const Constraint>(cs, 3), Span<Rect>(out, 3), 2);
  for (const Rect& r : out) {
    CHECK(r.x >= area.x && static_cast<u32>(r.x) + r.w <= 0xffff);
    CHECK(r.y == 33 && r.h == 19);
  }
  CHECK(out[0].w == 1);
}
