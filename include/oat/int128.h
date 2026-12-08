// oat/int128.h - u128 and i128: 128-bit integers that are the same type, with
// the same layout, on every compiler.
//
//   u128 big = u128{1} << 100;
//   u128 q = big / 10;
//   print("%u %#x\n", big, q);
//
// They are two 64-bit halves. Where the compiler has __int128 every operator
// uses it, so the code generated is the code for __int128. MSVC has no such
// type: there the operators are written out on the halves, with the compiler's
// carry, multiply and divide intrinsics on x64 and ARM64. Wide arithmetic is a
// carry chain, so there is nothing here for SIMD to do.
//
// Adding, subtracting and multiplying wrap for both types. Dividing by zero,
// dividing I128_MIN by -1 and shifting by 128 or more are asserts, and
// undefined in a release build as for the built-in types.
#pragma once

#include "base.h"

// 1: never use the compiler's __int128, as on MSVC. For testing that path.
#ifndef OAT_INT128_PORTABLE
#  define OAT_INT128_PORTABLE 0
#endif

#if defined(__SIZEOF_INT128__) && !OAT_INT128_PORTABLE
#  define OAT_INT128_NATIVE 1
#else
#  define OAT_INT128_NATIVE 0
#endif

#if defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64))
#  include <intrin.h>
#  define OAT_INT128_MSVC 1
#else
#  define OAT_INT128_MSVC 0
#endif

namespace oat {

namespace detail {

#if OAT_INT128_NATIVE
__extension__ typedef unsigned __int128 native_u128;
__extension__ typedef __int128 native_i128;
#endif

// The high and low halves of a * b.
constexpr u64 mul_64(u64 a, u64 b, u64* high) {
#if OAT_INT128_MSVC
  if (!__builtin_is_constant_evaluated()) {
#  if defined(_M_X64)
    return _umul128(a, b, high);
#  else
    *high = __umulh(a, b);
    return a * b;
#  endif
  }
#endif
  u64 a0 = a & 0xffffffffu, a1 = a >> 32;
  u64 b0 = b & 0xffffffffu, b1 = b >> 32;
  u64 p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
  u64 middle = (p00 >> 32) + (p01 & 0xffffffffu) + (p10 & 0xffffffffu);
  *high = p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32);
  return (middle << 32) | (p00 & 0xffffffffu);
}

// (high:low) / d for high < d, so that the quotient fits 64 bits. Knuth's
// algorithm D in two 32-bit digits, as in Hacker's Delight (divlu).
constexpr u64 div_128_by_64(u64 high, u64 low, u64 d, u64* remainder) {
#if OAT_INT128_MSVC && defined(_M_X64)
  if (!__builtin_is_constant_evaluated()) return _udiv128(high, low, d, remainder);
#endif
  const u64 b = u64{1} << 32;
  int s = 64 - std::bit_width(d);
  d <<= s;
  u64 d1 = d >> 32, d0 = d & 0xffffffffu;
  u64 n32 = s ? (high << s) | (low >> (64 - s)) : high;
  u64 n10 = low << s;
  u64 n1 = n10 >> 32, n0 = n10 & 0xffffffffu;

  u64 q1 = n32 / d1;
  u64 rhat = n32 - q1 * d1;
  while (q1 >= b || q1 * d0 > b * rhat + n1) {
    q1 -= 1;
    rhat += d1;
    if (rhat >= b) break;
  }
  u64 n21 = n32 * b + n1 - q1 * d;
  u64 q0 = n21 / d1;
  rhat = n21 - q0 * d1;
  while (q0 >= b || q0 * d0 > b * rhat + n0) {
    q0 -= 1;
    rhat += d1;
    if (rhat >= b) break;
  }
  *remainder = (n21 * b + n0 - q0 * d) >> s;
  return q1 * b + q0;
}

} // namespace detail

// An unsigned 128-bit integer. `lo` and `hi` are in the order __int128 keeps
// them on a little-endian machine.
struct alignas(16) u128 {
  u64 lo = 0;
  u64 hi = 0;

  constexpr u128() = default;
  constexpr u128(u64 low) : lo(low) {}
  static constexpr u128 from_halves(u64 high, u64 low) {
    u128 v;
    v.lo = low;
    v.hi = high;
    return v;
  }
#if OAT_INT128_NATIVE
  static constexpr u128 from_native(detail::native_u128 v) {
    return from_halves(static_cast<u64>(v >> 64), static_cast<u64>(v));
  }
  constexpr detail::native_u128 native() const { return (static_cast<detail::native_u128>(hi) << 64) | lo; }
#endif

  explicit constexpr operator u64() const { return lo; }
  explicit constexpr operator bool() const { return (lo | hi) != 0; }

  constexpr bool operator==(const u128& o) const { return lo == o.lo && hi == o.hi; }
  constexpr bool operator!=(const u128& o) const { return !(*this == o); }
  constexpr bool operator<(const u128& o) const {
#if OAT_INT128_NATIVE
    return native() < o.native();
#else
    return hi != o.hi ? hi < o.hi : lo < o.lo;
#endif
  }
  constexpr bool operator>(const u128& o) const { return o < *this; }
  constexpr bool operator<=(const u128& o) const { return !(o < *this); }
  constexpr bool operator>=(const u128& o) const { return !(*this < o); }

  constexpr u128 operator~() const { return from_halves(~hi, ~lo); }
  constexpr u128 operator&(const u128& o) const { return from_halves(hi & o.hi, lo & o.lo); }
  constexpr u128 operator|(const u128& o) const { return from_halves(hi | o.hi, lo | o.lo); }
  constexpr u128 operator^(const u128& o) const { return from_halves(hi ^ o.hi, lo ^ o.lo); }

  // A shift of 128 or more is an assert, as it is undefined for the built-in types.
  constexpr u128 operator<<(u32 n) const {
    OAT_ASSERT(n < 128);
#if OAT_INT128_NATIVE
    return from_native(native() << n);
#else
    if (n == 0) return *this;
    if (n >= 64) return from_halves(lo << (n - 64), 0);
    return from_halves((hi << n) | (lo >> (64 - n)), lo << n);
#endif
  }
  constexpr u128 operator>>(u32 n) const {
    OAT_ASSERT(n < 128);
#if OAT_INT128_NATIVE
    return from_native(native() >> n);
#else
    if (n == 0) return *this;
    if (n >= 64) return from_halves(0, hi >> (n - 64));
    return from_halves(hi >> n, (lo >> n) | (hi << (64 - n)));
#endif
  }

  constexpr u128 operator+(const u128& o) const {
#if OAT_INT128_NATIVE
    return from_native(native() + o.native());
#else
#  if OAT_INT128_MSVC && defined(_M_X64)
    if (!__builtin_is_constant_evaluated()) {
      u128 r;
      _addcarry_u64(_addcarry_u64(0, lo, o.lo, &r.lo), hi, o.hi, &r.hi);
      return r;
    }
#  endif
    u64 low = lo + o.lo;
    return from_halves(hi + o.hi + (low < lo), low);
#endif
  }
  constexpr u128 operator-(const u128& o) const {
#if OAT_INT128_NATIVE
    return from_native(native() - o.native());
#else
#  if OAT_INT128_MSVC && defined(_M_X64)
    if (!__builtin_is_constant_evaluated()) {
      u128 r;
      _subborrow_u64(_subborrow_u64(0, lo, o.lo, &r.lo), hi, o.hi, &r.hi);
      return r;
    }
#  endif
    return from_halves(hi - o.hi - (lo < o.lo), lo - o.lo);
#endif
  }
  constexpr u128 operator-() const {
#if OAT_INT128_NATIVE
    return from_native(-native());
#else
    return u128() - *this;
#endif
  }

  constexpr u128 operator*(const u128& o) const {
#if OAT_INT128_NATIVE
    return from_native(native() * o.native());
#else
    u64 high = 0;
    u64 low = detail::mul_64(lo, o.lo, &high);
    return from_halves(high + lo * o.hi + hi * o.lo, low);
#endif
  }

  // The quotient; `*remainder` gets what is left over.
  static constexpr u128 divide(const u128& n, const u128& d, u128* remainder) {
    OAT_ASSERT((d.lo | d.hi) != 0);
#if OAT_INT128_NATIVE
    *remainder = from_native(n.native() % d.native());
    return from_native(n.native() / d.native());
#else
    if ((d.lo | d.hi) == 0) return u128();
    if (d.hi == 0) {
      // The high half first, then its remainder with the low half.
      u64 r = n.hi % d.lo;
      u64 q_low = detail::div_128_by_64(r, n.lo, d.lo, &r);
      *remainder = u128(r);
      return from_halves(n.hi / d.lo, q_low);
    }
    // The divisor is 2^64 or more, so the quotient fits 64 bits. Estimate it
    // from the divisor's top 64 bits; the estimate is at most one too large
    // after the decrement, and one correction makes it exact (Hacker's
    // Delight, divdu).
    u32 s = static_cast<u32>(64 - std::bit_width(d.hi));
    u64 top = (d << s).hi;
    u128 half = n >> 1;
    u64 ignored = 0;
    u64 q = detail::div_128_by_64(half.hi, half.lo, top, &ignored);
    q = ((u128(q) << s) >> 63).lo;
    if (q != 0) q -= 1;
    u128 r = n - u128(q) * d;
    if (r >= d) {
      q += 1;
      r = r - d;
    }
    *remainder = r;
    return u128(q);
#endif
  }
  constexpr u128 operator/(const u128& o) const {
    u128 r;
    return divide(*this, o, &r);
  }
  constexpr u128 operator%(const u128& o) const {
    u128 r;
    divide(*this, o, &r);
    return r;
  }

  constexpr u128& operator+=(const u128& o) { return *this = *this + o; }
  constexpr u128& operator-=(const u128& o) { return *this = *this - o; }
  constexpr u128& operator*=(const u128& o) { return *this = *this * o; }
  constexpr u128& operator/=(const u128& o) { return *this = *this / o; }
  constexpr u128& operator%=(const u128& o) { return *this = *this % o; }
  constexpr u128& operator&=(const u128& o) { return *this = *this & o; }
  constexpr u128& operator|=(const u128& o) { return *this = *this | o; }
  constexpr u128& operator^=(const u128& o) { return *this = *this ^ o; }
  constexpr u128& operator<<=(u32 n) { return *this = *this << n; }
  constexpr u128& operator>>=(u32 n) { return *this = *this >> n; }
  constexpr u128& operator++() { return *this += u128(1); }
  constexpr u128& operator--() { return *this -= u128(1); }
};

// A signed 128-bit integer, two's complement in the same layout as u128.
struct alignas(16) i128 {
  u64 lo = 0;
  u64 hi = 0;

  constexpr i128() = default;
  constexpr i128(i64 v) : lo(static_cast<u64>(v)), hi(v < 0 ? ~u64{0} : 0) {}
  // The same bits, read as signed.
  explicit constexpr i128(const u128& v) : lo(v.lo), hi(v.hi) {}
  // The same bits, read as unsigned.
  constexpr u128 bits() const { return u128::from_halves(hi, lo); }
#if OAT_INT128_NATIVE
  static constexpr i128 from_native(detail::native_i128 v) {
    return i128(u128::from_native(static_cast<detail::native_u128>(v)));
  }
  constexpr detail::native_i128 native() const { return static_cast<detail::native_i128>(bits().native()); }
#endif

  constexpr bool is_negative() const { return (hi >> 63) != 0; }
  // The distance from zero. For the most negative value this is 2^127.
  constexpr u128 magnitude() const { return is_negative() ? -bits() : bits(); }

  explicit constexpr operator i64() const { return static_cast<i64>(lo); }
  explicit constexpr operator u128() const { return bits(); }
  explicit constexpr operator bool() const { return (lo | hi) != 0; }

  constexpr bool operator==(const i128& o) const { return lo == o.lo && hi == o.hi; }
  constexpr bool operator!=(const i128& o) const { return !(*this == o); }
  constexpr bool operator<(const i128& o) const {
#if OAT_INT128_NATIVE
    return native() < o.native();
#else
    return hi != o.hi ? static_cast<i64>(hi) < static_cast<i64>(o.hi) : lo < o.lo;
#endif
  }
  constexpr bool operator>(const i128& o) const { return o < *this; }
  constexpr bool operator<=(const i128& o) const { return !(o < *this); }
  constexpr bool operator>=(const i128& o) const { return !(*this < o); }

  constexpr i128 operator~() const { return i128(~bits()); }
  constexpr i128 operator&(const i128& o) const { return i128(bits() & o.bits()); }
  constexpr i128 operator|(const i128& o) const { return i128(bits() | o.bits()); }
  constexpr i128 operator^(const i128& o) const { return i128(bits() ^ o.bits()); }
  constexpr i128 operator<<(u32 n) const { return i128(bits() << n); }
  // Copies the sign into the bits that open up.
  constexpr i128 operator>>(u32 n) const {
    OAT_ASSERT(n < 128);
#if OAT_INT128_NATIVE
    return from_native(native() >> n);
#else
    u128 moved = bits() >> n;
    if (is_negative() && n > 0) moved = moved | (~u128() << (128 - n));
    return i128(moved);
#endif
  }

  constexpr i128 operator+(const i128& o) const { return i128(bits() + o.bits()); }
  constexpr i128 operator-(const i128& o) const { return i128(bits() - o.bits()); }
  constexpr i128 operator-() const { return i128(-bits()); }
  constexpr i128 operator*(const i128& o) const { return i128(bits() * o.bits()); }

  // Rounds toward zero, and the remainder has the sign of the dividend, as
  // for the built-in types.
  static constexpr i128 divide(const i128& n, const i128& d, i128* remainder) {
    OAT_ASSERT((d.lo | d.hi) != 0);
    // The most negative value divided by -1 does not fit.
    OAT_ASSERT(!(n.hi == u64{1} << 63 && n.lo == 0 && (d.lo & d.hi) == ~u64{0}));
#if OAT_INT128_NATIVE
    *remainder = from_native(n.native() % d.native());
    return from_native(n.native() / d.native());
#else
    u128 r;
    u128 q = u128::divide(n.magnitude(), d.magnitude(), &r);
    *remainder = i128(n.is_negative() ? -r : r);
    return i128(n.is_negative() != d.is_negative() ? -q : q);
#endif
  }
  constexpr i128 operator/(const i128& o) const {
    i128 r;
    return divide(*this, o, &r);
  }
  constexpr i128 operator%(const i128& o) const {
    i128 r;
    divide(*this, o, &r);
    return r;
  }

  constexpr i128& operator+=(const i128& o) { return *this = *this + o; }
  constexpr i128& operator-=(const i128& o) { return *this = *this - o; }
  constexpr i128& operator*=(const i128& o) { return *this = *this * o; }
  constexpr i128& operator/=(const i128& o) { return *this = *this / o; }
  constexpr i128& operator%=(const i128& o) { return *this = *this % o; }
  constexpr i128& operator<<=(u32 n) { return *this = *this << n; }
  constexpr i128& operator>>=(u32 n) { return *this = *this >> n; }
  constexpr i128& operator++() { return *this += i128(1); }
  constexpr i128& operator--() { return *this -= i128(1); }
};

inline constexpr u128 U128_MAX = u128::from_halves(~u64{0}, ~u64{0});
inline constexpr i128 I128_MAX = i128(u128::from_halves(~u64{0} >> 1, ~u64{0}));
inline constexpr i128 I128_MIN = i128(u128::from_halves(u64{1} << 63, 0));

} // namespace oat
