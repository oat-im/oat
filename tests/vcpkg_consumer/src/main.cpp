// One call into each oat library this project links, to prove that the
// installed package compiles, links and runs.
#include <oat/oat.h>
#include <oat/os.h>
#include <oat/tui.h>

using namespace oat;

int main() {
  Allocator h = heap();
  Array<u32> numbers;
  numbers.push(42, h);
  bool ok = numbers.len == 1;
  numbers.free(h);

  ok = ok && os::now_ns() > 0;
  ok = ok && !tui::intersect(tui::Rect{0, 0, 4, 4}, tui::Rect{2, 2, 4, 4}).empty();
  return ok ? 0 : 1;
}
