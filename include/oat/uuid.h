// oat/uuid.h - Uuid: a 128-bit identifier kept as one u128.
//
//   Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
//   print("%s\n", id);                         // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
//   Result<Uuid> back = parse_uuid("0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23");
//
// `value` is the 16 bytes read as one big-endian number, so comparing two ids
// as numbers gives the same order as comparing their bytes or their text. A
// version 7 id starts with the time it was made, so that order is also the
// order of creation. os::UuidGen in oat/os/random.h makes them.
#pragma once

/// @header
/// `Uuid` is a 128-bit identifier stored as one `u128`. `parse_uuid` reads one from text.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/uuid.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/uuid.h`](../../include/oat/uuid.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Wide integers and ids](../guide/3-core/11-wide-integers-and-ids.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Uuid`](uuid/Uuid.md) | A 128-bit identifier. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`parse_uuid`](uuid/parse_uuid.md) | Reads an id from its 36-character text. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`UUID_TEXT_SIZE`](uuid/UUID_TEXT_SIZE.md) | The number of characters in the text of an id. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/int128.h`](int128.md) | `u128`, the type of a `Uuid`'s value. |
/// | [`oat/os/random.h`](os/random.md) | `os::OsRng` and `os::UuidGen`, which make ids. |

#include "base.h"
#include "int128.h"

namespace oat {

/// @page UUID_TEXT_SIZE
/// The number of characters in the text of a [`Uuid`](Uuid.md): 32 hexadecimal digits and 4 hyphens. The count has no zero byte in it.
///
/// ## Example
///
/// ```cpp
/// char buf[UUID_TEXT_SIZE];
/// Str text = Uuid::v7(1700000000000, 1, 2).text(buf);
/// OAT_ASSERT(text.size() == UUID_TEXT_SIZE);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Uuid::text`](Uuid/text.md) | Writes the text into an array of this size. |
/// | [`parse_uuid`](parse_uuid.md) | Reads text of this length. |
inline constexpr usize UUID_TEXT_SIZE = 36;

/// @page Uuid
/// A `Uuid` is a 128-bit identifier. It holds its 16 bytes as one big-endian number in `value`, so two ids compare as numbers in the same order as their bytes and as their text. A version 7 id starts with the time at which it was made, so that order is also the order of creation.
///
/// A `Uuid` is trivially copyable, 16 bytes in size and aligned to 16 bytes. It can be an element of any oat container and a key of a `Map`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u128 value` | The 16 bytes, read as a big-endian number. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](Uuid/Uuid.md) | Makes the nil id, an id from a `u128`, or an id from the five groups of its text. |
/// | [`v4`](Uuid/v4.md) | Makes a version 4 id from random bits. |
/// | [`v7`](Uuid/v7.md) | Makes a version 7 id from a time and random bits. |
/// | [`from_bytes`](Uuid/from_bytes.md) | Reads an id from 16 bytes. |
/// | [`to_bytes`](Uuid/to_bytes.md) | Writes the id as 16 bytes. |
/// | [`text`](Uuid/text.md) | Writes the id as 36 characters. |
/// | [`is_nil`](Uuid/is_nil.md) | Tests whether every bit is zero. |
/// | [`version`](Uuid/version.md) | Returns the version field. |
/// | [`unix_ms`](Uuid/unix_ms.md) | Returns the time in a version 7 id. |
/// | [`operator==`, `!=`, `<`, `>`, `<=`, `>=`](Uuid/operators.md) | Compare two ids as numbers. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`parse_uuid`](parse_uuid.md) | Reads an id from its 36-character text. |
///
/// ## Notes
///
/// `v4` and `v7` only arrange the bits that they are given. For random bits that nobody can guess, use [`os::OsRng`](../os/random.md). For version 7 ids that always increase, use [`os::UuidGen`](../os/random.md).
///
/// [`print`](../str.md) and the other formatting functions take a `Uuid` for `%s`.
///
/// ## Example
///
/// ```cpp
/// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
///
/// char buf[UUID_TEXT_SIZE];
/// Str text = id.text(buf);          // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
///
/// Result<Uuid> back = parse_uuid(text);
/// OAT_ASSERT(back && *back == id);
///
/// print("%s is version %u\n", id, id.version());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u128`](../int128.md) | The type of `value`. |
/// | [`os::UuidGen`](../os/random.md) | Makes version 7 ids that always increase. |
struct Uuid {
  u128 value;

  /// @page Uuid/Uuid
  /// ```cpp nocheck
  /// constexpr Uuid();                                    // (1)
  /// explicit constexpr Uuid(const u128& v);              // (2)
  /// constexpr Uuid(u32 a, u16 b, u16 c, u16 d, u64 e);   // (3)
  /// ```
  ///
  /// Makes a [`Uuid`](../Uuid.md).
  ///
  /// 1. Makes the nil id, in which every bit is zero.
  /// 2. Makes the id whose value is `v`.
  /// 3. Makes the id from the five groups of its text, in the order in which they are written: 8, 4, 4, 4 and 12 hexadecimal digits.
  ///
  /// None of the three sets the version or the variant. The id has whatever bits it is given. To set them, use [`v4`](v4.md) or [`v7`](v7.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The 16 bytes of the id as one big-endian number. |
  /// | `a` | The first group, 8 hexadecimal digits. |
  /// | `b`, `c`, `d` | The second, third and fourth groups, 4 hexadecimal digits each. |
  /// | `e` | The last group, 12 hexadecimal digits. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `e` fits in 48 bits.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid nil;
  /// OAT_ASSERT(nil.is_nil());
  ///
  /// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
  /// print("%s\n", id);                // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
  ///
  /// Uuid same{u128::from_halves(0x0190a5c87b1e7c3a, 0x9d2f4b6a8c0e1f23)};
  /// OAT_ASSERT(same == id);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`parse_uuid`](../parse_uuid.md) | Reads an id from text at run time. |
  /// | [`from_bytes`](from_bytes.md) | Reads an id from 16 bytes. |
  constexpr Uuid() = default;
  explicit constexpr Uuid(const u128& v) : value(v) {}
  // The five groups as they are written: 8, 4, 4, 4 and 12 hex digits. The
  // version and variant are whatever those digits say; v4 and v7 set them.
  //   Uuid id{0x01a253c6, 0xf2ee, 0x7ea3, 0xa8f1, 0x25a09ecf5acc};
  constexpr Uuid(u32 a, u16 b, u16 c, u16 d, u64 e)
      : value(u128::from_halves((u64{a} << 32) | (u64{b} << 16) | c, (u64{d} << 48) | e)) {
    OAT_ASSERT(e >> 48 == 0);
  }

  /// @page Uuid/v7
  /// Makes a version 7 id, as RFC 9562 defines it. The id starts with 48 bits of time, so ids made later compare greater than ids made earlier.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `unix_ms` | The time in milliseconds since the Unix epoch. The low 48 bits are used. |
  /// | `rand_a` | The low 12 bits follow the time. |
  /// | `rand_b` | The low 62 bits fill the rest of the id. |
  ///
  /// ## Return value
  ///
  /// The id, with the version set to 7 and the variant set.
  ///
  /// ## Notes
  ///
  /// Two ids made in the same millisecond are ordered by `rand_a` and then by `rand_b`. If both are random, that order is random too. [`os::UuidGen`](../../os/random.md) counts within a millisecond, so that every id from one generator is greater than the id before it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid first = Uuid::v7(1700000000000, 0x123, 0x456);
  /// Uuid later = Uuid::v7(1700000000001, 0, 0);
  ///
  /// OAT_ASSERT(first.version() == 7);
  /// OAT_ASSERT(first.unix_ms() == 1700000000000);
  /// OAT_ASSERT(first < later);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`unix_ms`](unix_ms.md) | Reads the time back out of the id. |
  /// | [`v4`](v4.md) | Makes an id with no time in it. |
  static constexpr Uuid v7(u64 unix_ms, u64 rand_a, u64 rand_b) {
    u64 high = (unix_ms << 16) | 0x7000 | (rand_a & 0xfff);
    u64 low = (u64{2} << 62) | (rand_b & (~u64{0} >> 2));
    return Uuid{u128::from_halves(high, low)};
  }

  /// @page Uuid/v4
  /// Makes a version 4 id. The id keeps 122 bits of `random`, and the other 6 bits are set to the version, 4, and the variant.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `random` | The random bits. The function does not make them: an id is only as hard to guess as these bits are. |
  ///
  /// ## Return value
  ///
  /// The id.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Rng rng = Rng::seeded(7);
  /// u128 bits = u128::from_halves(rng.next_u64(), rng.next_u64());
  ///
  /// Uuid id = Uuid::v4(bits);
  /// OAT_ASSERT(id.version() == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`v7`](v7.md) | Makes an id that starts with the time. |
  /// | [`os::OsRng`](../../os/random.md) | Random bits from the operating system, for ids that must not be guessed. |
  static constexpr Uuid v4(const u128& random) {
    u64 high = (random.hi & ~u64{0xf000}) | 0x4000;
    u64 low = (random.lo & (~u64{0} >> 2)) | (u64{2} << 62);
    return Uuid(u128::from_halves(high, low));
  }

  /// @page Uuid/from_bytes
  /// Reads an id from 16 bytes in the order in which an id is written and sent over a network. The first byte becomes the highest byte of `value`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bytes` | The first of 16 bytes. The function does not check the length. |
  ///
  /// ## Return value
  ///
  /// The id.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
  ///
  /// u8 wire[16];
  /// id.to_bytes(wire);
  /// OAT_ASSERT(wire[0] == 0x01 && wire[15] == 0x23);
  ///
  /// OAT_ASSERT(Uuid::from_bytes(wire) == id);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`to_bytes`](to_bytes.md) | Writes the 16 bytes that `from_bytes` reads. |
  /// | [`parse_uuid`](../parse_uuid.md) | Reads an id from text. |
  static Uuid from_bytes(const u8* bytes);
  /// @page Uuid/to_bytes
  /// Writes the id as 16 bytes in the order in which an id is written and sent over a network. The highest byte of `value` is written first.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives 16 bytes. The function does not check that there is room. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
  ///
  /// u8 wire[16];
  /// id.to_bytes(wire);
  /// OAT_ASSERT(wire[0] == 0x01 && wire[1] == 0x90 && wire[15] == 0x23);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`from_bytes`](from_bytes.md) | Reads the 16 bytes back. |
  /// | [`text`](text.md) | Writes the id as characters. |
  void to_bytes(u8* out) const;

  /// @page Uuid/text
  /// Writes the id as 36 characters, `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`, with lowercase hexadecimal digits.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives the characters. It needs room for `UUID_TEXT_SIZE` of them. |
  ///
  /// ## Return value
  ///
  /// A view of the 36 characters in `out`. The view is valid for as long as `out` is.
  ///
  /// ## Preconditions
  ///
  /// Checks that `out.size() >= UUID_TEXT_SIZE`.
  ///
  /// ## Notes
  ///
  /// No zero byte is written after the text. To print an id, pass it to [`print`](../../str.md) for `%s`, which needs no array.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
  ///
  /// char buf[UUID_TEXT_SIZE];
  /// Str text = id.text(buf);
  /// OAT_ASSERT(text == "0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23");
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`parse_uuid`](../parse_uuid.md) | Reads the text back. |
  /// | [`to_bytes`](to_bytes.md) | Writes the id as 16 bytes. |
  Str text(Span<char> out) const;

  /// @page Uuid/is_nil
  /// Tests whether the id is the nil id, in which every bit is zero. A `Uuid` made with no arguments is nil.
  ///
  /// ## Return value
  ///
  /// `true` if every bit of `value` is zero.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid none_yet;
  /// OAT_ASSERT(none_yet.is_nil());
  ///
  /// Uuid id = Uuid::v7(1700000000000, 1, 2);
  /// OAT_ASSERT(!id.is_nil());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](Uuid.md) | Makes the nil id. |
  constexpr bool is_nil() const { return (value.lo | value.hi) == 0; }
  /// @page Uuid/version
  /// Returns the version field of the id, which is the first digit of the third group of its text.
  ///
  /// ## Return value
  ///
  /// A number from 0 to 15. [`v4`](v4.md) makes ids of version 4 and [`v7`](v7.md) makes ids of version 7. An id from a constructor or from [`parse_uuid`](../parse_uuid.md) has whatever its digits say.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid id{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23};
  /// OAT_ASSERT(id.version() == 7);    // the 7 of 7c3a
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`unix_ms`](unix_ms.md) | The time in an id of version 7. |
  constexpr u32 version() const { return static_cast<u32>(value.hi >> 12) & 0xf; }
  /// @page Uuid/unix_ms
  /// Returns the time in a version 7 id.
  ///
  /// ## Return value
  ///
  /// The first 48 bits of the id. For a version 7 id they are the time in milliseconds since the Unix epoch at which the id was made. For an id of any other version the number means nothing.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid id = Uuid::v7(1700000000000, 0, 0);
  /// OAT_ASSERT(id.unix_ms() == 1700000000000);
  ///
  /// Uuid other = Uuid::v4(u128(12345));
  /// if (other.version() == 7) print("made at %u ms\n", other.unix_ms());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`v7`](v7.md) | Makes an id from a time. |
  /// | [`version`](version.md) | Tells whether the id has a time in it. |
  constexpr u64 unix_ms() const { return value.hi >> 16; }

  /// @page Uuid/operators  Uuid::operator==, !=, <, >, <=, >=
  /// ```cpp nocheck
  /// constexpr bool operator==(const Uuid& o) const;
  /// constexpr bool operator!=(const Uuid& o) const;
  /// constexpr bool operator<(const Uuid& o) const;
  /// constexpr bool operator>(const Uuid& o) const;
  /// constexpr bool operator<=(const Uuid& o) const;
  /// constexpr bool operator>=(const Uuid& o) const;
  /// ```
  ///
  /// Compare two ids by `value`, as unsigned 128-bit numbers.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The id to compare with. |
  ///
  /// ## Return value
  ///
  /// `true` if the comparison holds.
  ///
  /// ## Notes
  ///
  /// The order of two ids as numbers is the order of their 16 bytes and of their text. For ids of version 7 it is also the order in which they were made, to the millisecond.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Uuid a = Uuid::v7(1700000000000, 0, 0);
  /// Uuid b = Uuid::v7(1700000000001, 0, 0);
  /// OAT_ASSERT(a < b && a != b);
  ///
  /// Uuid ids[] = {b, a};
  /// sort(Span<Uuid>(ids), [](const Uuid& x, const Uuid& y) { return x < y; });
  /// OAT_ASSERT(ids[0] == a);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`v7`](v7.md) | Makes ids whose order is the order of creation. |
  constexpr bool operator==(const Uuid& o) const { return value == o.value; }
  constexpr bool operator!=(const Uuid& o) const { return value != o.value; }
  constexpr bool operator<(const Uuid& o) const { return value < o.value; }
  constexpr bool operator>(const Uuid& o) const { return value > o.value; }
  constexpr bool operator<=(const Uuid& o) const { return value <= o.value; }
  constexpr bool operator>=(const Uuid& o) const { return value >= o.value; }
};

/// @page parse_uuid
/// Reads a [`Uuid`](Uuid.md) from its 36-character text, `xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx`. The hexadecimal digits may be in either case.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `text` | The characters to read. Nothing may come before or after the id. |
///
/// ## Return value
///
/// The id.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `text` is not 36 characters long, a hyphen is missing at position 8, 13, 18 or 23, or another character is not a hexadecimal digit. |
///
/// ## Notes
///
/// The version and the variant are not checked. Any 32 hexadecimal digits with the four hyphens in place are accepted.
///
/// ## Example
///
/// ```cpp
/// Result<Uuid> id = parse_uuid("0190A5C8-7B1E-7C3A-9D2F-4B6A8C0E1F23");
/// if (id) print("%s\n", *id);       // 0190a5c8-7b1e-7c3a-9d2f-4b6a8c0e1f23
///
/// Result<Uuid> bad = parse_uuid("not an id");
/// OAT_ASSERT(!bad && bad.error() == Error::InvalidArgument);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Uuid::text`](Uuid/text.md) | Writes the text that `parse_uuid` reads. |
/// | [`Uuid::from_bytes`](Uuid/from_bytes.md) | Reads an id from 16 bytes instead of text. |
[[nodiscard]] Result<Uuid> parse_uuid(Str text);

} // namespace oat
