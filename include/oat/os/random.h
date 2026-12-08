// oat/os/random.h - random numbers from the operating system, safe to use for
// keys, tokens and ids that must not be guessed, and version 7 UUIDs.
//
//   os::OsRng rng;
//   u64 token = rng.next_u64();
//   u32 roll = rng.range(1, 7);
//
//   os::UuidGen ids;
//   Uuid id = ids.next();
//
// For gameplay, shuffling and anything that must repeat from a seed, use Rng
// in oat/algo.h, which is several times faster and can be seeded from here:
// `Rng::seeded(rng.next_u64())`.
#pragma once

/// @header
/// `os::random_bytes` and `os::OsRng` give random bytes from the operating system that are safe for keys, tokens and ids that must not be guessed. `os::UuidGen` makes version 7 UUIDs.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/random.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/random.h`](../../../include/oat/os/random.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Secure random numbers and ids](../../guide/4-os/07-random-and-ids.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`OsRng`](random/OsRng.md) | Hands out bytes from `random_bytes` through a buffer of 256 bytes. |
/// | [`UuidGen`](random/UuidGen.md) | Makes version 7 UUIDs that always increase. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`random_bytes`](random/random_bytes.md) | Fills a buffer from the system's secure generator. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/uuid.h`](../uuid.md) | `Uuid`, which `UuidGen` makes. |
/// | [`oat/algo.h`](../algo.md) | `Rng`, a fast generator that repeats from a seed. |
/// | [`oat/int128.h`](../int128.md) | `u128`, which `OsRng::next_u128` returns. |
/// | [`oat/os/time.h`](time.md) | `wall_clock`, the time in each id. |

#include "../base.h"
#include "../int128.h"
#include "../uuid.h"

namespace oat::os {

/// @page random_bytes  os::random_bytes
/// Fills `out` from the system's cryptographically secure random generator. On Linux the function calls `getrandom`, on Windows it calls the system generator `RtlGenRandom`, and on other systems, such as macOS, it calls `arc4random_buf`.
///
/// The function makes a system call every time. To ask for many small amounts, use an [`OsRng`](OsRng.md), which keeps a buffer.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `out` | The bytes to fill. An empty span is allowed and fills nothing. |
///
/// ## Notes
///
/// The function does not fail. A system that cannot supply random bytes stops the program: every call to the system is checked with `OAT_CHECK`, in every build. On Linux a call that a signal interrupts is made again.
///
/// Both backends use the same code for this function.
///
/// For games, for shuffling and for anything that must repeat from a seed, use [`Rng`](../../algo/Rng.md), which is several times faster. `Rng::seeded(rng.next_u64())` seeds it from an `OsRng`.
///
/// ## Example
///
/// ```cpp
/// u8 key[32];
/// os::random_bytes(key);
///
/// u8 salt[16];
/// os::random_bytes(Span<u8>(salt, sizeof(salt)));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::OsRng`](OsRng.md) | Puts a buffer in front of this function. |
/// | [`os::OsRng::fill`](OsRng/fill.md) | Fills a span through that buffer. |
void random_bytes(Span<u8> out);

/// @page OsRng  os::OsRng
/// An `OsRng` keeps 256 bytes from [`random_bytes`](random_bytes.md) in a buffer, so that small requests do not each make a system call. Every byte that it hands out is erased from the buffer, so the numbers already handed out do not stay behind in memory.
///
/// An `OsRng` needs no set-up: a default-constructed one has an empty buffer and fills it on the first request.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u8 buffer[256]` | The bytes from the system. |
/// | `u32 left = 0` | The number of unused bytes, which are at the end of `buffer`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`fill`](OsRng/fill.md) | Fills a span with random bytes. |
/// | [`next_u64`](OsRng/next_u64.md) | Returns a random 64-bit number. |
/// | [`next_u32`](OsRng/next_u32.md) | Returns a random 32-bit number. |
/// | [`next_u128`](OsRng/next_u128.md) | Returns a random 128-bit number. |
/// | [`range`](OsRng/range.md) | Returns a number in a range, with every value equally likely. |
/// | [`clear`](OsRng/clear.md) | Erases the buffered bytes. |
///
/// ## Notes
///
/// One `OsRng` belongs to one thread.
///
/// A process that forks must call [`clear`](OsRng/clear.md) in the child. Otherwise the parent and the child hand out the same bytes.
///
/// ## Example
///
/// ```cpp
/// os::OsRng rng;
/// u64 token = rng.next_u64();
/// u32 roll = rng.range(1, 7);
/// OAT_ASSERT(roll >= 1 && roll < 7);
///
/// Rng fast = Rng::seeded(rng.next_u64());   // a fast generator for gameplay
/// print("token %u, roll %u, fast %u\n", token, roll, fast.next_u64());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::random_bytes`](random_bytes.md) | The system call behind the buffer. |
/// | [`os::UuidGen`](UuidGen.md) | Makes ids with the bits from an `OsRng`. |
/// | [`Rng`](../../algo/Rng.md) | A faster generator that repeats from a seed. |
struct OsRng {
  u8 buffer[256];
  u32 left = 0; // unused bytes, at the end of `buffer`

  /// @page OsRng/fill  os::OsRng::fill
  /// Fills `out` with random bytes from the buffer of the [`OsRng`](../OsRng.md), and erases those bytes from the buffer.
  ///
  /// A request larger than the buffer, more than 256 bytes, goes straight to [`random_bytes`](../random_bytes.md) and leaves the buffer as it is. A request larger than the number of unused bytes first refills the used part of the buffer from the system and keeps the bytes that were not used yet.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | The bytes to fill. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u8 nonce[12];
  /// rng.fill(nonce);
  /// OAT_ASSERT(rng.left == 256 - 12);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`os::random_bytes`](../random_bytes.md) | Fills a span with no buffer in between. |
  /// | [`next_u64`](next_u64.md) | Takes 8 bytes as one number. |
  void fill(Span<u8> out);
  /// @page OsRng/next_u64  os::OsRng::next_u64
  /// Returns a random 64-bit number made of the next 8 bytes of the buffer of the [`OsRng`](../OsRng.md). The bytes are erased from the buffer. When fewer than 8 bytes are left, the buffer is refilled as [`fill`](fill.md) describes.
  ///
  /// ## Return value
  ///
  /// A number in which every one of the 64 bits is random.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u64 token = rng.next_u64();
  /// print("session token %u\n", token);
  /// OAT_ASSERT(rng.left == 256 - 8);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_u32`](next_u32.md) | Returns the low half of a `next_u64`. |
  /// | [`next_u128`](next_u128.md) | Returns two of these as one number. |
  /// | [`range`](range.md) | Returns a number in a range. |
  u64 next_u64();
  /// @page OsRng/next_u32  os::OsRng::next_u32
  /// ```cpp nocheck
  /// u32 next_u32() { return static_cast<u32>(next_u64()); }
  /// ```
  ///
  /// Returns a random 32-bit number: the low half of [`next_u64`](next_u64.md). The call uses up 8 bytes of the buffer, the same as `next_u64`.
  ///
  /// ## Return value
  ///
  /// A number in which every one of the 32 bits is random.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u32 id = rng.next_u32();
  /// print("request %u\n", id);
  /// OAT_ASSERT(rng.left == 256 - 8);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_u64`](next_u64.md) | Returns the whole 64 bits. |
  /// | [`range`](range.md) | Returns a number in a range. |
  u32 next_u32() { return static_cast<u32>(next_u64()); }
  /// @page OsRng/next_u128  os::OsRng::next_u128
  /// Returns a random 128-bit number, made of two calls to [`next_u64`](next_u64.md). The first call gives the high half and the second gives the low half.
  ///
  /// ## Return value
  ///
  /// A [`u128`](../../../int128/u128.md) in which every one of the 128 bits is random.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u128 bits = rng.next_u128();
  /// Uuid random_id = Uuid::v4(bits);
  /// OAT_ASSERT(random_id.version() == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_u64`](next_u64.md) | Returns 64 random bits. |
  /// | [`u128`](../../../int128/u128.md) | The type that this function returns. |
  u128 next_u128();

  /// @page OsRng/range  os::OsRng::range
  /// Returns a random number from `lo` up to `hi`, not including `hi`. Every value in the range is equally likely: the function uses Lemire's multiply-and-shift method and draws again when a draw would favour some values over others.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `lo` | The smallest number that can be returned. |
  /// | `hi` | One more than the largest number that can be returned. |
  ///
  /// ## Return value
  ///
  /// A number `n` with `lo <= n < hi`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `lo < hi`.
  ///
  /// ## Notes
  ///
  /// Each draw calls [`next_u32`](next_u32.md), which uses up 8 bytes of the buffer. Most calls need one draw.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u32 roll = rng.range(1, 7);       // a die: 1 to 6
  /// OAT_ASSERT(roll >= 1 && roll <= 6);
  /// OAT_ASSERT(rng.range(41, 42) == 41);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_u32`](next_u32.md) | Returns 32 random bits with no range. |
  /// | [`Rng`](../../../algo/Rng.md) | Has a faster `range` that repeats from a seed. |
  u32 range(u32 lo, u32 hi);

  /// @page OsRng/clear  os::OsRng::clear
  /// Erases every byte in the buffer of the [`OsRng`](../OsRng.md) and sets `left` to 0. The next request asks the system for new bytes.
  ///
  /// ## Notes
  ///
  /// A process that forks must call `clear` in the child. Otherwise the parent and the child hand out the same bytes from their copies of the buffer.
  ///
  /// The bytes are set to zero in a way that the compiler does not remove.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::OsRng rng;
  /// u64 before = rng.next_u64();
  /// rng.clear();
  /// OAT_ASSERT(rng.left == 0);
  /// u64 after = rng.next_u64();       // read from a new buffer
  /// print("%u %u\n", before, after);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`fill`](fill.md) | Refills the buffer when it runs short. |
  /// | [`os::OsRng`](../OsRng.md) | The type and its buffer. |
  void clear();
};

/// @page UuidGen  os::UuidGen
/// A `UuidGen` makes version 7 UUIDs: the time in milliseconds since the Unix epoch, then 74 random bits. The random bits come from its own [`OsRng`](OsRng.md).
///
/// The ids from one generator always increase, even within one millisecond and when the system clock is set back. In those cases the generator adds a random step to the random part of the last id. It does not take a new time from the clock until the clock has passed the time in the last id. Ids from different generators are ordered by millisecond only.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `OsRng rng` | The source of the random bits. |
/// | `u64 ms = 0` | The time in the last id, in milliseconds since the Unix epoch. |
/// | `u64 rand_a = 0` | The 12 bits after the version in the last id. |
/// | `u64 rand_b = 0` | The 62 bits after the variant in the last id. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`next`](UuidGen/next.md) | Makes an id for the current time. |
/// | [`next_at`](UuidGen/next_at.md) | Makes an id for a time that the caller passes. |
///
/// ## Notes
///
/// One `UuidGen` belongs to one thread.
///
/// ## Example
///
/// ```cpp
/// os::UuidGen ids;
/// Uuid first = ids.next();
/// Uuid second = ids.next();
/// OAT_ASSERT(first < second);
/// OAT_ASSERT(first.version() == 7);
/// print("%s\n", first);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Uuid`](../../uuid/Uuid.md) | The type of the ids. |
/// | [`Uuid::v7`](../../uuid/Uuid/v7.md) | Arranges a time and random bits into an id. |
/// | [`os::OsRng`](OsRng.md) | The source of the random bits. |
struct UuidGen {
  OsRng rng;
  u64 ms = 0;     // the time in the last id
  u64 rand_a = 0; // its 12 bits after the version
  u64 rand_b = 0; // its 62 bits after the variant

  /// @page UuidGen/next  os::UuidGen::next
  /// Makes a version 7 id for the current time. The function reads [`wall_clock`](../../time.md), turns the nanoseconds into milliseconds and calls [`next_at`](next_at.md) with them. A clock that reads 0 or less counts as time 0.
  ///
  /// ## Return value
  ///
  /// A version 7 [`Uuid`](../../../uuid/Uuid.md) that is greater than every id that this generator made before.
  ///
  /// ## Notes
  ///
  /// When the clock has not moved past the time in the last id, the id keeps that time and counts up the random part, as [`next_at`](next_at.md) describes.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::UuidGen ids;
  /// Uuid id = ids.next();
  /// u64 now_ms = static_cast<u64>(os::wall_clock()) / 1000000;
  /// OAT_ASSERT(id.unix_ms() <= now_ms);
  /// print("new row %s\n", id);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_at`](next_at.md) | Makes an id for a time that the caller passes. |
  /// | [`Uuid::unix_ms`](../../../uuid/Uuid/unix_ms.md) | Reads the time back out of the id. |
  Uuid next();                // at wall_clock()
  /// @page UuidGen/next_at  os::UuidGen::next_at
  /// Makes a version 7 id for the time `unix_ms` instead of the clock. Tests and replays use it to get ids that do not depend on when they run.
  ///
  /// If `unix_ms` is later than the time in the last id, the id gets that time and 74 new random bits from `rng`. Otherwise the id keeps the time of the last id, and the generator adds 1 plus a random 32-bit number to the 62 low random bits. When those bits overflow, the count carries into the 12 high random bits, and when those overflow too, it carries into the time, which then moves one millisecond past the last id.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `unix_ms` | The time in milliseconds since the Unix epoch. |
  ///
  /// ## Return value
  ///
  /// A version 7 [`Uuid`](../../../uuid/Uuid.md) that is greater than every id that this generator made before. Its time is `unix_ms` or the time of the last id, whichever is later, or one millisecond more after a carry.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::UuidGen ids;
  /// Uuid a = ids.next_at(1700000000000);
  /// Uuid b = ids.next_at(1700000000000);   // the same millisecond
  /// Uuid c = ids.next_at(1699999999000);   // the clock went back
  /// OAT_ASSERT(a < b && b < c);
  /// OAT_ASSERT(a.unix_ms() == 1700000000000);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next`](next.md) | Makes an id for the current time. |
  /// | [`Uuid::v7`](../../../uuid/Uuid/v7.md) | Arranges the time and the random bits into the id. |
  Uuid next_at(u64 unix_ms);  // at a time you pass, for tests and replays
};

} // namespace oat::os
