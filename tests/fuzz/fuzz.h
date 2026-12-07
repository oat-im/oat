// Shared by the libFuzzer harnesses: an input reader, an aborting assert
// handler and FUZZ_CHECK for the harness's own invariants.
#pragma once

#include <oat/oat.h>
#include <oat/tui.h>

#include <cstdio>
#include <cstdlib>

#define FUZZ_CHECK(cond)                                                                           \
  do {                                                                                             \
    if (!(cond)) {                                                                                 \
      std::fprintf(stderr, "%s:%d: invariant failed: %s\n", __FILE__, __LINE__, #cond);            \
      std::abort();                                                                                \
    }                                                                                              \
  } while (0)

namespace fuzz {

using namespace oat;

inline void on_assert(const char* expr, const char* file, int line) {
  std::fprintf(stderr, "%s:%d: oat assert: %s\n", file, line, expr);
  std::abort();
}

// Reads the input front to back; past the end every value is 0.
struct Reader {
  const u8* data;
  usize size;
  usize pos = 0;

  bool done() const { return pos >= size; }
  usize left() const { return size - pos; }
  u8 byte() { return pos < size ? data[pos++] : u8(0); }
  u16 u16le() { return static_cast<u16>(byte() | byte() << 8); }
  u32 u32le() { return static_cast<u32>(u16le()) | static_cast<u32>(u16le()) << 16; }
  // One of `n` choices.
  u32 pick(u32 n) { return byte() % n; }
  Span<const u8> take(usize n) {
    n = min(n, left());
    Span<const u8> s(data + pos, n);
    pos += n;
    return s;
  }
  Str str(usize n) {
    Span<const u8> s = take(n);
    return Str(reinterpret_cast<const char*>(s.data()), s.size());
  }
};

// A coordinate or size: usually small, sometimes at the far end of u16.
inline u16 coord(Reader& r) {
  u8 b = r.byte();
  if (b < 224) return static_cast<u16>(b % 48);
  return static_cast<u16>(0xffff - (b - 224));
}

inline u32 right(tui::Rect r) { return static_cast<u32>(r.x) + r.w; }
inline u32 bottom(tui::Rect r) { return static_cast<u32>(r.y) + r.h; }

// `inner` lies within `outer`, measured without u16 wrap-around.
inline bool inside(tui::Rect inner, tui::Rect outer) {
  return inner.empty() || (inner.x >= outer.x && inner.y >= outer.y && right(inner) <= right(outer) &&
                           bottom(inner) <= bottom(outer));
}

} // namespace fuzz

extern "C" int LLVMFuzzerInitialize(int*, char***) {
  oat::set_assert_handler(fuzz::on_assert);
  return 0;
}
