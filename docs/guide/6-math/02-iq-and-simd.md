# IQ data, threads and vector widths

Analyse radio samples with `spectrum_iq`, run the transform forwards and back yourself, and know what makes an `Fft` fast.

[The last chapter](01-spectrum.md) turned real samples into magnitudes with one call, `spectrum`. This chapter opens `spectrum` up: the complex numbers inside it, the transform in both directions, the processor instructions it runs on, and how to share one `Fft` between threads.

## Two numbers per sample

A software radio, a receiver that hands its samples to a program, delivers two numbers per sample, called I and Q. Think of a sample as a point on a sheet of paper: I is how far right it is, Q how far up. A steady tone is a point going round a circle. The radius is the tone's amplitude and the turns per second are its frequency.

Q, the second number, tells which way the point turns. Anticlockwise is a positive frequency, clockwise a negative one. A radio tuned to 100 MHz reports every signal by its distance from 100 MHz, so a station at 99.97 MHz is a tone at -30 kHz and one at 100.1 MHz is a tone at +100 kHz. With one real number per sample, -30 kHz and +30 kHz look the same; with I and Q they do not.

![A point going round a circle anticlockwise. Its horizontal position traces a cosine labelled I, its vertical position a sine labelled Q.](../../images/guide/math-iq-circle.svg "One IQ sample is a point. A tone is the point going round: I and Q are its two coordinates, a quarter of a turn apart.")

The type for such a point is `math::Complex`: two `f32`, the real part (I) then the imaginary part (Q). `Complex` is the C++ standard library's complex number under oat's name. Radio and DSP libraries use the same layout, so a buffer from one of them is a `Span<Complex>` without a copy.

<!-- prelude
using namespace oat::math;
static constexpr f32 TAU = 6.2831853f;
-->

```cpp
Complex v(0.6f, 0.8f);                    // I = 0.6, Q = 0.8
f32 length = hypotf(v.real(), v.imag());  // 1: its distance from the centre
f32 angle = atan2f(v.imag(), v.real());   // 0.927 radians: how far round it is
Complex quarter(cosf(TAU / 4), sinf(TAU / 4));  // the point a quarter turn round
Complex turned = v * quarter;             // v, a quarter turn anticlockwise
Complex twice = v + v;
```

`+`, `-` and `*` work on `Complex` as they do on numbers; multiplying by a point on the unit circle turns a value by that point's angle. For length and angle, use C's functions `hypotf` and `atan2f`, as above. The standard library has helpers of its own, such as `std::polar`, but they are spelled with `std::`, and [the lint](../1-start/04-how-the-build-works.md) refuses that spelling in your sources:

```console
$ cmake --build build
/home/you/iq/src/main.cpp:10: oat lint:   Complex v = std::polar(amplitude, angle)_
CMake Error at build/_deps/oat-src/tools/check_oat.cmake:54 (message):
  oat lint: 1 violation(s); use oat's names instead of std:: (Str, Span,
  Option, none, Result, err, Expected, Atomic, oat::move, oat::forward,
  memcpy, bit_width)
```

## A spectrum of IQ samples

Make a folder `iq`. Its `CMakeLists.txt` is the one from [the last chapter](01-spectrum.md) with `tones` changed to `iq`:

```cmake file=math-iq/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(iq LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_MATH ON)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(iq src/main.cpp)
oat_use(iq math LINT src)
target_precompile_headers(iq PRIVATE <math.h>)
```

The program in `src/main.cpp` makes up the samples a radio would deliver: tuned to 100 MHz, taking 1,024,000 samples per second, with a station 30 kHz below the centre and a weaker one 100 kHz above.

```cpp file=math-iq/src/main.cpp
using namespace oat;
using namespace oat::math;

static constexpr u32 N = 1024;
static constexpr f32 RATE = 1'024'000;  // samples per second: a bin is 1 kHz wide
static constexpr f32 CENTRE_MHZ = 100;  // where the radio is tuned
static constexpr f32 TAU = 6.2831853f;

// Sample i of a tone: a point on a circle, `hz` turns per second.
static Complex tone(f32 amplitude, f32 hz, u32 i) {
  f32 angle = TAU * hz * static_cast<f32>(i) / RATE;
  return Complex(amplitude * cosf(angle), amplitude * sinf(angle));
}

int main() {
  Allocator h = heap();
  Fft fft = Fft::create(N, h);
  OAT_DEFER(fft.destroy(h));

  Complex iq[N];
  for (u32 i = 0; i < N; ++i) {
    iq[i] = tone(0.5f, -30'000, i) + tone(0.2f, 100'000, i);
  }

  Complex work[N];
  f32 mags[N];   // N of them, not N / 2
  spectrum_iq(fft, iq, Window::Hann, work, mags);

  for (u32 k = 1; k + 1 < N; ++k) {
    bool peak = mags[k] > 0.05f && mags[k] > mags[k - 1] && mags[k] >= mags[k + 1];
    if (!peak) continue;
    f32 offset_khz = (static_cast<f32>(k) - N / 2) * RATE / N / 1000;
    print("out[%u]  %+4.0f kHz  %6.2f MHz  amplitude %.2f\n", k, offset_khz,
          CENTRE_MHZ + offset_khz / 1000, mags[k]);
  }
  return 0;
}
```

```console run=math-iq
$ ./build/iq
out[482]   -30 kHz   99.97 MHz  amplitude 0.50
out[612]  +100 kHz  100.10 MHz  amplitude 0.20
```

`spectrum_iq` differs from `spectrum` in two ways. It returns `N` magnitudes for `N` samples, because negative frequencies are no longer a mirror image of the positive ones. It also orders them the way a radio display reads, from `-RATE / 2` on the left to just under `+RATE / 2` on the right, with the tuned frequency in the middle at `out[N / 2]`.

![Two rows of bins. The transform's own order starts at 0 Hz, runs up to the highest positive frequency, then jumps to the most negative and runs back up to just below 0. spectrum_iq swaps the two halves so that the row runs from the most negative frequency to the most positive, with 0 Hz in the middle.](../../images/guide/math-iq-order.svg "`forward` leaves the bins in the transform's own order. `spectrum_iq` swaps the halves so that frequency rises from left to right.")

## Forward and inverse

`spectrum` and `spectrum_iq` are wrappers around `Fft::forward`. Call it yourself when you want more than magnitudes, for instance to change a signal and turn it back into samples. This version of `src/main.cpp` removes the weaker station:

```cpp file=math-iq/src/main.cpp
using namespace oat;
using namespace oat::math;

static constexpr u32 N = 1024;
static constexpr f32 RATE = 1'024'000;
static constexpr f32 TAU = 6.2831853f;

static Complex tone(f32 amplitude, f32 hz, u32 i) {
  f32 angle = TAU * hz * static_cast<f32>(i) / RATE;
  return Complex(amplitude * cosf(angle), amplitude * sinf(angle));
}

static f32 length(Complex v) { return hypotf(v.real(), v.imag()); }

int main() {
  Allocator h = heap();
  Fft fft = Fft::create(N, h);
  OAT_DEFER(fft.destroy(h));

  Complex iq[N];
  for (u32 i = 0; i < N; ++i) {
    iq[i] = tone(0.5f, -30'000, i) + tone(0.2f, 100'000, i);
  }

  fft.forward(iq);   // in place: iq now holds bins, not samples
  print("bin 100 has length %.1f, bin %u has length %.1f\n", length(iq[100]),
        N - 30, length(iq[N - 30]));

  iq[100] = Complex(0, 0);   // silence +100 kHz
  fft.inverse(iq);           // bins back to samples

  f32 worst = 0;
  for (u32 i = 0; i < N; ++i) {
    worst = fmaxf(worst, length(iq[i] - tone(0.5f, -30'000, i)));
  }
  print("what is left differs from the first station alone by %s\n",
        worst < 0.0001f ? "less than 0.0001" : "too much");
  return 0;
}
```

```console run=math-iq
$ ./build/iq
bin 100 has length 204.8, bin 994 has length 512.0
what is left differs from the first station alone by less than 0.0001
```

Three rules apply when you call `forward` and `inverse` yourself:

- **It works in place.** The span you pass in is overwritten, and it must hold exactly `fft.n` values.
- **`forward` does not scale.** A tone of amplitude 0.2 that falls on a bin leaves a value of length 0.2 × 1,024 = 204.8 there. Divide by `N` to get amplitudes. `inverse` does divide, so `inverse` after `forward` gives back what you started with.
- **The bins are in the transform's order.** Bin `k` below `N / 2` is the frequency `+k * RATE / N`. From `N / 2` up they are the negative frequencies: bin `N - k` is `-k * RATE / N`, which is why the station at -30 kHz is in bin 994.

`forward` applies no window either. To window by hand, call `apply_window(span, Window::Hann)` on the samples first; it has an overload for `Span<f32>` and one for `Span<Complex>`. `apply_window` does not correct the scale as `spectrum_iq` does: after a Hann window a tone on a bin reads half its amplitude.

## Vector widths

A processor can do the same arithmetic on several `f32` at once: one instruction works on four, eight or sixteen numbers. The name for this is SIMD, and each number's place in the instruction is called a lane. A transform is mostly such arithmetic. `oat_math` contains its inner loops (kernels) up to four times over, once for each width, and picks the widest set the processor has while the program runs.

```cpp
print("%u f32 at a time\n", simd_lanes());
```

```console
16 f32 at a time
```

That output is from a processor with AVX-512; yours may say something else.

| `simd_lanes()` | Instructions | Found on |
| ---: | --- | --- |
| 16 | AVX-512 | Some server and desktop x86-64 processors. |
| 8 | AVX2 with FMA | Most x86-64 processors since about 2013. |
| 4 | SSE2, NEON | Every x86-64 processor; every 64-bit ARM one, Apple silicon included. |
| 0 | none: plain C++ | Other processors, and any build with the CMake option `OAT_SIMD` set to `OFF`. |

No configuration is needed: on x86-64 one build of oat holds all four sets, so the same program runs on any x86-64 processor and uses the widest set that processor has.

![Four rows of sixteen cells. In the plain row one cell is lit, in the SSE2 and NEON row four, in the AVX2 row eight, in the AVX-512 row all sixteen. Beside each row is the time for one transform relative to the plain row: about a quarter, a fifth and a sixth.](../../images/guide/math-simd-lanes.svg "How many `f32` one instruction handles, and the time for one transform relative to the plain C++ kernels.")

On the x86-64 processors in [the benchmarks](../../benchmarks.md#the-fourier-transform), a transform with the AVX-512 kernels takes about a sixth of the time it takes with the plain C++ ones, with AVX2 about a fifth, and with SSE2 about a quarter. The benchmarks have the exact figures.

An `Fft` remembers the width it was created with in its `lanes` field. Lower it to run a narrower set of kernels:

```cpp
Fft fft = Fft::create(4096, h);
Fft plain = fft;   // a copy shares the tables with the original
plain.lanes = 0;   // the plain C++ kernels
// ... plain.forward(data) and fft.forward(data) agree to about six digits ...
// Destroy one of the two, once. The copy must not be used after that.
fft.destroy(h);
```

Lowering `lanes` is for finding out whether a strange result comes from your code or from one kernel. The widths round differently in the last digits, so compare with a tolerance, never with `==`.

## One Fft, many threads

`Fft::create` writes the tables; after that `forward` and `inverse` only read them. One `Fft` can therefore serve any number of threads at once, as long as each thread transforms its own data. With [the job system](../4-os/03-threads-and-jobs.md), splitting the blocks of a recording between threads takes one small function:

```cpp decl
struct Blocks {
  const Fft* fft;     // one, read by every worker
  Span<Complex> iq;   // block after block of fft->n samples
};

// Transforms blocks [begin, end) in place. No two workers get the same block.
static void transform_blocks(void* ctx, u32 begin, u32 end) {
  Blocks* b = static_cast<Blocks*>(ctx);
  u32 n = b->fft->n;
  for (u32 i = begin; i < end; ++i) b->fft->forward(b->iq.subspan(i * n, n));
}
```

<!-- prelude
static Span<Complex> recording;
static os::JobSystem jobs;
-->

```cpp
Fft fft = Fft::create(4096, h);
Blocks blocks = {&fft, recording};
u32 count = static_cast<u32>(recording.size() / fft.n);
jobs.parallel_for(count, 4, transform_blocks, &blocks);  // returns when all is done
fft.destroy(h);
```

Threads can share one `Fft` for `spectrum` and `spectrum_iq` too, as long as each thread has its own `work` and `out`. Destroy the `Fft` only after every thread has finished with it.

## When it goes wrong

A span that is not exactly `fft.n` long stops a debug build with `oat assert failed: Fft: the data must have the size the Fft was created for`. Make one `Fft` for each size you need. The other mistakes are silent:

| What you see | Cause |
| --- | --- |
| Magnitudes a thousand times too large. | `forward` is unscaled: divide by `n`, or use `spectrum_iq`. |
| A signal at the wrong end of the display. | Bins in the transform's order were read as if they ran from negative to positive. `spectrum_iq` reorders them; after `forward` the swap is yours to do. |
| A crash on exit, or a double free under a sanitizer. | An `Fft` and its copy were both destroyed. A copy owns nothing. |

## When not to use it

For real samples such as audio, `spectrum` is the call: it builds the complex buffer for you and returns only the half of the bins that carries information. Reach for `forward` and `inverse` when you need the bins' angles as well as their lengths, or the way back to samples.

## In short

| Call | What it does |
| --- | --- |
| `Complex(i, q)`, `.real()`, `.imag()` | One IQ sample: two `f32`. Use `hypotf` and `atan2f` for length and angle. |
| `spectrum_iq(fft, iq, w, work, out)` | `n` IQ samples in, `n` magnitudes out, from `-rate / 2` up, 0 Hz at `out[n / 2]`. |
| `fft.forward(span)` | In place and unscaled. Bin `k` is `+k * rate / n`; bin `n - k` is `-k * rate / n`. |
| `fft.inverse(span)` | Bins back to samples, divided by `n`. |
| `apply_window(span, w)` | Windows real or IQ samples in place, for when you call `forward` yourself. |
| `simd_lanes()` | 16, 8, 4 or 0: how many `f32` the kernels handle at a time on this processor. |
| `fft.lanes = 0` | Runs the plain C++ kernels on that `Fft`, to compare. |

---

Next: [Project: a spectrum analyzer in the terminal](03-spectrum-analyzer.md)
