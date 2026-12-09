// oat/base.h - fixed-width types, asserts, the relocation trait, Error and Result.
#pragma once

/// @header
/// `oat/base.h` declares the fixed-width number types, the assert macros, the `Error` codes with `Result`, the names oat gives to a few standard types, and a handful of small utilities. Every other oat header includes it.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/base.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/base.h`](../../include/oat/base.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Errors and asserts](../guide/2-thinking/05-errors-and-asserts.md), [The standard library, as oat spells it](../guide/2-thinking/06-oat-names.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`u8`, `u16`, `u32`, `u64`](base/u8.md) | Unsigned integers of 8, 16, 32 and 64 bits. |
/// | [`i8`, `i16`, `i32`, `i64`](base/i8.md) | Signed integers of 8, 16, 32 and 64 bits. |
/// | [`f32`, `f64`](base/f32.md) | `float` and `double`. |
/// | [`usize`, `isize`](base/usize.md) | Unsigned and signed integers the width of a pointer. |
/// | [`AssertHandler`](base/AssertHandler.md) | The type of the function called when an assert fails. |
///
/// ## Standard library aliases
///
/// oat is built on the standard types in this table and on no others. Each name is an alias, not a wrapper, so an oat name and its standard name are the same type. Project code uses the oat names. The lint that `oat_use(<target> LINT <dir>)` turns on fails the build if a source file in that folder contains `std::` or `.value()`.
///
/// | Name | Description |
/// | --- | --- |
/// | [`Expected`](base/Expected.md) | `std::expected<T, E>`: a value or an error of type `E`. |
/// | [`Result`](base/Result.md) | `Expected<T, Error>`: a value or an `Error`. |
/// | [`Option`](base/Option.md) | `std::optional<T>`: a value or nothing. |
/// | [`none`](base/none.md) | `std::nullopt`: the empty `Option`. |
/// | [`Str`](base/Str.md) | `std::string_view`: a view of characters that someone else owns. |
/// | [`Span`](base/Span.md) | `std::span<T>`: a view of a run of elements that someone else owns. |
/// | [`move`](base/move.md) | `std::move`: casts a value so that it can be moved from. |
/// | [`forward`](base/forward.md) | `std::forward`: passes an argument on with the value category it arrived with. |
/// | [`memcpy`](base/memcpy.md) | `std::memcpy`: copies bytes between two blocks that do not overlap. |
/// | [`memmove`](base/memmove.md) | `std::memmove`: copies bytes between two blocks that may overlap. |
/// | [`memset`](base/memset.md) | `std::memset`: sets every byte of a block to one value. |
/// | [`memcmp`](base/memcmp.md) | `std::memcmp`: compares two blocks byte by byte. |
/// | [`bit_width`](base/bit_width.md) | `std::bit_width`: the number of bits needed to hold an unsigned value. |
///
/// `Atomic<T>`, the name for `std::atomic<T>`, is declared in [`oat/atomic.h`](atomic.md), not in this header.
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`err`](base/err.md) | Makes the error return for any `Result`. |
/// | [`error_name`](base/error_name.md) | Returns the name of an `Error` as text. |
/// | [`set_assert_handler`](base/set_assert_handler.md) | Replaces the function called when an assert fails. |
/// | [`assert_fail`](base/assert_fail.md) | Reports a failed assert and aborts the process. |
/// | [`min`, `max`](base/min.md) | Return the smaller or the larger of two values. |
/// | [`clamp`](base/clamp.md) | Holds a value between two bounds. |
/// | [`swap`](base/swap.md) | Exchanges two values. |
/// | [`array_count`](base/array_count.md) | Returns the number of elements in a C array. |
///
/// ## Macros
///
/// | Name | Description |
/// | --- | --- |
/// | [`OAT_CHECK`](base/OAT_CHECK.md) | Aborts if a condition is false, in every build. |
/// | [`OAT_ASSERT`](base/OAT_ASSERT.md) | Aborts if a condition is false, in debug builds. |
/// | [`OAT_ASSERT_MSG`](base/OAT_ASSERT_MSG.md) | Aborts with a message if a condition is false, in debug builds. |
/// | [`OAT_UNREACHABLE`](base/OAT_UNREACHABLE.md) | Marks a line that the program must never reach. |
/// | [`OAT_TRY`](base/OAT_TRY.md) | Returns the error of a `Result` from the enclosing function, or names its value. |
/// | [`OAT_TRY_VOID`](base/OAT_TRY_VOID.md) | Returns the error of a `Result` from the enclosing function. |
/// | [`OAT_DEFER`](base/OAT_DEFER.md) | Runs a statement when the enclosing scope ends. |
/// | [`OAT_DEBUG`](base/OAT_DEBUG.md) | Turns the debug checks and the heap statistics on or off. |
/// | [`OAT_ASAN`](base/OAT_ASAN.md) | Tells whether the code is compiled with AddressSanitizer. |
/// | [`OAT_NO_UNIQUE_ADDRESS`](base/OAT_NO_UNIQUE_ADDRESS.md) | Lets an empty member take no space, on every compiler. |
/// | [`OAT_PRINTF_LIKE`](base/OAT_PRINTF_LIKE.md) | Asks the compiler to check arguments against a `printf` format. |
/// | [`OAT_IS_TRIVIALLY_DESTRUCTIBLE`](base/OAT_IS_TRIVIALLY_DESTRUCTIBLE.md) | Tests whether destroying a type does nothing. |
/// | [`OAT_CONCAT`](base/OAT_CONCAT.md) | Joins two tokens into one after expanding them. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`U32_MAX`](base/U32_MAX.md) | The largest `u32`. |
/// | [`is_relocatable`](base/is_relocatable.md) | Tells whether a type may be moved with `memcpy`. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`Error`](base/Error.md) | The error codes that a `Result` carries. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/memory.h`](memory.md) | `Allocator`, `heap` and `Arena`. |
/// | [`oat/atomic.h`](atomic.md) | `Atomic<T>`, the name for `std::atomic<T>`. |
/// | [`oat/str.h`](str.md) | `print` and the other functions that work on a `Str`. |
/// | [`oat/array.h`](array.md) | `Array<T>`, whose elements must satisfy `is_relocatable`. |

#include <bit>
#include <cstdint>
#include <cstring>
#include <expected>
#include <new>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

// ---------------------------------------------------------------------------
// Configuration
// ---------------------------------------------------------------------------

/// @page OAT_DEBUG
/// ```cpp nocheck
/// #ifndef OAT_DEBUG
/// #  ifdef NDEBUG
/// #    define OAT_DEBUG 0
/// #  else
/// #    define OAT_DEBUG 1
/// #  endif
/// #endif
/// ```
///
/// Is 1 to turn on [`OAT_ASSERT`](OAT_ASSERT.md), [`OAT_ASSERT_MSG`](OAT_ASSERT_MSG.md), the check in [`OAT_UNREACHABLE`](OAT_UNREACHABLE.md) and the heap statistics, and 0 to turn them off. If you do not define it, it is 0 when `NDEBUG` is defined and 1 otherwise.
///
/// ## Notes
///
/// `OAT_DEBUG` must have the same value in the oat libraries and in the code that includes oat's headers.
///
/// [`heap_stats`](../memory.md) reports counts only when the oat library is built with `OAT_DEBUG` set to 1, and all zeros otherwise. [`OAT_CHECK`](OAT_CHECK.md) does not depend on `OAT_DEBUG`.
///
/// ## Example
///
/// ```cpp
/// #if OAT_DEBUG
/// HeapStats stats = heap_stats();
/// print("%u bytes live\n", stats.live_bytes);
/// #endif
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_ASSERT`](OAT_ASSERT.md) | The check that `OAT_DEBUG` turns on. |
/// | [`OAT_ASAN`](OAT_ASAN.md) | Tells whether AddressSanitizer is on. |
#ifndef OAT_DEBUG
#  ifdef NDEBUG
#    define OAT_DEBUG 0
#  else
#    define OAT_DEBUG 1
#  endif
#endif

#if defined(__SANITIZE_ADDRESS__)
/// @page OAT_ASAN
/// ```cpp nocheck
/// #if defined(__SANITIZE_ADDRESS__)
/// #  define OAT_ASAN 1
/// #elif defined(__has_feature)
/// #  if __has_feature(address_sanitizer)
/// #    define OAT_ASAN 1
/// #  endif
/// #endif
/// #ifndef OAT_ASAN
/// #  define OAT_ASAN 0
/// #endif
/// ```
///
/// Is 1 when the code is compiled with AddressSanitizer and 0 otherwise. oat sets it from `__SANITIZE_ADDRESS__` or from `__has_feature(address_sanitizer)`, whichever the compiler provides.
///
/// ## Notes
///
/// When the oat library is compiled with `OAT_ASAN` set to 1, an `Arena` marks the memory that it has not handed out, so that AddressSanitizer reports a read or write of that memory.
///
/// ## Example
///
/// ```cpp
/// print("AddressSanitizer: %s\n", OAT_ASAN ? "on" : "off");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_DEBUG`](OAT_DEBUG.md) | Turns the debug checks on and off. |
/// | [`oat/memory.h`](../memory.md) | `Arena`, which uses AddressSanitizer when it is on. |
#  define OAT_ASAN 1
#elif defined(__has_feature)
#  if __has_feature(address_sanitizer)
#    define OAT_ASAN 1
#  endif
#endif
#ifndef OAT_ASAN
#  define OAT_ASAN 0
#endif

#if defined(_MSC_VER) && !defined(__clang__)
/// @page OAT_NO_UNIQUE_ADDRESS
/// ```cpp nocheck
/// #if defined(_MSC_VER) && !defined(__clang__)
/// #  define OAT_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
/// #else
/// #  define OAT_NO_UNIQUE_ADDRESS [[no_unique_address]]
/// #endif
/// ```
///
/// Expands to the attribute that lets a member of an empty type take no space in its struct: `[[msvc::no_unique_address]]` on MSVC and `[[no_unique_address]]` on other compilers.
///
/// ## Notes
///
/// `MapEntry` uses the attribute for its value, so that the entries of a `Set`, whose values have an empty type, take no space for the value.
///
/// ## Example
///
/// ```cpp decl
/// struct Empty {};
/// struct Tagged {
///   u32 id;
///   OAT_NO_UNIQUE_ADDRESS Empty tag;
/// };
/// ```
///
/// ```cpp
/// static_assert(sizeof(Tagged) == sizeof(u32));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/map.h`](../map.md) | `Map`, which uses this attribute. |
#  define OAT_NO_UNIQUE_ADDRESS [[msvc::no_unique_address]]
/// @page OAT_PRINTF_LIKE
/// ```cpp nocheck
/// #if defined(_MSC_VER) && !defined(__clang__)
/// #  define OAT_PRINTF_LIKE(fmt_index, args_index)
/// #else
/// #  define OAT_PRINTF_LIKE(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
/// #endif
/// ```
///
/// Asks GCC and Clang to check the arguments of a C variadic function against its `printf` format string. The macro is empty on MSVC.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fmt_index` | The position of the format parameter, counting from 1. |
/// | `args_index` | The position of the `...`, counting from 1. |
///
/// ## Notes
///
/// oat's own [`print`](../str.md) and the other formatting functions check their arguments at compile time without this macro. `OAT_PRINTF_LIKE` is for a function of your own that takes `...` and passes it to a C function.
///
/// ## Example
///
/// ```cpp decl
/// OAT_PRINTF_LIKE(2, 3) void log_to(u32 channel, const char* fmt, ...);
/// ```
///
/// ```cpp
/// // log_to(1, "%d items\n", "ten");   warns: %d expects an int
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/str.h`](../str.md) | `print`, which checks its format at compile time. |
#  define OAT_PRINTF_LIKE(fmt_index, args_index)
/// @page OAT_IS_TRIVIALLY_DESTRUCTIBLE
/// ```cpp nocheck
/// #if defined(_MSC_VER) && !defined(__clang__)
/// #  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
/// #elif defined(__clang__)
/// #  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
/// #else
/// #  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __has_trivial_destructor(T)
/// #endif
/// ```
///
/// Is `true` if destroying a `T` does nothing, and `false` otherwise. The macro uses the compiler's built-in test, so it needs no standard header.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type to test. |
///
/// ## Notes
///
/// oat's containers never run an element's destructor. The `Array` functions that store elements do not compile for a type that fails this test, and the compiler message asks for an explicit `destroy()` function in place of a destructor.
///
/// ## Example
///
/// ```cpp decl
/// struct Point { f32 x, y; };
/// struct Owner { u8* data; ~Owner() {} };
/// ```
///
/// ```cpp
/// static_assert(OAT_IS_TRIVIALLY_DESTRUCTIBLE(Point));
/// static_assert(!OAT_IS_TRIVIALLY_DESTRUCTIBLE(Owner));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`is_relocatable`](is_relocatable.md) | The other test that every container element passes. |
/// | [`Array`](../array/Array.md) | A container that makes this test. |
#  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
#elif defined(__clang__)
#  define OAT_NO_UNIQUE_ADDRESS [[no_unique_address]]
#  define OAT_PRINTF_LIKE(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
#  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __is_trivially_destructible(T)
#else
#  define OAT_NO_UNIQUE_ADDRESS [[no_unique_address]]
#  define OAT_PRINTF_LIKE(fmt_index, args_index) __attribute__((format(printf, fmt_index, args_index)))
#  define OAT_IS_TRIVIALLY_DESTRUCTIBLE(T) __has_trivial_destructor(T)
#endif

#define OAT_CONCAT_(a, b) a##b
/// @page OAT_CONCAT
/// ```cpp nocheck
/// #define OAT_CONCAT_(a, b) a##b
/// #define OAT_CONCAT(a, b) OAT_CONCAT_(a, b)
/// ```
///
/// Joins two tokens into one after expanding any macros in them. `OAT_CONCAT(name_, __LINE__)` on line 12 gives `name_12`. `OAT_CONCAT_` is the helper that does the joining; calling it directly joins the tokens without expanding them first.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a` | The first token. |
/// | `b` | The second token. |
///
/// ## Notes
///
/// [`OAT_TRY`](OAT_TRY.md) and [`OAT_DEFER`](OAT_DEFER.md) use `OAT_CONCAT` with `__LINE__` to give each hidden variable a name of its own.
///
/// ## Example
///
/// ```cpp
/// u32 OAT_CONCAT(slot_, 3) = 7;
/// OAT_ASSERT(slot_3 == 7);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_DEFER`](OAT_DEFER.md) | Names its hidden object with `OAT_CONCAT`. |
#define OAT_CONCAT(a, b) OAT_CONCAT_(a, b)

namespace oat {

// ---------------------------------------------------------------------------
// Types
// ---------------------------------------------------------------------------

/// @page u8  u8, u16, u32, u64
/// ```cpp nocheck
/// using u8 = std::uint8_t;
/// using u16 = std::uint16_t;
/// using u32 = std::uint32_t;
/// using u64 = std::uint64_t;
/// ```
///
/// Names the unsigned integer types of exactly 8, 16, 32 and 64 bits. Each name is an alias, so a `u32` and a `std::uint32_t` are the same type.
///
/// ## Notes
///
/// An [`Array`](../array/Array.md) keeps its length in a `u32`, and [`array_count`](array_count.md) returns one. [`U32_MAX`](U32_MAX.md) is the largest `u32`.
///
/// [`print`](../str.md) prints any of these types with `%u` or `%d`, as the value it holds.
///
/// ## Example
///
/// ```cpp
/// u8 level = 255;
/// level = u8(level + 1);              // wraps to 0
/// OAT_ASSERT(level == 0);
///
/// u64 big = u64(1) << 40;
/// print("%u bytes\n", big);           // 1099511627776 bytes
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`i8, i16, i32, i64`](i8.md) | The signed integer types. |
/// | [`usize, isize`](usize.md) | The integer types the width of a pointer. |
/// | [`oat/int128.h`](../int128.md) | `u128` and `i128`, the 128-bit integer types. |
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
/// @page i8  i8, i16, i32, i64
/// ```cpp nocheck
/// using i8 = std::int8_t;
/// using i16 = std::int16_t;
/// using i32 = std::int32_t;
/// using i64 = std::int64_t;
/// ```
///
/// Names the signed integer types of exactly 8, 16, 32 and 64 bits. Each name is an alias, so an `i32` and a `std::int32_t` are the same type.
///
/// ## Notes
///
/// [`print`](../str.md) prints any of these types with `%d`, as the value it holds.
///
/// ## Example
///
/// ```cpp
/// i32 offset = -40;
/// i64 total = i64(offset) * 1000000000;
/// print("%d\n", total);               // -40000000000
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u8, u16, u32, u64`](u8.md) | The unsigned integer types. |
/// | [`usize, isize`](usize.md) | The integer types the width of a pointer. |
/// | [`oat/int128.h`](../int128.md) | `u128` and `i128`, the 128-bit integer types. |
using i8 = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;
/// @page f32  f32, f64
/// ```cpp nocheck
/// using f32 = float;
/// using f64 = double;
/// ```
///
/// Names the 32-bit and 64-bit floating-point types. `f32` is `float` and `f64` is `double`.
///
/// ## Notes
///
/// [`print`](../str.md) prints either type with `%f`, `%e`, `%g` or `%a`.
///
/// ## Example
///
/// ```cpp
/// f32 half = 0.5f;
/// f64 third = 1.0 / 3.0;
/// print("%.2f %.4f\n", half, third);  // 0.50 0.3333
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u8, u16, u32, u64`](u8.md) | The unsigned integer types. |
/// | [`i8, i16, i32, i64`](i8.md) | The signed integer types. |
using f32 = float;
using f64 = double;
/// @page usize  usize, isize
/// ```cpp nocheck
/// using usize = std::size_t;
/// using isize = std::ptrdiff_t;
/// ```
///
/// Names the integer types the width of a pointer. A `usize` is unsigned and can hold the size of any object. An `isize` is signed and can hold the difference of two pointers.
///
/// ## Notes
///
/// `sizeof` gives a `usize`, and [`Allocator`](../memory/Allocator.md) takes sizes and alignments as `usize`.
///
/// ## Example
///
/// ```cpp
/// u32 values[4] = {};
/// usize bytes = sizeof(values);
/// OAT_ASSERT(bytes == 16);
///
/// isize gap = &values[3] - &values[0];
/// OAT_ASSERT(gap == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u8, u16, u32, u64`](u8.md) | The unsigned integer types of a fixed width. |
/// | [`i8, i16, i32, i64`](i8.md) | The signed integer types of a fixed width. |
using usize = std::size_t;
using isize = std::ptrdiff_t;

/// @page U32_MAX
/// The largest value that a [`u32`](u8.md) can hold, 4294967295.
///
/// ## Notes
///
/// An [`Array`](../array/Array.md) keeps its length and capacity in a `u32`. When an `Array` would grow past `U32_MAX` elements, the library calls [`assert_fail`](assert_fail.md), in every build.
///
/// ## Example
///
/// ```cpp
/// u32 top = U32_MAX;
/// OAT_ASSERT(u32(top + 1) == 0);
///
/// u64 wide = u64(U32_MAX) + 1;
/// OAT_ASSERT(wide == u64(1) << 32);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`u8, u16, u32, u64`](u8.md) | The type of this constant. |
/// | [`OAT_CHECK`](OAT_CHECK.md) | Checks for 32-bit overflow in every build. |
inline constexpr u32 U32_MAX = 0xffffffffu;

// ---------------------------------------------------------------------------
// Asserts
// ---------------------------------------------------------------------------

/// @page AssertHandler
/// The type of the function that is called when an assert or check fails, or when the heap runs out of memory. [`set_assert_handler`](set_assert_handler.md) installs one.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `expr` | The text of the condition that failed, or a message such as `"out of memory"`. |
/// | `file` | The source file of the failed check. |
/// | `line` | The line of the failed check in `file`. |
///
/// ## Notes
///
/// When the handler returns, [`assert_fail`](assert_fail.md) aborts the process. A handler cannot make the program carry on past a failed check.
///
/// ## Example
///
/// ```cpp
/// AssertHandler current = set_assert_handler(nullptr);   // reads the handler
/// set_assert_handler(current);                           // and puts it back
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`set_assert_handler`](set_assert_handler.md) | Installs a handler. |
/// | [`assert_fail`](assert_fail.md) | Calls the handler. |
using AssertHandler = void (*)(const char* expr, const char* file, int line);
/// @page set_assert_handler
/// Makes `handler` the function that [`assert_fail`](assert_fail.md) calls. `assert_fail` is called when an [`OAT_ASSERT`](OAT_ASSERT.md) or [`OAT_CHECK`](OAT_CHECK.md) fails and when the heap runs out of memory.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `handler` | The new handler, or `nullptr` to restore the default. The default handler writes `<file>:<line>: oat assert failed: <expr>` to standard error. |
///
/// ## Return value
///
/// The handler that was installed before the call, so that the caller can put it back later.
///
/// ## Notes
///
/// The handler is stored in an atomic variable, so any thread may call `set_assert_handler`.
///
/// When the handler returns, `assert_fail` aborts the process. A handler can report the failure in its own way, such as to a log file, and cannot make the program carry on.
///
/// ## Example
///
/// ```cpp decl
/// void log_assert(const char* expr, const char* file, int line) {
///   eprint("check failed: %s at %s:%d\n", expr, file, line);
/// }
/// ```
///
/// ```cpp
/// AssertHandler before = set_assert_handler(log_assert);
/// // A failed check here is reported by log_assert.
/// set_assert_handler(before);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`AssertHandler`](AssertHandler.md) | The type of a handler. |
/// | [`assert_fail`](assert_fail.md) | Calls the handler and aborts. |
AssertHandler set_assert_handler(AssertHandler handler);

/// @page assert_fail
/// Calls the current [`AssertHandler`](AssertHandler.md) with its three arguments, then aborts the process. The process aborts even if the handler returns.
///
/// [`OAT_CHECK`](OAT_CHECK.md), [`OAT_ASSERT`](OAT_ASSERT.md), [`OAT_ASSERT_MSG`](OAT_ASSERT_MSG.md) and [`OAT_UNREACHABLE`](OAT_UNREACHABLE.md) call `assert_fail` when they fail. oat's containers and the heap call it directly when they run out of room or memory.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `expr` | The text to report: the failed condition or a message. |
/// | `file` | The source file to report, usually `__FILE__`. |
/// | `line` | The line to report, usually `__LINE__`. |
///
/// ## Return value
///
/// None. `assert_fail` never returns.
///
/// ## Example
///
/// ```cpp decl
/// u32 days_in_week_part(u32 part) {
///   if (part == 0) return 5;
///   if (part == 1) return 2;
///   assert_fail("part must be 0 or 1", __FILE__, __LINE__);
/// }
/// ```
///
/// ```cpp
/// OAT_ASSERT(days_in_week_part(1) == 2);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`set_assert_handler`](set_assert_handler.md) | Chooses the handler that `assert_fail` calls. |
/// | [`OAT_CHECK`](OAT_CHECK.md) | Calls `assert_fail` when a condition is false. |
[[noreturn]] void assert_fail(const char* expr, const char* file, int line);

} // namespace oat

/// @page OAT_CHECK
/// Evaluates `cond` and calls [`assert_fail`](assert_fail.md) with the text of `cond`, the file and the line if `cond` is false. The check is made in every build, whatever the value of [`OAT_DEBUG`](OAT_DEBUG.md).
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `cond` | The condition that must hold. It is evaluated exactly once. |
///
/// ## Notes
///
/// oat uses `OAT_CHECK` on cold paths, where a failure means the program cannot go on safely: 32-bit overflow and running out of memory. For checks that are only worth their cost while debugging, use [`OAT_ASSERT`](OAT_ASSERT.md).
///
/// The macro is one statement, so it can be the body of an `if` without braces.
///
/// ## Example
///
/// ```cpp
/// u64 wanted = 1000;
/// OAT_CHECK(wanted <= U32_MAX);
/// u32 count = u32(wanted);
/// OAT_ASSERT(count == 1000);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_ASSERT`](OAT_ASSERT.md) | The same check, made only when `OAT_DEBUG` is 1. |
/// | [`assert_fail`](assert_fail.md) | Reports the failure and aborts. |
#define OAT_CHECK(cond)                                                                            \
  do {                                                                                             \
    if (!(cond)) [[unlikely]]                                                                      \
      ::oat::assert_fail(#cond, __FILE__, __LINE__);                                               \
  } while (0)

#if OAT_DEBUG
/// @page OAT_ASSERT
/// ```cpp nocheck
/// #if OAT_DEBUG
/// #  define OAT_ASSERT(cond) OAT_CHECK(cond)
/// #else
/// #  define OAT_ASSERT(cond) ((void)sizeof(!(cond)))
/// #endif
/// ```
///
/// When [`OAT_DEBUG`](OAT_DEBUG.md) is 1, does the same as [`OAT_CHECK`](OAT_CHECK.md): evaluates `cond` and calls [`assert_fail`](assert_fail.md) if `cond` is false. When `OAT_DEBUG` is 0, `cond` is compiled but never evaluated.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `cond` | The condition that must hold. |
///
/// ## Notes
///
/// Because `OAT_ASSERT` does not evaluate its condition in a release build, the condition must not have a side effect that the program needs. `OAT_ASSERT(file.close())` closes the file only in a debug build.
///
/// ## Example
///
/// ```cpp
/// u32 values[] = {2, 4, 6};
/// u32 i = 2;
/// OAT_ASSERT(i < array_count(values));
/// print("%u\n", values[i]);           // 6
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_ASSERT_MSG`](OAT_ASSERT_MSG.md) | The same with a message of your own. |
/// | [`OAT_CHECK`](OAT_CHECK.md) | The same check, made in every build. |
/// | [`OAT_DEBUG`](OAT_DEBUG.md) | Turns the check on and off. |
#  define OAT_ASSERT(cond) OAT_CHECK(cond)
/// @page OAT_ASSERT_MSG
/// ```cpp nocheck
/// #if OAT_DEBUG
/// #  define OAT_ASSERT_MSG(cond, msg)                                                                \~
///     do {                                                                                           \~
///       if (!(cond)) [[unlikely]]                                                                    \~
///         ::oat::assert_fail(msg, __FILE__, __LINE__);                                               \~
///     } while (0)
/// #else
/// #  define OAT_ASSERT_MSG(cond, msg) ((void)sizeof(!(cond)))
/// #endif
/// ```
///
/// Does the same as [`OAT_ASSERT`](OAT_ASSERT.md), except that the handler receives `msg` in place of the text of `cond`. When [`OAT_DEBUG`](OAT_DEBUG.md) is 0, `cond` is compiled but never evaluated, and `msg` is neither compiled nor evaluated.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `cond` | The condition that must hold. |
/// | `msg` | The text to report, a `const char*`. |
///
/// ## Notes
///
/// The condition must not have a side effect that the program needs, for the reason given on the page for `OAT_ASSERT`.
///
/// ## Example
///
/// ```cpp
/// u32 width = 640, height = 480;
/// OAT_ASSERT_MSG(width % 8 == 0, "width must be a multiple of 8");
/// OAT_ASSERT(width * height == 307200);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_ASSERT`](OAT_ASSERT.md) | Reports the text of the condition. |
/// | [`AssertHandler`](AssertHandler.md) | The function that receives `msg`. |
#  define OAT_ASSERT_MSG(cond, msg)                                                                \
    do {                                                                                           \
      if (!(cond)) [[unlikely]]                                                                    \
        ::oat::assert_fail(msg, __FILE__, __LINE__);                                               \
    } while (0)
/// @page OAT_UNREACHABLE
/// ```cpp nocheck
/// #if OAT_DEBUG
/// #  define OAT_UNREACHABLE() ::oat::assert_fail("unreachable", __FILE__, __LINE__)
/// #else
/// #  if defined(_MSC_VER) && !defined(__clang__)
/// #    define OAT_UNREACHABLE() __assume(0)
/// #  else
/// #    define OAT_UNREACHABLE() __builtin_unreachable()
/// #  endif
/// #endif
/// ```
///
/// Marks a line that the program must never reach. When [`OAT_DEBUG`](OAT_DEBUG.md) is 1, reaching the line calls [`assert_fail`](assert_fail.md) with `"unreachable"`. When `OAT_DEBUG` is 0, the macro tells the compiler that the line cannot be reached, so reaching it is undefined behaviour.
///
/// ## Notes
///
/// The compiler knows that both forms do not return, so a function whose last line is `OAT_UNREACHABLE();` needs no `return` after it.
///
/// ## Example
///
/// ```cpp decl
/// enum class Side : u8 { Left, Right };
///
/// Str side_name(Side s) {
///   switch (s) {
///     case Side::Left: return "left";
///     case Side::Right: return "right";
///   }
///   OAT_UNREACHABLE();
/// }
/// ```
///
/// ```cpp
/// OAT_ASSERT(side_name(Side::Right) == "right");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_ASSERT`](OAT_ASSERT.md) | Checks a condition in debug builds. |
/// | [`assert_fail`](assert_fail.md) | Reports the failure and aborts. |
#  define OAT_UNREACHABLE() ::oat::assert_fail("unreachable", __FILE__, __LINE__)
#else
#  define OAT_ASSERT(cond) ((void)sizeof(!(cond)))
#  define OAT_ASSERT_MSG(cond, msg) ((void)sizeof(!(cond)))
#  if defined(_MSC_VER) && !defined(__clang__)
#    define OAT_UNREACHABLE() __assume(0)
#  else
#    define OAT_UNREACHABLE() __builtin_unreachable()
#  endif
#endif

namespace oat {

// ---------------------------------------------------------------------------
// Relocation
// ---------------------------------------------------------------------------

/// @page is_relocatable
/// Is `true` when a `T` can be moved to a new address by copying its bytes with `memcpy` and forgetting the old bytes. Every element of an oat container must satisfy this. For a type for which it is `false`, a call to `Array::push`, `Array::insert`, `Array::reserve` or another `Array` function that stores or moves elements does not compile.
///
/// The default is `true` for every trivially copyable type.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type to test. |
///
/// ## Notes
///
/// A trivially copyable type that holds a pointer into itself, such as `struct B { char buf[8]; char* p = buf; };`, passes the test and still breaks when a container moves it. The compiler cannot detect such a type, so do not write one.
///
/// A type that is not trivially copyable, because it has a copy constructor of its own for example, but is still safe to copy byte by byte, can opt in with a specialization at namespace scope, as `Ticket` does in the example below.
///
/// Containers also require that destroying an element does nothing; see [`OAT_IS_TRIVIALLY_DESTRUCTIBLE`](OAT_IS_TRIVIALLY_DESTRUCTIBLE.md).
///
/// ## Example
///
/// ```cpp decl
/// struct Ticket {
///   u32 id = 0;
///   Ticket() = default;
///   Ticket(const Ticket& o) : id(o.id) {}
///   Ticket& operator=(const Ticket& o) { id = o.id; return *this; }
/// };
///
/// template <> constexpr bool oat::is_relocatable<Ticket> = true;
/// ```
///
/// ```cpp
/// static_assert(is_relocatable<u32>);
/// static_assert(is_relocatable<Ticket>);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Array`](../array/Array.md) | A container whose elements must satisfy `is_relocatable`. |
/// | [`OAT_IS_TRIVIALLY_DESTRUCTIBLE`](OAT_IS_TRIVIALLY_DESTRUCTIBLE.md) | The other test that every element passes. |
template <class T>
constexpr bool is_relocatable = __is_trivially_copyable(T);

// ---------------------------------------------------------------------------
// Errors
// ---------------------------------------------------------------------------

/// @page Error
/// Lists the reasons that a call which returns a [`Result`](Result.md) can fail. A `Result<T>` holds either a `T` or one of these codes.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `OutOfRange` | An index, size or value is outside the range that the call accepts. |
/// | `InvalidArgument` | An argument is malformed or not allowed. |
/// | `NotFound` | The thing asked for does not exist. |
/// | `AlreadyExists` | The thing to be created exists already. |
/// | `PermissionDenied` | The operating system refused access. |
/// | `Io` | A read or write failed. |
/// | `EndOfStream` | A read reached the end of a file, or the other end closed the connection. |
/// | `Timeout` | The time allowed for the operation ran out. |
/// | `WouldBlock` | The operation could not finish without waiting, and the call does not wait. |
/// | `Unsupported` | The operation is not supported. |
/// | `Unknown` | A failure that matches none of the other codes. |
///
/// ## Notes
///
/// Each function's page lists the codes that the function returns and when. [`error_name`](error_name.md) gives the name of a code as text.
///
/// ## Example
///
/// ```cpp
/// Result<u32> r = err(Error::NotFound);
/// if (!r) {
///   switch (r.error()) {
///     case Error::NotFound: print("missing\n"); break;
///     default: print("failed: %s\n", error_name(r.error())); break;
///   }
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Result`](Result.md) | A value or one of these codes. |
/// | [`err`](err.md) | Makes the error return for a code. |
/// | [`error_name`](error_name.md) | Gives the name of a code. |
enum class Error : u32 {
  OutOfRange,
  InvalidArgument,
  NotFound,
  AlreadyExists,
  PermissionDenied,
  Io,
  EndOfStream,
  Timeout,
  WouldBlock,
  Unsupported,
  Unknown,
};

/// @page error_name
/// Returns the name of an [`Error`](Error.md) enumerator without the `Error::` prefix, such as `"NotFound"`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | (unnamed) | The error code. |
///
/// ## Return value
///
/// The name as a string literal, which is never freed. For a value that is not one of the enumerators, the function returns `"Unknown"`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(Str(error_name(Error::NotFound)) == "NotFound");
///
/// Result<u32> r = err(Error::Timeout);
/// print("failed: %s\n", error_name(r.error()));   // failed: Timeout
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Error`](Error.md) | The codes that this function names. |
const char* error_name(Error);

// ---------------------------------------------------------------------------
// Standard library aliases
//
// These are the only standard types oat is built on. They are aliases, not
// wrappers, so they cost nothing and convert freely; project code uses these
// names and never spells the standard namespace (the lint enforces that).
// ---------------------------------------------------------------------------

/// @page Expected
/// Names `std::expected<T, E>`, which holds either a value of type `T` or an error of type `E`. The name is an alias, not a wrapper, so every member of `std::expected` is available and an `Expected` converts to and from a `std::expected` without a copy.
///
/// For an `Expected` named `r`, test for a value with `if (r)`, read the value with `*r` or `r->`, and read the error with `r.error()`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the value. `void` makes an `Expected` that holds no value and only reports success or an error. |
/// | `E` | The type of the error. |
///
/// ## Notes
///
/// Never call `value()` on an `Expected`. That member throws when the object holds an error, and oat code is built with exceptions off, so the call aborts the process. The lint that `oat_use(<target> LINT <dir>)` turns on rejects `.value()`.
///
/// oat's own functions use [`Result`](Result.md), which is `Expected<T, Error>`. [`err`](err.md) makes the error return for a `Result` only. oat gives no name to `std::unexpected` for other error types.
///
/// [`OAT_TRY`](OAT_TRY.md) and [`OAT_TRY_VOID`](OAT_TRY_VOID.md) work with any `Expected`.
///
/// ## Example
///
/// ```cpp
/// Expected<u32, Error> parsed = 42u;
/// OAT_ASSERT(parsed && *parsed == 42);
///
/// Result<u32> same = parsed;          // Result<u32> is this type
/// Expected<u32, Error> failed = err(Error::OutOfRange);
/// OAT_ASSERT(!failed && failed.error() == Error::OutOfRange);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Result`](Result.md) | `Expected` with [`Error`](Error.md) as the error type. |
/// | [`Option`](Option.md) | A value or nothing, with no error. |
template <class T, class E>
using Expected = std::expected<T, E>;
/// @page Result
/// Names `std::expected<T, Error>`: a value of type `T` or an [`Error`](Error.md). Every oat function that can fail returns a `Result`.
///
/// For a `Result` named `r`, test for a value with `if (r)`, read the value with `*r` or `r->`, and read the error with `r.error()`. A function returns a value by returning it and an error by returning [`err`](err.md)`(code)`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the value. `Result<void>` holds no value and only reports success or an error. |
///
/// ## Notes
///
/// Never call `value()` on a `Result`. That member throws when the object holds an error, and oat code is built with exceptions off, so the call aborts the process.
///
/// A function that returns `Result<void>` reports success with `return {};`.
///
/// To pass an error up to the caller, use [`OAT_TRY`](OAT_TRY.md), or [`OAT_TRY_VOID`](OAT_TRY_VOID.md) for a `Result<void>`. [`error_name`](error_name.md) gives the name of the error as text.
///
/// ## Example
///
/// ```cpp decl
/// Result<u32> parse_digit(char c) {
///   if (c < '0' || c > '9') return err(Error::InvalidArgument);
///   return u32(c - '0');
/// }
/// ```
///
/// ```cpp
/// Result<u32> seven = parse_digit('7');
/// OAT_ASSERT(seven && *seven == 7);
///
/// Result<u32> bad = parse_digit('x');
/// if (!bad) print("%s\n", error_name(bad.error()));   // InvalidArgument
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Error`](Error.md) | The error codes. |
/// | [`err`](err.md) | Makes the error return. |
/// | [`OAT_TRY`](OAT_TRY.md) | Returns the error to the caller, or reads the value. |
/// | [`Expected`](Expected.md) | The same with an error type of your own. |
template <class T>
using Result = Expected<T, Error>;

/// @page err
/// Makes the error return for a function whose return type is any [`Result`](Result.md), as in `return err(Error::NotFound);`. The returned object converts to a `Result<T>` of any `T` that holds the error `e`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `e` | The error code to return. |
///
/// ## Return value
///
/// `std::unexpected<Error>(e)`.
///
/// ## Example
///
/// ```cpp decl
/// Result<u32> checked_div(u32 a, u32 b) {
///   if (b == 0) return err(Error::InvalidArgument);
///   return a / b;
/// }
/// ```
///
/// ```cpp
/// OAT_ASSERT(*checked_div(12, 4) == 3);
///
/// Result<u32> bad = checked_div(1, 0);
/// OAT_ASSERT(!bad && bad.error() == Error::InvalidArgument);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Result`](Result.md) | The type that `err` converts to. |
/// | [`Error`](Error.md) | The codes. |
/// | [`OAT_TRY`](OAT_TRY.md) | Returns the error of another call. |
constexpr std::unexpected<Error> err(Error e) { return std::unexpected<Error>(e); }

/// @page Option
/// Names `std::optional<T>`, which holds either a value of type `T` or nothing. The name is an alias, not a wrapper, so every member of `std::optional` is available.
///
/// For an `Option` named `o`, test for a value with `if (o)` and read the value with `*o` or `o->`. Assigning [`none`](none.md) empties it.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the value. |
///
/// ## Notes
///
/// Never call `value()` on an `Option`. That member throws when the object is empty, and oat code is built with exceptions off, so the call aborts the process.
///
/// Use `Option` when an empty answer is not an error. When the caller needs to know why there is no value, return a [`Result`](Result.md).
///
/// ## Example
///
/// ```cpp
/// Option<u32> found = none;
/// OAT_ASSERT(!found);
///
/// found = 3u;
/// OAT_ASSERT(found && *found == 3);
///
/// found = none;
/// OAT_ASSERT(!found);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`none`](none.md) | The empty value. |
/// | [`Result`](Result.md) | A value or an error code. |
template <class T>
using Option = std::optional<T>;
/// @page none
/// The empty value for an [`Option`](Option.md) of any type. `none` is `std::nullopt` under another name.
///
/// ## Example
///
/// ```cpp
/// Option<u32> slot = none;
/// OAT_ASSERT(!slot);
///
/// slot = 8u;
/// OAT_ASSERT(slot != none);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Option`](Option.md) | A value or nothing. |
inline constexpr std::nullopt_t none = std::nullopt;

/// @page Str
/// Names `std::string_view`, a view of characters that someone else owns. A `Str` holds a pointer and a length. The characters are not followed by a zero byte, so a `Str` cannot be passed where a C string is expected.
///
/// The name is an alias, not a wrapper, so a `Str` has `size()`, `data()`, `starts_with()` and every other member of `std::string_view`, and it can be passed to any function that takes a `std::string_view`.
///
/// ## Notes
///
/// A `Str` does not keep its characters alive. It is valid for as long as the array, literal or buffer it points into.
///
/// [`print`](../str.md) prints a `Str` with `%s`, exactly `size()` bytes. The functions that build, split, compare and parse text are in [`oat/str.h`](../str.md).
///
/// ## Example
///
/// ```cpp
/// Str name = "oat library";
/// OAT_ASSERT(name.size() == 11);
/// OAT_ASSERT(name.starts_with("oat"));
///
/// Str first(name.data(), 3);
/// print("[%s]\n", first);             // [oat]
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/str.h`](../str.md) | The functions that work on text. |
/// | [`Span`](Span.md) | A view of elements of any type. |
using Str = std::string_view;

/// @page Span
/// Names `std::span<T>`, a view of a contiguous run of `T` that someone else owns. A `Span` holds a pointer and a count. The name is an alias, not a wrapper, so a `Span` has `size()`, `data()`, `subspan()` and every other member of `std::span`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the elements. `Span<const T>` gives read-only access. |
///
/// ## Notes
///
/// A `Span` does not keep its elements alive. It is valid for as long as the array or container it points into, and only until that container moves its elements.
///
/// A C array and a `Span<T>` both convert to a `Span<const T>`.
///
/// ## Example
///
/// ```cpp
/// u32 values[] = {4, 8, 15, 16};
/// Span<u32> all = values;
/// OAT_ASSERT(all.size() == 4);
///
/// Span<const u32> tail = all.subspan(2);
/// OAT_ASSERT(tail.size() == 2 && tail[0] == 15);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Str`](Str.md) | A view of characters. |
/// | [`Array`](../array/Array.md) | A growable array that gives out a `Span` of its elements. |
template <class T>
using Span = std::span<T>;

/// @page forward
/// Brings `std::forward` into the namespace `oat`. In a template that takes `T&& v`, `forward<T>(v)` passes `v` on as an lvalue if the caller passed an lvalue and as an rvalue if the caller passed an rvalue.
///
/// ## Notes
///
/// `oat::forward` is the standard function brought in by a using-declaration, not a new overload. Compilers therefore still treat it as a built-in, and a call cannot be ambiguous between `oat::forward` and `std::forward`.
///
/// ## Example
///
/// ```cpp decl
/// u32 which(u32&) { return 1; }
/// u32 which(u32&&) { return 2; }
///
/// template <class T>
/// u32 pass_on(T&& v) { return which(forward<T>(v)); }
/// ```
///
/// ```cpp
/// u32 n = 5;
/// OAT_ASSERT(pass_on(n) == 1);        // an lvalue stays an lvalue
/// OAT_ASSERT(pass_on(5u) == 2);       // a temporary stays an rvalue
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`move`](move.md) | Casts a value so that it can be moved from. |
using std::forward;
/// @page move
/// Brings `std::move` into the namespace `oat`. `move(x)` casts `x` to an rvalue reference, so that a function or constructor that moves from its argument is chosen.
///
/// ## Notes
///
/// `oat::move` is the standard function brought in by a using-declaration, not a new overload. Compilers therefore still treat it as a built-in, and a call cannot be ambiguous between `oat::move` and `std::move`.
///
/// oat's containers and most oat types are plain data, which is copied. A move of such a type is the same as a copy.
///
/// ## Example
///
/// ```cpp decl
/// u32 which(u32&) { return 1; }
/// u32 which(u32&&) { return 2; }
/// ```
///
/// ```cpp
/// u32 n = 5;
/// OAT_ASSERT(which(n) == 1);
/// OAT_ASSERT(which(move(n)) == 2);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`forward`](forward.md) | Passes an argument on with the value category it arrived with. |
/// | [`swap`](swap.md) | Exchanges two values by moving them. |
using std::move;
/// @page memcpy
/// Brings `std::memcpy` into the namespace `oat`. `memcpy(dst, src, n)` copies `n` bytes from `src` to `dst`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `dst` | The address to copy to. |
/// | `src` | The address to copy from. |
/// | `n` | The number of bytes to copy. |
///
/// ## Return value
///
/// `dst`.
///
/// ## Preconditions
///
/// The two blocks must not overlap. Both pointers must be valid even when `n` is 0.
///
/// ## Notes
///
/// Copy only types for which [`is_relocatable`](is_relocatable.md) is `true`. For blocks that may overlap, call [`memmove`](memmove.md).
///
/// ## Example
///
/// ```cpp
/// u32 from[3] = {1, 2, 3};
/// u32 to[3] = {};
/// memcpy(to, from, sizeof(from));
/// OAT_ASSERT(to[2] == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`memmove`](memmove.md) | Copies between blocks that may overlap. |
/// | [`memset`](memset.md) | Sets every byte of a block to one value. |
/// | [`Allocator`](../memory/Allocator.md) | An allocator copies a block with `memcpy` when it resizes the block to a new address. |
using std::memcpy;
/// @page memmove
/// Brings `std::memmove` into the namespace `oat`. `memmove(dst, src, n)` copies `n` bytes from `src` to `dst`, and the two blocks may overlap.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `dst` | The address to copy to. |
/// | `src` | The address to copy from. |
/// | `n` | The number of bytes to copy. |
///
/// ## Return value
///
/// `dst`.
///
/// ## Example
///
/// ```cpp
/// u32 v[4] = {1, 2, 3, 4};
/// memmove(v + 1, v, 3 * sizeof(u32));   // shift three elements up by one
/// OAT_ASSERT(v[1] == 1 && v[3] == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`memcpy`](memcpy.md) | Copies between blocks that do not overlap. |
using std::memmove;
/// @page memset
/// Brings `std::memset` into the namespace `oat`. `memset(dst, value, n)` sets each of the `n` bytes at `dst` to `value`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `dst` | The address of the block. |
/// | `value` | The value for each byte. It is an `int` that is converted to `unsigned char`. |
/// | `n` | The number of bytes to set. |
///
/// ## Return value
///
/// `dst`.
///
/// ## Example
///
/// ```cpp
/// u8 bytes[16];
/// memset(bytes, 0xff, sizeof(bytes));
/// OAT_ASSERT(bytes[15] == 0xff);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`memcpy`](memcpy.md) | Copies bytes from another block. |
using std::memset;
/// @page memcmp
/// Brings `std::memcmp` into the namespace `oat`. `memcmp(a, b, n)` compares the first `n` bytes of two blocks as `unsigned char` values.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a` | The address of the first block. |
/// | `b` | The address of the second block. |
/// | `n` | The number of bytes to compare. |
///
/// ## Return value
///
/// 0 if the blocks are equal. Otherwise a negative value if the first byte that differs is smaller in `a`, and a positive value if it is smaller in `b`.
///
/// ## Notes
///
/// Padding bytes inside a struct have no defined value, so two structs with equal members can compare unequal.
///
/// ## Example
///
/// ```cpp
/// u8 a[3] = {1, 2, 3};
/// u8 b[3] = {1, 2, 4};
/// OAT_ASSERT(memcmp(a, b, 2) == 0);
/// OAT_ASSERT(memcmp(a, b, 3) < 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`memcpy`](memcpy.md) | Copies bytes from one block to another. |
using std::memcmp;
/// @page bit_width
/// Brings `std::bit_width` into the namespace `oat`. `bit_width(x)` returns the number of bits needed to hold the unsigned value `x`: 0 for 0, and otherwise one more than the position of the highest set bit.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `x` | The value. Its type must be an unsigned integer type. |
///
/// ## Return value
///
/// The number of bits, as an `int`.
///
/// ## Notes
///
/// For `n` above zero, `bit_width(n - 1)` is the exponent of the smallest power of two that is not less than `n`. An allocator that hands out blocks in power-of-two sizes uses that to pick the size of a block.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(bit_width(0u) == 0);
/// OAT_ASSERT(bit_width(1u) == 1);
/// OAT_ASSERT(bit_width(255u) == 8);
/// OAT_ASSERT(bit_width(256u) == 9);
///
/// usize size = 100;
/// OAT_ASSERT((usize{1} << bit_width(size - 1)) == 128);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Allocator`](../memory/Allocator.md) | The interface a custom allocator implements. |
using std::bit_width;

} // namespace oat

/// @page OAT_TRY
/// Evaluates `expr`, which gives an [`Expected`](Expected.md) such as a [`Result`](Result.md). If `expr` holds an error, the enclosing function returns that error. Otherwise the macro declares `name` as a reference to the value, and the code after it uses `name` as a plain variable.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `name` | The name of the variable to declare. |
/// | `expr` | The call or expression to test. It is evaluated once, and the object it gives lives until the end of the enclosing scope. |
///
/// ## Notes
///
/// `OAT_TRY` expands to several statements, not one. It therefore cannot be the body of an `if`, `for` or `while` that has no braces.
///
/// The enclosing function must return an `Expected` whose error type can be made from the error of `expr`. Any function that returns a `Result` can use `OAT_TRY` on another `Result`.
///
/// The hidden variable is named after the line, so only one `OAT_TRY` fits on a line.
///
/// A `Result<void>` has no value to name. Use [`OAT_TRY_VOID`](OAT_TRY_VOID.md) for it.
///
/// ## Example
///
/// ```cpp decl
/// Result<u32> parse_digit(char c) {
///   if (c < '0' || c > '9') return err(Error::InvalidArgument);
///   return u32(c - '0');
/// }
///
/// Result<u32> add_digits(char a, char b) {
///   OAT_TRY(x, parse_digit(a));
///   OAT_TRY(y, parse_digit(b));
///   return x + y;
/// }
/// ```
///
/// ```cpp
/// Result<u32> sum = add_digits('4', '7');
/// OAT_ASSERT(sum && *sum == 11);
///
/// Result<u32> bad = add_digits('4', 'x');
/// OAT_ASSERT(!bad && bad.error() == Error::InvalidArgument);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_TRY_VOID`](OAT_TRY_VOID.md) | The same for a call whose value is not needed. |
/// | [`err`](err.md) | Returns an error of the function's own. |
/// | [`Result`](Result.md) | The type that `OAT_TRY` tests. |
#define OAT_TRY(name, expr)                                                                        \
  auto&& OAT_CONCAT(oat_try_, __LINE__) = (expr);                                                  \
  if (!OAT_CONCAT(oat_try_, __LINE__))                                                             \
    return ::std::unexpected(OAT_CONCAT(oat_try_, __LINE__).error());                              \
  auto& name = *OAT_CONCAT(oat_try_, __LINE__)

/// @page OAT_TRY_VOID
/// Evaluates `expr`, which gives an [`Expected`](Expected.md) such as a [`Result`](Result.md), and returns its error from the enclosing function if it holds one. The value, if there is one, is discarded at the end of the statement.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `expr` | The call or expression to test. It is evaluated once. |
///
/// ## Notes
///
/// `OAT_TRY_VOID` is one statement, so it can be the body of an `if` without braces, and several fit on one line.
///
/// The enclosing function must return an `Expected` whose error type can be made from the error of `expr`.
///
/// ## Example
///
/// ```cpp decl
/// Result<void> check_even(u32 n) {
///   if (n % 2 != 0) return err(Error::InvalidArgument);
///   return {};
/// }
///
/// Result<void> check_pair(u32 a, u32 b) {
///   OAT_TRY_VOID(check_even(a));
///   OAT_TRY_VOID(check_even(b));
///   return {};
/// }
/// ```
///
/// ```cpp
/// OAT_ASSERT(check_pair(2, 4));
/// OAT_ASSERT(!check_pair(2, 5));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`OAT_TRY`](OAT_TRY.md) | The same, keeping the value. |
/// | [`Result`](Result.md) | The type that `OAT_TRY_VOID` tests. |
#define OAT_TRY_VOID(expr)                                                                         \
  do {                                                                                             \
    auto&& oat_try_void_ = (expr);                                                                 \
    if (!oat_try_void_) return ::std::unexpected(oat_try_void_.error());                           \
  } while (0)

namespace oat::detail {
template <class F>
struct Defer {
  F run;
  ~Defer() { run(); }
};
template <class F>
Defer(F) -> Defer<F>;
} // namespace oat::detail

/// @page OAT_DEFER
/// Runs a statement when the enclosing scope ends, by any path out of the scope: the end of the block, `return`, `break` or `continue`. Several `OAT_DEFER` lines in one scope run in reverse order, the newest first.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `...` | The statement to run. It may contain commas, as a call with several arguments does. |
///
/// ## Notes
///
/// The statement captures variables by reference, so it sees their values at the end of the scope, not at the line where `OAT_DEFER` appears.
///
/// The hidden object is named after the line, so only one `OAT_DEFER` fits on a line.
///
/// ## Example
///
/// ```cpp
/// void* scratch = h.alloc(64, 8);
/// OAT_DEFER(h.free(scratch, 64));
///
/// u32 order[2] = {};
/// u32 n = 0;
/// {
///   OAT_DEFER(order[n++] = 1);
///   OAT_DEFER(order[n++] = 2);
/// }
/// OAT_ASSERT(order[0] == 2 && order[1] == 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Allocator`](../memory/Allocator.md) | Memory that an `OAT_DEFER` often frees. |
/// | [`OAT_TRY`](OAT_TRY.md) | Leaves a function early, which runs the deferred statements. |
#define OAT_DEFER(...)                                                                             \
  ::oat::detail::Defer OAT_CONCAT(oat_defer_, __LINE__) { [&] { __VA_ARGS__; } }

namespace oat {

// ---------------------------------------------------------------------------
// Small utilities
// ---------------------------------------------------------------------------

/// @page min  min, max
/// ```cpp nocheck
/// template <class T>
/// constexpr const T& min(const T& a, const T& b);   // (1)
///
/// template <class T>
/// constexpr const T& max(const T& a, const T& b);   // (2)
/// ```
///
/// 1. Returns the smaller of `a` and `b`, compared with `<`. Returns `a` if neither is less than the other.
/// 2. Returns the larger of `a` and `b`, compared with `<`. Returns `a` if neither is less than the other.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of both arguments. It needs an `operator<`. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a`, `b` | The values to compare. Both have the type `T`, so a `u32` and an `int` literal cannot be mixed: write `5u`. |
///
/// ## Return value
///
/// A reference to `a` or to `b`.
///
/// ## Notes
///
/// The result is a reference to an argument. Holding on to the result of a call with a temporary argument, such as `const u32& m = min(a, 5u);`, leaves the reference pointing at an object that no longer exists. Copy the result into a variable instead.
///
/// For arguments of a standard type such as [`Str`](Str.md), an unqualified call is ambiguous with `std::min` or `std::max`, which argument-dependent lookup finds. Write `oat::min` and `oat::max` for such types.
///
/// ## Example
///
/// ```cpp
/// u32 a = 3, b = 7;
/// u32 lo = min(a, b);
/// u32 hi = max(a, b);
/// OAT_ASSERT(lo == 3 && hi == 7);
///
/// Str x = "pear", y = "apple";
/// OAT_ASSERT(oat::min(x, y) == "apple");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`clamp`](clamp.md) | Holds a value between two bounds. |
template <class T>
constexpr const T& min(const T& a, const T& b) {
  return b < a ? b : a;
}

template <class T>
constexpr const T& max(const T& a, const T& b) {
  return a < b ? b : a;
}

/// @page clamp
/// Returns `lo` if `v` is less than `lo`, `hi` if `hi` is less than `v`, and `v` otherwise. Only `<` is used to compare.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of all three arguments. It needs an `operator<`. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `v` | The value to hold between the bounds. |
/// | `lo` | The lower bound. The function does not check that `lo` is not greater than `hi`. |
/// | `hi` | The upper bound. |
///
/// ## Return value
///
/// A reference to `v`, `lo` or `hi`.
///
/// ## Notes
///
/// The result is a reference to an argument. Holding on to the result of a call with a temporary argument leaves the reference pointing at an object that no longer exists. Copy the result into a variable instead.
///
/// ## Example
///
/// ```cpp
/// i32 volume = 140;
/// i32 shown = clamp(volume, 0, 100);
/// OAT_ASSERT(shown == 100);
///
/// f32 t = clamp(-0.25f, 0.0f, 1.0f);
/// OAT_ASSERT(t == 0.0f);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`min, max`](min.md) | The smaller or the larger of two values. |
template <class T>
constexpr const T& clamp(const T& v, const T& lo, const T& hi) {
  return v < lo ? lo : (hi < v ? hi : v);
}

/// @page swap
/// Exchanges the values of `a` and `b` by moving each through a temporary of type `T`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of both arguments. It must be move-constructible and move-assignable. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a`, `b` | The values to exchange. |
///
/// ## Notes
///
/// For arguments of a standard type such as [`Str`](Str.md), an unqualified call is ambiguous with `std::swap`, which argument-dependent lookup finds. Write `oat::swap` for such types.
///
/// ## Example
///
/// ```cpp
/// u32 left = 1, right = 2;
/// swap(left, right);
/// OAT_ASSERT(left == 2 && right == 1);
///
/// Str a = "first", b = "second";
/// oat::swap(a, b);
/// OAT_ASSERT(a == "second");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`move`](move.md) | The cast that `swap` uses on each value. |
template <class T>
constexpr void swap(T& a, T& b) {
  T tmp = static_cast<T&&>(a);
  a = static_cast<T&&>(b);
  b = static_cast<T&&>(tmp);
}

/// @page array_count
/// Returns the number of elements `N` of a C array, as a [`u32`](u8.md).
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the elements. |
/// | `N` | The number of elements, deduced from the array. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | (unnamed) | The array. It must be an array, not a pointer: a pointer does not compile. |
///
/// ## Return value
///
/// `N`, converted to `u32`.
///
/// ## Notes
///
/// The function is `constexpr`, so its result can size another array or appear in a `static_assert`.
///
/// ## Example
///
/// ```cpp
/// u32 scores[] = {3, 9, 4};
/// u32 best = 0;
/// for (u32 i = 0; i < array_count(scores); i++) best = max(best, scores[i]);
/// OAT_ASSERT(best == 9);
///
/// static_assert(array_count(scores) == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Span`](Span.md) | A view that carries its own count. |
template <class T, usize N>
constexpr u32 array_count(const T (&)[N]) {
  return static_cast<u32>(N);
}

} // namespace oat
