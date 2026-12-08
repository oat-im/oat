// oat/str.h - StrBuf, string_view helpers, number parsing, UTF-8, interning.
#pragma once

/// @header
/// This header declares the formatting functions and the types they use, the growable text buffer `StrBuf`, functions that read `Str` views, UTF-8 encoding and decoding, and the interning types `StrTable` and `Sym`. `Str` itself is declared in [`oat/base.h`](base.md), and the format directives are listed on the page of [`FmtString`](str/FmtString.md).
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/str.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/str.h`](../../include/oat/str.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Strings and text](../guide/3-core/04-strings.md), [Printing and formatting](../guide/3-core/05-printing.md), [Interned strings](../guide/3-core/06-interning.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`StrBuf`](str/StrBuf.md) | A growable character buffer that always ends with a zero byte. |
/// | [`Sym`](str/Sym.md) | The number that a `StrTable` gives a string. |
/// | [`StrTable`](str/StrTable.md) | Stores each string once and gives it a `Sym`. |
/// | [`FmtString`](str/FmtString.md) | A format string that is checked against the argument types when it is compiled. |
/// | [`Fmt`](str/Fmt.md) | The format parameter type for a function that passes a format on. |
/// | [`FmtArg`](str/FmtArg.md) | One argument of a format call. |
/// | [`FmtSink`](str/FmtSink.md) | A function and a context pointer that receive formatted text. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`print`](str/print.md) | Formats text to standard output. |
/// | [`eprint`](str/eprint.md) | Formats text to standard error. |
/// | [`format_into`](str/format_into.md) | Formats text into an array of `char` that you supply. |
/// | [`format`](str/format.md) | Formats text into a `FmtSink`, with the format checked as it runs. |
/// | [`trim`](str/trim.md) | Removes ASCII whitespace from both ends of a `Str`. |
/// | [`split_once`](str/split_once.md) | Splits a `Str` at the first copy of a character. |
/// | [`parse_int`](str/parse_int.md) | Reads a whole `Str` as an integer. |
/// | [`parse_float`](str/parse_float.md) | Reads a whole `Str` as an `f64`. |
/// | [`to_cstr`](str/to_cstr.md) | Copies a `Str` into new memory with a zero byte after it. |
/// | [`utf8_decode`](str/utf8_decode.md) | Reads one code point from UTF-8 text. |
/// | [`utf8_encode`](str/utf8_encode.md) | Writes one code point as UTF-8. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`FmtKind`](str/FmtKind.md) | What kind of value a `FmtArg` holds. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/base.h`](base.md) | `Str`, `Span`, `Result` and `Option`. |
/// | [`oat/memory.h`](memory.md) | `Allocator` and `Arena`. |
/// | [`oat/int128.h`](int128.md) | `u128` and `i128`, which the directives print and `parse_int` reads. |
/// | [`oat/uuid.h`](uuid.md) | `Uuid`, which `%s` prints. |
/// | [`oat/map.h`](map.md) | `Map`, which `StrTable` uses. |
/// | [`oat/array.h`](array.md) | `Array`, which `StrTable` uses. |

#include "array.h"
#include "base.h"
#include "int128.h"
#include "map.h"
#include "memory.h"
#include "uuid.h"

namespace oat {

// ---------------------------------------------------------------------------
// Formatting: printf's directives, with the type taken from the argument.
//
//   print("%s by %s, %d\n", book.title, book.author, book.year);
//   buf.appendf(a, "%-12s %6.2f", name, price);
//
// %s takes a Str (exactly size() bytes), a const char* or a StrBuf; %d and %u
// take any integer type at its own width; flags, width and precision mean
// what they do in C, and `*` reads one from the arguments. A directive that
// does not fit its argument, or a wrong number of arguments, does not compile.
//
//   %s          Str, const char*, StrBuf; bool as true or false; Uuid as its 36 characters
//   %d %i %u    any integer, printed as the value it has; bool, char
//   %x %X %o %b any integer or char, as the bits of its own width
//   %c          char; an integer as the UTF-8 of that code point
//   %f %e %g %a f32, f64 (and the capitals)
//   %p          a pointer; for a Str, const char* or StrBuf, where its text is
//   %%          a percent sign
// ---------------------------------------------------------------------------

/// @page StrBuf
/// A `StrBuf` is a growable array of characters with a zero byte after the last one, so its text can be passed to a C function. A `StrBuf` holds no allocator: every call that can grow it takes an [`Allocator&`](../memory/Allocator.md), and the same allocator must be used for every call on one buffer. A `StrBuf` that is made with `{}` is empty and owns no memory.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `char* data` | The characters, or `nullptr` before the first allocation. |
/// | `u32 len` | The number of characters, not counting the zero byte. |
/// | `u32 cap` | The number of bytes allocated, counting room for the zero byte. |
///
/// ## Member functions
///
/// ### Adding text
///
/// | Name | Description |
/// | --- | --- |
/// | [`append`](StrBuf/append.md) | Adds the characters of a `Str` at the end. |
/// | [`append_char`](StrBuf/append_char.md) | Adds one character at the end. |
/// | [`append_int`](StrBuf/append_int.md) | Adds a signed integer in decimal. |
/// | [`append_uint`](StrBuf/append_uint.md) | Adds an unsigned integer in decimal. |
/// | [`append_float`](StrBuf/append_float.md) | Adds the shortest text that reads back as the same `f64`. |
/// | [`appendf`](StrBuf/appendf.md) | Adds formatted text, with the format checked when the program is compiled. |
/// | [`append_format`](StrBuf/append_format.md) | Adds formatted text, with the format checked as it runs. |
///
/// ### Size and memory
///
/// | Name | Description |
/// | --- | --- |
/// | [`reserve`](StrBuf/reserve.md) | Makes room for a number of characters and the zero byte. |
/// | [`is_empty`](StrBuf/is_empty.md) | Tests whether the buffer has no characters. |
/// | [`clear`](StrBuf/clear.md) | Removes every character and keeps the memory. |
/// | [`free`](StrBuf/free.md) | Frees the memory and leaves the buffer empty. |
///
/// ### Reading
///
/// | Name | Description |
/// | --- | --- |
/// | [`view`](StrBuf/view.md) | Returns the characters as a `Str`. |
/// | [`c_str`](StrBuf/c_str.md) | Returns the characters with the zero byte after them. |
///
/// ## Notes
///
/// The owner of a `StrBuf` frees it with [`free`](StrBuf/free.md). A call that adds text can move the characters to new memory, so a pointer or a `Str` taken from `data`, `view()` or `c_str()` is not valid after it.
///
/// When the buffer grows, its capacity at least doubles, and the first allocation is at least 8 bytes. Every call that grows the buffer checks that it would hold no more than `U32_MAX` bytes, the zero byte included, and stops the program if it would not.
///
/// [`print`](print.md) and the other formatting functions take a `StrBuf` for `%s`.
///
/// ## Example
///
/// ```cpp
/// StrBuf path;
/// OAT_DEFER(path.free(h));
///
/// path.append("saves/", h);
/// path.appendf(h, "slot%02d", 3);
/// path.append_char('.', h);
/// path.append("dat", h);
///
/// OAT_ASSERT(path.view() == Str("saves/slot03.dat"));
/// print("%s has %u characters\n", path, path.len);   // saves/slot03.dat has 16 characters
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`format_into`](format_into.md) | Formats into an array of `char` that needs no allocator. |
/// | [`to_cstr`](to_cstr.md) | Copies a `Str` into new memory with a zero byte after it. |
/// | [`Str`](../base/Str.md) | The view that `view()` returns. |
struct StrBuf;

/// @page FmtKind
/// A `FmtKind` says what kind of value a [`FmtArg`](FmtArg.md) holds, and so which member of the `FmtArg` has the value. The constructors of `FmtArg` set it.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `None` | No argument. A default-made `FmtArg` has this kind. |
/// | `Bool` | A `bool`, in `u`. |
/// | `Char` | A `char`, in `i`. |
/// | `Int` | A signed integer of up to 64 bits, in `i`. |
/// | `Uint` | An unsigned integer of up to 64 bits, in `u`. |
/// | `Float` | An `f32` or an `f64`, in `f`. |
/// | `Chars` | Text, in `s`. |
/// | `Ptr` | A pointer, in `p`. |
/// | `Int128` | An `i128`, in `w`. |
/// | `Uint128` | A `u128`, in `w`. |
/// | `Id` | A `Uuid`, in `w`. |
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(FmtArg(5).kind == FmtKind::Int);
/// OAT_ASSERT(FmtArg(5u).kind == FmtKind::Uint);
/// OAT_ASSERT(FmtArg('a').kind == FmtKind::Char);
/// OAT_ASSERT(FmtArg("text").kind == FmtKind::Chars);
/// OAT_ASSERT(FmtArg().kind == FmtKind::None);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FmtArg`](FmtArg.md) | The argument whose kind this is. |
enum class FmtKind : u8 { None, Bool, Char, Int, Uint, Float, Chars, Ptr, Int128, Uint128, Id };

/// @page FmtArg
/// A `FmtArg` holds one argument of a format call and the kind of value it is. Every type that the directives accept converts to a `FmtArg` implicitly, so a list of `FmtArg` for [`format`](format.md) or [`StrBuf::append_format`](StrBuf/append_format.md) can be written as a list of values.
///
/// A `FmtArg` copies a number, but it does not copy text: for a `Str`, a `const char*` or a `StrBuf` it holds a pointer to the characters and their count. [`print`](print.md) and the other functions that take a [`Fmt`](Fmt.md) make their `FmtArg` list themselves.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `FmtKind kind` | What the argument is, and so which member of the union holds it. `FmtKind::None` for a default-made `FmtArg`. |
/// | `u8 size` | The size in bytes of the integer type the argument came from: 1 for a `bool` or a `char`, 16 for a `u128`, an `i128` or a `Uuid`, and 0 for a float, text or a pointer. |
/// | `i64 i` | The value of a signed integer or a `char`. A member of an anonymous union. |
/// | `u64 u` | The value of an unsigned integer or a `bool`. A member of the union. |
/// | `f64 f` | The value of an `f32` or an `f64`. A member of the union. |
/// | `const void* p` | The value of a pointer. A member of the union. |
/// | `Text s` | The text, as a pointer and a length in a [`FmtArg::Text`](FmtArg/Text.md). A member of the union. |
/// | `Wide w` | A 128-bit value or the value of a `Uuid`, as two halves in a [`FmtArg::Wide`](FmtArg/Wide.md). A member of the union. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](FmtArg/FmtArg.md) | Makes an argument from a value of any type that the directives accept. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`format`](format.md) | Formats a list of `FmtArg` into a `FmtSink`. |
///
/// ## Example
///
/// ```cpp
/// const FmtArg args[] = {Str("disk"), 93, 0.5};
/// OAT_ASSERT(args[1].kind == FmtKind::Int && args[1].i == 93 && args[1].size == 4);
///
/// StrBuf line;
/// line.append_format(h, Str("%s is %d%% full, %.1f free"), args);
/// print("%s\n", line);   // disk is 93% full, 0.5 free
/// line.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FmtKind`](FmtKind.md) | The kinds of value an argument can hold. |
/// | [`FmtSink`](FmtSink.md) | Where `format` sends the text. |
struct FmtArg {
  FmtKind kind = FmtKind::None;
  u8 size = 0; // bytes of the integer type it came from
  /// @page FmtArg/Text
  /// ```cpp nocheck
  /// struct Text {
  ///   const char* data;
  ///   usize len;
  /// };
  /// ```
  ///
  /// A `Text` is the text of a [`FmtArg`](../FmtArg.md) of kind `FmtKind::Chars`, held in the member `s`. It points at the characters of the argument and does not own them.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `const char* data` | The first character. |
  /// | `usize len` | The number of characters. The text need not end with a zero byte. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Str word = "hello world";
  /// FmtArg arg = word.substr(0, 5);
  /// OAT_ASSERT(arg.s.data == word.data() && arg.s.len == 5);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`FmtArg::FmtArg`](FmtArg.md) | The constructors that fill in `s`. |
  /// | [`Wide`](Wide.md) | The other member type of `FmtArg`. |
  struct Text {
    const char* data;
    usize len;
  };
  /// @page FmtArg/Wide
  /// ```cpp nocheck
  /// struct Wide {
  ///   u64 lo;
  ///   u64 hi;
  /// };
  /// ```
  ///
  /// A `Wide` is the value of a [`FmtArg`](../FmtArg.md) of kind `FmtKind::Uint128`, `FmtKind::Int128` or `FmtKind::Id`, held in the member `w`. An `i128` is kept as its bits in two's complement.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `u64 lo` | The low 64 bits. |
  /// | `u64 hi` | The high 64 bits. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FmtArg arg = i128(-1);
  /// OAT_ASSERT(arg.kind == FmtKind::Int128);
  /// OAT_ASSERT(arg.w.lo == ~u64{0} && arg.w.hi == ~u64{0});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`FmtArg::FmtArg`](FmtArg.md) | The constructors that fill in `w`. |
  /// | [`Text`](Text.md) | The other member type of `FmtArg`. |
  /// | [`u128`](../../int128/u128.md) | The 128-bit type whose halves these are. |
  struct Wide {
    u64 lo;
    u64 hi;
  };
  union {
    i64 i;
    u64 u;
    f64 f;
    const void* p;
    Text s;
    Wide w;
  };

  /// @page FmtArg/FmtArg
  /// ```cpp nocheck
  /// constexpr FmtArg();                              // (1)
  /// constexpr FmtArg(bool v);                        // (2)
  /// constexpr FmtArg(char v);                        // (3)
  /// constexpr FmtArg(signed char v);                 // (4)
  /// constexpr FmtArg(short v);                       // (5)
  /// constexpr FmtArg(int v);                         // (6)
  /// constexpr FmtArg(long v);                        // (7)
  /// constexpr FmtArg(long long v);                   // (8)
  /// constexpr FmtArg(unsigned char v);               // (9)
  /// constexpr FmtArg(unsigned short v);              // (10)
  /// constexpr FmtArg(unsigned v);                    // (11)
  /// constexpr FmtArg(unsigned long v);               // (12)
  /// constexpr FmtArg(unsigned long long v);          // (13)
  /// constexpr FmtArg(const u128& v);                 // (14)
  /// constexpr FmtArg(const i128& v);                 // (15)
  /// constexpr FmtArg(const Uuid& v);                 // (16)
  /// constexpr FmtArg(f32 v);                         // (17)
  /// constexpr FmtArg(f64 v);                         // (18)
  /// constexpr FmtArg(Str v);                         // (19)
  /// constexpr FmtArg(const char* v);                 // (20)
  /// inline FmtArg(const StrBuf& v);                  // (21)
  /// constexpr FmtArg(const void* v);                 // (22)
  /// constexpr FmtArg(decltype(nullptr));             // (23)
  /// ```
  ///
  /// Makes a [`FmtArg`](../FmtArg.md) and sets its `kind` from the type of `v`. None of the constructors is `explicit`, so a value of any of these types converts to a `FmtArg` where one is expected.
  ///
  /// - (1) Makes an argument of kind `None`, with `u` set to zero.
  /// - (2) Kind `Bool`, with the value in `u` and `size` set to 1.
  /// - (3) Kind `Char`, with the value in `i` and `size` set to 1.
  /// - (4) to (8) Kind `Int`, with the value in `i` and `size` set to the size of the type. These cover `i8` to `i64`.
  /// - (9) to (13) Kind `Uint`, with the value in `u` and `size` set to the size of the type. These cover `u8` to `u64`.
  /// - (14) Kind `Uint128`, with the halves in `w` and `size` set to 16.
  /// - (15) Kind `Int128`, with the halves in `w` and `size` set to 16.
  /// - (16) Kind `Id`, with the halves of `v.value` in `w` and `size` set to 16.
  /// - (17), (18) Kind `Float`, with the value in `f`. An `f32` is widened to `f64`.
  /// - (19) Kind `Chars`, with the pointer and the length of `v` in `s`. The text is not copied.
  /// - (20) Kind `Chars`, as (19) for the characters up to the first zero byte. A null pointer becomes the text `(null)`.
  /// - (21) Kind `Chars`, made from `v.view()`. The constructor is defined after `StrBuf`, which is why it is declared `inline` without a body.
  /// - (22) Kind `Ptr`, with the pointer in `p`. A pointer to any object type converts to `const void*` and takes this constructor.
  /// - (23) Kind `Ptr`, holding a null pointer.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value of the argument. |
  ///
  /// ## Notes
  ///
  /// A `char` is kind `Char`, while `signed char` and `unsigned char`, which are `i8` and `u8`, are integers. `%d` prints a `char` as a number and `%c` prints it as one byte; `%c` reads an integer as a Unicode code point.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FmtArg a = i8{-5};
  /// OAT_ASSERT(a.kind == FmtKind::Int && a.size == 1 && a.i == -5);
  ///
  /// FmtArg b = u128::from_halves(1, 2);
  /// OAT_ASSERT(b.kind == FmtKind::Uint128 && b.w.hi == 1 && b.w.lo == 2);
  ///
  /// const char* missing = nullptr;
  /// FmtArg c = missing;
  /// OAT_ASSERT(c.kind == FmtKind::Chars && Str(c.s.data, c.s.len) == Str("(null)"));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`FmtKind`](../FmtKind.md) | The kind that each constructor sets. |
  /// | [`FmtString`](../FmtString.md) | The directives that accept each kind. |
  constexpr FmtArg() : u(0) {}
  constexpr FmtArg(bool v) : kind(FmtKind::Bool), size(1), u(v) {}
  constexpr FmtArg(char v) : kind(FmtKind::Char), size(1), i(v) {}
  constexpr FmtArg(signed char v) : kind(FmtKind::Int), size(sizeof(v)), i(v) {}
  constexpr FmtArg(short v) : kind(FmtKind::Int), size(sizeof(v)), i(v) {}
  constexpr FmtArg(int v) : kind(FmtKind::Int), size(sizeof(v)), i(v) {}
  constexpr FmtArg(long v) : kind(FmtKind::Int), size(sizeof(v)), i(v) {}
  constexpr FmtArg(long long v) : kind(FmtKind::Int), size(sizeof(v)), i(v) {}
  constexpr FmtArg(unsigned char v) : kind(FmtKind::Uint), size(sizeof(v)), u(v) {}
  constexpr FmtArg(unsigned short v) : kind(FmtKind::Uint), size(sizeof(v)), u(v) {}
  constexpr FmtArg(unsigned v) : kind(FmtKind::Uint), size(sizeof(v)), u(v) {}
  constexpr FmtArg(unsigned long v) : kind(FmtKind::Uint), size(sizeof(v)), u(v) {}
  constexpr FmtArg(unsigned long long v) : kind(FmtKind::Uint), size(sizeof(v)), u(v) {}
  constexpr FmtArg(const u128& v) : kind(FmtKind::Uint128), size(16), w{v.lo, v.hi} {}
  constexpr FmtArg(const i128& v) : kind(FmtKind::Int128), size(16), w{v.lo, v.hi} {}
  constexpr FmtArg(const Uuid& v) : kind(FmtKind::Id), size(16), w{v.value.lo, v.value.hi} {}
  constexpr FmtArg(f32 v) : kind(FmtKind::Float), f(v) {}
  constexpr FmtArg(f64 v) : kind(FmtKind::Float), f(v) {}
  constexpr FmtArg(Str v) : kind(FmtKind::Chars), s{v.data(), v.size()} {}
  constexpr FmtArg(const char* v) : FmtArg(v ? Str(v) : Str("(null)")) {}
  inline FmtArg(const StrBuf& v);
  constexpr FmtArg(const void* v) : kind(FmtKind::Ptr), p(v) {}
  constexpr FmtArg(decltype(nullptr)) : kind(FmtKind::Ptr), p(nullptr) {}
};

/// @page FmtSink
/// A `FmtSink` is where [`format`](format.md) sends its text. `format` calls `write` once for each piece of text, in order, with `ctx` as the first argument. The pieces together are the whole output, and no zero byte is sent.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `void (*write)(void* ctx, Str text)` | Called with `ctx` and each piece of text in order. The `Str` is valid only during the call. |
/// | `void* ctx` | Passed to `write` unchanged. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`format`](format.md) | Formats text into a `FmtSink`. |
///
/// ## Notes
///
/// A lambda with no captures converts to the function pointer that `write` needs.
///
/// ## Example
///
/// ```cpp
/// usize total = 0;
/// FmtSink count{[](void* ctx, Str text) { *static_cast<usize*>(ctx) += text.size(); }, &total};
///
/// const FmtArg args[] = {12345, Str("abc")};
/// format(count, "%d-%s", args);
/// OAT_ASSERT(total == 9);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FmtArg`](FmtArg.md) | One argument for `format`. |
/// | [`format_into`](format_into.md) | Formats into an array of `char` without a sink of your own. |
struct FmtSink {
  void (*write)(void* ctx, Str text);
  void* ctx;
};

namespace detail {

struct FmtSpec {
  bool left = false, plus = false, space = false, alt = false, zero = false;
  bool star_width = false, star_precision = false;
  i32 width = -1;     // -1: none
  i32 precision = -1; // -1: none
  char conv = 0;      // 0: not a directive
};

// Reads the directive that follows the '%' before fmt[i]. Returns the index
// after it.
constexpr usize fmt_parse(Str fmt, usize i, FmtSpec* out) {
  FmtSpec s;
  for (; i < fmt.size(); ++i) {
    char c = fmt[i];
    if (c == '-') s.left = true;
    else if (c == '+') s.plus = true;
    else if (c == ' ') s.space = true;
    else if (c == '#') s.alt = true;
    else if (c == '0') s.zero = true;
    else break;
  }
  auto number = [&](i32* value, bool* star) {
    if (i < fmt.size() && fmt[i] == '*') {
      *star = true;
      ++i;
      return;
    }
    for (; i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9'; ++i) {
      if (*value < 0) *value = 0;
      if (*value < 100000) *value = *value * 10 + (fmt[i] - '0');
    }
  };
  number(&s.width, &s.star_width);
  if (i < fmt.size() && fmt[i] == '.') {
    ++i;
    s.precision = 0;
    number(&s.precision, &s.star_precision);
  }
  // C's length modifiers are accepted and mean nothing: the argument has a type.
  while (i < fmt.size() && (fmt[i] == 'h' || fmt[i] == 'l' || fmt[i] == 'z' || fmt[i] == 'j' ||
                            fmt[i] == 't' || fmt[i] == 'L'))
    ++i;
  if (i < fmt.size()) {
    char c = fmt[i];
    for (char known : Str("sdiuxXobcfFeEgGaAp%"))
      if (c == known) s.conv = c;
    if (s.conv) ++i;
  }
  *out = s;
  return i;
}

constexpr bool fmt_accepts(char conv, FmtKind k) {
  bool wide = k == FmtKind::Int128 || k == FmtKind::Uint128;
  bool integer = k == FmtKind::Int || k == FmtKind::Uint;
  switch (conv) {
  case 's': return k == FmtKind::Chars || k == FmtKind::Bool || k == FmtKind::Id;
  case 'd':
  case 'i':
  case 'u': return integer || wide || k == FmtKind::Bool || k == FmtKind::Char;
  case 'x':
  case 'X':
  case 'o':
  case 'b': return integer || wide || k == FmtKind::Char;
  case 'c': return integer || k == FmtKind::Char;
  case 'p': return k == FmtKind::Ptr || k == FmtKind::Chars;
  default: return k == FmtKind::Float;
  }
}

// What is wrong with a format string. Calling one of these while a format
// string is checked is the compile error; the name is the message.
void fmt_error_unknown_directive();
void fmt_error_more_directives_than_arguments();
void fmt_error_more_arguments_than_directives();
void fmt_error_argument_type_does_not_fit_directive();
void fmt_error_star_needs_an_integer_argument();

constexpr void fmt_check(Str fmt, const FmtKind* kinds, usize count) {
  usize arg = 0;
  for (usize i = 0; i < fmt.size();) {
    if (fmt[i++] != '%') continue;
    FmtSpec s;
    i = fmt_parse(fmt, i, &s);
    if (!s.conv) return fmt_error_unknown_directive();
    if (s.conv == '%') continue;
    for (u32 star = 0; star < u32{s.star_width} + u32{s.star_precision}; ++star) {
      if (arg >= count) return fmt_error_more_directives_than_arguments();
      FmtKind k = kinds[arg++];
      if (k != FmtKind::Int && k != FmtKind::Uint) return fmt_error_star_needs_an_integer_argument();
    }
    if (arg >= count) return fmt_error_more_directives_than_arguments();
    if (!fmt_accepts(s.conv, kinds[arg++])) return fmt_error_argument_type_does_not_fit_directive();
  }
  if (arg != count) fmt_error_more_arguments_than_directives();
}

// The kind an argument of type T becomes: the overload that FmtArg's
// constructors would pick, read from the size of what it returns.
template <FmtKind K>
using FmtProbe = char (&)[static_cast<usize>(K) + 1];
FmtProbe<FmtKind::Bool> fmt_probe(bool);
FmtProbe<FmtKind::Char> fmt_probe(char);
FmtProbe<FmtKind::Int> fmt_probe(signed char);
FmtProbe<FmtKind::Int> fmt_probe(short);
FmtProbe<FmtKind::Int> fmt_probe(int);
FmtProbe<FmtKind::Int> fmt_probe(long);
FmtProbe<FmtKind::Int> fmt_probe(long long);
FmtProbe<FmtKind::Uint> fmt_probe(unsigned char);
FmtProbe<FmtKind::Uint> fmt_probe(unsigned short);
FmtProbe<FmtKind::Uint> fmt_probe(unsigned);
FmtProbe<FmtKind::Uint> fmt_probe(unsigned long);
FmtProbe<FmtKind::Uint> fmt_probe(unsigned long long);
FmtProbe<FmtKind::Uint128> fmt_probe(const u128&);
FmtProbe<FmtKind::Int128> fmt_probe(const i128&);
FmtProbe<FmtKind::Id> fmt_probe(const Uuid&);
FmtProbe<FmtKind::Float> fmt_probe(f32);
FmtProbe<FmtKind::Float> fmt_probe(f64);
FmtProbe<FmtKind::Chars> fmt_probe(Str);
FmtProbe<FmtKind::Chars> fmt_probe(const char*);
FmtProbe<FmtKind::Chars> fmt_probe(const StrBuf&);
FmtProbe<FmtKind::Ptr> fmt_probe(const void*);
FmtProbe<FmtKind::Ptr> fmt_probe(decltype(nullptr));

template <class T>
constexpr FmtKind fmt_kind = static_cast<FmtKind>(sizeof(fmt_probe(*static_cast<const T*>(nullptr))) - 1);

// Keeps a parameter out of template argument deduction.
template <class T>
struct FmtSame {
  using type = T;
};

void print_args(bool to_stderr, Str fmt, Span<const FmtArg> args);
Str format_into_args(Span<char> out, Str fmt, Span<const FmtArg> args);

} // namespace detail

/// @page FmtString
/// A `FmtString` holds a format string and checks it against the types `Args` when the program is compiled. It is made from a string literal through a `consteval` constructor. A mistake in the format stops the build, and the compiler's error names the mistake.
///
/// [`print`](print.md), [`eprint`](eprint.md), [`format_into`](format_into.md) and [`StrBuf::appendf`](StrBuf/appendf.md) take their format as a [`Fmt<Args...>`](Fmt.md), which is a `FmtString`. The directives below are the same for [`format`](format.md) and [`StrBuf::append_format`](StrBuf/append_format.md), which check the format as it runs instead.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Args` | The types of the arguments, in order. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Str text` | The format string, without the zero byte at the end of the literal. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](FmtString/FmtString.md) | Makes the format from a string literal and checks it against `Args`. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`print`](print.md) | Formats text to standard output. |
/// | [`eprint`](eprint.md) | Formats text to standard error. |
/// | [`format_into`](format_into.md) | Formats text into an array of `char` that you supply. |
///
/// ## Notes
///
/// ### Directives
///
/// The directives are those of C's `printf`. The type of each argument comes from the argument itself, so a directive does not name a type. The table lists the types that each directive accepts.
///
/// | Directive | Accepts | Prints |
/// | --- | --- | --- |
/// | `%s` | `Str`, `const char*`, `StrBuf` | The text. A `Str` prints exactly `size()` bytes. A null `const char*` prints `(null)`. |
/// | `%s` | `bool` | `true` or `false`. |
/// | `%s` | `Uuid` | The 36-character lowercase text of the id. |
/// | `%d`, `%i`, `%u` | Any integer type, `u128`, `i128`, `bool`, `char` | The value in decimal. A negative value prints with its sign under all three directives, and a `bool` prints as `0` or `1`. |
/// | `%x`, `%X` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in hexadecimal. `%X` uses capital letters. |
/// | `%o` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in octal. |
/// | `%b` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in binary. |
/// | `%c` | `char`, any integer type | A `char` prints as that one byte. An integer is read as a Unicode code point and printed as UTF-8, or as U+FFFD if it is not a valid code point. |
/// | `%f`, `%F`, `%e`, `%E`, `%g`, `%G`, `%a`, `%A` | `f32`, `f64` | The number, as C's `snprintf` prints it. |
/// | `%p` | `const void*` and other pointers, `nullptr`, `Str`, `const char*`, `StrBuf` | The address, as C's `snprintf` prints `%p`. For text, the address of its first character. |
/// | `%%` | Nothing | A percent sign. |
///
/// "Any integer type" means `signed char`, `short`, `int`, `long`, `long long` and their unsigned forms, so `i8` to `u64`. A `u128` or an `i128` is not accepted by `%c`, and a `bool` is not accepted by `%x`, `%X`, `%o`, `%b` or `%c`.
///
/// C's length modifiers `h`, `l`, `z`, `j`, `t` and `L` are accepted between the `%` and the letter and mean nothing.
///
/// ### Flags, width and precision
///
/// | Part | Where | Effect |
/// | --- | --- | --- |
/// | `-` | Flag | Pads on the right instead of the left. |
/// | `+` | Flag | Prints `+` before a number that is not negative under `%d`, `%i` and `%u`. Unlike C, the plus also shows for an unsigned value. |
/// | space | Flag | Prints a space before a number that is not negative under `%d`, `%i` and `%u`, when `+` is not given. Unlike C, the space also shows for an unsigned value. |
/// | `#` | Flag | Adds `0x` to `%x`, `0X` to `%X` and `0b` to `%b` when the value is not zero, and a leading `0` to `%o`. For floating-point directives the flag means what it means in C. |
/// | `0` | Flag | Pads a number with zeros instead of spaces. The flag is ignored when `-` is given, and for integers it is ignored when a precision is given. |
/// | width | A number after the flags | The least number of characters to print. Shorter output is padded with spaces, or zeros with the `0` flag. |
/// | `*` as width | In place of the number | Takes the width from the next argument, which must be an integer. A negative width pads on the right, as the `-` flag does. |
/// | `.`precision | A `.` and a number after the width | For `%s`, the most characters of the text to print. For integers, the least number of digits. For `%f` and `%e`, the digits after the point; for `%g`, the significant digits. A `.` with no number is a precision of zero. |
/// | `*` as precision | After the `.`, in place of the number | Takes the precision from the next argument, which must be an integer. A negative precision counts as none. |
///
/// A `*` reads its argument before the argument of the directive. A width or precision that comes from a `*` is limited to 100000. For a number that is printed through C's `snprintf`, which is every number except `%b` and 128-bit values, the width is limited to 480 and the precision to 100.
///
/// ### Compile errors
///
/// A mistake in the format calls a function that is not `constexpr` while the constructor runs. The compiler's error names that function, and the name says what is wrong.
///
/// | In the compiler's error | The mistake |
/// | --- | --- |
/// | `fmt_error_argument_type_does_not_fit_directive` | A directive does not accept the type of its argument. |
/// | `fmt_error_more_directives_than_arguments` | An argument is missing. |
/// | `fmt_error_more_arguments_than_directives` | An argument has no directive. |
/// | `fmt_error_unknown_directive` | A letter that is not a directive follows a `%`, or the format ends with a `%`. |
/// | `fmt_error_star_needs_an_integer_argument` | The argument for a `*` is not an integer type. |
///
/// ## Example
///
/// ```cpp
/// FmtString<Str, int> line = "%-8s %3d\n";
/// OAT_ASSERT(line.text.size() == 9);
/// print(line, Str("apples"), 12);   // apples    12
///
/// print("[%*d] [%.2s] [%#b]\n", 5, 42, "abc", 5u);   // [   42] [ab] [0b101]
/// ```
///
/// ```cpp fails="fmt_error_argument_type_does_not_fit_directive"
/// print("%d\n", "not a number");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Fmt`](Fmt.md) | The `FmtString` to use as a parameter of your own function. |
/// | [`format`](format.md) | Formats with a format that is checked as it runs. |
/// | [`FmtArg`](FmtArg.md) | Holds one argument of a format call. |
template <class... Args>
struct FmtString {
  Str text;
  /// @page FmtString/FmtString
  /// ```cpp nocheck
  /// template <usize N>
  /// consteval FmtString(const char (&literal)[N]);
  /// ```
  ///
  /// Makes a [`FmtString`](../FmtString.md) from a string literal and checks it against the argument types `Args`. The constructor is `consteval`, so the check runs when the program is compiled, and a format with a mistake does not compile. The table of mistakes and the names the compiler shows for them is on the page of [`FmtString`](../FmtString.md#compile-errors).
  ///
  /// The constructor is not `explicit`, so a string literal converts to a `FmtString` wherever one is expected. That is how `print("%d\n", n)` checks its format.
  ///
  /// ## Template parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `N` | The size of the array, counting the zero byte at the end of the literal. |
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `literal` | The format. `text` is set to its first `N - 1` characters. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FmtString<u32, f64> row = "%u: %.1f\n";
  /// OAT_ASSERT(row.text == Str("%u: %.1f\n"));
  /// print(row, 7u, 2.5);   // 7: 2.5
  /// ```
  ///
  /// ```cpp fails="fmt_error_more_directives_than_arguments"
  /// FmtString<int> two = "%d and %d";
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Fmt`](../Fmt.md) | The `FmtString` type that `print` and the other functions take. |
  template <usize N>
  consteval FmtString(const char (&literal)[N]) : text(literal, N - 1) {
    const FmtKind kinds[] = {detail::fmt_kind<Args>..., FmtKind::None};
    detail::fmt_check(text, kinds, sizeof...(Args));
  }
};

/// @page Fmt
/// `Fmt<Args...>` is a [`FmtString<Args...>`](FmtString.md) in which `Args` is not deduced from the format. [`print`](print.md), [`eprint`](eprint.md), [`format_into`](format_into.md) and [`StrBuf::appendf`](StrBuf/appendf.md) take their format as a `Fmt<Args...>`, so `Args` is deduced from the arguments alone, and the format is then checked against them.
///
/// Use `Fmt<Args...>` as the format parameter of a function of your own that takes `const Args&... args` and passes them on. The caller's format is checked against the caller's arguments when the program is compiled.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Args` | The types of the arguments, in order. |
///
/// ## Example
///
/// ```cpp decl
/// template <class... Args>
/// void warn(Fmt<Args...> fmt, const Args&... args) {
///   eprint("warning: ");
///   eprint(fmt, args...);
///   eprint("\n");
/// }
/// ```
///
/// ```cpp
/// warn("%s has %d lives left", "player", 3);   // warning: player has 3 lives left
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FmtString`](FmtString.md) | The type that `Fmt` names, and the list of directives. |
/// | [`eprint`](eprint.md) | Formats text to standard error. |
template <class... Args>
using Fmt = FmtString<typename detail::FmtSame<Args>::type...>;

/// @page format
/// Formats `args` by the directives in `fmt` and passes the text to `sink` one piece at a time. The directives are those of [`print`](print.md). The format is checked as it runs, not when the program is compiled, so `fmt` need not be a string literal.
///
/// [`print`](print.md), [`eprint`](eprint.md), [`format_into`](format_into.md) and [`StrBuf::append_format`](StrBuf/append_format.md) all call `format` with a sink of their own.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `sink` | Receives the text. `sink.write` is called with `sink.ctx` and one piece of text, as many times as needed, in order. |
/// | `fmt` | The format. The page of [`print`](print.md#format-directives) lists the directives. |
/// | `args` | The arguments, one [`FmtArg`](FmtArg.md) for each value and each `*`. |
///
/// ## Preconditions
///
/// Asserts that every directive is known, that there is an argument for every directive and every `*`, that the argument of each `*` is an integer, that each argument is accepted by its directive, and that every argument is used.
///
/// In a build without asserts, a directive that is unknown, has no argument or does not accept its argument prints nothing, and the rest of the format is still printed. A `*` without an integer argument counts as zero. Arguments that are left over are ignored.
///
/// ## Notes
///
/// `format` allocates nothing. To measure the text before writing it, call `format` once with a sink that adds up the sizes of the pieces, as `StrBuf::append_format` does.
///
/// ## Example
///
/// ```cpp
/// usize length = 0;
/// FmtSink counter{[](void* ctx, Str text) { *static_cast<usize*>(ctx) += text.size(); }, &length};
///
/// Str fmt = "%s scored %d";            // need not be a literal
/// const FmtArg args[] = {"Ada", 42};
/// format(counter, fmt, args);
/// OAT_ASSERT(length == 13);            // "Ada scored 42"
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FmtSink`](FmtSink.md) | The function and context that receive the text. |
/// | [`FmtArg`](FmtArg.md) | One argument. |
/// | [`StrBuf::append_format`](StrBuf/append_format.md) | Formats into a growable buffer, checked at run time. |
/// | [`print`](print.md) | Formats with a format that is checked when the program is compiled. |
void format(FmtSink sink, Str fmt, Span<const FmtArg> args);

/// @page print
/// Formats `args` by the directives in `fmt` and writes the text to standard output. The directives are those of C's `printf`, but the type of each argument comes from the argument itself, so a directive needs no length modifier such as `l` or `ll`.
///
/// The format is checked against the types of `args` when the program is compiled. A directive that does not accept the type of its argument, a missing argument or an extra argument stops the build. [`FmtString`](FmtString.md) lists the errors that the compiler reports.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Args` | The types of the arguments. Each type must convert to a [`FmtArg`](FmtArg.md). |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fmt` | The format, a string literal. Characters other than directives are printed as they are. |
/// | `args` | The values for the directives, in order. A `*` in a directive takes one argument before the value. |
///
/// ## Format directives
///
/// A directive is a `%`, then flags, a width, a precision, an optional length modifier and a letter, in that order. Only the `%` and the letter are required.
///
/// | Directive | Accepts | Prints |
/// | --- | --- | --- |
/// | `%s` | `Str`, `const char*`, `StrBuf` | The text. A `Str` prints exactly `size()` bytes. A null `const char*` prints `(null)`. |
/// | `%s` | `bool` | `true` or `false`. |
/// | `%s` | `Uuid` | The 36 characters of its text, in lower case. |
/// | `%d`, `%i`, `%u` | Any integer type, `u128`, `i128`, `bool`, `char` | The value in decimal. A negative value prints with its sign under all three letters. A `bool` prints as `0` or `1`, and a `char` as the number of its code. |
/// | `%x`, `%X` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in hexadecimal, so an `i8` of -1 prints `ff`. `%X` uses capital letters. |
/// | `%o` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in octal. |
/// | `%b` | Any integer type, `u128`, `i128`, `char` | The bits of the value at the width of its own type, in binary. |
/// | `%c` | `char`, any integer type | A `char` prints as that one byte. An integer is read as a Unicode code point and printed as its UTF-8 bytes, or as U+FFFD if it is not a Unicode scalar value. |
/// | `%f`, `%F`, `%e`, `%E`, `%g`, `%G`, `%a`, `%A` | `f32`, `f64` | The number, as C's `snprintf` prints it. |
/// | `%p` | Any pointer, `nullptr`, `Str`, `const char*`, `StrBuf` | The address, as C's `snprintf` prints `%p`. For text, the address of its first character. |
/// | `%%` | No argument | A percent sign. |
///
/// "Any integer type" means `signed char`, `short`, `int`, `long`, `long long` and their unsigned forms, which covers `i8` to `u64`. A `u128` or an `i128` is not accepted by `%c`. A `bool` is not accepted by `%x`, `%X`, `%o`, `%b` or `%c`.
///
/// C's length modifiers `h`, `l`, `z`, `j`, `t` and `L` may stand before the letter, and they change nothing.
///
/// ### Flags, width and precision
///
/// | Part | Where | Effect |
/// | --- | --- | --- |
/// | `-` | Flag | Pads on the right instead of the left. |
/// | `+` | Flag | Prints `+` before a number that is not negative. Unlike C, `%d`, `%i` and `%u` show the plus for an unsigned value too. |
/// | space | Flag | Prints a space before a number that is not negative, when `+` is not given. Unlike C, `%d`, `%i` and `%u` show the space for an unsigned value too. |
/// | `#` | Flag | Adds `0x` to `%x`, `0X` to `%X` and `0b` to `%b` when the value is not zero, and a leading `0` to `%o`. For the floating-point letters it means what it means in C. |
/// | `0` | Flag | Pads a number with zeros instead of spaces. The flag is ignored when `-` is given, and for an integer it is ignored when a precision is given. Text is always padded with spaces. |
/// | width | A number after the flags | The least number of characters to print. Shorter output is padded with spaces, or with zeros under the `0` flag. |
/// | `*` as width | In place of the number | Takes the width from the next argument, which must be an integer. A negative width pads on the right, as the `-` flag does. |
/// | `.`precision | A `.` and a number after the width | For `%s`, the most bytes of the text to print. For an integer, the least number of digits. For `%f` and `%e`, the digits after the point, and for `%g`, the significant digits. A `.` with no number is a precision of zero. |
/// | `*` as precision | After the `.`, in place of the number | Takes the precision from the next argument, which must be an integer. A negative precision counts as none. |
///
/// A `*` reads its argument before the argument of the directive. A width or a precision that comes from a `*` is limited to 100000. A number that is printed through C's `snprintf` has its width limited to 480 and its precision to 100. Every number goes through `snprintf` except `%b`, the 128-bit types, and an unsigned value under `%d`, `%i` or `%u` with the `+` or space flag.
///
/// ## Notes
///
/// `print` allocates nothing. The text goes to the C stream `stdout` through `fwrite`, collected in a buffer of 1024 bytes on the stack, so that a call that prints up to 1024 bytes makes one `fwrite`. `print` does not flush `stdout`.
///
/// The format must be a string literal. To format with a format that is only known at run time, use [`format`](format.md) or [`StrBuf::append_format`](StrBuf/append_format.md), which check it as they run. To write a function of your own that takes a format and passes it on, give it a parameter of type [`Fmt<Args...>`](Fmt.md).
///
/// A directive that does not fit its argument does not compile:
///
/// ```cpp fails="fmt_error_argument_type_does_not_fit_directive"
/// print("%d\n", "seven");
/// ```
///
/// ## Example
///
/// ```cpp
/// print("%s has %d items\n", Str("cart"), 3);               // cart has 3 items
/// print("[%-6s] [%6.2f] [%#x]\n", "ok", 3.14159, 255u);      // [ok    ] [  3.14] [0xff]
/// print("%08b %x %c %s\n", u8{5}, i8{-1}, 0x263A, true);    // 00000101 ff ☺ true
/// print("[%*d] [%.*s] 100%%\n", 4, 7, 3, "abcdef");          // [   7] [abc] 100%
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`eprint`](eprint.md) | Writes to standard error instead. |
/// | [`format_into`](format_into.md) | Writes into an array of your own. |
/// | [`StrBuf::appendf`](StrBuf/appendf.md) | Adds the text to a growable buffer. |
/// | [`format`](format.md) | Formats with a format that is checked at run time. |
/// | [`Fmt`](Fmt.md) | The format parameter for a function that passes a format on. |
template <class... Args>
void print(Fmt<Args...> fmt, const Args&... args) {
  const FmtArg list[] = {FmtArg(args)..., FmtArg()};
  detail::print_args(false, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
}

/// @page eprint
/// Formats `args` by the directives in `fmt` and writes the text to standard error. The directives, and the check of the format against the types of `args` when the program is compiled, are those of [`print`](print.md).
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Args` | The types of the arguments. Each type must convert to a [`FmtArg`](FmtArg.md). |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fmt` | The format, a string literal. The page of [`print`](print.md#format-directives) lists the directives. |
/// | `args` | The values for the directives, in order. |
///
/// ## Notes
///
/// `eprint` allocates nothing. The text goes to the C stream `stderr` through `fwrite`, collected in a buffer of 1024 bytes on the stack, so that a call that prints up to 1024 bytes makes one `fwrite`.
///
/// ## Example
///
/// ```cpp
/// Str path = "save/slot1.dat";
/// i32 code = 2;
/// eprint("error: cannot open %s (code %d)\n", path, code);   // error: cannot open save/slot1.dat (code 2)
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`print`](print.md) | Writes to standard output, and lists the directives. |
/// | [`format_into`](format_into.md) | Writes into an array of your own. |
/// | [`Fmt`](Fmt.md) | The format parameter for a function that passes a format on. |
template <class... Args>
void eprint(Fmt<Args...> fmt, const Args&... args) {
  const FmtArg list[] = {FmtArg(args)..., FmtArg()};
  detail::print_args(true, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
}

/// @page format_into
/// Formats `args` by the directives in `fmt` into `out` and writes a zero byte after the text. Text that does not fit is cut off, so that the text and the zero byte take at most `out.size()` bytes. The directives, and the check of the format against the types of `args` when the program is compiled, are those of [`print`](print.md).
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Args` | The types of the arguments. Each type must convert to a [`FmtArg`](FmtArg.md). |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `out` | The array to write into. An array of `char` converts to it. |
/// | `fmt` | The format, a string literal. The page of [`print`](print.md#format-directives) lists the directives. |
/// | `args` | The values for the directives, in order. |
///
/// ## Return value
///
/// A [`Str`](../base/Str.md) that views the text in `out`, without the zero byte. If `out` is empty, nothing is written, not even the zero byte, and the result is empty.
///
/// ## Notes
///
/// `format_into` allocates nothing. Use it for text that is used at once and has a known greatest length, such as a label. The result views `out`, so it is valid as long as `out` is.
///
/// The text is cut at a byte, so a UTF-8 character at the end can be cut in two.
///
/// ## Example
///
/// ```cpp
/// char buf[8];
/// Str text = format_into(buf, "%d-%d", 1234, 5678);
/// OAT_ASSERT(text == Str("1234-56"));   // 7 characters, then the zero byte
/// OAT_ASSERT(buf[7] == '\0');
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`print`](print.md) | Writes to standard output, and lists the directives. |
/// | [`StrBuf::appendf`](StrBuf/appendf.md) | Formats into a buffer that grows to fit the text. |
/// | [`format`](format.md) | Sends the text to a function of your own. |
template <class... Args>
Str format_into(Span<char> out, Fmt<Args...> fmt, const Args&... args) {
  const FmtArg list[] = {FmtArg(args)..., FmtArg()};
  return detail::format_into_args(out, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
}

// A growable character buffer that is always NUL-terminated.
struct StrBuf {
  char* data = nullptr;
  u32 len = 0; // not counting the terminator
  u32 cap = 0; // bytes allocated, including room for the terminator

  /// @page StrBuf/append
  /// Adds the characters of `s` at the end of the [`StrBuf`](../StrBuf.md), and writes a zero byte after them. The buffer grows from `a` if it has no room.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The characters to add. `s` may contain zero bytes, which are copied like any other byte. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `s` is empty or does not point into the buffer's own memory.
  ///
  /// ## Notes
  ///
  /// Growing can move the characters, so `s` must not be a view of the same buffer. To repeat a buffer's text, copy the text somewhere else first.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf greeting;
  /// greeting.append("hello", h);
  /// greeting.append(Str(", world"), h);
  /// OAT_ASSERT(greeting.view() == Str("hello, world"));
  /// greeting.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`append_char`](append_char.md) | Adds one character. |
  /// | [`appendf`](appendf.md) | Adds formatted text. |
  void append(Str s, Allocator& a);
  /// @page StrBuf/append_char
  /// Adds the one character `c` at the end of the [`StrBuf`](../StrBuf.md), and writes a zero byte after it. The buffer grows from `a` if it has no room.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `c` | The character to add. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf row;
  /// for (u32 i = 0; i < 3; ++i) row.append_char('#', h);
  /// OAT_ASSERT(row.view() == Str("###"));
  /// row.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`append`](append.md) | Adds a whole `Str`. |
  /// | [`utf8_encode`](../utf8_encode.md) | Writes a code point as the bytes to add. |
  void append_char(char c, Allocator& a);
  /// @page StrBuf/append_int
  /// Adds `v` in decimal at the end of the [`StrBuf`](../StrBuf.md), with a `-` in front if it is negative, and writes a zero byte after it. The most negative `i64` is written correctly.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The number to add. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf text;
  /// text.append_int(-42, h);
  /// text.append_char(' ', h);
  /// text.append_int(-9223372036854775807 - 1, h);
  /// OAT_ASSERT(text.view() == Str("-42 -9223372036854775808"));
  /// text.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`append_uint`](append_uint.md) | Adds an unsigned number. |
  /// | [`parse_int`](../parse_int.md) | Reads a number back from text. |
  void append_int(i64 v, Allocator& a);
  /// @page StrBuf/append_uint
  /// Adds `v` in decimal at the end of the [`StrBuf`](../StrBuf.md), and writes a zero byte after it.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The number to add. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf text;
  /// text.append_uint(0, h);
  /// text.append_char('/', h);
  /// text.append_uint(~u64{0}, h);
  /// OAT_ASSERT(text.view() == Str("0/18446744073709551615"));
  /// text.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`append_int`](append_int.md) | Adds a signed number. |
  /// | [`appendf`](appendf.md) | Adds a number with a width, padding or another base. |
  void append_uint(u64 v, Allocator& a);
  /// @page StrBuf/append_float
  /// Adds the shortest text that reads back as the same `v` at the end of the [`StrBuf`](../StrBuf.md), and writes a zero byte after it. The text is what `std::to_chars` writes for an `f64` when no format is given.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The number to add. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Notes
  ///
  /// The text reads back as `v` with [`parse_float`](../parse_float.md). To choose the number of digits, use [`appendf`](appendf.md) with `%f`, `%e` or `%g`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf text;
  /// text.append_float(0.1, h);
  /// text.append_char(' ', h);
  /// text.append_float(1e20, h);
  /// OAT_ASSERT(text.view() == Str("0.1 1e+20"));
  ///
  /// Result<f64> back = parse_float(text.view().substr(0, 3));
  /// OAT_ASSERT(back && *back == 0.1);
  /// text.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`parse_float`](../parse_float.md) | Reads the number back. |
  /// | [`appendf`](appendf.md) | Adds a number with a chosen precision. |
  void append_float(f64 v, Allocator& a);
  /// @page StrBuf/appendf
  /// Formats `args` by `fmt` and adds the text at the end of the [`StrBuf`](../StrBuf.md), with a zero byte after it. The format is checked against the types of `args` when the program is compiled, so a directive that does not fit its argument does not compile. The directives are listed on the page of [`FmtString`](../FmtString.md).
  ///
  /// ## Template parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `Args` | The types of the arguments, deduced from `args`. |
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator of the buffer. |
  /// | `fmt` | The format, a string literal. |
  /// | `args` | The values for the directives in `fmt`, in order. |
  ///
  /// ## Notes
  ///
  /// `appendf` calls [`append_format`](append_format.md), which measures the text first and grows the buffer once. An argument must not be the buffer itself or a view of its text, because growing can move the characters.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf report;
  /// report.appendf(h, "%-6s|%5.1f|%#x\n", "cpu", 87.5, 255u);
  /// report.appendf(h, "%-6s|%5.1f|%#x\n", "disk", 3.5, 16u);
  /// print("%s", report);
  /// // cpu   | 87.5|0xff
  /// // disk  |  3.5|0x10
  /// report.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`append_format`](append_format.md) | Adds formatted text with a format that is checked as it runs. |
  /// | [`format_into`](../format_into.md) | Formats into an array of `char` instead. |
  template <class... Args>
  void appendf(Allocator& a, Fmt<Args...> fmt, const Args&... args) {
    const FmtArg list[] = {FmtArg(args)..., FmtArg()};
    append_format(a, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
  }
  /// @page StrBuf/append_format
  /// Formats `args` by `fmt` and adds the text at the end of the [`StrBuf`](../StrBuf.md), with a zero byte after it. The format is checked as it runs, as [`format`](../format.md) checks it, so `fmt` can be text that is made while the program runs. The directives are listed on the page of [`FmtString`](../FmtString.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator of the buffer. |
  /// | `fmt` | The format. |
  /// | `args` | The arguments, one [`FmtArg`](../FmtArg.md) for each value and each `*`. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that every directive is known, that there is an argument for every directive and every `*`, that each argument fits its directive, and that every argument is used. In a build without asserts, a directive that is unknown or does not fit its argument adds nothing, and the rest of the format is still added.
  ///
  /// ## Notes
  ///
  /// `append_format` runs the format twice: once to measure the text and once to write it. The buffer grows at most once in between. An argument must not be a view of the buffer's own text.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Str fmt = "%s=%d";   // could come from a file
  /// const FmtArg args[] = {Str("level"), 4};
  ///
  /// StrBuf line;
  /// line.append_format(h, fmt, args);
  /// OAT_ASSERT(line.view() == Str("level=4"));
  /// line.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`appendf`](appendf.md) | Adds formatted text with a format checked when the program is compiled. |
  /// | [`format`](../format.md) | Sends formatted text to a `FmtSink`. |
  void append_format(Allocator& a, Str fmt, Span<const FmtArg> args);

  /// @page StrBuf/reserve
  /// Makes room in the [`StrBuf`](../StrBuf.md) for at least `chars` characters and the zero byte after them, so that adding text up to that length allocates nothing. The characters already in the buffer stay. The buffer allocates from `a` when `chars` is more than `len`, and also when the buffer has no memory yet, even if `chars` is zero.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `chars` | The number of characters the buffer must be able to hold, counting those it has. |
  /// | `a` | The allocator of the buffer. |
  ///
  /// ## Notes
  ///
  /// After `reserve`, `data` is not `nullptr` and holds a zero byte at `data[len]`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf line;
  /// line.reserve(80, h);
  /// OAT_ASSERT(line.cap >= 81 && line.len == 0);
  ///
  /// char* before = line.data;
  /// line.append("fits in the room already made", h);
  /// OAT_ASSERT(line.data == before);
  /// line.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Removes the characters and keeps the room. |
  /// | [`free`](free.md) | Gives the memory back. |
  void reserve(u32 chars, Allocator& a);

  /// @page StrBuf/view
  /// Returns the characters of the [`StrBuf`](../StrBuf.md) as a [`Str`](../../base/Str.md), without the zero byte.
  ///
  /// ## Return value
  ///
  /// A view of the `len` characters at `data`, or an empty view of `""` if the buffer has no memory.
  ///
  /// ## Notes
  ///
  /// The view is not valid after a call that adds text, `reserve` or `free`, because those can move or free the characters.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf text;
  /// OAT_ASSERT(text.view().empty());
  ///
  /// text.append("key = value", h);
  /// Str key, value;
  /// split_once(text.view(), '=', &key, &value);
  /// OAT_ASSERT(trim(key) == Str("key"));
  /// text.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`c_str`](c_str.md) | Returns the characters as a `const char*`. |
  Str view() const { return Str(data ? data : "", len); }
  /// @page StrBuf/c_str
  /// Returns the characters of the [`StrBuf`](../StrBuf.md) with the zero byte after them, for a function that takes a C string.
  ///
  /// ## Return value
  ///
  /// `data`, or `""` if the buffer has no memory. The result is never `nullptr`.
  ///
  /// ## Notes
  ///
  /// The pointer is not valid after a call that adds text, `reserve` or `free`, because those can move or free the characters. A zero byte inside the text ends the C string early.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf path;
  /// path.append("notes.txt", h);
  /// OAT_ASSERT(strlen(path.c_str()) == 9);
  /// path.free(h);
  ///
  /// StrBuf none;
  /// OAT_ASSERT(none.c_str()[0] == '\0');
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`view`](view.md) | Returns the characters as a `Str`. |
  /// | [`to_cstr`](../to_cstr.md) | Copies a `Str` into new memory with a zero byte after it. |
  const char* c_str() const { return data ? data : ""; }
  /// @page StrBuf/is_empty
  /// Tests whether the [`StrBuf`](../StrBuf.md) has no characters.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is zero.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf text;
  /// OAT_ASSERT(text.is_empty());
  /// text.append_char('x', h);
  /// OAT_ASSERT(!text.is_empty());
  /// text.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Makes the buffer empty. |
  bool is_empty() const { return len == 0; }

  /// @page StrBuf/clear
  /// Removes every character from the [`StrBuf`](../StrBuf.md) by setting `len` to zero, and writes a zero byte at the start if the buffer has memory. The memory stays allocated, so the buffer can be filled again without allocating.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf line;
  /// OAT_DEFER(line.free(h));
  /// for (i64 n = 1; n <= 3; ++n) {
  ///   line.clear();
  ///   line.appendf(h, "line %d", n);
  ///   print("%s\n", line);   // line 1, line 2, line 3
  /// }
  /// OAT_ASSERT(line.view() == Str("line 3"));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the memory back as well. |
  /// | [`is_empty`](is_empty.md) | Tests whether the buffer has no characters. |
  void clear() {
    len = 0;
    if (data) data[0] = '\0';
  }
  /// @page StrBuf/free
  /// Frees the memory of the [`StrBuf`](../StrBuf.md) to `a` and sets every member back to its default, so the buffer is empty and owns no memory. The buffer can be used again afterwards. Calling `free` on a buffer that owns no memory does nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator of the buffer, the one that every call that grew it was given. |
  ///
  /// ## Notes
  ///
  /// A pointer or a `Str` taken from `data`, `view()` or `c_str()` is not valid after `free`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrBuf name;
  /// name.append("temporary", h);
  /// name.free(h);
  /// OAT_ASSERT(name.data == nullptr && name.len == 0 && name.cap == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Removes the characters and keeps the memory. |
  /// | [`OAT_DEFER`](../../base/OAT_DEFER.md) | Runs `free` when the scope ends. |
  void free(Allocator& a) {
    a.free(data, cap);
    *this = StrBuf{};
  }
};

inline FmtArg::FmtArg(const StrBuf& v) : FmtArg(v.view()) {}

/// @page trim
/// Returns `s` without the ASCII whitespace at either end. The whitespace characters are the space, `\t`, `\n`, `\r`, `\v` and `\f`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The text to trim. |
///
/// ## Return value
///
/// A [`Str`](../base/Str.md) that views the part of `s` between the whitespace at its ends. The result is empty if `s` is empty or holds only whitespace.
///
/// ## Notes
///
/// `trim` copies nothing, so the result is valid as long as the text that `s` views. Whitespace inside the text is kept. Bytes outside ASCII, such as the UTF-8 of a no-break space, are not whitespace to `trim`.
///
/// ## Example
///
/// ```cpp
/// Str line = "\t volume = 80 \r\n";
/// OAT_ASSERT(trim(line) == Str("volume = 80"));
/// OAT_ASSERT(trim("   ").empty());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`split_once`](split_once.md) | Splits text at a character, often before trimming each part. |
/// | [`parse_int`](parse_int.md) | Reads an integer, and accepts no whitespace around it. |
Str trim(Str s);

/// @page split_once
/// Finds the first `sep` in `s`, sets `*left` to the text before it and `*right` to the text after it. The separator itself is in neither part.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The text to split. |
/// | `sep` | The character to split at. |
/// | `left` | Receives the text before the first `sep`, or the whole of `s` if there is none. Must not be null. The function does not check it. |
/// | `right` | Receives the text after the first `sep`, or an empty `Str` if there is none. Must not be null. The function does not check it. |
///
/// ## Return value
///
/// `true` if `s` has a `sep`, `false` if it has none.
///
/// ## Notes
///
/// Both parts view `s`, so they are valid as long as the text that `s` views. Only the first `sep` splits: any later `sep` stays in `*right`.
///
/// ## Complexity
///
/// Linear in the number of characters before the first `sep`.
///
/// ## Example
///
/// ```cpp
/// Str key, value;
/// bool found = split_once("name=Ada=Lovelace", '=', &key, &value);
/// OAT_ASSERT(found && key == Str("name") && value == Str("Ada=Lovelace"));
///
/// found = split_once("no separator", '=', &key, &value);
/// OAT_ASSERT(!found && key == Str("no separator") && value.empty());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`trim`](trim.md) | Removes the whitespace around each part. |
/// | [`parse_int`](parse_int.md) | Reads a part as an integer. |
bool split_once(Str s, char sep, Str* left, Str* right);

namespace detail {
// The value in two's complement, checked against an integer of `bits` bits.
Result<u64> parse_int_64(Str s, bool is_signed, u32 bits);
Result<u128> parse_int_128(Str s, bool is_signed);
} // namespace detail

/// @page parse_int
/// ```cpp nocheck
/// template <class T = i64>
/// [[nodiscard]] Result<T> parse_int(Str s);                            // (1)
/// template <>
/// [[nodiscard]] inline Result<u128> parse_int<u128>(Str s);            // (2)
/// template <>
/// [[nodiscard]] inline Result<i128> parse_int<i128>(Str s);            // (3)
/// ```
///
/// Reads the whole of `s` as a decimal integer of type `T`.
///
/// 1. Reads an integer of any type from `i8` to `u64`, or an `i64` when no type is named.
/// 2. Reads a [`u128`](../int128/u128.md).
/// 3. Reads an [`i128`](../int128/i128.md).
///
/// The text is an optional `+` or `-` followed by one or more decimal digits. Nothing may come before or after the number, not even whitespace.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the result: a signed or unsigned integer type, `u128` or `i128`. `i64` if it is not given. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The text to read. |
///
/// ## Return value
///
/// The value.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `s` is empty, holds only a sign, or has a character that is not a decimal digit after the sign. |
/// | `Error::OutOfRange` | The number is in the right form but does not fit `T`. |
///
/// ## Notes
///
/// An unsigned `T` accepts `-0`, which reads as 0, and returns `Error::OutOfRange` for any other negative number. The most negative value of a signed type is read correctly, so `parse_int<i8>("-128")` returns -128. Leading zeros are allowed.
///
/// A character that is not a digit is reported even after a number that is already too large, so `"99999999999999999999x"` gives `Error::InvalidArgument`.
///
/// ## Complexity
///
/// Linear in the length of `s`.
///
/// ## Example
///
/// ```cpp
/// Result<i64> a = parse_int("-42");
/// OAT_ASSERT(a && *a == -42);
///
/// Result<u8> b = parse_int<u8>("255");
/// OAT_ASSERT(b && *b == 255);
///
/// Result<u8> c = parse_int<u8>("256");
/// OAT_ASSERT(!c && c.error() == Error::OutOfRange);
///
/// Result<u32> d = parse_int<u32>(" 7");
/// OAT_ASSERT(!d && d.error() == Error::InvalidArgument);   // whitespace is not trimmed
///
/// Result<u128> e = parse_int<u128>("340282366920938463463374607431768211455");
/// OAT_ASSERT(e && *e == u128::from_halves(~u64{0}, ~u64{0}));   // the largest u128
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`parse_float`](parse_float.md) | Reads a floating-point number. |
/// | [`trim`](trim.md) | Removes whitespace before reading. |
/// | [`Result`](../base/Result.md) | The type it returns. |
template <class T = i64>
[[nodiscard]] Result<T> parse_int(Str s) {
  bool is_signed = static_cast<T>(-1) < static_cast<T>(1);
  Result<u64> bits = detail::parse_int_64(s, is_signed, sizeof(T) * 8);
  if (!bits) return err(bits.error());
  return static_cast<T>(*bits);
}
template <>
[[nodiscard]] inline Result<u128> parse_int<u128>(Str s) {
  return detail::parse_int_128(s, false);
}
template <>
[[nodiscard]] inline Result<i128> parse_int<i128>(Str s) {
  Result<u128> bits = detail::parse_int_128(s, true);
  if (!bits) return err(bits.error());
  return i128(*bits);
}
/// @page parse_float
/// Reads the whole of `s` as a floating-point number. The text is an optional `+` or `-`, then a decimal number with an optional point and an optional exponent such as `e-3`, or the words `inf`, `infinity` or `nan`. Nothing may come before or after the number, not even whitespace.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The text to read. |
///
/// ## Return value
///
/// The value, rounded to the nearest `f64`.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | `s` is empty, starts with whitespace, or is not a number in the form above from its first character to its last. |
/// | `Error::OutOfRange` | The number is too large for an `f64`. |
///
/// ## Notes
///
/// The function calls `std::from_chars` where the standard library has it for floating-point types. There, a number too close to zero for an `f64`, such as `1e-400`, also gives `Error::OutOfRange`, and a hexadecimal number such as `0x1p3` gives `Error::InvalidArgument`.
///
/// On a standard library without it, the function copies `s` and calls `strtod`. There, `s` of 128 characters or more gives `Error::InvalidArgument`, a number too close to zero reads as that tiny value or zero, hexadecimal numbers are accepted, and the decimal point is that of the C locale.
///
/// ## Example
///
/// ```cpp
/// Result<f64> a = parse_float("-2.5e3");
/// OAT_ASSERT(a && *a == -2500.0);
///
/// Result<f64> b = parse_float("+0.125");
/// OAT_ASSERT(b && *b == 0.125);
///
/// Result<f64> c = parse_float("3.5 ");
/// OAT_ASSERT(!c && c.error() == Error::InvalidArgument);
///
/// Result<f64> d = parse_float("1e400");
/// OAT_ASSERT(!d && d.error() == Error::OutOfRange);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`parse_int`](parse_int.md) | Reads an integer. |
/// | [`StrBuf::append_float`](StrBuf/append_float.md) | Writes the shortest text that `parse_float` reads back as the same value. |
/// | [`Result`](../base/Result.md) | The type it returns. |
[[nodiscard]] Result<f64> parse_float(Str s);

/// @page to_cstr
/// Allocates `s.size() + 1` bytes from `a`, copies the characters of `s` into them, writes a zero byte after the last one and returns the copy. Use it to pass a `Str` to a C function that wants a zero-terminated string.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The text to copy. It may be empty. |
/// | `a` | The allocator that the copy comes from. |
///
/// ## Return value
///
/// The copy, with a zero byte at `s.size()`. The caller owns the copy and frees it to `a` with a size of `s.size() + 1`.
///
/// ## Notes
///
/// A zero byte inside `s` is copied like any other, so a C function sees the text end there.
///
/// ## Example
///
/// ```cpp
/// Str name = Str("player one").substr(0, 6);
/// const char* c = to_cstr(name, h);
/// OAT_ASSERT(strcmp(c, "player") == 0);
/// h.free(const_cast<char*>(c), name.size() + 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`StrBuf::c_str`](StrBuf/c_str.md) | The zero-terminated text of a `StrBuf`, with no copy. |
/// | [`Allocator`](../memory/Allocator.md) | The interface that the copy comes from. |
const char* to_cstr(Str s, Allocator& a);

/// @page utf8_decode
/// Reads the code point whose UTF-8 encoding starts at `s[*index]`, moves `*index` past it and returns it. Called in a loop until `*index` reaches `s.size()`, it reads every code point of `s` in order.
///
/// Text that is not valid UTF-8 returns U+FFFD, the replacement character, and moves `*index` on by one byte only. Invalid text is a byte that cannot start a sequence, a sequence cut short by a byte that does not continue it or by the end of `s`, an overlong form, a surrogate, or a value above U+10FFFF.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `s` | The UTF-8 text. |
/// | `index` | On entry, the byte at which the code point starts. On return, the byte after it. |
///
/// ## Return value
///
/// The code point, from 0 to 0x10FFFF, or 0xFFFD for invalid text.
///
/// ## Preconditions
///
/// Asserts that `*index < s.size()`.
///
/// ## Notes
///
/// A U+FFFD that is written in the text as its three bytes returns 0xFFFD too and moves `*index` on by three. To tell it apart from invalid text, compare how far `*index` moved.
///
/// ## Example
///
/// ```cpp
/// Str text = "a\xC3\xA9\xE2\x82\xAC\xFF";   // a, é, €, then a byte that is not UTF-8
/// u32 i = 0;
/// OAT_ASSERT(utf8_decode(text, &i) == 'a' && i == 1);
/// OAT_ASSERT(utf8_decode(text, &i) == 0xE9 && i == 3);
/// OAT_ASSERT(utf8_decode(text, &i) == 0x20AC && i == 6);
/// OAT_ASSERT(utf8_decode(text, &i) == 0xFFFD && i == 7);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`utf8_encode`](utf8_encode.md) | Writes a code point as UTF-8. |
u32 utf8_decode(Str s, u32* index);

/// @page utf8_encode
/// Writes the UTF-8 encoding of `codepoint` into `out` and returns its length in bytes. A code point below 0x80 takes 1 byte, below 0x800 takes 2, below 0x10000 takes 3, and up to 0x10FFFF takes 4.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `codepoint` | The code point to encode. |
/// | `out` | Receives the bytes. It must have room for 4, and the bytes after the encoding are left as they were. No zero byte is written. |
///
/// ## Return value
///
/// The number of bytes written, from 1 to 4, or 0 if `codepoint` is not a Unicode scalar value: a surrogate from 0xD800 to 0xDFFF, or a value above 0x10FFFF. Nothing is written when the result is 0.
///
/// ## Example
///
/// ```cpp
/// char bytes[4];
/// u32 n = utf8_encode(0x20AC, bytes);              // the euro sign
/// OAT_ASSERT(Str(bytes, n) == Str("\xE2\x82\xAC"));
///
/// OAT_ASSERT(utf8_encode(0xD800, bytes) == 0);     // a surrogate
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`utf8_decode`](utf8_decode.md) | Reads a code point from UTF-8. |
/// | [`print`](print.md) | Its `%c` directive writes an integer as UTF-8. |
u32 utf8_encode(u32 codepoint, char out[4]);

// ---------------------------------------------------------------------------
// Interning
// ---------------------------------------------------------------------------

/// @page Sym
/// A `Sym` is the number that a [`StrTable`](StrTable.md) gives a string when the string is interned. Two `Sym` values from the same table are equal exactly when their strings are equal, so comparing two `Sym` values compares one `u32` instead of the characters. `Sym{0}` stands for the empty string in every table, and a `Sym` made with `{}` is `Sym{0}`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 id` | The number. Zero for the empty string, and otherwise one more than the string's place in the table's `strs`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](Sym/operators.md) | Compares two `Sym` values by `id`. |
///
/// ## Notes
///
/// A `Sym` says nothing about which table gave it out. A `Sym` from one table compared with a `Sym` from another, or looked up in another, gives a meaningless result.
///
/// ## Example
///
/// ```cpp
/// Sym fire = names.intern("fire");
/// Sym ice = names.intern("ice");
/// OAT_ASSERT(fire != ice);
/// OAT_ASSERT(names.intern("fire") == fire);
/// OAT_ASSERT(Sym{} == names.intern(""));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`StrTable`](StrTable.md) | Gives out `Sym` values and holds their strings. |
/// | [`StrTable::intern`](StrTable/intern.md) | Returns the `Sym` of a string. |
/// | [`StrTable::str`](StrTable/str.md) | Returns the string of a `Sym`. |
struct Sym {
  u32 id = 0;
  /// @page Sym/operators  Sym::operator==
  /// Compares two [`Sym`](../Sym.md) values by `id`. The operator is defaulted, so C++20 also makes `a != b` mean `!(a == b)`.
  ///
  /// ## Return value
  ///
  /// `true` if the two `id` values are equal. For two `Sym` values from the same table, that is exactly when their strings are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Sym a = names.intern("door");
  /// Sym b = names.intern(Str("doorway").substr(0, 4));
  /// OAT_ASSERT(a == b);
  /// OAT_ASSERT(a != names.intern("window"));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`StrTable::intern`](../StrTable/intern.md) | Gives equal strings the same `Sym`. |
  bool operator==(const Sym&) const = default;
};

/// @page StrTable
/// A `StrTable` copies each string that it is given into an arena once, and gives the copy a [`Sym`](Sym.md). Two calls to [`intern`](StrTable/intern.md) with equal strings return the same `Sym`, so strings that are compared often can be compared as numbers. Each copy has a zero byte after it.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Arena arena` | Holds the copies of the strings. |
/// | `Allocator backing` | The allocator given to `create`. `ids` and `strs` grow from it, and `arena` takes its blocks from it. |
/// | `Map<Str, u32> ids` | The number of each string, keyed by the copy in `arena`. |
/// | `Array<Str> strs` | The copies in the order they were added. The string of `Sym{n}` is `strs[n - 1]`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](StrTable/create.md) | Makes an empty table. |
/// | [`destroy`](StrTable/destroy.md) | Frees all the memory of the table. |
/// | [`intern`](StrTable/intern.md) | Returns the `Sym` of a string, adding a copy if the table does not have it. |
/// | [`find`](StrTable/find.md) | Returns the `Sym` of a string without adding it. |
/// | [`str`](StrTable/str.md) | Returns the string of a `Sym`. |
/// | [`len`](StrTable/len.md) | Returns the number of strings added. |
///
/// ## Notes
///
/// The owner of a `StrTable` frees it with [`destroy`](StrTable/destroy.md). The copies never move, so a `Str` from [`str`](StrTable/str.md) stays valid until `destroy`, however many strings are added in between.
///
/// A `StrTable` is not thread-safe.
///
/// ## Example
///
/// ```cpp
/// StrTable tags = StrTable::create(h);
/// OAT_DEFER(tags.destroy());
///
/// Str words[] = {"red", "green", "red", "blue", "green"};
/// u32 red_count = 0;
/// Sym red = tags.intern("red");
/// for (Str w : words)
///   if (tags.intern(w) == red) ++red_count;
///
/// OAT_ASSERT(red_count == 2);
/// OAT_ASSERT(tags.len() == 3);
/// print("%s\n", tags.str(red));   // red
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Sym`](Sym.md) | The number of an interned string. |
/// | [`Arena`](../memory/Arena.md) | Where the copies are kept. |
/// | [`Map`](../map/Map.md) | Finds the number of a string. |
struct StrTable {
  Arena arena;
  Allocator backing;
  Map<Str, u32> ids;
  Array<Str> strs; // strs[id - 1]

  /// @page StrTable/create
  /// Makes an empty [`StrTable`](../StrTable.md) that takes all its memory from `backing`. The table keeps a copy of `backing` in the member of the same name.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `backing` | The allocator for the arena, the map and the array of the table. |
  ///
  /// ## Return value
  ///
  /// The empty table. Its `len()` is zero.
  ///
  /// ## Notes
  ///
  /// The table must be freed with [`destroy`](destroy.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrTable table = StrTable::create(h);
  /// OAT_ASSERT(table.len() == 0);
  /// table.intern("first");
  /// OAT_ASSERT(table.len() == 1);
  /// table.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Frees what `create` and later calls allocated. |
  static StrTable create(Allocator& backing);
  /// @page StrTable/destroy
  /// Frees all the memory of the [`StrTable`](../StrTable.md): the map, the array and the arena with every copy of a string in it. The memory goes back to the allocator given to [`create`](create.md).
  ///
  /// ## Notes
  ///
  /// Every `Str` from [`str`](str.md) and every `const char*` taken from one is invalid after `destroy`. The `Sym` values the table gave out mean nothing afterwards.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrTable table = StrTable::create(h);
  /// Sym s = table.intern("short-lived");
  /// OAT_ASSERT(table.str(s) == Str("short-lived"));
  /// table.destroy();   // the Str above is no longer valid
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the table. |
  /// | [`OAT_DEFER`](../../base/OAT_DEFER.md) | Runs `destroy` when the scope ends. |
  void destroy();

  /// @page StrTable/intern
  /// Returns the [`Sym`](../Sym.md) of `s` in the [`StrTable`](../StrTable.md). If the table does not have `s` yet, `intern` copies `s` into the arena with a zero byte after it, gives the copy the next number, and returns that number.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The string. The table keeps its own copy, so `s` may be freed or changed afterwards. |
  ///
  /// ## Return value
  ///
  /// The `Sym` of `s`. `Sym{0}` if `s` is empty, which adds nothing.
  ///
  /// ## Notes
  ///
  /// The numbers are given out in order, starting at 1. Adding a string can grow `ids` and `strs` from `backing`, and the arena can take a new block from `backing`. The copies of earlier strings do not move.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Sym a = names.intern("alpha");
  /// Sym again = names.intern(Str("alphabet").substr(0, 5));
  /// OAT_ASSERT(a == again);
  /// OAT_ASSERT(names.intern("") == Sym{0});
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`find`](find.md) | Returns the `Sym` without adding the string. |
  /// | [`str`](str.md) | Returns the string of a `Sym`. |
  Sym intern(Str s);
  /// @page StrTable/find
  /// Returns the [`Sym`](../Sym.md) of `s` if the [`StrTable`](../StrTable.md) has it, without adding `s`. Use `find` to look up a name that must already exist, such as a command typed by a user.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The string to look up. |
  ///
  /// ## Return value
  ///
  /// The `Sym` of `s`, or `none` if the table does not have `s`. An empty `s` always gives `Sym{0}`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Sym quit = names.intern("quit");
  /// Option<Sym> typed = names.find("quit");
  /// OAT_ASSERT(typed && *typed == quit);
  ///
  /// OAT_ASSERT(!names.find("no such command"));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`intern`](intern.md) | Returns the `Sym` and adds the string if needed. |
  /// | [`Option`](../../base/Option.md) | The type of the result. |
  Option<Sym> find(Str s) const;
  /// @page StrTable/str
  /// Returns the string that `sym` stands for in the [`StrTable`](../StrTable.md). A zero byte follows the last character, at `view.data()[view.size()]`, so `data()` can be passed to a function that takes a C string.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `sym` | A `Sym` that this table gave out, or `Sym{0}`. |
  ///
  /// ## Return value
  ///
  /// The table's copy of the string. An empty string for `Sym{0}`. The view stays valid until [`destroy`](destroy.md).
  ///
  /// ## Preconditions
  ///
  /// Asserts that `sym.id` is no greater than `len()`. The assert does not catch a `Sym` from another table whose number is in range.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Sym s = names.intern("lantern");
  /// Str text = names.str(s);
  /// OAT_ASSERT(text == Str("lantern"));
  /// OAT_ASSERT(text.data()[text.size()] == '\0');
  /// OAT_ASSERT(names.str(Sym{0}).empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`intern`](intern.md) | Returns the `Sym` of a string. |
  Str str(Sym sym) const;
  /// @page StrTable/len
  /// Returns the number of strings added to the [`StrTable`](../StrTable.md), which is `strs.len`.
  ///
  /// ## Return value
  ///
  /// The number of different strings interned, not counting the empty string. It is also the largest `id` that the table has given out.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// StrTable table = StrTable::create(h);
  /// table.intern("a");
  /// table.intern("b");
  /// table.intern("a");
  /// table.intern("");
  /// OAT_ASSERT(table.len() == 2);
  /// table.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`intern`](intern.md) | Adds strings. |
  u32 len() const { return strs.len; }
};

} // namespace oat
