#include "test.h"

#include <oat/oat.h>
#include <oat/os.h>

using namespace oat;

TEST(os_random_bytes) {
  // 64 random bytes are all zero, or the same twice, once in 2^512 runs.
  u8 a[64] = {}, b[64] = {}, zero[64] = {};
  os::random_bytes(a);
  os::random_bytes(b);
  CHECK(std::memcmp(a, zero, 64) != 0);
  CHECK(std::memcmp(a, b, 64) != 0);
  os::random_bytes(Span<u8>()); // nothing to do
}

TEST(os_rng) {
  os::OsRng rng;
  // Crossing a refill and a request larger than the buffer.
  u8 big[1000] = {};
  rng.fill(big);
  u32 zeros = 0;
  for (u8 byte : big) zeros += byte == 0;
  CHECK(zeros < 40); // about 4 expected

  // Bits come out about half set.
  u32 set = 0;
  for (u32 i = 0; i < 1000; ++i) set += static_cast<u32>(std::popcount(rng.next_u64()));
  CHECK(set > 31000 && set < 33000);

  u128 wide = rng.next_u128();
  CHECK(wide.hi != 0 && wide.lo != 0 && wide != rng.next_u128());

  u32 counts[6] = {};
  for (u32 i = 0; i < 60000; ++i) {
    u32 v = rng.range(1, 7);
    CHECK(v >= 1 && v < 7);
    counts[v - 1] += 1;
  }
  for (u32 c : counts) CHECK(c > 9000 && c < 11000);
  CHECK(rng.range(41, 42) == 41);

  // Bytes handed out do not stay in the buffer.
  rng.clear();
  u64 first = rng.next_u64();
  u64 kept;
  std::memcpy(&kept, rng.buffer, sizeof(kept));
  CHECK(kept == 0 && first != 0);
  rng.clear();
  CHECK(rng.left == 0);
}

TEST(os_uuid_gen) {
  os::UuidGen ids;
  Uuid a = ids.next();
  CHECK(a.version() == 7);
  CHECK((a.value.lo >> 62) == 2); // the variant
  u64 now_ms = static_cast<u64>(os::wall_clock()) / 1000000;
  CHECK(a.unix_ms() <= now_ms && now_ms - a.unix_ms() < 10000);

  // Strictly increasing, far more than one a millisecond.
  Uuid last = a;
  for (u32 i = 0; i < 200000; ++i) {
    Uuid id = ids.next();
    CHECK(id > last);
    CHECK(id.version() == 7 && (id.value.lo >> 62) == 2);
    last = id;
  }

  // Also when the clock stands still or goes back.
  os::UuidGen fixed;
  Uuid x = fixed.next_at(1000);
  Uuid y = fixed.next_at(1000);
  Uuid z = fixed.next_at(400);
  CHECK(x < y && y < z);
  CHECK(x.unix_ms() == 1000 && z.unix_ms() == 1000);
  CHECK(fixed.next_at(1001).unix_ms() == 1001);

  // The random part running out carries into the time.
  fixed.rand_a = 0xfff;
  fixed.rand_b = ~u64{0} >> 2;
  Uuid carried = fixed.next_at(1001);
  CHECK(carried.unix_ms() == 1002 && carried > z && carried.version() == 7);

  // Two generators do not make the same id.
  os::UuidGen other;
  CHECK(other.next_at(1000) != os::UuidGen().next_at(1000));
}
