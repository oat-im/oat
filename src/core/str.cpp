#include <oat/str.h>

#include <cerrno>
#include <charconv>
#include <cstdio>
#include <cstdlib>

namespace oat {

// ---------------------------------------------------------------------------
// StrBuf
// ---------------------------------------------------------------------------

// Makes room for `extra` more characters plus the terminator.
static char* strbuf_grow(StrBuf* s, u64 extra, Allocator& a) {
  u64 need = static_cast<u64>(s->len) + extra + 1;
  if (need > s->cap) s->data = static_cast<char*>(detail::array_grow(s->data, &s->cap, need, 1, 1, a));
  return s->data + s->len;
}

void StrBuf::reserve(u32 chars, Allocator& a) {
  if (chars > len || !data) strbuf_grow(this, chars > len ? chars - len : 0, a);
  data[len] = '\0';
}

void StrBuf::append(Str s, Allocator& a) {
  OAT_ASSERT_MSG(s.empty() || !detail::points_into(s.data(), data, cap),
                 "appending a StrBuf to itself");
  char* dst = strbuf_grow(this, s.size(), a);
  if (!s.empty()) std::memcpy(dst, s.data(), s.size());
  len += static_cast<u32>(s.size());
  data[len] = '\0';
}

void StrBuf::append_char(char c, Allocator& a) {
  char* dst = strbuf_grow(this, 1, a);
  dst[0] = c;
  dst[1] = '\0';
  ++len;
}

void StrBuf::append_uint(u64 v, Allocator& a) {
  char digits[20];
  u32 n = 0;
  do {
    digits[n++] = static_cast<char>('0' + v % 10);
    v /= 10;
  } while (v);
  char* dst = strbuf_grow(this, n, a);
  for (u32 i = 0; i < n; ++i) dst[i] = digits[n - 1 - i];
  len += n;
  data[len] = '\0';
}

void StrBuf::append_int(i64 v, Allocator& a) {
  if (v < 0) {
    append_char('-', a);
    append_uint(0 - static_cast<u64>(v), a); // well defined for the most negative value
  } else {
    append_uint(static_cast<u64>(v), a);
  }
}

void StrBuf::append_float(f64 v, Allocator& a) {
  char text[40];
  std::to_chars_result r = std::to_chars(text, text + sizeof(text), v);
  append(Str(text, static_cast<usize>(r.ptr - text)), a);
}

// ---------------------------------------------------------------------------
// Formatting
// ---------------------------------------------------------------------------

namespace detail {

void fmt_error_unknown_directive() { assert_fail("unknown format directive", __FILE__, __LINE__); }
void fmt_error_more_directives_than_arguments() {
  assert_fail("format has more directives than arguments", __FILE__, __LINE__);
}
void fmt_error_more_arguments_than_directives() {
  assert_fail("format has more arguments than directives", __FILE__, __LINE__);
}
void fmt_error_argument_type_does_not_fit_directive() {
  assert_fail("format argument does not fit its directive", __FILE__, __LINE__);
}
void fmt_error_star_needs_an_integer_argument() {
  assert_fail("format * needs an integer argument", __FILE__, __LINE__);
}

} // namespace detail

static void fmt_fill(FmtSink sink, usize n, char c) {
  char run[32];
  std::memset(run, c, sizeof(run));
  for (; n > 0; n -= n < sizeof(run) ? n : sizeof(run))
    sink.write(sink.ctx, Str(run, n < sizeof(run) ? n : sizeof(run)));
}

// `text`, padded with spaces to the directive's width.
static void fmt_padded(FmtSink sink, Str text, const detail::FmtSpec& s) {
  usize pad = s.width > 0 && static_cast<usize>(s.width) > text.size()
                  ? static_cast<usize>(s.width) - text.size()
                  : 0;
  if (!s.left) fmt_fill(sink, pad, ' ');
  if (!text.empty()) sink.write(sink.ctx, text);
  if (s.left) fmt_fill(sink, pad, ' ');
}

// Numbers go through snprintf with the directive rebuilt for one known type,
// so they come out exactly as C prints them.
static void fmt_number(FmtSink sink, const detail::FmtSpec& s, const char* length, char conv,
                       const FmtArg& v) {
  char spec[48];
  usize n = 0;
  spec[n++] = '%';
  if (s.left) spec[n++] = '-';
  if (s.plus) spec[n++] = '+';
  if (s.space) spec[n++] = ' ';
  if (s.alt) spec[n++] = '#';
  if (s.zero) spec[n++] = '0';
  spec[n++] = '*';
  spec[n++] = '.';
  spec[n++] = '*';
  for (; *length; ++length) spec[n++] = *length;
  spec[n++] = conv;
  spec[n] = '\0';
  // Bounded so that the longest number, 1e308 with %.100f, fits the buffer.
  int width = s.width < 0 ? 0 : s.width > 480 ? 480 : s.width;
  int precision = s.precision > 100 ? 100 : s.precision; // negative: none, as in C
  char text[512];
  int len = 0;
  if (v.kind == FmtKind::Float) len = std::snprintf(text, sizeof(text), spec, width, precision, v.f);
  else if (v.kind == FmtKind::Int || v.kind == FmtKind::Char)
    len = std::snprintf(text, sizeof(text), spec, width, precision, static_cast<long long>(v.i));
  else len = std::snprintf(text, sizeof(text), spec, width, precision, static_cast<unsigned long long>(v.u));
  if (len > 0) sink.write(sink.ctx, Str(text, static_cast<usize>(len) < sizeof(text) ? len : sizeof(text) - 1));
}

// The bits of an integer at the width of the type it came from.
static u64 fmt_bits(const FmtArg& v) {
  u64 bits = v.kind == FmtKind::Uint ? v.u : static_cast<u64>(v.i);
  return v.size >= 8 ? bits : bits & ((u64{1} << (v.size * 8)) - 1);
}

// An integer written out by hand: 128-bit values in any base, and binary,
// which C's printf does not have everywhere. `conv` is d, x, X, o or b.
static void fmt_wide(FmtSink sink, const detail::FmtSpec& s, char conv, u128 value, bool negative,
                     bool is_signed) {
  char digits[128];
  usize n = sizeof(digits);
  if (conv == 'd') {
    const u128 chunk = u128(10000000000000000000ull); // 10^19: the most digits a u64 holds
    do {
      u128 rest;
      value = u128::divide(value, chunk, &rest);
      u64 part = rest.lo;
      for (u32 i = 0; i < 19 && (part != 0 || value || i == 0); ++i, part /= 10)
        digits[--n] = static_cast<char>('0' + part % 10);
      if (value)
        while (sizeof(digits) - n < 19 * ((sizeof(digits) - n + 18) / 19)) digits[--n] = '0';
    } while (value);
  } else {
    u32 bits = conv == 'b' ? 1 : conv == 'o' ? 3 : 4;
    const char* alphabet = conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
    do {
      digits[--n] = alphabet[value.lo & ((1u << bits) - 1)];
      value >>= bits;
    } while (value);
  }
  usize count = sizeof(digits) - n;

  char lead[3];
  usize lead_len = 0;
  if (conv == 'd' && is_signed) {
    if (negative) lead[lead_len++] = '-';
    else if (s.plus) lead[lead_len++] = '+';
    else if (s.space) lead[lead_len++] = ' ';
  }
  bool zero_value = count == 1 && digits[n] == '0';
  if (s.alt && !zero_value && (conv == 'x' || conv == 'X' || conv == 'b')) {
    lead[lead_len++] = '0';
    lead[lead_len++] = conv;
  }
  usize zeros = s.precision > 0 && static_cast<usize>(s.precision) > count ? static_cast<usize>(s.precision) - count : 0;
  if (s.alt && conv == 'o' && zeros == 0 && !zero_value) zeros = 1;
  usize total = lead_len + zeros + count;
  usize pad = s.width > 0 && static_cast<usize>(s.width) > total ? static_cast<usize>(s.width) - total : 0;
  if (s.zero && !s.left && s.precision < 0) {
    zeros += pad;
    pad = 0;
  }
  if (!s.left) fmt_fill(sink, pad, ' ');
  if (lead_len) sink.write(sink.ctx, Str(lead, lead_len));
  fmt_fill(sink, zeros, '0');
  sink.write(sink.ctx, Str(digits + n, count));
  if (s.left) fmt_fill(sink, pad, ' ');
}

void format(FmtSink sink, Str fmt, Span<const FmtArg> args) {
  usize arg = 0;
  usize literal = 0;
  auto next = [&]() -> const FmtArg* {
    OAT_ASSERT_MSG(arg < args.size(), "format has more directives than arguments");
    return arg < args.size() ? &args[arg++] : nullptr;
  };
  for (usize i = 0; i < fmt.size();) {
    if (fmt[i] != '%') {
      ++i;
      continue;
    }
    if (i > literal) sink.write(sink.ctx, fmt.substr(literal, i - literal));
    detail::FmtSpec s;
    i = detail::fmt_parse(fmt, i + 1, &s);
    literal = i;
    OAT_ASSERT_MSG(s.conv, "unknown format directive");
    if (!s.conv) continue;
    if (s.conv == '%') {
      sink.write(sink.ctx, "%");
      continue;
    }
    for (u32 star = 0; star < u32{s.star_width} + u32{s.star_precision}; ++star) {
      const FmtArg* n = next();
      bool integer = n && (n->kind == FmtKind::Int || n->kind == FmtKind::Uint);
      OAT_ASSERT_MSG(integer, "format * needs an integer argument");
      i64 value = !integer ? 0 : n->kind == FmtKind::Int ? n->i : static_cast<i64>(n->u);
      i32 clamped = static_cast<i32>(value < -100000 ? -100000 : value > 100000 ? 100000 : value);
      if (star == 0 && s.star_width) {
        s.width = clamped < 0 ? -clamped : clamped; // a negative width is a left-aligned one
        s.left = s.left || clamped < 0;
      } else {
        s.precision = clamped; // negative: none
      }
    }
    const FmtArg* v = next();
    bool fits = v && detail::fmt_accepts(s.conv, v->kind);
    OAT_ASSERT_MSG(fits, "format argument does not fit its directive");
    if (!fits) continue;

    if (v->kind == FmtKind::Int128 || v->kind == FmtKind::Uint128) {
      u128 bits = u128::from_halves(v->w.hi, v->w.lo);
      bool decimal = s.conv == 'd' || s.conv == 'i' || s.conv == 'u';
      bool negative = decimal && v->kind == FmtKind::Int128 && i128(bits).is_negative();
      fmt_wide(sink, s, decimal ? 'd' : s.conv, negative ? -bits : bits, negative, true);
      continue;
    }
    switch (s.conv) {
    case 's': {
      char id[UUID_TEXT_SIZE];
      Str text;
      if (v->kind == FmtKind::Id) text = Uuid{u128::from_halves(v->w.hi, v->w.lo)}.text(id);
      else text = v->kind == FmtKind::Bool ? Str(v->u ? "true" : "false") : Str(v->s.data, v->s.len);
      if (s.precision >= 0 && text.size() > static_cast<usize>(s.precision))
        text = text.substr(0, static_cast<usize>(s.precision));
      fmt_padded(sink, text, s);
      break;
    }
    case 'c': {
      char bytes[4] = {static_cast<char>(v->i)};
      u32 n = 1;
      if (v->kind != FmtKind::Char) {
        n = utf8_encode(static_cast<u32>(fmt_bits(*v)), bytes);
        if (n == 0) n = utf8_encode(0xfffd, bytes);
      }
      fmt_padded(sink, Str(bytes, n), s);
      break;
    }
    case 'p': {
      char text[32];
      const void* p = v->kind == FmtKind::Chars ? v->s.data : v->p;
      int n = std::snprintf(text, sizeof(text), "%p", p);
      fmt_padded(sink, Str(text, n > 0 ? static_cast<usize>(n) : 0), s);
      break;
    }
    case 'd':
    case 'i':
    case 'u':
      // C ignores + and space for an unsigned value; here they show for any number.
      if (v->kind == FmtKind::Int || v->kind == FmtKind::Char) fmt_number(sink, s, "ll", 'd', *v);
      else if (s.plus || s.space) fmt_wide(sink, s, 'd', u128(v->u), false, true);
      else fmt_number(sink, s, "ll", 'u', *v);
      break;
    case 'x':
    case 'X':
    case 'o': {
      FmtArg bits = fmt_bits(*v);
      fmt_number(sink, s, "ll", s.conv, bits);
      break;
    }
    case 'b': fmt_wide(sink, s, 'b', u128(fmt_bits(*v)), false, false); break;
    default: fmt_number(sink, s, "", s.conv, *v); break;
    }
  }
  if (fmt.size() > literal) sink.write(sink.ctx, fmt.substr(literal));
  OAT_ASSERT_MSG(arg == args.size(), "format has more arguments than directives");
}

namespace {

// Collects a line's worth before it reaches the stream, so that one print is
// one write in the common case.
struct FileSink {
  std::FILE* file = nullptr;
  usize len = 0;
  char text[1024];

  void flush() {
    if (len) std::fwrite(text, 1, len, file);
    len = 0;
  }
};

struct ArraySink {
  char* out;
  usize cap; // not counting the terminator
  usize len = 0;
};

} // namespace

void StrBuf::append_format(Allocator& a, Str fmt, Span<const FmtArg> args) {
  // Measure, grow once to the size needed, then write.
  u64 size = 0;
  format(FmtSink{[](void* c, Str text) { *static_cast<u64*>(c) += text.size(); }, &size}, fmt, args);
  char* at = strbuf_grow(this, size, a);
  format(FmtSink{[](void* c, Str text) {
                   char** to = static_cast<char**>(c);
                   if (!text.empty()) std::memcpy(*to, text.data(), text.size());
                   *to += text.size();
                 },
                 &at},
         fmt, args);
  len += static_cast<u32>(size);
  data[len] = '\0';
}

void detail::print_args(bool to_stderr, Str fmt, Span<const FmtArg> args) {
  FileSink ctx;
  ctx.file = to_stderr ? stderr : stdout;
  format(FmtSink{[](void* c, Str text) {
                   FileSink* s = static_cast<FileSink*>(c);
                   if (text.size() > sizeof(s->text) - s->len) s->flush();
                   if (text.size() > sizeof(s->text)) {
                     std::fwrite(text.data(), 1, text.size(), s->file);
                     return;
                   }
                   std::memcpy(s->text + s->len, text.data(), text.size());
                   s->len += text.size();
                 },
                 &ctx},
         fmt, args);
  ctx.flush();
}

Str detail::format_into_args(Span<char> out, Str fmt, Span<const FmtArg> args) {
  if (out.empty()) return Str();
  ArraySink ctx{out.data(), out.size() - 1};
  format(FmtSink{[](void* c, Str text) {
                   ArraySink* s = static_cast<ArraySink*>(c);
                   usize n = text.size() < s->cap - s->len ? text.size() : s->cap - s->len;
                   std::memcpy(s->out + s->len, text.data(), n);
                   s->len += n;
                 },
                 &ctx},
         fmt, args);
  out[ctx.len] = '\0';
  return Str(out.data(), ctx.len);
}

// ---------------------------------------------------------------------------
// string_view helpers
// ---------------------------------------------------------------------------

static bool str_is_space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f';
}

Str trim(Str s) {
  usize begin = 0;
  usize end = s.size();
  while (begin < end && str_is_space(s[begin])) ++begin;
  while (end > begin && str_is_space(s[end - 1])) --end;
  return s.substr(begin, end - begin);
}

bool split_once(Str s, char sep, Str* left, Str* right) {
  for (usize i = 0; i < s.size(); ++i) {
    if (s[i] == sep) {
      *left = s.substr(0, i);
      *right = s.substr(i + 1);
      return true;
    }
  }
  *left = s;
  *right = Str();
  return false;
}

// M is the type the digits are added up in: u64 or u128.
template <class M>
static Result<M> parse_magnitude(Str s, bool is_signed, u32 bits) {
  usize i = 0;
  bool negative = false;
  if (i < s.size() && (s[i] == '-' || s[i] == '+')) {
    negative = s[i] == '-';
    ++i;
  }
  if (i == s.size()) return err(Error::InvalidArgument);

  // Accumulate as a magnitude so the most negative value parses. An unsigned
  // type takes "-0" and nothing else below zero.
  const M top = M(1) << (bits - 1);
  const M limit = !is_signed ? (negative ? M(0) : top - M(1) + top) : negative ? top : top - M(1);
  M value = 0;
  bool overflow = false;
  for (; i < s.size(); ++i) {
    char c = s[i];
    if (c < '0' || c > '9') return err(Error::InvalidArgument);
    M digit = M(static_cast<u64>(c - '0'));
    if (overflow || digit > limit || value > (limit - digit) / M(10)) overflow = true;
    else value = value * M(10) + digit;
  }
  if (overflow) return err(Error::OutOfRange);
  return negative ? M(0) - value : value;
}

Result<u64> detail::parse_int_64(Str s, bool is_signed, u32 bits) {
  return parse_magnitude<u64>(s, is_signed, bits);
}

Result<u128> detail::parse_int_128(Str s, bool is_signed) { return parse_magnitude<u128>(s, is_signed, 128); }

Result<f64> parse_float(Str s) {
  if (s.empty() || str_is_space(s[0])) return err(Error::InvalidArgument);
#if defined(__cpp_lib_to_chars) && __cpp_lib_to_chars >= 201611L
  const char* first = s.data();
  const char* last = first + s.size();
  if (*first == '+') { // from_chars rejects a leading plus
    ++first;
    if (first != last && (*first == '+' || *first == '-')) return err(Error::InvalidArgument);
  }
  if (first == last) return err(Error::InvalidArgument);
  f64 value = 0;
  std::from_chars_result r = std::from_chars(first, last, value);
  if (r.ec == std::errc::result_out_of_range) return err(Error::OutOfRange);
  if (r.ec != std::errc() || r.ptr != last) return err(Error::InvalidArgument);
  return value;
#else
  // Standard libraries without floating-point from_chars: strtod on a
  // terminated copy. strtod follows the C locale's decimal point.
  char text[128];
  if (s.size() >= sizeof(text)) return err(Error::InvalidArgument);
  std::memcpy(text, s.data(), s.size());
  text[s.size()] = '\0';
  if (std::strlen(text) != s.size()) return err(Error::InvalidArgument); // embedded NUL
  char* end = nullptr;
  errno = 0;
  f64 value = std::strtod(text, &end);
  if (end != text + s.size()) return err(Error::InvalidArgument);
  if (errno == ERANGE && (value > 1.0 || value < -1.0)) return err(Error::OutOfRange);
  return value;
#endif
}

const char* to_cstr(Str s, Allocator& a) {
  char* p = static_cast<char*>(a.alloc(s.size() + 1, 1));
  if (!s.empty()) std::memcpy(p, s.data(), s.size());
  p[s.size()] = '\0';
  return p;
}

// ---------------------------------------------------------------------------
// UTF-8
// ---------------------------------------------------------------------------

u32 utf8_decode(Str s, u32* index) {
  constexpr u32 REPLACEMENT = 0xfffd;
  OAT_ASSERT(*index < s.size());
  usize i = *index;
  usize left = s.size() - i;
  u8 b0 = static_cast<u8>(s[i]);
  *index = static_cast<u32>(i + 1);
  if (b0 < 0x80) return b0;

  u32 count; // continuation bytes
  u32 cp;
  u32 min_cp; // smallest value that needs this many bytes; rejects overlong forms
  if ((b0 & 0xe0) == 0xc0) {
    count = 1;
    cp = b0 & 0x1f;
    min_cp = 0x80;
  } else if ((b0 & 0xf0) == 0xe0) {
    count = 2;
    cp = b0 & 0x0f;
    min_cp = 0x800;
  } else if ((b0 & 0xf8) == 0xf0) {
    count = 3;
    cp = b0 & 0x07;
    min_cp = 0x10000;
  } else {
    return REPLACEMENT;
  }
  if (left <= count) return REPLACEMENT;
  for (u32 k = 1; k <= count; ++k) {
    u8 b = static_cast<u8>(s[i + k]);
    if ((b & 0xc0) != 0x80) return REPLACEMENT;
    cp = (cp << 6) | (b & 0x3f);
  }
  if (cp < min_cp || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff)) return REPLACEMENT;
  *index = static_cast<u32>(i + 1 + count);
  return cp;
}

u32 utf8_encode(u32 cp, char out[4]) {
  if (cp < 0x80) {
    out[0] = static_cast<char>(cp);
    return 1;
  }
  if (cp < 0x800) {
    out[0] = static_cast<char>(0xc0 | (cp >> 6));
    out[1] = static_cast<char>(0x80 | (cp & 0x3f));
    return 2;
  }
  if (cp < 0x10000) {
    if (cp >= 0xd800 && cp <= 0xdfff) return 0;
    out[0] = static_cast<char>(0xe0 | (cp >> 12));
    out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    out[2] = static_cast<char>(0x80 | (cp & 0x3f));
    return 3;
  }
  if (cp <= 0x10ffff) {
    out[0] = static_cast<char>(0xf0 | (cp >> 18));
    out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3f));
    out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3f));
    out[3] = static_cast<char>(0x80 | (cp & 0x3f));
    return 4;
  }
  return 0;
}

// ---------------------------------------------------------------------------
// StrTable
// ---------------------------------------------------------------------------

StrTable StrTable::create(Allocator& backing) {
  StrTable t;
  t.backing = backing;
  t.arena = Arena::create(backing, 16 * 1024);
  return t;
}

void StrTable::destroy() {
  ids.free(backing);
  strs.free(backing);
  arena.destroy();
}

Option<Sym> StrTable::find(Str s) const {
  if (s.empty()) return Sym{0};
  if (const u32* id = ids.find(s)) return Sym{*id};
  return none;
}

Sym StrTable::intern(Str s) {
  if (s.empty()) return Sym{0};
  if (const u32* id = ids.find(s)) return Sym{*id};

  char* copy = static_cast<char*>(arena.alloc(s.size() + 1, 1));
  std::memcpy(copy, s.data(), s.size());
  copy[s.size()] = '\0';
  Str stored(copy, s.size());

  strs.push(stored, backing);
  u32 id = strs.len;
  ids.insert(stored, id, backing);
  return Sym{id};
}

Str StrTable::str(Sym sym) const {
  if (sym.id == 0) return Str("", 0);
  OAT_ASSERT(sym.id <= strs.len);
  return strs[sym.id - 1];
}

} // namespace oat
