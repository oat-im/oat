// oat/uuid.h - Uuid: a 128-bit identifier kept as one u128.
//
//   Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
//   print("%s\n", id);                         // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
//   Option<Uuid> back = Uuid::parse("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23");
//
// `value` is the 16 bytes read as one big-endian number, so comparing two ids
// as numbers gives the same order as comparing their bytes or their text. A
// version 7 id starts with the time it was made, so that order is also the
// order of creation. os::UuidGen in oat/os/random.h makes them.
#pragma once

#include "base.h"
#include "int128.h"

namespace oat {

inline constexpr usize UUID_TEXT_SIZE = 36;

struct Uuid {
  u128 value;

  constexpr Uuid() = default;
  explicit constexpr Uuid(const u128& v) : value(v) {}
  // The five groups as they are written: 8, 4, 4, 4 and 12 hex digits. The
  // version and variant are whatever those digits say; v4 and v7 set them.
  //   Uuid id{0x01a253c6, 0xf2ee, 0x7ea3, 0xa8f1, 0x25a09ecf5acc};
  constexpr Uuid(u32 a, u16 b, u16 c, u16 d, u64 e)
      : value(u128::from_halves((u64{a} << 32) | (u64{b} << 16) | c, (u64{d} << 48) | e)) {
    OAT_ASSERT(e >> 48 == 0);
  }

  // A version 7 id (RFC 9562): 48 bits of Unix time in milliseconds, then 12
  // and 62 bits that the caller fills with random or counted bits.
  static constexpr Uuid v7(u64 unix_ms, u64 rand_a, u64 rand_b) {
    u64 high = (unix_ms << 16) | 0x7000 | (rand_a & 0xfff);
    u64 low = (u64{2} << 62) | (rand_b & (~u64{0} >> 2));
    return Uuid{u128::from_halves(high, low)};
  }

  // A version 4 id: 122 bits of `random`, with the version and variant set.
  static constexpr Uuid v4(const u128& random) {
    u64 high = (random.hi & ~u64{0xf000}) | 0x4000;
    u64 low = (random.lo & (~u64{0} >> 2)) | (u64{2} << 62);
    return Uuid(u128::from_halves(high, low));
  }

  // The 16 bytes in the order they are written and sent.
  static Uuid from_bytes(const u8* bytes);
  void to_bytes(u8* out) const;

  // Reads the 36-character form, in either case. Nothing else is accepted.
  static Option<Uuid> parse(Str text);

  // Writes the 36-character lowercase form into `out`, which must have room
  // for UUID_TEXT_SIZE characters, and returns it. No terminator is written.
  Str text(Span<char> out) const;

  constexpr bool is_nil() const { return (value.lo | value.hi) == 0; }
  constexpr u32 version() const { return static_cast<u32>(value.hi >> 12) & 0xf; }
  // The time in a version 7 id, in milliseconds since the Unix epoch.
  constexpr u64 unix_ms() const { return value.hi >> 16; }

  constexpr bool operator==(const Uuid& o) const { return value == o.value; }
  constexpr bool operator!=(const Uuid& o) const { return value != o.value; }
  constexpr bool operator<(const Uuid& o) const { return value < o.value; }
  constexpr bool operator>(const Uuid& o) const { return value > o.value; }
  constexpr bool operator<=(const Uuid& o) const { return value <= o.value; }
  constexpr bool operator>=(const Uuid& o) const { return value >= o.value; }
};

} // namespace oat
