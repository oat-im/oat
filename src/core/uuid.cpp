#include <oat/uuid.h>

#if defined(__aarch64__) || defined(_M_ARM64)
#  include <arm_neon.h>
#  define OAT_UUID_NEON 1
#elif defined(__SSE2__) || defined(_M_X64)
#  include <emmintrin.h>
#  define OAT_UUID_SSE2 1
#endif
#if defined(_MSC_VER)
#  include <stdlib.h>
#endif

namespace oat {

static u64 byte_swap(u64 v) {
#if defined(_MSC_VER) && !defined(__clang__)
  return _byteswap_uint64(v);
#else
  return __builtin_bswap64(v);
#endif
}

static u64 big_endian(u64 v) { return std::endian::native == std::endian::little ? byte_swap(v) : v; }

Uuid Uuid::from_bytes(const u8* bytes) {
  u64 high, low;
  std::memcpy(&high, bytes, 8);
  std::memcpy(&low, bytes + 8, 8);
  return Uuid{u128::from_halves(big_endian(high), big_endian(low))};
}

void Uuid::to_bytes(u8* out) const {
  u64 high = big_endian(value.hi), low = big_endian(value.lo);
  std::memcpy(out, &high, 8);
  std::memcpy(out + 8, &low, 8);
}

// The 32 hex digits of a value, without the dashes.
static void uuid_hex(const u128& value, char* hex) {
  u64 first = big_endian(value.hi), second = big_endian(value.lo);
#if defined(OAT_UUID_NEON)
  // Each byte becomes two digits: its high and low four bits, side by side.
  uint8x16_t b = vreinterpretq_u8_u64(vcombine_u64(vcreate_u64(first), vcreate_u64(second)));
  uint8x16_t high = vshrq_n_u8(b, 4), low = vandq_u8(b, vdupq_n_u8(0x0f));
  auto digit = [](uint8x16_t n) {
    uint8x16_t letter = vandq_u8(vcgtq_u8(n, vdupq_n_u8(9)), vdupq_n_u8('a' - '0' - 10));
    return vaddq_u8(vaddq_u8(n, vdupq_n_u8('0')), letter);
  };
  high = digit(high);
  low = digit(low);
  vst1q_u8(reinterpret_cast<u8*>(hex), vzip1q_u8(high, low));
  vst1q_u8(reinterpret_cast<u8*>(hex) + 16, vzip2q_u8(high, low));
#elif defined(OAT_UUID_SSE2)
  __m128i b = _mm_set_epi64x(static_cast<long long>(second), static_cast<long long>(first));
  __m128i nibble = _mm_set1_epi8(0x0f);
  __m128i high = _mm_and_si128(_mm_srli_epi16(b, 4), nibble), low = _mm_and_si128(b, nibble);
  auto digit = [](__m128i n) {
    __m128i letter = _mm_and_si128(_mm_cmpgt_epi8(n, _mm_set1_epi8(9)), _mm_set1_epi8('a' - '0' - 10));
    return _mm_add_epi8(_mm_add_epi8(n, _mm_set1_epi8('0')), letter);
  };
  high = digit(high);
  low = digit(low);
  _mm_storeu_si128(reinterpret_cast<__m128i*>(hex), _mm_unpacklo_epi8(high, low));
  _mm_storeu_si128(reinterpret_cast<__m128i*>(hex + 16), _mm_unpackhi_epi8(high, low));
#else
  static const char DIGITS[] = "0123456789abcdef";
  u8 bytes[16];
  std::memcpy(bytes, &first, 8);
  std::memcpy(bytes + 8, &second, 8);
  for (u32 i = 0; i < 16; ++i) {
    hex[2 * i] = DIGITS[bytes[i] >> 4];
    hex[2 * i + 1] = DIGITS[bytes[i] & 0x0f];
  }
#endif
}

Str Uuid::text(Span<char> out) const {
  OAT_CHECK(out.size() >= UUID_TEXT_SIZE);
  char hex[32];
  uuid_hex(value, hex);
  // 8-4-4-4-12
  char* p = out.data();
  std::memcpy(p, hex, 8);
  std::memcpy(p + 9, hex + 8, 4);
  std::memcpy(p + 14, hex + 12, 4);
  std::memcpy(p + 19, hex + 16, 4);
  std::memcpy(p + 24, hex + 20, 12);
  p[8] = p[13] = p[18] = p[23] = '-';
  return Str(p, UUID_TEXT_SIZE);
}

// The value of each hex digit; 0x80 for every other character.
struct HexValues {
  u8 of[256];
  constexpr HexValues() : of() {
    for (u32 c = 0; c < 256; ++c) of[c] = 0x80;
    for (u32 d = 0; d < 10; ++d) of['0' + d] = static_cast<u8>(d);
    for (u32 d = 0; d < 6; ++d) of['a' + d] = of['A' + d] = static_cast<u8>(10 + d);
  }
};
static constexpr HexValues HEX;

Result<Uuid> parse_uuid(Str text) {
  if (text.size() != UUID_TEXT_SIZE) return err(Error::InvalidArgument);
  const u8* p = reinterpret_cast<const u8*>(text.data());
  if (p[8] != '-' || p[13] != '-' || p[18] != '-' || p[23] != '-') return err(Error::InvalidArgument);
  // Where the digits of each half start: 8-4-4 and 4-12.
  static const u8 HIGH_AT[16] = {0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 11, 12, 14, 15, 16, 17};
  static const u8 LOW_AT[16] = {19, 20, 21, 22, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35};
  u64 high = 0, low = 0;
  u8 bad = 0;
  for (u32 i = 0; i < 16; ++i) {
    u8 h = HEX.of[p[HIGH_AT[i]]], l = HEX.of[p[LOW_AT[i]]];
    bad |= h | l;
    high = (high << 4) | (h & 0x0f);
    low = (low << 4) | (l & 0x0f);
  }
  if (bad & 0x80) return err(Error::InvalidArgument);
  return Uuid{u128::from_halves(high, low)};
}

} // namespace oat
