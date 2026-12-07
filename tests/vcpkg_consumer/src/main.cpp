// One call into each oat library this project links, to prove that the
// installed package compiles, links and runs.
#include <oat/math.h>
#include <oat/oat.h>
#include <oat/os.h>
#include <oat/tui.h>
#if CONSUMER_HAS_POSIX
#  include <oat/posix.h>
#endif

using namespace oat;

int main() {
  // oat::core
  Allocator h = heap();
  Array<u32> numbers;
  numbers.push(42, h);
  bool ok = numbers.len == 1;
  numbers.free(h);

  // The OS backend: oat::posix or oat::sdl3, behind the same header.
  ok = ok && os::init().has_value();
  u64 start = os::now_ns();
  os::sleep_ns(1000 * 1000);
  ok = ok && os::now_ns() > start;

  // oat::tui: two wide glyphs take four columns.
  ok = ok && tui::text_width("\xe6\x97\xa5\xe6\x9c\xac") == 4;

  // oat::math: an impulse transforms to ones.
  math::Fft fft = math::Fft::create(64, h);
  math::Complex impulse[64] = {math::Complex(1, 0)};
  fft.forward(impulse);
  ok = ok && impulse[63].real() > 0.999f && impulse[63].real() < 1.001f;
  fft.destroy(h);

#if CONSUMER_HAS_POSIX
  Result<int> listener = posix::listen_tcp("127.0.0.1", 0);
  ok = ok && listener.has_value();
  if (listener) {
    Result<u16> port = posix::local_port(*listener);
    ok = ok && port && *port != 0;
    posix::close(*listener);
  }
#endif
  return ok ? 0 : 1;
}
