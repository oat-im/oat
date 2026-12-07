// src/math/simd.h - several f32 at a time. F32x4 is NEON on arm64, SSE2 on
// x86-64, and Plain4 elsewhere or when the build sets OAT_SIMD to 0 (the
// CMake option of that name). F32x8 (AVX2 with FMA) and F32x16 (AVX-512)
// exist only in the units built for those instruction sets, which define
// OAT_SIMD_AVX2 and OAT_SIMD_AVX512. Internal to oat_math, and only as large as its
// kernels need; they are templates over these types.
#pragma once

#ifndef OAT_SIMD
#  define OAT_SIMD 1
#endif

#ifndef OAT_MATH_AVX
#  define OAT_MATH_AVX 0
#endif

#if !OAT_SIMD
#elif defined(__ARM_NEON) || defined(_M_ARM64)
#  include <arm_neon.h>
#  define OAT_SIMD_NEON 1
#  define OAT_SIMD_ACTIVE 1
#elif defined(__SSE2__) || defined(_M_X64)
#  include <emmintrin.h>
#  define OAT_SIMD_SSE2 1
#  define OAT_SIMD_ACTIVE 1
#endif

namespace oat::simd {

// The plain C++ one, always there: the fallback, and what the others are
// measured against.
struct Plain4 {
  static constexpr u32 N = 4;
  f32 v[4];
  static Plain4 load(const f32* p) { return {{p[0], p[1], p[2], p[3]}}; }
  static Plain4 splat(f32 x) { return {{x, x, x, x}}; }
};

static inline void store(f32* p, Plain4 a) {
  for (u32 i = 0; i < 4; ++i) p[i] = a.v[i];
}
static inline Plain4 operator+(Plain4 a, Plain4 b) {
  return {{a.v[0] + b.v[0], a.v[1] + b.v[1], a.v[2] + b.v[2], a.v[3] + b.v[3]}};
}
static inline Plain4 operator-(Plain4 a, Plain4 b) {
  return {{a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2], a.v[3] - b.v[3]}};
}
static inline Plain4 operator*(Plain4 a, Plain4 b) {
  return {{a.v[0] * b.v[0], a.v[1] * b.v[1], a.v[2] * b.v[2], a.v[3] * b.v[3]}};
}
static inline Plain4 mul_add(Plain4 a, Plain4 b, Plain4 c) { return a * b + c; }
static inline Plain4 mul_sub(Plain4 a, Plain4 b, Plain4 c) { return c - a * b; }

static inline void load2(const f32* p, Plain4& even, Plain4& odd) {
  even = {{p[0], p[2], p[4], p[6]}};
  odd = {{p[1], p[3], p[5], p[7]}};
}

static inline void store2(f32* p, Plain4 even, Plain4 odd) {
  for (u32 i = 0; i < 4; ++i) {
    p[2 * i] = even.v[i];
    p[2 * i + 1] = odd.v[i];
  }
}

#if defined(OAT_SIMD_NEON)

struct F32x4 {
  static constexpr u32 N = 4;
  float32x4_t v;
  static F32x4 load(const f32* p) { return {vld1q_f32(p)}; }
  static F32x4 splat(f32 x) { return {vdupq_n_f32(x)}; }
};

static inline void store(f32* p, F32x4 a) { vst1q_f32(p, a.v); }
static inline F32x4 operator+(F32x4 a, F32x4 b) { return {vaddq_f32(a.v, b.v)}; }
static inline F32x4 operator-(F32x4 a, F32x4 b) { return {vsubq_f32(a.v, b.v)}; }
static inline F32x4 operator*(F32x4 a, F32x4 b) { return {vmulq_f32(a.v, b.v)}; }
static inline F32x4 mul_add(F32x4 a, F32x4 b, F32x4 c) { return {vfmaq_f32(c.v, a.v, b.v)}; }
static inline F32x4 mul_sub(F32x4 a, F32x4 b, F32x4 c) { return {vfmsq_f32(c.v, a.v, b.v)}; }

static inline void load2(const f32* p, F32x4& even, F32x4& odd) {
  float32x4x2_t t = vld2q_f32(p);
  even.v = t.val[0];
  odd.v = t.val[1];
}

static inline void store2(f32* p, F32x4 even, F32x4 odd) {
  float32x4x2_t t;
  t.val[0] = even.v;
  t.val[1] = odd.v;
  vst2q_f32(p, t);
}

#elif defined(OAT_SIMD_SSE2)

struct F32x4 {
  static constexpr u32 N = 4;
  __m128 v;
  static F32x4 load(const f32* p) { return {_mm_loadu_ps(p)}; }
  static F32x4 splat(f32 x) { return {_mm_set1_ps(x)}; }
};

static inline void store(f32* p, F32x4 a) { _mm_storeu_ps(p, a.v); }
static inline F32x4 operator+(F32x4 a, F32x4 b) { return {_mm_add_ps(a.v, b.v)}; }
static inline F32x4 operator-(F32x4 a, F32x4 b) { return {_mm_sub_ps(a.v, b.v)}; }
static inline F32x4 operator*(F32x4 a, F32x4 b) { return {_mm_mul_ps(a.v, b.v)}; }
static inline F32x4 mul_add(F32x4 a, F32x4 b, F32x4 c) { return {_mm_add_ps(c.v, _mm_mul_ps(a.v, b.v))}; }
static inline F32x4 mul_sub(F32x4 a, F32x4 b, F32x4 c) { return {_mm_sub_ps(c.v, _mm_mul_ps(a.v, b.v))}; }

static inline void load2(const f32* p, F32x4& even, F32x4& odd) {
  __m128 a = _mm_loadu_ps(p), b = _mm_loadu_ps(p + 4);
  even.v = _mm_shuffle_ps(a, b, _MM_SHUFFLE(2, 0, 2, 0));
  odd.v = _mm_shuffle_ps(a, b, _MM_SHUFFLE(3, 1, 3, 1));
}

static inline void store2(f32* p, F32x4 even, F32x4 odd) {
  _mm_storeu_ps(p, _mm_unpacklo_ps(even.v, odd.v));
  _mm_storeu_ps(p + 4, _mm_unpackhi_ps(even.v, odd.v));
}

#else

#  define OAT_SIMD_ACTIVE 0
using F32x4 = Plain4;

#endif

// The wide types. GCC and Clang get them from their vector types, with no
// header to read: the compiler picks the shuffles, and fuses the multiplies
// and adds because these units are built with -ffp-contract=fast. MSVC has
// no such types and takes the intrinsics (OAT_SIMD_INTRINSICS, which the
// other compilers accept too, to check that path).
#if defined(OAT_SIMD_AVX2) && !defined(OAT_SIMD_INTRINSICS)

typedef f32 Raw8 __attribute__((vector_size(32)));
typedef f32 Raw8Unaligned __attribute__((vector_size(32), aligned(4), may_alias));

struct F32x8 {
  static constexpr u32 N = 8;
  Raw8 v;
  static F32x8 load(const f32* p) { return {*reinterpret_cast<const Raw8Unaligned*>(p)}; }
  static F32x8 splat(f32 x) { return {x + Raw8{}}; }
};

static inline void store(f32* p, F32x8 a) { *reinterpret_cast<Raw8Unaligned*>(p) = a.v; }
static inline F32x8 operator+(F32x8 a, F32x8 b) { return {a.v + b.v}; }
static inline F32x8 operator-(F32x8 a, F32x8 b) { return {a.v - b.v}; }
static inline F32x8 operator*(F32x8 a, F32x8 b) { return {a.v * b.v}; }
static inline F32x8 mul_add(F32x8 a, F32x8 b, F32x8 c) { return {a.v * b.v + c.v}; }
static inline F32x8 mul_sub(F32x8 a, F32x8 b, F32x8 c) { return {c.v - a.v * b.v}; }

static inline void load2(const f32* p, F32x8& even, F32x8& odd) {
  Raw8 a = F32x8::load(p).v, b = F32x8::load(p + 8).v;
  even.v = __builtin_shufflevector(a, b, 0, 2, 4, 6, 8, 10, 12, 14);
  odd.v = __builtin_shufflevector(a, b, 1, 3, 5, 7, 9, 11, 13, 15);
}

static inline void store2(f32* p, F32x8 even, F32x8 odd) {
  store(p, F32x8{__builtin_shufflevector(even.v, odd.v, 0, 8, 1, 9, 2, 10, 3, 11)});
  store(p + 8, F32x8{__builtin_shufflevector(even.v, odd.v, 4, 12, 5, 13, 6, 14, 7, 15)});
}

#elif defined(OAT_SIMD_AVX2)

struct F32x8 {
  static constexpr u32 N = 8;
  __m256 v;
  static F32x8 load(const f32* p) { return {_mm256_loadu_ps(p)}; }
  static F32x8 splat(f32 x) { return {_mm256_set1_ps(x)}; }
};

static inline void store(f32* p, F32x8 a) { _mm256_storeu_ps(p, a.v); }
static inline F32x8 operator+(F32x8 a, F32x8 b) { return {_mm256_add_ps(a.v, b.v)}; }
static inline F32x8 operator-(F32x8 a, F32x8 b) { return {_mm256_sub_ps(a.v, b.v)}; }
static inline F32x8 operator*(F32x8 a, F32x8 b) { return {_mm256_mul_ps(a.v, b.v)}; }
static inline F32x8 mul_add(F32x8 a, F32x8 b, F32x8 c) { return {_mm256_fmadd_ps(a.v, b.v, c.v)}; }
static inline F32x8 mul_sub(F32x8 a, F32x8 b, F32x8 c) { return {_mm256_fnmadd_ps(a.v, b.v, c.v)}; }

// The shuffles of AVX work inside each half of a register, so the halves
// are put in order before or after.
static inline void load2(const f32* p, F32x8& even, F32x8& odd) {
  __m256 a = _mm256_loadu_ps(p), b = _mm256_loadu_ps(p + 8);
  __m256 lo = _mm256_permute2f128_ps(a, b, 0x20), hi = _mm256_permute2f128_ps(a, b, 0x31);
  even.v = _mm256_shuffle_ps(lo, hi, _MM_SHUFFLE(2, 0, 2, 0));
  odd.v = _mm256_shuffle_ps(lo, hi, _MM_SHUFFLE(3, 1, 3, 1));
}

static inline void store2(f32* p, F32x8 even, F32x8 odd) {
  __m256 lo = _mm256_unpacklo_ps(even.v, odd.v), hi = _mm256_unpackhi_ps(even.v, odd.v);
  _mm256_storeu_ps(p, _mm256_permute2f128_ps(lo, hi, 0x20));
  _mm256_storeu_ps(p + 8, _mm256_permute2f128_ps(lo, hi, 0x31));
}

#endif

#if defined(OAT_SIMD_AVX512) && !defined(OAT_SIMD_INTRINSICS)

typedef f32 Raw16 __attribute__((vector_size(64)));
typedef f32 Raw16Unaligned __attribute__((vector_size(64), aligned(4), may_alias));

struct F32x16 {
  static constexpr u32 N = 16;
  Raw16 v;
  static F32x16 load(const f32* p) { return {*reinterpret_cast<const Raw16Unaligned*>(p)}; }
  static F32x16 splat(f32 x) { return {x + Raw16{}}; }
};

static inline void store(f32* p, F32x16 a) { *reinterpret_cast<Raw16Unaligned*>(p) = a.v; }
static inline F32x16 operator+(F32x16 a, F32x16 b) { return {a.v + b.v}; }
static inline F32x16 operator-(F32x16 a, F32x16 b) { return {a.v - b.v}; }
static inline F32x16 operator*(F32x16 a, F32x16 b) { return {a.v * b.v}; }
static inline F32x16 mul_add(F32x16 a, F32x16 b, F32x16 c) { return {a.v * b.v + c.v}; }
static inline F32x16 mul_sub(F32x16 a, F32x16 b, F32x16 c) { return {c.v - a.v * b.v}; }

static inline void load2(const f32* p, F32x16& even, F32x16& odd) {
  Raw16 a = F32x16::load(p).v, b = F32x16::load(p + 16).v;
  even.v = __builtin_shufflevector(a, b, 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30);
  odd.v = __builtin_shufflevector(a, b, 1, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31);
}

static inline void store2(f32* p, F32x16 even, F32x16 odd) {
  store(p, F32x16{__builtin_shufflevector(even.v, odd.v, 0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23)});
  store(p + 16, F32x16{__builtin_shufflevector(even.v, odd.v, 8, 24, 9, 25, 10, 26, 11, 27, 12, 28, 13, 29, 14, 30, 15, 31)});
}

#elif defined(OAT_SIMD_AVX512)

struct F32x16 {
  static constexpr u32 N = 16;
  __m512 v;
  static F32x16 load(const f32* p) { return {_mm512_loadu_ps(p)}; }
  static F32x16 splat(f32 x) { return {_mm512_set1_ps(x)}; }
};

static inline void store(f32* p, F32x16 a) { _mm512_storeu_ps(p, a.v); }
static inline F32x16 operator+(F32x16 a, F32x16 b) { return {_mm512_add_ps(a.v, b.v)}; }
static inline F32x16 operator-(F32x16 a, F32x16 b) { return {_mm512_sub_ps(a.v, b.v)}; }
static inline F32x16 operator*(F32x16 a, F32x16 b) { return {_mm512_mul_ps(a.v, b.v)}; }
static inline F32x16 mul_add(F32x16 a, F32x16 b, F32x16 c) { return {_mm512_fmadd_ps(a.v, b.v, c.v)}; }
static inline F32x16 mul_sub(F32x16 a, F32x16 b, F32x16 c) { return {_mm512_fnmadd_ps(a.v, b.v, c.v)}; }

static inline void load2(const f32* p, F32x16& even, F32x16& odd) {
  __m512 a = _mm512_loadu_ps(p), b = _mm512_loadu_ps(p + 16);
  __m512i pick = _mm512_setr_epi32(0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30);
  even.v = _mm512_permutex2var_ps(a, pick, b);
  odd.v = _mm512_permutex2var_ps(a, _mm512_add_epi32(pick, _mm512_set1_epi32(1)), b);
}

static inline void store2(f32* p, F32x16 even, F32x16 odd) {
  __m512i first = _mm512_setr_epi32(0, 16, 1, 17, 2, 18, 3, 19, 4, 20, 5, 21, 6, 22, 7, 23);
  _mm512_storeu_ps(p, _mm512_permutex2var_ps(even.v, first, odd.v));
  _mm512_storeu_ps(p + 16, _mm512_permutex2var_ps(even.v, _mm512_add_epi32(first, _mm512_set1_epi32(8)), odd.v));
}

#endif

} // namespace oat::simd
