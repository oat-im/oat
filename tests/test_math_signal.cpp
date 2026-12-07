#include "test.h"

#include <oat/math.h>
#include <oat/oat.h>

#include <chrono>
#include <cmath>
#include <vector>

using namespace oat;
using namespace oat::math;

namespace {

const f64 TAU = 6.283185307179586;

// The transform by its definition, in f64: what Fft has to agree with.
std::vector<std::complex<f64>> dft(const std::vector<Complex>& x, f64 sign) {
  usize n = x.size();
  std::vector<std::complex<f64>> out(n);
  for (usize k = 0; k < n; ++k)
    for (usize i = 0; i < n; ++i)
      out[k] += std::complex<f64>(x[i]) * std::polar(1.0, sign * TAU * static_cast<f64>(k * i % n) / static_cast<f64>(n));
  return out;
}

std::vector<Complex> noise(u32 n, u64 seed) {
  Rng rng = Rng::seeded(seed);
  std::vector<Complex> x(n);
  for (Complex& v : x) v = Complex(rng.next_f32() * 2 - 1, rng.next_f32() * 2 - 1);
  return x;
}

bool near(f64 a, f64 b, f64 tolerance) { return std::abs(a - b) <= tolerance; }

} // namespace

TEST(math_fft_matches_the_definition) {
  Allocator h = heap();
  for (u32 n : {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 1024u, 2048u, 16384u}) {
    Fft fft = Fft::create(n, h);
    std::vector<Complex> x = noise(n, n);
    std::vector<std::complex<f64>> want = dft(x, -1);
    std::vector<Complex> got = x;
    fft.forward(got);
    f64 worst = 0;
    for (u32 k = 0; k < n; ++k) worst = std::max(worst, std::abs(std::complex<f64>(got[k]) - want[k]));
    CHECK(worst < 1e-5 * n); // sums of n values of size 1 in f32

    fft.inverse(got);
    worst = 0;
    for (u32 k = 0; k < n; ++k) worst = std::max(worst, static_cast<f64>(std::abs(got[k] - x[k])));
    CHECK(worst < 1e-5);
    fft.destroy(h);
    CHECK(fft.twiddles == nullptr && fft.n == 0);
  }
}

// Every width of kernel this build and processor have, against the plain
// C++ ones: the same values at sizes that take each path, and in an
// optimized build the widest takes less time, which is what shows it is the
// one running.
TEST(math_fft_simd_matches_plain_and_is_faster) {
  Allocator h = heap();
  for (u32 n : {16u, 32u, 64u, 128u, 256u, 2048u, 1u << 16}) {
    Fft fft = Fft::create(n, h);
    CHECK(fft.lanes == simd_lanes());
    Fft plain = fft;
    plain.lanes = 0;
    std::vector<Complex> x = noise(n, 99), want = x;
    plain.forward(want);
    for (u32 lanes : {4u, 8u, 16u}) {
      if (lanes > simd_lanes()) break;
      Fft narrow = fft;
      narrow.lanes = lanes;
      std::vector<Complex> got = x;
      narrow.forward(got);
      f64 worst = 0;
      for (u32 k = 0; k < n; ++k) worst = std::max(worst, static_cast<f64>(std::abs(got[k] - want[k])));
      CHECK(worst < 1e-6 * n); // they round differently where one has a fused multiply-add
    }
    fft.destroy(h);
  }

#if !OAT_DEBUG && !OAT_ASAN
  if (simd_lanes() > 0) {
    const u32 n = 1u << 16;
    Fft fft = Fft::create(n, h);
    Fft plain = fft;
    plain.lanes = 0;
    std::vector<Complex> x = noise(n, 99);
    auto best = [&](const Fft& f) {
      f64 least = 1e9;
      for (u32 trial = 0; trial < 9; ++trial) {
        std::vector<Complex> work = x;
        auto start = std::chrono::steady_clock::now();
        for (u32 r = 0; r < 8; ++r) f.forward(work);
        least = std::min(least, std::chrono::duration<f64>(std::chrono::steady_clock::now() - start).count());
      }
      return least;
    };
    f64 fast = best(fft), slow = best(plain);
    CHECK(fast < slow);
    if (!(fast < slow)) std::printf("  simd %.1f us, plain %.1f us\n", fast * 1e6 / 8, slow * 1e6 / 8);
    fft.destroy(h);
  }
#endif
}

TEST(math_fft_known_transforms) {
  Allocator h = heap();
  Fft fft = Fft::create(8, h);
  Complex impulse[8] = {Complex(1, 0)};
  fft.forward(impulse);
  for (Complex v : impulse) CHECK(near(v.real(), 1, 1e-6) && near(v.imag(), 0, 1e-6));

  // e^(2 pi i 3 t / 8) is bin 3 alone, with all 8 samples added up.
  Complex tone[8];
  for (u32 i = 0; i < 8; ++i) tone[i] = std::polar(1.0f, static_cast<f32>(TAU * 3 * i / 8));
  fft.forward(tone);
  for (u32 k = 0; k < 8; ++k) CHECK(near(std::abs(tone[k]), k == 3 ? 8 : 0, 1e-5));

  // Energy is kept: the sum of |X|^2 is n times the sum of |x|^2.
  std::vector<Complex> x = noise(8, 7);
  f64 before = 0;
  f64 after = 0;
  for (Complex v : x) before += std::norm(v);
  fft.forward(x);
  for (Complex v : x) after += std::norm(v);
  CHECK(near(after, 8 * before, 1e-4));
  fft.destroy(h);
}

#if OAT_DEBUG
TEST(math_fft_asserts_on_a_wrong_size) {
  Allocator h = heap();
  CHECK_ASSERTS(Fft::create(12, h));
  CHECK_ASSERTS(Fft::create(0, h));
  Fft fft = Fft::create(8, h);
  Complex four[4];
  CHECK_ASSERTS(fft.forward(four));
  fft.destroy(h);
}
#endif

TEST(math_windows) {
  CHECK(window_at(Window::None, 3, 8) == 1);
  CHECK(near(window_at(Window::Hann, 0, 8), 0, 1e-7) && near(window_at(Window::Hann, 4, 8), 1, 1e-7));
  CHECK(near(window_at(Window::Hamming, 0, 8), 0.08, 1e-6) && near(window_at(Window::Hamming, 4, 8), 1, 1e-6));
  CHECK(near(window_at(Window::Blackman, 0, 8), 0, 1e-6) && near(window_at(Window::Blackman, 4, 8), 1, 1e-6));
  // Periodic: the value at n would be the value at 0, so 1 and n - 1 are a pair.
  CHECK(near(window_at(Window::Hann, 1, 8), window_at(Window::Hann, 7, 8), 1e-7));

  f32 real[4] = {1, 1, 1, 1};
  apply_window(Span<f32>(real), Window::Hann);
  CHECK(near(real[0], 0, 1e-7) && near(real[1], 0.5, 1e-7) && near(real[2], 1, 1e-7) && near(real[3], 0.5, 1e-7));
  Complex iq[4] = {Complex(2, 4), Complex(2, 4), Complex(2, 4), Complex(2, 4)};
  apply_window(Span<Complex>(iq), Window::Hann);
  CHECK(near(iq[1].real(), 1, 1e-6) && near(iq[1].imag(), 2, 1e-6) && near(iq[2].imag(), 4, 1e-6));
  apply_window(Span<f32>(), Window::Hann);
}

TEST(math_spectrum_reads_amplitude) {
  Allocator h = heap();
  const u32 n = 256;
  Fft fft = Fft::create(n, h);
  std::vector<f32> samples(n);
  std::vector<Complex> work(n);
  std::vector<f32> out(n / 2);
  // 0.5 at bin 20, 0.25 at bin 70, and a constant 0.1.
  for (u32 i = 0; i < n; ++i)
    samples[i] = static_cast<f32>(0.1 + 0.5 * std::sin(TAU * 20 * i / n) + 0.25 * std::cos(TAU * 70 * i / n));
  for (Window w : {Window::None, Window::Hann, Window::Hamming, Window::Blackman}) {
    spectrum(fft, samples, w, work, out);
    CHECK(near(out[0], 0.1, 1e-3) && near(out[20], 0.5, 1e-3) && near(out[70], 0.25, 1e-3));
    CHECK(out[40] < 1e-3 && out[120] < 1e-3); // far from every tone
  }

  // IQ: a tone 30 bins below the centre, and nothing at its mirror image.
  std::vector<Complex> iq(n);
  for (u32 i = 0; i < n; ++i) iq[i] = std::polar(0.5f, static_cast<f32>(-TAU * 30 * i / n));
  std::vector<f32> full(n);
  spectrum_iq(fft, iq, Window::Hann, work, full);
  CHECK(near(full[n / 2 - 30], 0.5, 1e-3) && full[n / 2 + 30] < 1e-3 && full[n / 2] < 1e-3);
  fft.destroy(h);
}

TEST(math_decibels_and_levels) {
  CHECK(near(decibels(1), 0, 1e-6) && near(decibels(0.1f), -20, 1e-4) && near(decibels(10), 20, 1e-4));
  CHECK(decibels(0) == -120 && decibels(-1) == -120 && decibels(1e-9f, -60) == -60);
  CHECK(decibels(std::nanf("")) == -120);

  f32 m[5] = {1, 0.1f, 0.001f, 0, 100};
  to_levels(m, -60);
  CHECK(near(m[0], 1, 1e-6) && near(m[1], 2.0 / 3, 1e-5) && near(m[2], 0, 1e-5) && m[3] == 0 && m[4] == 1);
}

TEST(math_log_bands) {
  // 512 bins of 10 Hz. One bin is lit at 1 kHz; a ramp sits in the lowest bins.
  std::vector<f32> bins(512);
  bins[100] = 1;
  bins[2] = 0.2f;
  bins[3] = 0.4f;
  f32 bands[10];
  log_bands(bins, 10240, 20, 5120, bands); // 8 octaves in 10 bands
  // 1 kHz is 5.64 octaves above 20 Hz: band 7.
  for (u32 b = 4; b < 10; ++b) CHECK(bands[b] == (b == 7 ? 1.0f : 0.0f));
  // Band 0 is 20 to 34.8 Hz, wider than a bin: bins 2 and 3.
  CHECK(bands[0] == 0.4f);

  // Narrower than a bin: read between the bins around the band's centre.
  f32 fine[4];
  log_bands(bins, 10240, 20, 30, fine);
  CHECK(fine[0] > 0.2f && fine[0] < fine[1] && fine[1] < fine[2] && fine[2] < fine[3] && fine[3] < 0.4f);

  f32 beyond[2];
  log_bands(bins, 10240, 6000, 12000, beyond);
  CHECK(beyond[0] == 0 && beyond[1] == 0);
  log_bands(Span<const f32>(), 10240, 20, 5120, bands);
  CHECK(bands[7] == 0);
  log_bands(bins, 10240, 20, 5120, Span<f32>());
}

TEST(math_peak_hold) {
  f32 held[3] = {0.5f, 0.5f, 0.05f};
  f32 now[2] = {0.9f, 0.1f};
  peak_hold(held, now, 0.1f);
  CHECK(held[0] == 0.9f && near(held[1], 0.4, 1e-6) && held[2] == 0);
}
