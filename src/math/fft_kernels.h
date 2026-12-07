// src/math/fft_kernels.h - the passes of the Fourier transform, written once
// over a vector type V of V::N floats (see simd.h). Everything here is static:
// the file is compiled again, with other instruction sets switched on, by the
// units that hold the wide kernels, and the copies must not be merged.
//
// A transform of n values is log2(n) passes, each joining blocks of `half`
// values in pairs, after the values are put in bit-reversed order. Here they
// go two passes at a time, and the first four happen before the reordering
// (fft_first, fft_second): the values that meet in them are far apart then,
// each stream of them contiguous, where afterwards they would be neighbours
// that no vector could hold apart.
#pragma once

namespace oat::math {

static constexpr u32 FFT_BLOCK = 4096; // values: 32 KiB, inside a first-level cache
static constexpr u32 FFT_EARLY_MIN = 64; // from this size fft_second runs

// The block size the passes after the reordering start from.
static inline u32 fft_start(u32 n) { return n >= FFT_EARLY_MIN ? 16 : 4; }

// Those passes go two at a time (fft_pass4), after a single fft_pass2 if
// their number is odd.
static inline bool fft_starts_with_pass2(u32 n) {
  u32 passes = 0;
  for (u32 half = fft_start(n); half < n; half *= 2) ++passes;
  return passes % 2 == 1;
}

// Blocks of `half` joined in fours, the arithmetic of two passes with three
// multiplies where they would take four on their own: with w the twiddle of
// the second pass, the first one's is w squared and the upper pair's is
// -i w. x0 to x3 are the four blocks in order; w1, w2, w3 are w, its square
// and its cube.
template <class V>
static inline void fft_butterfly(V& x0r, V& x0i, V& x1r, V& x1i, V& x2r, V& x2i, V& x3r, V& x3i, V w1r, V w1i, V w2r,
                                 V w2i, V w3r, V w3i) {
  V ar = simd::mul_sub(x1i, w2i, x1r * w2r), ai = simd::mul_add(x1i, w2r, x1r * w2i);
  V br = simd::mul_sub(x2i, w1i, x2r * w1r), bi = simd::mul_add(x2i, w1r, x2r * w1i);
  V cr = simd::mul_sub(x3i, w3i, x3r * w3r), ci = simd::mul_add(x3i, w3r, x3r * w3i);
  V s0r = x0r + ar, s0i = x0i + ai, s1r = x0r - ar, s1i = x0i - ai;
  V s2r = br + cr, s2i = bi + ci, s3r = br - cr, s3i = bi - ci;
  x0r = s0r + s2r, x0i = s0i + s2i;
  x1r = s1r + s3i, x1i = s1i - s3r;
  x2r = s0r - s2r, x2i = s0i - s2i;
  x3r = s1r - s3i, x3i = s1i + s3r;
}

// The first two passes, whose twiddles are 1 and -i, before the reordering:
// the four values that meet are a quarter of the data apart, in the order
// 0, 2, 1, 3. n is at least 4 V::N.
template <class V>
static void fft_first(f32* d, u32 n) {
  f32* q1 = d + n / 2; // the value at j + n / 4
  f32* q2 = d + n;     // at j + n / 2
  f32* q3 = q2 + n / 2;
  for (u32 j = 0; j < n / 2; j += 2 * V::N) {
    V ar, ai, br, bi, cr, ci, er, ei;
    simd::load2(d + j, ar, ai);
    simd::load2(q2 + j, br, bi);
    simd::load2(q1 + j, cr, ci);
    simd::load2(q3 + j, er, ei);
    V s0r = ar + br, s0i = ai + bi, s1r = ar - br, s1i = ai - bi;
    V t0r = cr + er, t0i = ci + ei, t1r = ci - ei, t1i = er - cr; // t1 is -i times the difference
    simd::store2(d + j, s0r + t0r, s0i + t0i);
    simd::store2(q2 + j, s1r + t1r, s1i + t1i);
    simd::store2(q1 + j, s0r - t0r, s0i - t0i);
    simd::store2(q3 + j, s1r - t1r, s1i - t1i);
  }
}

// The third and fourth passes, before the reordering as well. What will be
// a block of 16 neighbours is 16 runs here, each a sixteenth of the data:
// the four runs of a quarter meet, in the order 0, 2, 1, 3, and a whole
// quarter shares one twiddle, e^(-2 pi i k / 16) with k = 0, 2, 1, 3 for the
// quarters in turn. n is at least 16 V::N.
template <class V>
static void fft_second(f32* d, u32 n) {
  // e^(-2 pi i m / 16) for m up to 9: the twiddle of k = 3, cubed.
  static const f32 RE[10] = {1.0f,          0.923879533f,  0.707106781f,  0.382683432f,  0.0f,
                             -0.382683432f, -0.707106781f, -0.923879533f, -1.0f,         -0.923879533f};
  static const f32 IM[10] = {0.0f,          -0.382683432f, -0.707106781f, -0.923879533f, -1.0f,
                             -0.923879533f, -0.707106781f, -0.382683432f, 0.0f,          0.382683432f};
  static const u32 ORDER[4] = {0, 2, 1, 3};
  u32 run = n / 8; // floats in a sixteenth
  for (u32 q = 0; q < 4; ++q) {
    u32 k = ORDER[q];
    V w1r = V::splat(RE[k]), w1i = V::splat(IM[k]);
    V w2r = V::splat(RE[2 * k]), w2i = V::splat(IM[2 * k]);
    V w3r = V::splat(RE[3 * k]), w3i = V::splat(IM[3 * k]);
    f32* p0 = d + q * 4 * run;
    f32* p1 = p0 + 2 * run;
    f32* p2 = p0 + run;
    f32* p3 = p0 + 3 * run;
    for (u32 j = 0; j < run; j += 2 * V::N) {
      V x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i;
      simd::load2(p0 + j, x0r, x0i);
      simd::load2(p1 + j, x1r, x1i);
      simd::load2(p2 + j, x2r, x2i);
      simd::load2(p3 + j, x3r, x3i);
      fft_butterfly(x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, w1r, w1i, w2r, w2i, w3r, w3i);
      simd::store2(p0 + j, x0r, x0i);
      simd::store2(p1 + j, x1r, x1i);
      simd::store2(p2 + j, x2r, x2i);
      simd::store2(p3 + j, x3r, x3i);
    }
  }
}

// Between the passes after the reordering the values are kept as V::N real
// parts, then their V::N imaginary parts, and so on: a pass then loads and
// stores whole vectors with nothing to shuffle. The first of them reads the
// usual pairs (interleaved) and the last writes them again.
template <class V>
static inline void fft_load(const f32* p, V& re, V& im, bool interleaved) {
  if (interleaved) return simd::load2(p, re, im);
  re = V::load(p);
  im = V::load(p + V::N);
}

template <class V>
static inline void fft_store(f32* p, V re, V im, bool interleaved) {
  if (interleaved) return simd::store2(p, re, im);
  simd::store(p, re);
  simd::store(p + V::N, im);
}

// One pass: blocks of `half` values are joined in pairs. Only ever the first
// pass after the reordering, with another to follow.
template <class V>
static void fft_pass2(f32* d, const f32* w, u32 n, u32 half) {
  for (f32* lo = d, *end = d + 2 * n; lo < end; lo += 4 * half) {
    f32* hi = lo + 2 * half;
    for (u32 k = 0; k < half; k += V::N) {
      V wr = V::load(w + k), wi = V::load(w + half + k);
      V lr, li, hr, hj;
      simd::load2(lo + 2 * k, lr, li);
      simd::load2(hi + 2 * k, hr, hj);
      V tr = simd::mul_sub(hj, wi, hr * wr), ti = simd::mul_add(hj, wr, hr * wi);
      fft_store(lo + 2 * k, lr + tr, li + ti, false);
      fft_store(hi + 2 * k, lr - tr, li - ti, false);
    }
  }
}

// Two passes in one sweep over the data.
template <class V>
static void fft_pass4(f32* d, const f32* w, u32 n, u32 half, bool first, bool last) {
  for (f32* p0 = d, *end = d + 2 * n; p0 < end; p0 += 8 * half) {
    f32* p1 = p0 + 2 * half;
    f32* p2 = p1 + 2 * half;
    f32* p3 = p2 + 2 * half;
    for (u32 k = 0; k < half; k += V::N) {
      V w1r = V::load(w + k), w1i = V::load(w + half + k);
      V w2r = V::load(w + 2 * half + k), w2i = V::load(w + 3 * half + k);
      V w3r = V::load(w + 4 * half + k), w3i = V::load(w + 5 * half + k);
      V x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i;
      fft_load(p0 + 2 * k, x0r, x0i, first);
      fft_load(p1 + 2 * k, x1r, x1i, first);
      fft_load(p2 + 2 * k, x2r, x2i, first);
      fft_load(p3 + 2 * k, x3r, x3i, first);
      fft_butterfly(x0r, x0i, x1r, x1i, x2r, x2i, x3r, x3i, w1r, w1i, w2r, w2i, w3r, w3i);
      fft_store(p0 + 2 * k, x0r, x0i, last);
      fft_store(p1 + 2 * k, x1r, x1i, last);
      fft_store(p2 + 2 * k, x2r, x2i, last);
      fft_store(p3 + 2 * k, x3r, x3i, last);
    }
  }
}

// Every pass after the reordering. A large transform goes block by block
// through the passes that stay inside a block, while it is in the cache, and
// only then through the passes that span blocks. The blocks the passes start
// from are at least V::N long.
template <class V>
static void fft_passes(f32* d, const f32* w, u32 n) {
  u32 block = n > FFT_BLOCK ? FFT_BLOCK : n;
  u32 half = 0;
  const f32* rest = w;
  for (u32 at = 0; at < n; at += block) {
    f32* b = d + 2 * at;
    bool first = true;
    half = fft_start(n);
    rest = w;
    if (fft_starts_with_pass2(n)) {
      fft_pass2<V>(b, rest, block, half);
      rest += 2 * half;
      half *= 2;
      first = false;
    }
    for (; 4 * half <= block; half *= 4) {
      fft_pass4<V>(b, rest, block, half, first, 4 * half == n);
      rest += 6 * half;
      first = false;
    }
  }
  for (; half < n; half *= 4) {
    fft_pass4<V>(d, rest, n, half, false, 4 * half == n);
    rest += 6 * half;
  }
}

// The three stages of a transform on the widest of three types that the
// size allows. S has four floats, which every size from 16 can use.
enum class FftStage : u8 { First, Second, Passes };

template <class S, class M, class W>
static void fft_stage(f32* d, const f32* w, u32 n, FftStage stage) {
  switch (stage) {
  case FftStage::First:
    if (n >= 4 * W::N) return fft_first<W>(d, n);
    if (n >= 4 * M::N) return fft_first<M>(d, n);
    return fft_first<S>(d, n);
  case FftStage::Second:
    if (n < FFT_EARLY_MIN) return;
    if (n >= 16 * W::N) return fft_second<W>(d, n);
    if (n >= 16 * M::N) return fft_second<M>(d, n);
    return fft_second<S>(d, n);
  case FftStage::Passes:
    if (fft_start(n) >= W::N) return fft_passes<W>(d, w, n);
    if (fft_start(n) >= M::N) return fft_passes<M>(d, w, n);
    return fft_passes<S>(d, w, n);
  }
}

} // namespace oat::math
