// src/math/signal.cpp - the Fourier transform and what a spectrum display needs around it.

namespace oat::math {

static constexpr f64 SIGNAL_TAU = 6.283185307179586476925;
static constexpr u32 FFT_REVERSE_BITS = 5;
static constexpr u32 FFT_REVERSE_MIN = 1u << 14; // from this size the plain swaps miss the cache

// e^(-2 pi i k / n) as cosine and sine.
static void fft_root(u32 k, u32 n, f32& re, f32& im) {
  f64 angle = -SIGNAL_TAU * k / n;
  re = static_cast<f32>(std::cos(angle));
  im = static_cast<f32>(std::sin(angle));
}

// `twiddles` holds 2 n values. From 16 up they are what each pass after the
// reordering reads, in the order it reads them, real and imaginary parts in
// arrays of their own so the kernels load them a vector at a time. Below 16 it is the n roots of
// one, for the transform by its definition. `swaps` is the bit-reversed
// order as the pairs to exchange, for the sizes that use it.
Fft Fft::create(u32 n, Allocator& a) {
  OAT_ASSERT_MSG(n > 0 && (n & (n - 1)) == 0, "Fft::create: the size must be a power of two");
  Fft fft;
  fft.n = n;
  fft.lanes = simd_lanes();
  fft.twiddles = alloc_array<f32>(a, 2 * n);
  f32* w = fft.twiddles;
  if (n < 16) {
    for (u32 k = 0; k < n; ++k) fft_root(k, n, w[2 * k], w[2 * k + 1]);
    return fft;
  }
  u32 half = fft_start(n);
  if (fft_starts_with_pass2(n)) {
    for (u32 k = 0; k < half; ++k) fft_root(k, 2 * half, w[k], w[half + k]);
    w += 2 * half;
    half *= 2;
  }
  for (; half < n; half *= 4) {
    for (u32 k = 0; k < half; ++k) {
      fft_root(k, 4 * half, w[k], w[half + k]); // w, its square and its cube
      fft_root(2 * k, 4 * half, w[2 * half + k], w[3 * half + k]);
      fft_root(3 * k, 4 * half, w[4 * half + k], w[5 * half + k]);
    }
    w += 6 * half;
  }
  if (n >= FFT_REVERSE_MIN) return fft; // fft_reorder needs no table
  fft.swaps = alloc_array<u32>(a, n);
  for (u32 i = 1, j = 0; i < n; ++i) {
    u32 bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      fft.swaps[fft.swap_count++] = i;
      fft.swaps[fft.swap_count++] = j;
    }
  }
  return fft;
}

void Fft::destroy(Allocator& a) {
  a.free(twiddles, sizeof(f32) * 2 * n);
  if (swaps) a.free(swaps, sizeof(u32) * n);
  *this = Fft{};
}

// The sizes too small for the kernels, by the definition.
static void fft_small(f32* d, const f32* roots, u32 n) {
  f32 in[16];
  for (u32 i = 0; i < 2 * n; ++i) in[i] = d[i];
  for (u32 k = 0; k < n; ++k) {
    f32 re = 0, im = 0;
    for (u32 i = 0; i < n; ++i) {
      u32 r = (k * i) & (n - 1);
      re += in[2 * i] * roots[2 * r] - in[2 * i + 1] * roots[2 * r + 1];
      im += in[2 * i] * roots[2 * r + 1] + in[2 * i + 1] * roots[2 * r];
    }
    d[2 * k] = re;
    d[2 * k + 1] = im;
  }
}

static u32 fft_reverse(u32 v, u32 bits) {
  u32 r = 0;
  for (u32 i = 0; i < bits; ++i) r |= ((v >> i) & 1) << (bits - 1 - i);
  return r;
}

// Bit-reversed order for a large size. Swapping value by value jumps between
// addresses a large power of two apart, which all land in the same few cache
// slots. This moves blocks through a small buffer instead, so that both the
// reads and the writes run along rows (Carter and Gatlin's COBRA). An index
// is taken as top, middle and low bits (a, b, c); its place is (c, b, a)
// with each part reversed.
static void fft_reorder(Complex* x, u32 n) {
  constexpr u32 Q = FFT_REVERSE_BITS, SIDE = 1u << Q;
  u32 bits = 0;
  while ((1u << bits) < n) ++bits;
  u32 middle = bits - 2 * Q, top = bits - Q;
  u32 rev[SIDE];
  for (u32 i = 0; i < SIDE; ++i) rev[i] = fft_reverse(i, Q);
  Complex buffer[SIDE * SIDE];
  for (u32 b = 0; b < (1u << middle); ++b) {
    u32 rb = fft_reverse(b, middle);
    if (b > rb) continue;
    for (u32 a = 0; a < SIDE; ++a) {
      const Complex* row = x + ((a << top) | (b << Q));
      Complex* out = buffer + (rev[a] << Q);
      for (u32 c = 0; c < SIDE; ++c) out[c] = row[c];
    }
    for (u32 c = 0; c < SIDE; ++c) {
      Complex* row = x + ((rev[c] << top) | (rb << Q));
      for (u32 a = 0; a < SIDE; ++a) {
        Complex t = row[a];
        row[a] = buffer[(a << Q) | c];
        buffer[(a << Q) | c] = t;
      }
    }
    if (b == rb) continue;
    for (u32 a = 0; a < SIDE; ++a) {
      Complex* row = x + ((rev[a] << top) | (b << Q));
      const Complex* in = buffer + (a << Q);
      for (u32 c = 0; c < SIDE; ++c) row[c] = in[c];
    }
  }
}

// What this processor can run of what the build has: 16 (AVX-512), 8 (AVX2
// with FMA), 4 (NEON, SSE2) or 0.
static u32 fft_lanes() {
#if OAT_MATH_AVX
#  if defined(_MSC_VER) && !defined(__clang__)
  int r[4];
  __cpuidex(r, 1, 0);
  bool os_saves = (r[2] & (1 << 27)) != 0, fma = (r[2] & (1 << 12)) != 0;
  u64 saved = os_saves ? _xgetbv(0) : 0;
  __cpuidex(r, 7, 0);
  bool avx2 = (r[1] & (1 << 5)) != 0 && fma && (saved & 0x6) == 0x6;
  bool avx512 = (r[1] & (1 << 16)) != 0 && (saved & 0xe6) == 0xe6;
#  else
  bool avx2 = __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
  bool avx512 = __builtin_cpu_supports("avx512f");
#  endif
  if (avx512) return 16;
  if (avx2) return 8;
#endif
  return OAT_SIMD_ACTIVE ? 4 : 0;
}

u32 simd_lanes() {
  static const u32 lanes = fft_lanes();
  return lanes;
}

// A stage on the kernels of one width.
static void fft_kernels(f32* d, const f32* w, u32 n, u32 lanes, FftStage stage) {
#if OAT_MATH_AVX
  if (lanes >= 16) return fft_stage_avx512(d, w, n, stage);
  if (lanes >= 8) return fft_stage_avx2(d, w, n, stage);
#endif
  if (lanes >= 4) return fft_stage<simd::F32x4, simd::F32x4, simd::F32x4>(d, w, n, stage);
  fft_stage<simd::Plain4, simd::Plain4, simd::Plain4>(d, w, n, stage);
}

// Works on the f32 pairs directly: multiplying two std::complex also checks
// for infinities and NaN on every product, which a transform has no use for.
void Fft::forward(Span<Complex> data) const {
  OAT_ASSERT_MSG(data.size() == n, "Fft: the data must have the size the Fft was created for");
  f32* d = reinterpret_cast<f32*>(data.data());
  if (n < 16) return fft_small(d, twiddles, n);
  u32 use = min(lanes, simd_lanes());
  fft_kernels(d, twiddles, n, use, FftStage::First);
  fft_kernels(d, twiddles, n, use, FftStage::Second);
  if (n >= FFT_REVERSE_MIN) fft_reorder(data.data(), n);
  for (u32 s = 0; s < swap_count; s += 2) {
    Complex* a = data.data() + swaps[s];
    Complex* b = data.data() + swaps[s + 1];
    Complex t = *a;
    *a = *b;
    *b = t;
  }
  fft_kernels(d, twiddles, n, use, FftStage::Passes);
}

// The inverse is the forward transform read backwards: bin k of one is bin
// n - k of the other, over n.
void Fft::inverse(Span<Complex> data) const {
  forward(data);
  f32 scale = 1.0f / static_cast<f32>(n);
  Complex* d = data.data();
  d[0] *= scale;
  if (n > 1) d[n / 2] *= scale;
  for (u32 k = 1; k < n / 2; ++k) {
    Complex lo = d[k], hi = d[n - k];
    d[k] = hi * scale;
    d[n - k] = lo * scale;
  }
}

f32 window_at(Window w, u32 i, u32 n) {
  f64 x = n > 0 ? SIGNAL_TAU * i / n : 0;
  switch (w) {
  case Window::None: return 1;
  case Window::Hann: return static_cast<f32>(0.5 - 0.5 * std::cos(x));
  case Window::Hamming: return static_cast<f32>(0.54 - 0.46 * std::cos(x));
  case Window::Blackman: return static_cast<f32>(0.42 - 0.5 * std::cos(x) + 0.08 * std::cos(2 * x));
  }
  return 1;
}

// The mean of a window's values: what it leaves of a steady tone.
static f32 window_mean(Window w) {
  switch (w) {
  case Window::None: return 1;
  case Window::Hann: return 0.5f;
  case Window::Hamming: return 0.54f;
  case Window::Blackman: return 0.42f;
  }
  return 1;
}

void apply_window(Span<f32> samples, Window w) {
  if (w == Window::None) return;
  u32 n = static_cast<u32>(samples.size());
  for (u32 i = 0; i < n; ++i) samples[i] *= window_at(w, i, n);
}

void apply_window(Span<Complex> samples, Window w) {
  if (w == Window::None) return;
  u32 n = static_cast<u32>(samples.size());
  for (u32 i = 0; i < n; ++i) samples[i] *= window_at(w, i, n);
}

void spectrum(const Fft& fft, Span<const f32> samples, Window w, Span<Complex> work, Span<f32> out) {
  u32 n = fft.n;
  OAT_ASSERT(samples.size() == n && work.size() >= n && out.size() >= n / 2);
  for (u32 i = 0; i < n; ++i) work[i] = Complex(samples[i] * window_at(w, i, n), 0);
  fft.forward(work.first(n));
  // A real tone is split between a bin and its mirror image; bin 0 is its own.
  f32 scale = 2.0f / (static_cast<f32>(n) * window_mean(w));
  for (u32 k = 0; k < n / 2; ++k) out[k] = std::hypot(work[k].real(), work[k].imag()) * scale;
  if (n >= 2) out[0] *= 0.5f;
}

void spectrum_iq(const Fft& fft, Span<const Complex> samples, Window w, Span<Complex> work, Span<f32> out) {
  u32 n = fft.n;
  OAT_ASSERT(samples.size() == n && work.size() >= n && out.size() >= n);
  for (u32 i = 0; i < n; ++i) work[i] = samples[i] * window_at(w, i, n);
  fft.forward(work.first(n));
  f32 scale = 1.0f / (static_cast<f32>(n) * window_mean(w));
  for (u32 k = 0; k < n; ++k) {
    Complex bin = work[(k + n / 2) % n];
    out[k] = std::hypot(bin.real(), bin.imag()) * scale;
  }
}

f32 decibels(f32 magnitude, f32 floor_db) {
  if (!(magnitude > 0)) return floor_db;
  f32 db = 20 * std::log10(magnitude);
  return db > floor_db ? db : floor_db;
}

void to_levels(Span<f32> magnitudes, f32 floor_db) {
  OAT_ASSERT(floor_db < 0);
  for (f32& m : magnitudes) {
    f32 level = 1 - decibels(m, floor_db) / floor_db;
    m = level < 1 ? level : 1;
  }
}

void log_bands(Span<const f32> magnitudes, f32 sample_rate, f32 lo_hz, f32 hi_hz, Span<f32> bands) {
  OAT_ASSERT(sample_rate > 0 && lo_hz > 0 && hi_hz > lo_hz);
  usize bins = magnitudes.size();
  f64 bin_hz = sample_rate / (2.0 * static_cast<f64>(bins));
  f64 octaves = std::log2(static_cast<f64>(hi_hz) / lo_hz);
  for (usize b = 0; b < bands.size(); ++b) {
    f64 from = lo_hz * std::exp2(octaves * static_cast<f64>(b) / static_cast<f64>(bands.size())) / bin_hz;
    f64 to = lo_hz * std::exp2(octaves * static_cast<f64>(b + 1) / static_cast<f64>(bands.size())) / bin_hz;
    f32 value = 0;
    if (bins == 0 || from >= static_cast<f64>(bins)) {
      // past the last bin: nothing
    } else if (to - from < 1) {
      f64 centre = (from + to) / 2;
      usize i = static_cast<usize>(centre);
      f32 next = i + 1 < bins ? magnitudes[i + 1] : magnitudes[i];
      value = magnitudes[i] + (next - magnitudes[i]) * static_cast<f32>(centre - static_cast<f64>(i));
    } else {
      usize end = min(static_cast<usize>(std::ceil(to)), bins);
      for (usize i = static_cast<usize>(from); i < end; ++i) value = max(value, magnitudes[i]);
    }
    bands[b] = value;
  }
}

void peak_hold(Span<f32> held, Span<const f32> now, f32 fall) {
  for (usize i = 0; i < held.size(); ++i) {
    f32 v = held[i] - fall;
    held[i] = i < now.size() && now[i] > v ? now[i] : v > 0 ? v : 0;
  }
}

} // namespace oat::math
