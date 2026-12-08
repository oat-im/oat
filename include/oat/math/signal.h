// oat/math/signal.h - from samples to a spectrum: the Fourier transform,
// windows, magnitudes, decibels and bands.
//
// IQ data is Complex, an alias of std::complex<f32>: two f32, real then
// imaginary, the layout radio and DSP libraries exchange, so a buffer from
// one of them is a Span<Complex> without a copy.
//
// Nothing here allocates except Fft::create. The callers pass the scratch.
#pragma once

#include "../memory.h"

#include <complex>

namespace oat::math {

using Complex = std::complex<f32>;

// The discrete Fourier transform for one size, a power of two. create builds
// the tables for that size once; forward and inverse then work in place and
// may run on several threads at the same time.
//
//   Fft fft = Fft::create(1024, a);
//   fft.forward(iq);   // iq.size() == 1024
//   fft.destroy(a);
struct Fft {
  f32* twiddles = nullptr;
  u32* swaps = nullptr;
  u32 swap_count = 0;
  u32 n = 0;
  // How many f32 the kernels work on at a time: what simd_lanes() returned when
  // the Fft was created. Lower it to run narrower kernels (0 is the plain C++
  // ones): the same results to within rounding, slower. For telling them apart when something
  // looks wrong.
  u32 lanes = 0;

  static Fft create(u32 n, Allocator& a);
  void destroy(Allocator& a);

  // forward is unscaled: bin k is the sum of data[i] * e^(-2 pi i k / n).
  // inverse divides by n, so inverse(forward(x)) is x.
  void forward(Span<Complex> data) const;
  void inverse(Span<Complex> data) const;
};

// The widest kernels this build of oat_math has that this processor runs:
// 16 (AVX-512), 8 (AVX2 with FMA), 4 (NEON, SSE2), or 0 for plain C++ only,
// as on other targets and when oat was configured with OAT_SIMD=OFF.
u32 simd_lanes();

// Periodic windows, the kind meant for a transform.
enum class Window : u8 { None, Hann, Hamming, Blackman };

f32 window_at(Window w, u32 i, u32 n);
void apply_window(Span<f32> samples, Window w);
void apply_window(Span<Complex> samples, Window w);

// The magnitude spectrum of fft.n real samples: out[k], for k below n / 2,
// is the bin at k * sample_rate / n Hz. Scaled so that a sine of amplitude 1
// that falls on a bin reads 1, whichever window is used. `work` is scratch
// for n values; `out` takes n / 2.
void spectrum(const Fft& fft, Span<const f32> samples, Window w, Span<Complex> work, Span<f32> out);

// The same for IQ samples, where every bin is its own frequency: out takes n
// values, ordered from -sample_rate / 2 up, with 0 Hz at out[n / 2].
void spectrum_iq(const Fft& fft, Span<const Complex> samples, Window w, Span<Complex> work, Span<f32> out);

// 20 log10(magnitude), and floor_db for anything below that.
f32 decibels(f32 magnitude, f32 floor_db = -120);

// Magnitudes to display levels, in place: floor_db (negative) and below
// become 0, a magnitude of 1 and above becomes 1, linear in decibels between.
void to_levels(Span<f32> magnitudes, f32 floor_db);

// The bins of a spectrum (see spectrum) grouped into bands that are equally
// wide in octaves, from lo_hz to hi_hz. A band takes the largest of its
// bins; one narrower than a bin, as the low bands are, reads between the two
// bins around its centre.
void log_bands(Span<const f32> magnitudes, f32 sample_rate, f32 lo_hz, f32 hi_hz, Span<f32> bands);

// Peak marks that drop slowly: each held value falls by `fall` and is lifted
// to `now` where that is higher.
void peak_hold(Span<f32> held, Span<const f32> now, f32 fall);

} // namespace oat::math
