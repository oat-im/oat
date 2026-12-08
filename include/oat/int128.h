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

/// @header
/// `u128` and `i128` are unsigned and signed 128-bit integers with the same type and the same layout on every compiler. The header also defines their limits and three macros that say how the operators are built.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/int128.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/int128.h`](../../include/oat/int128.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [128-bit integers and ids](../guide/3-core/11-wide-integers-and-ids.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`u128`](int128/u128.md) | An unsigned 128-bit integer. |
/// | [`i128`](int128/i128.md) | A signed 128-bit integer in two's complement. |
///
/// ## Macros
///
/// | Name | Description |
/// | --- | --- |
/// | [`OAT_INT128_PORTABLE`](int128/OAT_INT128_PORTABLE.md) | Keeps the header from using the compiler's `__int128` when it is set to 1. |
/// | [`OAT_INT128_NATIVE`](int128/OAT_INT128_NATIVE.md) | Is 1 when the operators use the compiler's `__int128`. |
/// | [`OAT_INT128_MSVC`](int128/OAT_INT128_MSVC.md) | Is 1 when the operators use MSVC's intrinsics. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`U128_MAX`](int128/U128_MAX.md) | The largest `u128`. |
/// | [`I128_MAX`](int128/I128_MAX.md) | The largest `i128`. |
/// | [`I128_MIN`](int128/I128_MIN.md) | The most negative `i128`. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/uuid.h`](uuid.md) | `Uuid`, which stores its value as a `u128`. |
/// | [`oat/str.h`](str.md) | `print` and `parse_int`, which write and read 128-bit values. |
/// | [`oat/base.h`](base.md) | `u64`, `i64` and the other fixed-width types. |

#include "base.h"

/// @page OAT_INT128_PORTABLE
/// ```cpp nocheck
/// #ifndef OAT_INT128_PORTABLE
/// #  define OAT_INT128_PORTABLE 0
/// #endif
/// ```
///
/// Chooses whether [`u128`](u128.md) and [`i128`](i128.md) may use the compiler's `__int128`. The header defines the macro as 0 if it is not defined already. When the macro is 1, the operators work on the two 64-bit halves even where the compiler has `__int128`, as they do on MSVC.
///
/// ## Notes
///
/// The macro is for testing the code that MSVC builds on another compiler. To set it, define it as 1 before the header is included, for example on the compiler's command line.
///
/// ## Example
///
/// ```cpp
/// #if OAT_INT128_PORTABLE
/// static_assert(!OAT_INT128_NATIVE);
/// #endif
/// OAT_ASSERT(u128{3} * 5 == u128{15});      // the same result either way
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_INT128_NATIVE`](OAT_INT128_NATIVE.md) | Says whether `__int128` is in use. |
/// | [`OAT_INT128_MSVC`](OAT_INT128_MSVC.md) | Says whether MSVC's intrinsics are in use. |
#ifndef OAT_INT128_PORTABLE
#  define OAT_INT128_PORTABLE 0
#endif

#if defined(__SIZEOF_INT128__) && !OAT_INT128_PORTABLE
/// @page OAT_INT128_NATIVE
/// ```cpp nocheck
/// #if defined(__SIZEOF_INT128__) && !OAT_INT128_PORTABLE
/// #  define OAT_INT128_NATIVE 1
/// #else
/// #  define OAT_INT128_NATIVE 0
/// #endif
/// ```
///
/// Is 1 when the operators of [`u128`](u128.md) and [`i128`](i128.md) use the compiler's `__int128`, and 0 otherwise. The header sets it to 1 when the compiler has `__int128` and [`OAT_INT128_PORTABLE`](OAT_INT128_PORTABLE.md) is 0. Do not define the macro yourself.
///
/// ## Notes
///
/// `u128::from_native`, `u128::native`, `i128::from_native` and `i128::native` are declared only when the macro is 1. Code that calls them must sit inside `#if OAT_INT128_NATIVE`.
///
/// ## Example
///
/// ```cpp
/// #if OAT_INT128_NATIVE
/// OAT_ASSERT(u128{7}.native() == 7);
/// #else
/// OAT_ASSERT(u128{7}.lo == 7);
/// #endif
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u128::native`](u128/native.md) | Exists only when the macro is 1. |
/// | [`OAT_INT128_PORTABLE`](OAT_INT128_PORTABLE.md) | Turns the macro off. |
#  define OAT_INT128_NATIVE 1
#else
#  define OAT_INT128_NATIVE 0
#endif

#if defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64))
#  include <intrin.h>
/// @page OAT_INT128_MSVC
/// ```cpp nocheck
/// #if defined(_MSC_VER) && !defined(__clang__) && (defined(_M_X64) || defined(_M_ARM64))
/// #  include <intrin.h>
/// #  define OAT_INT128_MSVC 1
/// #else
/// #  define OAT_INT128_MSVC 0
/// #endif
/// ```
///
/// Is 1 when the compiler is MSVC, not clang, and the target is x64 or ARM64, and 0 otherwise. When the macro is 1, the header includes `<intrin.h>`, and the operators of [`u128`](u128.md) and [`i128`](i128.md) use MSVC's intrinsics for the carry in addition, the borrow in subtraction, the high half of a 64-bit product and, on x64, 128-bit by 64-bit division. Do not define the macro yourself.
///
/// ## Notes
///
/// The intrinsics are used only at run time. In a constant expression the operators use the same portable code as with [`OAT_INT128_PORTABLE`](OAT_INT128_PORTABLE.md), so every operator stays `constexpr`.
///
/// ## Example
///
/// ```cpp
/// #if OAT_INT128_MSVC
/// static_assert(!OAT_INT128_NATIVE);
/// #endif
/// constexpr u128 product = u128{~u64{0}} * u128{~u64{0}};
/// static_assert(product.hi == ~u64{0} - 1 && product.lo == 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_INT128_NATIVE`](OAT_INT128_NATIVE.md) | Is 1 when `__int128` is used instead. |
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

/// @page u128
/// A `u128` holds an unsigned 128-bit value as two 64-bit halves, `lo` and `hi`, in the order in which `__int128` keeps them on a little-endian machine. A `u128` is 16 bytes in size, aligned to 16 bytes and trivially copyable. Every member function is `constexpr`.
///
/// Where the compiler has `__int128`, every operator uses it. On MSVC, which has no such type, the operators work on the two halves and use the compiler's carry, multiply and divide intrinsics on x64 and ARM64. [`OAT_INT128_NATIVE`](OAT_INT128_NATIVE.md) says which of the two is in use.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 lo` | The low 64 bits. It starts at zero. |
/// | `u64 hi` | The high 64 bits. It starts at zero. |
///
/// ## Member functions
///
/// ### Making a value
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](u128/u128.md) | Makes zero, or the value of a `u64`. |
/// | [`from_halves`](u128/from_halves.md) | Makes a value from its high and low 64 bits. |
/// | [`from_native`](u128/from_native.md) | Makes a value from a compiler `unsigned __int128`. |
///
/// ### Conversions
///
/// | Name | Description |
/// | --- | --- |
/// | [`native`](u128/native.md) | Returns the value as a compiler `unsigned __int128`. |
/// | [`operator u64`](u128/operator_u64.md) | Returns the low 64 bits. |
/// | [`operator bool`](u128/operator_bool.md) | Tests whether the value is not zero. |
///
/// ### Operators
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`, `!=`, `<`, `>`, `<=`, `>=`](u128/operators.md) | Compare two values as unsigned numbers. |
/// | [`operator+`, `-`, `*`, `/`, `%`](u128/operator_arithmetic.md) | Add, subtract, negate, multiply, divide and take the remainder. |
/// | [`divide`](u128/divide.md) | Returns the quotient and stores the remainder in one call. |
/// | [`operator~`, `&`, `\|`, `^`](u128/operator_bitwise.md) | Flip, and, or and exclusive-or the bits. |
/// | [`operator<<`, `>>`](u128/operator_shift.md) | Shift the bits left or right. |
/// | [`operator+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `\|=`, `^=`, `<<=`, `>>=`](u128/operator_assign.md) | Apply an operator and store the result. |
/// | [`operator++`, `--`](u128/operator_inc.md) | Add or subtract one. |
///
/// ## Notes
///
/// Adding, subtracting, multiplying and negating wrap modulo 2<sup>128</sup>. Dividing by zero and shifting by 128 or more are asserts, and undefined in a build without asserts.
///
/// The constructor from `u64` is implicit, so a `u64` or a smaller unsigned literal can be passed wherever a `u128` is expected, as in `big / 10`.
///
/// [`print`](../str.md) takes a `u128` for `%d`, `%i`, `%u`, `%x`, `%X`, `%o` and `%b`, and `parse_int<u128>` in [`oat/str.h`](../str.md) reads one from text.
///
/// ## Example
///
/// ```cpp
/// u128 big = u128{1} << 100;
/// u128 rest;
/// u128 q = u128::divide(big, 10, &rest);
/// OAT_ASSERT(q * 10 + rest == big);
/// print("%u\n", big);               // 1267650600228229401496703205376
///
/// Result<u128> parsed = parse_int<u128>("340282366920938463463374607431768211455");
/// OAT_ASSERT(parsed && *parsed == U128_MAX);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`i128`](i128.md) | The signed type with the same layout. |
/// | [`U128_MAX`](U128_MAX.md) | The largest `u128`. |
/// | [`Uuid`](../uuid/Uuid.md) | An id that stores its value as a `u128`. |
struct alignas(16) u128 {
  u64 lo = 0;
  u64 hi = 0;

  /// @page u128/u128
  /// ```cpp nocheck
  /// constexpr u128() = default;        // (1)
  /// constexpr u128(u64 low);           // (2)
  /// ```
  ///
  /// Makes a [`u128`](../u128.md).
  ///
  /// 1. Makes zero.
  /// 2. Makes the value `low`, with `hi` set to zero.
  ///
  /// Constructor (2) is not `explicit`, so a `u64` converts to a `u128` wherever one is expected. To set the high 64 bits as well, use [`from_halves`](from_halves.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `low` | The value, which becomes the low 64 bits. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 zero;
  /// OAT_ASSERT(zero.lo == 0 && zero.hi == 0);
  ///
  /// u128 n = 42;
  /// OAT_ASSERT(n.lo == 42 && n.hi == 0);
  ///
  /// u128 sum = n + 8;                 // 8 converts to a u128
  /// OAT_ASSERT(sum == u128{50});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`from_halves`](from_halves.md) | Makes a value from both halves. |
  /// | [`operator u64`](operator_u64.md) | Reads the low 64 bits back. |
  constexpr u128() = default;
  constexpr u128(u64 low) : lo(low) {}
  /// @page u128/from_halves
  /// Makes the [`u128`](../u128.md) whose top 64 bits are `high` and whose bottom 64 bits are `low`. The value is `high` × 2<sup>64</sup> + `low`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `high` | The high 64 bits, stored in `hi`. |
  /// | `low` | The low 64 bits, stored in `lo`. |
  ///
  /// ## Return value
  ///
  /// The value with those two halves.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 two_64 = u128::from_halves(1, 0);
  /// OAT_ASSERT(two_64 == u128{1} << 64);
  /// OAT_ASSERT(two_64.hi == 1 && two_64.lo == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](u128.md) | Makes a value from a `u64`. |
  /// | [`U128_MAX`](../U128_MAX.md) | Is `from_halves` with every bit of both halves set. |
  static constexpr u128 from_halves(u64 high, u64 low) {
    u128 v;
    v.lo = low;
    v.hi = high;
    return v;
  }
#if OAT_INT128_NATIVE
  /// @page u128/from_native
  /// Makes the [`u128`](../u128.md) with the value of a compiler `unsigned __int128`. `detail::native_u128` is that compiler type.
  ///
  /// The function is declared only when [`OAT_INT128_NATIVE`](../OAT_INT128_NATIVE.md) is 1. Code that calls it must sit inside `#if OAT_INT128_NATIVE`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. |
  ///
  /// ## Return value
  ///
  /// The same value as a `u128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// #if OAT_INT128_NATIVE
  /// unsigned __int128 wide = static_cast<unsigned __int128>(3) << 64;
  /// u128 v = u128::from_native(wide);
  /// OAT_ASSERT(v == u128::from_halves(3, 0));
  /// OAT_ASSERT(v.native() == wide);
  /// #endif
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`native`](native.md) | Converts the other way. |
  /// | [`i128::from_native`](../i128/from_native.md) | Does the same for the signed type. |
  static constexpr u128 from_native(detail::native_u128 v) {
    return from_halves(static_cast<u64>(v >> 64), static_cast<u64>(v));
  }
  /// @page u128/native
  /// Returns the value as a compiler `unsigned __int128`. `detail::native_u128` is that compiler type.
  ///
  /// The function is declared only when [`OAT_INT128_NATIVE`](../OAT_INT128_NATIVE.md) is 1. Code that calls it must sit inside `#if OAT_INT128_NATIVE`.
  ///
  /// ## Return value
  ///
  /// The value, with `hi` as its top 64 bits and `lo` as its bottom 64 bits.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// #if OAT_INT128_NATIVE
  /// u128 v = u128::from_halves(1, 5);
  /// unsigned __int128 wide = v.native();
  /// OAT_ASSERT(static_cast<u64>(wide >> 64) == 1 && static_cast<u64>(wide) == 5);
  /// #endif
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`from_native`](from_native.md) | Converts the other way. |
  /// | [`i128::native`](../i128/native.md) | Does the same for the signed type. |
  constexpr detail::native_u128 native() const { return (static_cast<detail::native_u128>(hi) << 64) | lo; }
#endif

  /// @page u128/operator_arithmetic  u128::operator+, -, *, /, %
  /// ```cpp nocheck
  /// constexpr u128 operator+(const u128& o) const;   // (1)
  /// constexpr u128 operator-(const u128& o) const;   // (2)
  /// constexpr u128 operator-() const;                // (3)
  /// constexpr u128 operator*(const u128& o) const;   // (4)
  /// constexpr u128 operator/(const u128& o) const;   // (5)
  /// constexpr u128 operator%(const u128& o) const;   // (6)
  /// ```
  ///
  /// Do unsigned arithmetic modulo 2<sup>128</sup>.
  ///
  /// 1. Returns the sum. It wraps past [`U128_MAX`](../U128_MAX.md) to zero.
  /// 2. Returns the difference. It wraps below zero to `U128_MAX`.
  /// 3. Returns zero minus the value, wrapped.
  /// 4. Returns the low 128 bits of the product.
  /// 5. Returns the quotient, rounded down.
  /// 6. Returns the remainder.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. A `u64` converts to a `u128` here. |
  ///
  /// ## Return value
  ///
  /// The result of the operation, as a `u128`.
  ///
  /// ## Preconditions
  ///
  /// (5) and (6) assert that `o` is not zero. In a build without asserts, a division by zero is undefined.
  ///
  /// ## Notes
  ///
  /// (5) and (6) call [`divide`](divide.md). Where both the quotient and the remainder are needed, call `divide` once instead.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(U128_MAX + 1 == u128{});
  /// OAT_ASSERT(u128{} - 1 == U128_MAX);
  /// OAT_ASSERT(-u128{1} == U128_MAX);
  ///
  /// u128 two_64 = u128{1} << 64;
  /// OAT_ASSERT(two_64 * two_64 == u128{});    // only the low 128 bits are kept
  /// OAT_ASSERT(two_64 / 10 == u128{1844674407370955161});
  /// OAT_ASSERT(two_64 % 10 == u128{6});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`divide`](divide.md) | Returns the quotient and the remainder together. |
  /// | [`operator+=`](operator_assign.md) | Stores the result in the value on the left. |
  /// | [`i128::operator+`](../i128/operator_arithmetic.md) | Does signed arithmetic. |
  /// @page u128/operator_assign  u128::operator+=, -=, *=, /=, %=, &=, |=, ^=, <<=, >>=
  /// ```cpp nocheck
  /// constexpr u128& operator+=(const u128& o);
  /// constexpr u128& operator-=(const u128& o);
  /// constexpr u128& operator*=(const u128& o);
  /// constexpr u128& operator/=(const u128& o);
  /// constexpr u128& operator%=(const u128& o);
  /// constexpr u128& operator&=(const u128& o);
  /// constexpr u128& operator|=(const u128& o);
  /// constexpr u128& operator^=(const u128& o);
  /// constexpr u128& operator<<=(u32 n);
  /// constexpr u128& operator>>=(u32 n);
  /// ```
  ///
  /// Apply the operator to the value and `o` (or `n`), and store the result in the value. Each one does what its [arithmetic](operator_arithmetic.md), [bitwise](operator_bitwise.md) or [shift](operator_shift.md) operator does, including the wrapping.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. A `u64` converts to a `u128` here. |
  /// | `n` | The number of bits to shift by, from 0 to 127. |
  ///
  /// ## Return value
  ///
  /// A reference to the value, after the change.
  ///
  /// ## Preconditions
  ///
  /// `/=` and `%=` assert that `o` is not zero. `<<=` and `>>=` assert that `n < 128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 v = 1;
  /// v <<= 100;
  /// v += 5;
  /// v %= 10;
  /// OAT_ASSERT(v == u128{1});         // 2^100 + 5 ends in 1
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator++`, `--`](operator_inc.md) | Add or subtract one in place. |
  /// | [`i128::operator+=`](../i128/operator_assign.md) | Does the same for the signed type. |
  /// @page u128/operator_bitwise  u128::operator~, &, |, ^
  /// ```cpp nocheck
  /// constexpr u128 operator~() const;                // (1)
  /// constexpr u128 operator&(const u128& o) const;   // (2)
  /// constexpr u128 operator|(const u128& o) const;   // (3)
  /// constexpr u128 operator^(const u128& o) const;   // (4)
  /// ```
  ///
  /// Work on the 128 bits one at a time.
  ///
  /// 1. Returns the value with every bit flipped.
  /// 2. Returns the bits set in both values.
  /// 3. Returns the bits set in either value.
  /// 4. Returns the bits set in exactly one of the values.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. A `u64` converts to a `u128` here. |
  ///
  /// ## Return value
  ///
  /// The result of the operation, as a `u128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(~u128{} == U128_MAX);
  ///
  /// u128 v = u128::from_halves(0xf0, 0x0f);
  /// OAT_ASSERT((v & 0xff) == u128{0x0f});
  /// OAT_ASSERT((v | 0xf0) == u128::from_halves(0xf0, 0xff));
  /// OAT_ASSERT((v ^ v) == u128{});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator<<`, `>>`](operator_shift.md) | Move the bits. |
  /// | [`operator&=`](operator_assign.md) | Stores the result in the value on the left. |
  /// @page u128/operator_inc  u128::operator++, --
  /// ```cpp nocheck
  /// constexpr u128& operator++();   // (1)
  /// constexpr u128& operator--();   // (2)
  /// ```
  ///
  /// 1. Adds one to the value. One added to [`U128_MAX`](../U128_MAX.md) wraps to zero.
  /// 2. Subtracts one from the value. One subtracted from zero wraps to `U128_MAX`.
  ///
  /// Only the prefix forms exist: `++v` compiles, and `v++` does not.
  ///
  /// ## Return value
  ///
  /// A reference to the value, after the change.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 v = ~u64{0};
  /// ++v;
  /// OAT_ASSERT(v == u128::from_halves(1, 0));   // the carry reaches the high half
  /// --v;
  /// OAT_ASSERT(v == u128{~u64{0}});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator+=`, `-=`](operator_assign.md) | Add or subtract any amount in place. |
  /// @page u128/operator_shift  u128::operator<<, >>
  /// ```cpp nocheck
  /// constexpr u128 operator<<(u32 n) const;   // (1)
  /// constexpr u128 operator>>(u32 n) const;   // (2)
  /// ```
  ///
  /// Move the bits by `n` places.
  ///
  /// 1. Returns the value shifted left by `n` bits. Bits shifted past the top are lost, and zeros fill the bottom.
  /// 2. Returns the value shifted right by `n` bits. Bits shifted past the bottom are lost, and zeros fill the top.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The number of bits to shift by, from 0 to 127. |
  ///
  /// ## Return value
  ///
  /// The shifted value.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `n < 128`. In a build without asserts, a larger shift is undefined, as it is for the built-in types.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 top = u128{1} << 127;
  /// OAT_ASSERT(top.hi == u64{1} << 63 && top.lo == 0);
  /// OAT_ASSERT((top >> 127) == u128{1});
  /// OAT_ASSERT((top << 1) == u128{});           // the bit falls off the top
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`i128::operator>>`](../i128/operator_shift.md) | Copies the sign bit into the top instead of zeros. |
  /// | [`operator<<=`](operator_assign.md) | Shifts the value in place. |
  /// @page u128/operator_u64  u128::operator u64
  /// Returns the low 64 bits, `lo`. The high 64 bits are dropped, so the result equals the value only when the value is below 2<sup>64</sup>. The conversion is `explicit`: write `static_cast<u64>(v)` or `u64(v)`.
  ///
  /// ## Return value
  ///
  /// `lo`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 small = 1000;
  /// OAT_ASSERT(static_cast<u64>(small) == 1000);
  ///
  /// u128 big = u128::from_halves(7, 9);
  /// OAT_ASSERT(static_cast<u64>(big) == 9);   // the high half is dropped
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](u128.md) | Converts a `u64` to a `u128`. |
  /// | [`operator bool`](operator_bool.md) | Tests the whole value for zero. |
  /// @page u128/operators  u128::operator==, !=, <, >, <=, >=
  /// ```cpp nocheck
  /// constexpr bool operator==(const u128& o) const;
  /// constexpr bool operator!=(const u128& o) const;
  /// constexpr bool operator<(const u128& o) const;
  /// constexpr bool operator>(const u128& o) const;
  /// constexpr bool operator<=(const u128& o) const;
  /// constexpr bool operator>=(const u128& o) const;
  /// ```
  ///
  /// Compare two values as unsigned 128-bit numbers. The high halves decide the order, and the low halves decide it when the high halves are equal.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value to compare with. A `u64` converts to a `u128` here. |
  ///
  /// ## Return value
  ///
  /// `true` if the comparison holds.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 a = u128::from_halves(1, 0);
  /// u128 b = ~u64{0};
  /// OAT_ASSERT(b < a && a != b);
  /// OAT_ASSERT(a >= b + 1 && a <= b + 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`i128::operator<`](../i128/operators.md) | Compares signed values. |
  /// | [`operator bool`](operator_bool.md) | Tests for zero. |
  explicit constexpr operator u64() const { return lo; }
  /// @page u128/operator_bool  u128::operator bool
  /// Tests whether the value is not zero. Both halves are tested. The conversion is `explicit`, so it applies in an `if`, a `while`, after `!` and in `&&` or `||`, and not in an assignment to a `bool`.
  ///
  /// ## Return value
  ///
  /// `true` if any bit is set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 high_only = u128::from_halves(1, 0);
  /// OAT_ASSERT(high_only);
  /// OAT_ASSERT(!u128{});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator==`](operators.md) | Compares with any value. |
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

  /// @page u128/divide
  /// Divides `n` by `d` and returns the quotient, rounded down. The remainder is stored in `*remainder`. One call gives both results, where `/` and `%` would each divide once.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The dividend. |
  /// | `d` | The divisor. |
  /// | `remainder` | Receives `n % d`. It must not be null, which the function does not check. It may point to `n` or to `d`: the function writes the remainder last. |
  ///
  /// ## Return value
  ///
  /// `n / d`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `d` is not zero. In a build without asserts, a division by zero is undefined.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 big = u128{1} << 100;
  /// u128 rest;
  /// u128 q = u128::divide(big, 10, &rest);
  /// OAT_ASSERT(q * 10 + rest == big);
  /// OAT_ASSERT(rest == u128{6});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator/`, `%`](operator_arithmetic.md) | Return the quotient or the remainder alone. |
  /// | [`i128::divide`](../i128/divide.md) | Divides signed values. |
  static constexpr u128 divide(const u128& n, const u128& d, u128* remainder) {
    OAT_ASSERT((d.lo | d.hi) != 0);
#if OAT_INT128_NATIVE
    u128 q = from_native(n.native() / d.native());
    *remainder = from_native(n.native() % d.native()); // last: it may point at n or d
    return q;
#else
    if ((d.lo | d.hi) == 0) return u128();
    if (d.hi == 0) {
      // The high half first, then its remainder with the low half.
      u64 r = n.hi % d.lo;
      u64 q_low = detail::div_128_by_64(r, n.lo, d.lo, &r);
      u128 q = from_halves(n.hi / d.lo, q_low);
      *remainder = u128(r);
      return q;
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

/// @page i128
/// An `i128` holds a signed 128-bit value in two's complement, with the same layout as [`u128`](u128.md). Its operators work on the same bits as those of `u128`, except for comparison, right shift and division, which read the top bit as the sign. An `i128` is 16 bytes in size, aligned to 16 bytes and trivially copyable. Every member function is `constexpr`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 lo` | The low 64 bits. It starts at zero. |
/// | `u64 hi` | The high 64 bits, including the sign bit. It starts at zero. |
///
/// ## Member functions
///
/// ### Making a value
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](i128/i128.md) | Makes zero, the value of an `i64`, or the value whose bits are a `u128`. |
/// | [`from_native`](i128/from_native.md) | Makes a value from a compiler `__int128`. |
///
/// ### Reading the value
///
/// | Name | Description |
/// | --- | --- |
/// | [`bits`](i128/bits.md) | Returns the same 128 bits as a `u128`. |
/// | [`is_negative`](i128/is_negative.md) | Tests whether the sign bit is set. |
/// | [`magnitude`](i128/magnitude.md) | Returns the distance from zero as a `u128`. |
/// | [`native`](i128/native.md) | Returns the value as a compiler `__int128`. |
/// | [`operator i64`](i128/operator_i64.md) | Returns the low 64 bits as a signed number. |
/// | [`operator u128`](i128/operator_u128.md) | Returns the same 128 bits as a `u128`. |
/// | [`operator bool`](i128/operator_bool.md) | Tests whether the value is not zero. |
///
/// ### Operators
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`, `!=`, `<`, `>`, `<=`, `>=`](i128/operators.md) | Compare two values as signed numbers. |
/// | [`operator+`, `-`, `*`, `/`, `%`](i128/operator_arithmetic.md) | Add, subtract, negate, multiply, divide and take the remainder. |
/// | [`divide`](i128/divide.md) | Returns the quotient and stores the remainder in one call. |
/// | [`operator~`, `&`, `\|`, `^`](i128/operator_bitwise.md) | Flip, and, or and exclusive-or the bits. |
/// | [`operator<<`, `>>`](i128/operator_shift.md) | Shift the bits left, or right with the sign copied in. |
/// | [`operator+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `\|=`, `^=`, `<<=`, `>>=`](i128/operator_assign.md) | Apply an operator and store the result. |
/// | [`operator++`, `--`](i128/operator_inc.md) | Add or subtract one. |
///
/// ## Notes
///
/// Adding, subtracting, multiplying and negating wrap in two's complement. Dividing by zero, dividing `I128_MIN` by -1 and shifting by 128 or more are asserts, and undefined in a build without asserts.
///
/// The constructor from `i64` is implicit, so an `i64` or an `int` can be passed wherever an `i128` is expected, as in `x / 2`. The constructor from `u128` is explicit.
///
/// [`print`](../str.md) takes an `i128` for `%d`, `%i`, `%u`, `%x`, `%X`, `%o` and `%b`, and `parse_int<i128>` in [`oat/str.h`](../str.md) reads one from text.
///
/// ## Example
///
/// ```cpp
/// i128 debt = -i128(I128_MAX);
/// OAT_ASSERT(debt.is_negative() && debt.magnitude() == I128_MAX.bits());
///
/// OAT_ASSERT(i128(-7) / 2 == i128(-3));
/// OAT_ASSERT(i128(-7) % 2 == i128(-1));
/// print("%d\n", I128_MIN);          // -170141183460469231731687303715884105728
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u128`](u128.md) | The unsigned type with the same layout. |
/// | [`I128_MIN`](I128_MIN.md), [`I128_MAX`](I128_MAX.md) | The limits of an `i128`. |
struct alignas(16) i128 {
  u64 lo = 0;
  u64 hi = 0;

  /// @page i128/i128
  /// ```cpp nocheck
  /// constexpr i128() = default;                 // (1)
  /// constexpr i128(i64 v);                      // (2)
  /// explicit constexpr i128(const u128& v);     // (3)
  /// ```
  ///
  /// Makes an [`i128`](../i128.md).
  ///
  /// 1. Makes zero.
  /// 2. Makes the value `v`. The sign of `v` is extended into `hi`, so a negative `v` gives a negative `i128`.
  /// 3. Makes the value whose 128 bits are the bits of `v`, read as signed. A `v` with its top bit set gives a negative value.
  ///
  /// Constructor (2) is not `explicit`, so an `i64` or an `int` converts to an `i128` wherever one is expected. Constructor (3) is `explicit`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value, or the bits, to copy. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// i128 minus_one = -1;
  /// OAT_ASSERT(minus_one.lo == ~u64{0} && minus_one.hi == ~u64{0});
  ///
  /// i128 same{U128_MAX};              // every bit set, read as signed
  /// OAT_ASSERT(same == minus_one);
  ///
  /// i128 big{u128{1} << 100};
  /// OAT_ASSERT(big > i128(0));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`bits`](bits.md) | Reads the bits back as a `u128`. |
  /// | [`from_native`](from_native.md) | Makes a value from a compiler `__int128`. |
  constexpr i128() = default;
  constexpr i128(i64 v) : lo(static_cast<u64>(v)), hi(v < 0 ? ~u64{0} : 0) {}
  // The same bits, read as signed.
  explicit constexpr i128(const u128& v) : lo(v.lo), hi(v.hi) {}
  /// @page i128/bits
  /// Returns the same 128 bits as a [`u128`](../u128.md). A negative value gives a `u128` of 2<sup>128</sup> plus the value. Nothing is changed but the type.
  ///
  /// ## Return value
  ///
  /// A `u128` with the same `lo` and `hi`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(i128(-1).bits() == U128_MAX);
  /// OAT_ASSERT(I128_MIN.bits() == u128{1} << 127);
  /// OAT_ASSERT(i128(i128(-9).bits()) == i128(-9));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](i128.md) | Reads a `u128`'s bits as signed. |
  /// | [`magnitude`](magnitude.md) | Returns the distance from zero instead of the bits. |
  /// | [`operator u128`](operator_u128.md) | Does the same as an explicit conversion. |
  constexpr u128 bits() const { return u128::from_halves(hi, lo); }
#if OAT_INT128_NATIVE
  /// @page i128/from_native
  /// Makes the [`i128`](../i128.md) with the value of a compiler `__int128`. `detail::native_i128` is that compiler type.
  ///
  /// The function is declared only when [`OAT_INT128_NATIVE`](../OAT_INT128_NATIVE.md) is 1. Code that calls it must sit inside `#if OAT_INT128_NATIVE`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. |
  ///
  /// ## Return value
  ///
  /// The same value as an `i128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// #if OAT_INT128_NATIVE
  /// __int128 wide = -5;
  /// i128 v = i128::from_native(wide);
  /// OAT_ASSERT(v == i128(-5));
  /// OAT_ASSERT(v.native() == wide);
  /// #endif
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`native`](native.md) | Converts the other way. |
  /// | [`u128::from_native`](../u128/from_native.md) | Does the same for the unsigned type. |
  static constexpr i128 from_native(detail::native_i128 v) {
    return i128(u128::from_native(static_cast<detail::native_u128>(v)));
  }
  /// @page i128/native
  /// Returns the value as a compiler `__int128`. `detail::native_i128` is that compiler type.
  ///
  /// The function is declared only when [`OAT_INT128_NATIVE`](../OAT_INT128_NATIVE.md) is 1. Code that calls it must sit inside `#if OAT_INT128_NATIVE`.
  ///
  /// ## Return value
  ///
  /// The value, with the same 128 bits.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// #if OAT_INT128_NATIVE
  /// __int128 wide = i128(-7).native();
  /// OAT_ASSERT(wide < 0 && static_cast<i64>(wide) == -7);
  /// #endif
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`from_native`](from_native.md) | Converts the other way. |
  /// | [`u128::native`](../u128/native.md) | Does the same for the unsigned type. |
  constexpr detail::native_i128 native() const { return static_cast<detail::native_i128>(bits().native()); }
#endif

  /// @page i128/is_negative
  /// Tests whether the value is below zero, by reading the top bit of `hi`.
  ///
  /// ## Return value
  ///
  /// `true` if the sign bit is set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(i128(-1).is_negative());
  /// OAT_ASSERT(I128_MIN.is_negative());
  /// OAT_ASSERT(!i128(0).is_negative() && !I128_MAX.is_negative());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`magnitude`](magnitude.md) | Returns the value without its sign. |
  constexpr bool is_negative() const { return (hi >> 63) != 0; }
  /// @page i128/magnitude
  /// Returns the distance of the value from zero, as a [`u128`](../u128.md). The result is a `u128` so that the magnitude of [`I128_MIN`](../I128_MIN.md), which is 2<sup>127</sup> and does not fit an `i128`, is exact.
  ///
  /// ## Return value
  ///
  /// The value if it is zero or more, and minus the value if it is negative.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(i128(-42).magnitude() == u128{42});
  /// OAT_ASSERT(i128(42).magnitude() == u128{42});
  /// OAT_ASSERT(I128_MIN.magnitude() == u128{1} << 127);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_negative`](is_negative.md) | Returns the sign that `magnitude` drops. |
  /// | [`bits`](bits.md) | Returns the bits without changing them. |
  constexpr u128 magnitude() const { return is_negative() ? -bits() : bits(); }

  /// @page i128/operator_arithmetic  i128::operator+, -, *, /, %
  /// ```cpp nocheck
  /// constexpr i128 operator+(const i128& o) const;   // (1)
  /// constexpr i128 operator-(const i128& o) const;   // (2)
  /// constexpr i128 operator-() const;                // (3)
  /// constexpr i128 operator*(const i128& o) const;   // (4)
  /// constexpr i128 operator/(const i128& o) const;   // (5)
  /// constexpr i128 operator%(const i128& o) const;   // (6)
  /// ```
  ///
  /// Do signed arithmetic in two's complement.
  ///
  /// 1. Returns the sum. It wraps past [`I128_MAX`](../I128_MAX.md) to [`I128_MIN`](../I128_MIN.md).
  /// 2. Returns the difference. It wraps below `I128_MIN` to `I128_MAX`.
  /// 3. Returns the value with its sign changed. The negation of `I128_MIN` wraps to `I128_MIN`.
  /// 4. Returns the low 128 bits of the product.
  /// 5. Returns the quotient, rounded toward zero.
  /// 6. Returns the remainder, which has the sign of the value on the left.
  ///
  /// (1) to (4) work on the same bits as the [`u128`](../u128/operator_arithmetic.md) operators.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. An `i64` or an `int` converts to an `i128` here. |
  ///
  /// ## Return value
  ///
  /// The result of the operation, as an `i128`.
  ///
  /// ## Preconditions
  ///
  /// (5) and (6) assert that `o` is not zero, and that the value is not `I128_MIN` while `o` is -1. In a build without asserts, both cases are undefined.
  ///
  /// ## Notes
  ///
  /// (5) and (6) call [`divide`](divide.md). Where both the quotient and the remainder are needed, call `divide` once instead.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(I128_MAX + 1 == I128_MIN);
  /// OAT_ASSERT(-I128_MIN == I128_MIN);
  /// OAT_ASSERT(i128(-6) * 7 == i128(-42));
  ///
  /// OAT_ASSERT(i128(-7) / 2 == i128(-3));
  /// OAT_ASSERT(i128(-7) % 2 == i128(-1));
  /// OAT_ASSERT(i128(7) % -2 == i128(1));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`divide`](divide.md) | Returns the quotient and the remainder together. |
  /// | [`operator+=`](operator_assign.md) | Stores the result in the value on the left. |
  /// | [`u128::operator+`](../u128/operator_arithmetic.md) | Does unsigned arithmetic. |
  /// @page i128/operator_assign  i128::operator+=, -=, *=, /=, %=, &=, |=, ^=, <<=, >>=
  /// ```cpp nocheck
  /// constexpr i128& operator+=(const i128& o);
  /// constexpr i128& operator-=(const i128& o);
  /// constexpr i128& operator*=(const i128& o);
  /// constexpr i128& operator/=(const i128& o);
  /// constexpr i128& operator%=(const i128& o);
  /// constexpr i128& operator&=(const i128& o);
  /// constexpr i128& operator|=(const i128& o);
  /// constexpr i128& operator^=(const i128& o);
  /// constexpr i128& operator<<=(u32 n);
  /// constexpr i128& operator>>=(u32 n);
  /// ```
  ///
  /// Apply the operator to the value and `o` (or `n`), and store the result in the value. Each one does what its [arithmetic](operator_arithmetic.md), [bitwise](operator_bitwise.md) or [shift](operator_shift.md) operator does, including the wrapping and the copying of the sign bit on a right shift.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. An `i64` or an `int` converts to an `i128` here. |
  /// | `n` | The number of bits to shift by, from 0 to 127. |
  ///
  /// ## Return value
  ///
  /// A reference to the value, after the change.
  ///
  /// ## Preconditions
  ///
  /// `/=` and `%=` assert that `o` is not zero, and that the value is not [`I128_MIN`](../I128_MIN.md) while `o` is -1. `<<=` and `>>=` assert that `n < 128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// i128 v = -100;
  /// v *= 3;
  /// v /= 7;
  /// OAT_ASSERT(v == i128(-42));
  /// v >>= 1;
  /// OAT_ASSERT(v == i128(-21));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator++`, `--`](operator_inc.md) | Add or subtract one in place. |
  /// | [`u128::operator+=`](../u128/operator_assign.md) | Does the same for the unsigned type. |
  /// @page i128/operator_bitwise  i128::operator~, &, |, ^
  /// ```cpp nocheck
  /// constexpr i128 operator~() const;                // (1)
  /// constexpr i128 operator&(const i128& o) const;   // (2)
  /// constexpr i128 operator|(const i128& o) const;   // (3)
  /// constexpr i128 operator^(const i128& o) const;   // (4)
  /// ```
  ///
  /// Work on the 128 bits one at a time, sign bit included.
  ///
  /// 1. Returns the value with every bit flipped, which is minus the value minus one.
  /// 2. Returns the bits set in both values.
  /// 3. Returns the bits set in either value.
  /// 4. Returns the bits set in exactly one of the values.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value on the right. An `i64` or an `int` converts to an `i128` here. |
  ///
  /// ## Return value
  ///
  /// The result of the operation, as an `i128`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(~i128(0) == i128(-1));
  /// OAT_ASSERT(~I128_MAX == I128_MIN);
  /// OAT_ASSERT((i128(-1) & 0xff) == i128(0xff));
  /// OAT_ASSERT((i128(-8) | 7) == i128(-1));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator<<`, `>>`](operator_shift.md) | Move the bits. |
  /// | [`u128::operator&`](../u128/operator_bitwise.md) | Does the same for the unsigned type. |
  /// @page i128/operator_i64  i128::operator i64
  /// Returns the low 64 bits, `lo`, read as a signed number. The high 64 bits are dropped, so the result equals the value only when the value fits an `i64`. The conversion is `explicit`: write `static_cast<i64>(v)` or `i64(v)`.
  ///
  /// ## Return value
  ///
  /// `lo` as an `i64`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(static_cast<i64>(i128(-300)) == -300);
  ///
  /// i128 big{u128{1} << 64};
  /// OAT_ASSERT(static_cast<i64>(big) == 0);   // the high half is dropped
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [(constructor)](i128.md) | Converts an `i64` to an `i128`. |
  /// | [`operator u128`](operator_u128.md) | Keeps all 128 bits. |
  /// @page i128/operator_inc  i128::operator++, --
  /// ```cpp nocheck
  /// constexpr i128& operator++();   // (1)
  /// constexpr i128& operator--();   // (2)
  /// ```
  ///
  /// 1. Adds one to the value. One added to [`I128_MAX`](../I128_MAX.md) wraps to [`I128_MIN`](../I128_MIN.md).
  /// 2. Subtracts one from the value. One subtracted from `I128_MIN` wraps to `I128_MAX`.
  ///
  /// Only the prefix forms exist: `++v` compiles, and `v++` does not.
  ///
  /// ## Return value
  ///
  /// A reference to the value, after the change.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// i128 v = -1;
  /// ++v;
  /// OAT_ASSERT(v == i128(0));
  /// --v;
  /// --v;
  /// OAT_ASSERT(v == i128(-2));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator+=`, `-=`](operator_assign.md) | Add or subtract any amount in place. |
  /// @page i128/operator_shift  i128::operator<<, >>
  /// ```cpp nocheck
  /// constexpr i128 operator<<(u32 n) const;   // (1)
  /// constexpr i128 operator>>(u32 n) const;   // (2)
  /// ```
  ///
  /// Move the bits by `n` places.
  ///
  /// 1. Returns the bits shifted left by `n`. Bits shifted past the top are lost, and zeros fill the bottom. The sign bit can change.
  /// 2. Returns the bits shifted right by `n`. Bits shifted past the bottom are lost, and copies of the sign bit fill the top, so a negative value stays negative.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The number of bits to shift by, from 0 to 127. |
  ///
  /// ## Return value
  ///
  /// The shifted value.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `n < 128`. In a build without asserts, a larger shift is undefined, as it is for the built-in types.
  ///
  /// ## Notes
  ///
  /// A right shift of a negative value rounds toward minus infinity, so `i128(-7) >> 1` is -4, while `i128(-7) / 2` is -3.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT((i128(-7) >> 1) == i128(-4));
  /// OAT_ASSERT((I128_MIN >> 127) == i128(-1));
  /// OAT_ASSERT((i128(1) << 127) == I128_MIN);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`u128::operator>>`](../u128/operator_shift.md) | Fills the top with zeros instead. |
  /// | [`operator<<=`](operator_assign.md) | Shifts the value in place. |
  /// @page i128/operators  i128::operator==, !=, <, >, <=, >=
  /// ```cpp nocheck
  /// constexpr bool operator==(const i128& o) const;
  /// constexpr bool operator!=(const i128& o) const;
  /// constexpr bool operator<(const i128& o) const;
  /// constexpr bool operator>(const i128& o) const;
  /// constexpr bool operator<=(const i128& o) const;
  /// constexpr bool operator>=(const i128& o) const;
  /// ```
  ///
  /// Compare two values as signed 128-bit numbers. Every negative value is less than every value that is zero or more.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `o` | The value to compare with. An `i64` or an `int` converts to an `i128` here. |
  ///
  /// ## Return value
  ///
  /// `true` if the comparison holds.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(i128(-1) < 0);
  /// OAT_ASSERT(I128_MIN < I128_MAX);
  /// OAT_ASSERT(i128(-1).bits() > I128_MAX.bits());   // as unsigned, the order flips
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`u128::operator<`](../u128/operators.md) | Compares unsigned values. |
  /// | [`is_negative`](is_negative.md) | Compares with zero. |
  explicit constexpr operator i64() const { return static_cast<i64>(lo); }
  /// @page i128/operator_u128  i128::operator u128
  /// Returns the same 128 bits as a [`u128`](../u128.md), as [`bits`](bits.md) does. The conversion is `explicit`: write `static_cast<u128>(v)` or `u128(v)`.
  ///
  /// ## Return value
  ///
  /// `bits()`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u128 all = static_cast<u128>(i128(-1));
  /// OAT_ASSERT(all == U128_MAX);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`bits`](bits.md) | Does the same as a named function. |
  /// | [(constructor)](i128.md) | Converts a `u128` to an `i128`. |
  explicit constexpr operator u128() const { return bits(); }
  /// @page i128/operator_bool  i128::operator bool
  /// Tests whether the value is not zero. Both halves are tested. The conversion is `explicit`, so it applies in an `if`, a `while`, after `!` and in `&&` or `||`, and not in an assignment to a `bool`.
  ///
  /// ## Return value
  ///
  /// `true` if any bit is set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(i128(-1));
  /// OAT_ASSERT(!i128{});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_negative`](is_negative.md) | Tests the sign. |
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

  /// @page i128/divide
  /// Divides `n` by `d` and returns the quotient, rounded toward zero. The remainder is stored in `*remainder` and has the sign of `n`, as for the built-in integer types. One call gives both results, where `/` and `%` would each divide once.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The dividend. |
  /// | `d` | The divisor. |
  /// | `remainder` | Receives `n % d`. It must not be null, which the function does not check. It may point to `n` or to `d`: the function writes the remainder last. |
  ///
  /// ## Return value
  ///
  /// `n / d`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `d` is not zero. Asserts that `n` is not [`I128_MIN`](../I128_MIN.md) while `d` is -1, because that quotient does not fit an `i128`. In a build without asserts, both cases are undefined.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// i128 rest;
  /// i128 q = i128::divide(-17, 5, &rest);
  /// OAT_ASSERT(q == i128(-3) && rest == i128(-2));
  /// OAT_ASSERT(q * 5 + rest == i128(-17));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`operator/`, `%`](operator_arithmetic.md) | Return the quotient or the remainder alone. |
  /// | [`u128::divide`](../u128/divide.md) | Divides unsigned values. |
  static constexpr i128 divide(const i128& n, const i128& d, i128* remainder) {
    OAT_ASSERT((d.lo | d.hi) != 0);
    // The most negative value divided by -1 does not fit.
    OAT_ASSERT(!(n.hi == u64{1} << 63 && n.lo == 0 && (d.lo & d.hi) == ~u64{0}));
#if OAT_INT128_NATIVE
    i128 q = from_native(n.native() / d.native());
    *remainder = from_native(n.native() % d.native()); // last: it may point at n or d
    return q;
#else
    u128 r;
    u128 q = u128::divide(n.magnitude(), d.magnitude(), &r);
    bool negative = n.is_negative(), flip = n.is_negative() != d.is_negative();
    *remainder = i128(negative ? -r : r);
    return i128(flip ? -q : q);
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
  constexpr i128& operator&=(const i128& o) { return *this = *this & o; }
  constexpr i128& operator|=(const i128& o) { return *this = *this | o; }
  constexpr i128& operator^=(const i128& o) { return *this = *this ^ o; }
  constexpr i128& operator<<=(u32 n) { return *this = *this << n; }
  constexpr i128& operator>>=(u32 n) { return *this = *this >> n; }
  constexpr i128& operator++() { return *this += i128(1); }
  constexpr i128& operator--() { return *this -= i128(1); }
};

/// @page U128_MAX
/// The largest [`u128`](u128.md), 2<sup>128</sup> - 1, with every bit set. In decimal it is 340282366920938463463374607431768211455.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(U128_MAX == ~u128{});
/// OAT_ASSERT(U128_MAX + 1 == u128{});       // one more wraps to zero
/// print("%x\n", U128_MAX);          // ffffffffffffffffffffffffffffffff
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`I128_MAX`](I128_MAX.md) | The largest `i128`. |
/// | [`u128::operator+`](u128/operator_arithmetic.md) | Wraps past this value to zero. |
inline constexpr u128 U128_MAX = u128::from_halves(~u64{0}, ~u64{0});
/// @page I128_MAX
/// The largest [`i128`](i128.md), 2<sup>127</sup> - 1. Every bit is set except the sign bit. In decimal it is 170141183460469231731687303715884105727.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(!I128_MAX.is_negative());
/// OAT_ASSERT(I128_MAX + 1 == I128_MIN);     // one more wraps to the most negative value
/// OAT_ASSERT(-I128_MAX == I128_MIN + 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`I128_MIN`](I128_MIN.md) | The most negative `i128`. |
/// | [`U128_MAX`](U128_MAX.md) | The largest `u128`. |
inline constexpr i128 I128_MAX = i128(u128::from_halves(~u64{0} >> 1, ~u64{0}));
/// @page I128_MIN
/// The most negative [`i128`](i128.md), -2<sup>127</sup>. Only the sign bit is set. In decimal it is -170141183460469231731687303715884105728.
///
/// ## Notes
///
/// `I128_MIN` has no positive counterpart in an `i128`. Its negation wraps to `I128_MIN`, and dividing it by -1 asserts. [`magnitude`](i128/magnitude.md) returns its distance from zero exactly, as a `u128`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(I128_MIN.is_negative());
/// OAT_ASSERT(-I128_MIN == I128_MIN);
/// OAT_ASSERT(I128_MIN.magnitude() == I128_MAX.bits() + 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`I128_MAX`](I128_MAX.md) | The largest `i128`. |
/// | [`i128::divide`](i128/divide.md) | Asserts when this value is divided by -1. |
inline constexpr i128 I128_MIN = i128(u128::from_halves(u64{1} << 63, 0));

} // namespace oat
