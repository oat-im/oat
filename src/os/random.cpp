// The secure random source, the same code in every backend.
#include "os_internal.h"

#if defined(_WIN32)
// RtlGenRandom, under the name advapi32 exports it by. Declared here so that
// <windows.h> stays out of the unity build.
extern "C" __declspec(dllimport) unsigned char __stdcall SystemFunction036(void* buffer, unsigned long size);
#  if defined(_MSC_VER)
#    pragma comment(lib, "advapi32")
#  endif
#elif defined(__linux__)
#  include <cerrno>
#  include <sys/random.h>
#else
#  include <stdlib.h>
#endif

namespace oat::os {

void random_bytes(Span<u8> out) {
#if defined(_WIN32)
  u8* p = out.data();
  usize n = out.size();
  while (n > 0) {
    unsigned long part = n > 0x40000000u ? 0x40000000u : static_cast<unsigned long>(n);
    OAT_CHECK(SystemFunction036(p, part) != 0);
    p += part;
    n -= part;
  }
#elif defined(__linux__)
  u8* p = out.data();
  usize n = out.size();
  while (n > 0) {
    ssize_t got = getrandom(p, n, 0);
    if (got < 0) {
      OAT_CHECK(errno == EINTR);
      continue;
    }
    p += got;
    n -= static_cast<usize>(got);
  }
#else
  arc4random_buf(out.data(), out.size());
#endif
}

// memset that the compiler may not remove, for bytes that must not stay behind.
static void erase(void* p, usize n) {
#if defined(__GNUC__) || defined(__clang__)
  std::memset(p, 0, n);
  __asm__ __volatile__("" : : "r"(p) : "memory"); // the bytes count as read
#else
  volatile u8* bytes = static_cast<volatile u8*>(p);
  for (usize i = 0; i < n; ++i) bytes[i] = 0;
#endif
}

void OsRng::fill(Span<u8> out) {
  if (out.size() > sizeof(buffer)) return random_bytes(out);
  if (out.size() > left) {
    // Refill only the used part at the front, and keep what is left.
    random_bytes(Span<u8>(buffer, sizeof(buffer) - left));
    left = sizeof(buffer);
  }
  u8* from = buffer + sizeof(buffer) - left;
  std::memcpy(out.data(), from, out.size());
  erase(from, out.size());
  left -= static_cast<u32>(out.size());
}

u64 OsRng::next_u64() {
  u64 v;
  if (left >= sizeof(v)) {
    u8* from = buffer + sizeof(buffer) - left;
    std::memcpy(&v, from, sizeof(v));
    erase(from, sizeof(v));
    left -= sizeof(v);
    return v;
  }
  fill(Span<u8>(reinterpret_cast<u8*>(&v), sizeof(v)));
  return v;
}

u128 OsRng::next_u128() {
  u64 high = next_u64();
  return u128::from_halves(high, next_u64());
}

u32 OsRng::range(u32 lo, u32 hi) {
  OAT_ASSERT(lo < hi);
  u32 span = hi - lo;
  // Lemire's multiply-shift with rejection, so the result has no modulo bias.
  u64 m = static_cast<u64>(next_u32()) * span;
  if (static_cast<u32>(m) < span) {
    u32 threshold = (0u - span) % span;
    while (static_cast<u32>(m) < threshold) m = static_cast<u64>(next_u32()) * span;
  }
  return lo + static_cast<u32>(m >> 32);
}

void OsRng::clear() {
  erase(buffer, sizeof(buffer));
  left = 0;
}

Uuid UuidGen::next() {
  i64 now = wall_clock();
  return next_at(now > 0 ? static_cast<u64>(now) / 1000000 : 0);
}

Uuid UuidGen::next_at(u64 unix_ms) {
  const u64 A_MASK = 0xfff, B_MASK = ~u64{0} >> 2;
  if (unix_ms > ms) {
    u64 r[2];
    rng.fill(Span<u8>(reinterpret_cast<u8*>(r), sizeof(r)));
    ms = unix_ms;
    rand_a = r[0] & A_MASK;
    rand_b = r[1] & B_MASK;
  } else {
    // The same millisecond, or the clock went back: count the last id up by a
    // random step, carrying into the time if the 74 bits run out.
    rand_b += 1 + rng.next_u32();
    if (rand_b > B_MASK) {
      rand_b &= B_MASK;
      rand_a += 1;
      if (rand_a > A_MASK) {
        rand_a = 0;
        ms += 1;
      }
    }
  }
  return Uuid::v7(ms, rand_a, rand_b);
}

} // namespace oat::os
