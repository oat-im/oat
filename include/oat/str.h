// oat/str.h - StrBuf, string_view helpers, number parsing, UTF-8, interning.
#pragma once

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
//   %x %X %o %b any integer, as the bits of its own width
//   %c          char; an integer as the UTF-8 of that code point
//   %f %e %g %a f32, f64 (and the capitals)
//   %p          a pointer
//   %%          a percent sign
// ---------------------------------------------------------------------------

struct StrBuf;

enum class FmtKind : u8 { None, Bool, Char, Int, Uint, Float, Chars, Ptr, Int128, Uint128, Id };

// One argument of a format call. Made implicitly from the argument.
struct FmtArg {
  FmtKind kind = FmtKind::None;
  u8 size = 0; // bytes of the integer type it came from
  struct Text {
    const char* data;
    usize len;
  };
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

// Where formatted text goes: called with one piece at a time.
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

// A format string, checked against the argument types when it is compiled.
// It is made from a string literal.
template <class... Args>
struct FmtString {
  Str text;
  template <usize N>
  consteval FmtString(const char (&literal)[N]) : text(literal, N - 1) {
    const FmtKind kinds[] = {detail::fmt_kind<Args>..., FmtKind::None};
    detail::fmt_check(text, kinds, sizeof...(Args));
  }
};

// The format parameter of a function of your own that passes its arguments on:
//   template <class... Args>
//   void warn(Fmt<Args...> fmt, const Args&... args) { eprint(fmt, args...); }
template <class... Args>
using Fmt = FmtString<typename detail::FmtSame<Args>::type...>;

// Formats into `sink`. The format is checked when it runs: a directive that
// does not fit its argument asserts in a debug build and prints nothing.
void format(FmtSink sink, Str fmt, Span<const FmtArg> args);

// To stdout.
template <class... Args>
void print(Fmt<Args...> fmt, const Args&... args) {
  const FmtArg list[] = {FmtArg(args)..., FmtArg()};
  detail::print_args(false, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
}

// To stderr.
template <class... Args>
void eprint(Fmt<Args...> fmt, const Args&... args) {
  const FmtArg list[] = {FmtArg(args)..., FmtArg()};
  detail::print_args(true, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
}

// Into an array of your own, for text that is used at once and needs no
// allocator. The text is cut off if it does not fit, and is NUL-terminated.
// Returns a view of what was written.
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

  void append(Str s, Allocator& a);
  void append_char(char c, Allocator& a);
  void append_int(i64 v, Allocator& a);
  void append_uint(u64 v, Allocator& a);
  // Shortest text that parses back to the same value.
  void append_float(f64 v, Allocator& a);
  // Formatted text: see "Formatting" above.
  template <class... Args>
  void appendf(Allocator& a, Fmt<Args...> fmt, const Args&... args) {
    const FmtArg list[] = {FmtArg(args)..., FmtArg()};
    append_format(a, fmt.text, Span<const FmtArg>(list, sizeof...(Args)));
  }
  void append_format(Allocator& a, Str fmt, Span<const FmtArg> args);

  void reserve(u32 chars, Allocator& a);

  Str view() const { return Str(data ? data : "", len); }
  const char* c_str() const { return data ? data : ""; }
  bool is_empty() const { return len == 0; }

  void clear() {
    len = 0;
    if (data) data[0] = '\0';
  }
  void free(Allocator& a) {
    a.free(data, cap);
    *this = StrBuf{};
  }
};

inline FmtArg::FmtArg(const StrBuf& v) : FmtArg(v.view()) {}

// Removes ASCII whitespace from both ends.
Str trim(Str s);

// Splits at the first `sep`. False, with *left = s and *right empty, if there is none.
bool split_once(Str s, char sep, Str* left, Str* right);

// The whole string must be a number: no surrounding whitespace, no trailing
// characters. InvalidArgument if it is not, OutOfRange if it does not fit.
[[nodiscard]] Result<i64> parse_int(Str s);
[[nodiscard]] Result<f64> parse_float(Str s);

// A NUL-terminated copy.
const char* to_cstr(Str s, Allocator& a);

// Decodes the code point starting at s[*index] and advances *index past it.
// Malformed input yields U+FFFD and advances one byte. Requires *index < s.size().
u32 utf8_decode(Str s, u32* index);

// Writes the encoding of `codepoint` and returns its length in bytes (1-4),
// or 0 if the value is not a Unicode scalar value.
u32 utf8_encode(u32 codepoint, char out[4]);

// ---------------------------------------------------------------------------
// Interning
// ---------------------------------------------------------------------------

// An interned string. Two Syms from the same table are equal exactly when
// their strings are. Sym{0} is the empty string.
struct Sym {
  u32 id = 0;
  bool operator==(const Sym&) const = default;
};

// Strings are copied into an arena and never move, so the views returned by
// str() stay valid until destroy(). Not thread-safe.
struct StrTable {
  Arena arena;
  Allocator backing;
  Map<Str, u32> ids;
  Array<Str> strs; // strs[id - 1]

  static StrTable create(Allocator& backing);
  void destroy();

  Sym intern(Str s);
  // The existing Sym for s, without adding it.
  Option<Sym> find(Str s) const;
  // The view is NUL-terminated at view.data()[view.size()].
  Str str(Sym sym) const;
  u32 len() const { return strs.len; }
};

} // namespace oat
