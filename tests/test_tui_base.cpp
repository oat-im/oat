#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

using namespace oat;

TEST(tui_rect_intersect) {
  tui::Rect r = tui::intersect(tui::Rect{0, 0, 10, 5}, tui::Rect{8, 3, 10, 10});
  CHECK((r == tui::Rect{8, 3, 2, 2}));
  CHECK(tui::intersect(tui::Rect{0, 0, 2, 2}, tui::Rect{2, 0, 2, 2}).empty());
}
