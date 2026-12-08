#include "test.h"

#include <oat/oat.h>

#include <string>

using namespace oat;

template <class... Args>
static std::string fmt(FmtString<typename detail::FmtSame<Args>::type...> f, const Args&... args) {
  char text[512];
  return std::string(format_into(text, f, args...));
}

static constexpr u128 pow10(u32 n) {
  u128 v = 1;
  for (u32 i = 0; i < n; ++i) v *= 10;
  return v;
}

// The operators work in constant expressions on every compiler.
static_assert(sizeof(u128) == 16 && alignof(u128) == 16 && sizeof(i128) == 16);
static_assert(((u128(1) << 100) >> 100) == u128(1));
static_assert(U128_MAX + 1 == u128(0));
static_assert(pow10(38) / pow10(19) == pow10(19));
static_assert(pow10(38) % 7 == u128(2));
static_assert(i128(-7) / i128(2) == i128(-3) && i128(-7) % i128(2) == i128(-1));
static_assert(I128_MIN < i128(0) && I128_MAX > i128(0) && I128_MIN - 1 == I128_MAX);

TEST(u128_arithmetic) {
  u128 a = u128::from_halves(0, ~u64{0});
  CHECK(a + 1 == u128::from_halves(1, 0));
  CHECK(u128::from_halves(1, 0) - 1 == a);
  CHECK(u128(0) - 1 == U128_MAX);
  CHECK(a * a == u128::from_halves(~u64{0} - 1, 1));
  CHECK(U128_MAX / U128_MAX == u128(1) && U128_MAX % U128_MAX == u128(0));
  CHECK(U128_MAX / 1 == U128_MAX);
  CHECK(u128(5) / U128_MAX == u128(0) && u128(5) % U128_MAX == u128(5));
  CHECK(pow10(30) / pow10(10) == pow10(20));
  CHECK((pow10(30) + 7) % pow10(20) == u128(7));
  CHECK(static_cast<u64>(pow10(19) / 10) == 1000000000000000000ull);

  CHECK((u128(1) << 64) == u128::from_halves(1, 0));
  CHECK(((u128(1) << 127) >> 127) == u128(1));
  CHECK((U128_MAX >> 64) == a && (U128_MAX << 64) == u128::from_halves(~u64{0}, 0));
  CHECK((u128(3) << 63) == u128::from_halves(1, u64{1} << 63));
  CHECK((~u128(0)) == U128_MAX && (a ^ U128_MAX) == u128::from_halves(~u64{0}, 0));
  CHECK((a | u128::from_halves(1, 0)) == u128::from_halves(1, ~u64{0}));

  CHECK(u128(1) < u128(2) && u128::from_halves(1, 0) > a && a <= a && a >= a && a != a + 1);
  u128 n = 10;
  n += 5;
  n *= 2;
  n -= 1;
  n /= 2;
  n %= 9;
  ++n;
  --n;
  n <<= 4;
  n >>= 2;
  CHECK(n == u128(20));
  CHECK(static_cast<bool>(u128(1) << 100) && !static_cast<bool>(u128()));
#if OAT_DEBUG
  CHECK_ASSERTS((void)(u128(1) / u128(0)));
  CHECK_ASSERTS((void)(u128(1) << 128));
#endif
}

TEST(i128_arithmetic) {
  CHECK(i128(-1).bits() == U128_MAX);
  CHECK(i128(-5) + i128(3) == i128(-2) && i128(3) - i128(5) == i128(-2));
  CHECK(i128(-6) * i128(7) == i128(-42) && i128(-6) * i128(-7) == i128(42));
  CHECK(i128(7) / i128(-2) == i128(-3) && i128(7) % i128(-2) == i128(1));
  CHECK(i128(-7) / i128(-2) == i128(3) && i128(-7) % i128(-2) == i128(-1));
  CHECK(-i128(5) == i128(-5) && -I128_MIN == I128_MIN);
  i128 bits(-1);
  bits &= i128(0xff);
  bits |= i128(0x100);
  bits ^= i128(0x0f);
  CHECK(bits == i128(0x1f0));
  CHECK((i128(-8) >> 1) == i128(-4) && (i128(-1) >> 100) == i128(-1) && (i128(8) >> 1) == i128(4));
  CHECK(((i128(1) << 100) >> 100) == i128(1) && ((i128(-1) << 64) >> 64) == i128(-1));
  CHECK(i128(-1) < i128(0) && I128_MIN < i128(-1) && I128_MAX > i128(1) && i128(-2) < i128(-1));
  CHECK(static_cast<i64>(i128(-9)) == -9 && i128(-9).is_negative() && i128(-9).magnitude() == u128(9));
  CHECK(I128_MIN.magnitude() == u128(1) << 127);
}

#if defined(__SIZEOF_INT128__)
__extension__ typedef unsigned __int128 native_u;
__extension__ typedef __int128 native_i;

static native_u to_native(u128 v) { return (static_cast<native_u>(v.hi) << 64) | v.lo; }
static u128 from_native(native_u v) {
  return u128::from_halves(static_cast<u64>(v >> 64), static_cast<u64>(v));
}

// A value with a random number of significant bits, so that small and large
// operands and every mix of them come up.
static u128 random_u128(Rng& rng) {
  u128 v = u128::from_halves(rng.next_u64(), rng.next_u64());
  u32 keep = rng.range(1, 129);
  v = keep == 128 ? v : v >> (128 - keep);
  if (rng.range(0, 8) == 0) v = v | (u128(1) << (keep - 1)); // all of `keep` bits used
  if (rng.range(0, 16) == 0) v = U128_MAX >> (128 - keep);   // all ones
  return v;
}

TEST(int128_matches_the_compiler) {
  Rng rng = Rng::seeded(128);
  bool ok = true;
  for (u32 i = 0; i < 400000 && ok; ++i) {
    u128 a = random_u128(rng);
    u128 b = random_u128(rng);
    native_u na = to_native(a), nb = to_native(b);
    u32 shift = rng.range(0, 128);
    ok = ok && a + b == from_native(na + nb);
    ok = ok && a - b == from_native(na - nb);
    ok = ok && a * b == from_native(na * nb);
    ok = ok && (a << shift) == from_native(na << shift) && (a >> shift) == from_native(na >> shift);
    ok = ok && (a < b) == (na < nb) && (a == b) == (na == nb);
    if (b) {
      u128 r;
      u128 q = u128::divide(a, b, &r);
      ok = ok && q == from_native(na / nb) && r == from_native(na % nb);
      // The remainder may be written over the dividend or the divisor.
      u128 n2 = a, d2 = b;
      ok = ok && u128::divide(n2, b, &n2) == q && n2 == r;
      ok = ok && u128::divide(a, d2, &d2) == q && d2 == r;
      i128 sn = i128(a >> 1), sd = i128(b >> 1), sn2 = sn;
      if (sd) {
        i128 sr;
        i128 sq = i128::divide(sn, sd, &sr);
        ok = ok && i128::divide(sn2, sd, &sn2) == sq && sn2 == sr;
      }
    }
    i128 sa = i128(a), sb = i128(b);
    native_i nsa = static_cast<native_i>(na), nsb = static_cast<native_i>(nb);
    ok = ok && (sa < sb) == (nsa < nsb);
    ok = ok && (sa >> shift).bits() == from_native(static_cast<native_u>(nsa >> shift));
    if (b && !(sa == I128_MIN && sb == i128(-1))) {
      ok = ok && (sa / sb).bits() == from_native(static_cast<native_u>(nsa / nsb));
      ok = ok && (sa % sb).bits() == from_native(static_cast<native_u>(nsa % nsb));
    }
  }
  CHECK(ok);
}
#endif

TEST(int128_format) {
  CHECK(fmt("%u", U128_MAX) == "340282366920938463463374607431768211455");
  CHECK(fmt("%d", I128_MIN) == "-170141183460469231731687303715884105728");
  CHECK(fmt("%d", I128_MAX) == "170141183460469231731687303715884105727");
  CHECK(fmt("%u %d", u128(0), i128(0)) == "0 0");
  CHECK(fmt("%u", pow10(19)) == "10000000000000000000");
  CHECK(fmt("%u", pow10(38)) == "100000000000000000000000000000000000000");
  CHECK(fmt("%u", pow10(20) + 7) == "100000000000000000007");
  CHECK(fmt("%d", i128(-42)) == "-42");
  CHECK(fmt("%x", U128_MAX) == "ffffffffffffffffffffffffffffffff");
  CHECK(fmt("%x %X", i128(-1), u128(0xabc)) == "ffffffffffffffffffffffffffffffff ABC");
  CHECK(fmt("%#x %#b %#o %o", u128(255), u128(5), u128(8), u128(8)) == "0xff 0b101 010 10");
  CHECK(fmt("%032x", u128(1) << 100) == "00000010000000000000000000000000");
  CHECK(fmt("[%6d][%-6d][%06d][%+d][% d][%.4d]", i128(-42), i128(-42), i128(-42), i128(42), i128(42), i128(42)) ==
        "[   -42][-42   ][-00042][+42][ 42][0042]");
  CHECK(fmt("%b", u128(1) << 127).size() == 128);
}
