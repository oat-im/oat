#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

using namespace oat;

TEST(tui_rect_intersect) {
  tui::Rect r = tui::intersect(tui::Rect{0, 0, 10, 5}, tui::Rect{8, 3, 10, 10});
  CHECK((r == tui::Rect{8, 3, 2, 2}));
  CHECK(tui::intersect(tui::Rect{0, 0, 2, 2}, tui::Rect{2, 0, 2, 2}).empty());
}

// Found by fuzz_text: a rect running past column 65535 wrapped and met nothing.
TEST(tui_rect_intersect_past_u16) {
  CHECK((tui::intersect(tui::Rect{1, 0, 65535, 1}, tui::Rect{0, 0, 10, 3}) == tui::Rect{1, 0, 9, 1}));
  CHECK((tui::intersect(tui::Rect{0, 0, 10, 3}, tui::Rect{2, 1, 1, 65535}) == tui::Rect{2, 1, 1, 2}));
  CHECK(tui::intersect(tui::Rect{65534, 0, 5, 1}, tui::Rect{0, 0, 10, 1}).empty());
}
