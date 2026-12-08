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

#include "../base.h"
#include "../int128.h"
#include "../uuid.h"

namespace oat::os {

// Fills `out` from the system's cryptographically secure generator
// (getrandom, arc4random_buf, the Windows system generator). It does not fail:
// a system that cannot supply random bytes stops the program.
void random_bytes(Span<u8> out);

// random_bytes with a buffer in front, so that small requests do not each cost
// a system call. Every byte handed out is erased from the buffer.
//
// One OsRng belongs to one thread. A process that forks must call clear() in
// the child, or parent and child hand out the same bytes.
struct OsRng {
  u8 buffer[256];
  u32 left = 0; // unused bytes, at the end of `buffer`

  void fill(Span<u8> out);
  u64 next_u64();
  u32 next_u32() { return static_cast<u32>(next_u64()); }
  u128 next_u128();

  // Uniform in [lo, hi). Requires lo < hi.
  u32 range(u32 lo, u32 hi);

  // Erases the buffered bytes; the next call asks the system again.
  void clear();
};

// Makes version 7 UUIDs: the time in milliseconds, then 74 random bits.
//
// Ids from one generator are strictly increasing, also within one millisecond
// and when the system clock is set back: then the random part of the last id
// is counted up by a random step, and the time is not taken from the clock
// until the clock has passed it. Ids from different generators are ordered by
// millisecond only. One UuidGen belongs to one thread.
struct UuidGen {
  OsRng rng;
  u64 ms = 0;     // the time in the last id
  u64 rand_a = 0; // its 12 bits after the version
  u64 rand_b = 0; // its 62 bits after the variant

  Uuid next();                // at wall_clock()
  Uuid next_at(u64 unix_ms);  // at a time you pass, for tests and replays
};

} // namespace oat::os
