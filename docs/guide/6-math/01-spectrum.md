# From samples to a spectrum

Turn a buffer of samples into a spectrum with `Fft` and `spectrum`, and read off which frequencies are in it and how loud.

`oat::math` is one header, [`oat/math/signal.h`](../../../include/oat/math/signal.h), for finding which frequencies a signal contains. This chapter assumes you have built [your first project](../1-start/03-first-project.md) and know what an [allocator](../2-thinking/01-allocators.md) is. It assumes you know nothing about signal processing.

## Samples, sample rate and frequency

A microphone turns sound into a voltage that goes up and down. A computer cannot store a curve, so it measures the voltage at regular moments and keeps the numbers. Each number is a **sample**, usually an `f32` between -1 and 1. The **sample rate** is how many samples are taken per second: 48,000 for most audio, and 8,000 in this chapter to keep the numbers small.

A pure tone is a sine wave. Its **frequency**, in hertz (Hz), is how many times it repeats per second: the pitch. Its **amplitude** is how far it swings from zero: the loudness. Real sound is many sine waves added together, and the samples hold only the sum.

A **spectrum** takes the sum apart again: it says how much of each frequency is in a stretch of samples. The calculation is the Fourier transform, and the fast way to do it is called the FFT.

![A wave drawn as sample dots, then the same wave as the sum of a slow strong sine and a fast weak one, then a bar chart with one tall bar at 500 Hz and a shorter one at 1250 Hz.](../../images/guide/math-wave-spectrum.svg "The samples hold the sum of two tones. The spectrum shows each one as a bar: where it is says the frequency, how tall it is says the amplitude.")

## Set up the project

Make a folder `tones` with the same two files as the first project, `CMakeLists.txt` and `src/main.cpp`. Three lines in `CMakeLists.txt` are new:

```cmake file=math-tones/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(tones LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_MATH ON)   # build oat_math: it is off unless you ask
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(tones src/main.cpp)
oat_use(tones math LINT src)
target_precompile_headers(tones PRIVATE <math.h>)
```

`set(OAT_BUILD_MATH ON)` builds the library and the word `math` in `oat_use` links it and puts `<oat/math.h>` in front of your sources. `<math.h>` is C's header, added for `sinf`: the program has to make a sound to analyse.

## Find two tones

The program fills a buffer with a loud 500 Hz tone plus a quiet 1250 Hz one, as if it had been recorded, then asks which tones are in it. The answer is an array of **magnitudes**: each is the amplitude found at one frequency.

```cpp file=math-tones/src/main.cpp
using namespace oat;
using namespace oat::math;

static constexpr u32 N = 1024;          // samples per transform: a power of two
static constexpr f32 RATE = 8000;       // samples per second
static constexpr f32 TAU = 6.2831853f;  // one full turn in radians: 2 pi

int main() {
  Allocator h = heap();
  Fft fft = Fft::create(N, h);
  OAT_DEFER(fft.destroy(h));

  f32 samples[N];
  for (u32 i = 0; i < N; ++i) {
    f32 t = static_cast<f32>(i) / RATE;  // when sample i was taken, in seconds
    samples[i] = 0.8f * sinf(TAU * 500 * t) + 0.3f * sinf(TAU * 1250 * t);
  }

  Complex work[N];   // scratch for the transform
  f32 mags[N / 2];   // the spectrum: N / 2 magnitudes
  spectrum(fft, samples, Window::None, work, mags);

  for (u32 k = 1; k + 1 < N / 2; ++k) {
    bool peak = mags[k] > 0.05f && mags[k] > mags[k - 1] && mags[k] >= mags[k + 1];
    if (!peak) continue;
    print("bin %3u  %6.1f Hz  amplitude %.2f\n", k, k * RATE / N, mags[k]);
  }
  return 0;
}
```

```console run=math-tones
$ ./build/tones
bin  64   500.0 Hz  amplitude 0.80
bin 160  1250.0 Hz  amplitude 0.30
```

Both tones come back, with the amplitudes that went in. Three parts did the work:

- **`Fft::create(N, h)`** builds the tables for one transform size. The size must be a power of two (256, 1024, 4096 and so on). Make an `Fft` once and keep it: creating is the expensive part, using it is not. It is the only thing in `oat::math` that allocates, so it is the only thing you `destroy`.
- **`spectrum(fft, samples, window, work, out)`** takes `N` samples and writes `N / 2` magnitudes to `out`. It allocates nothing: `work` is `N` values of scratch space that you provide. The type of `work`, `Complex`, is two `f32`; [the next chapter](02-iq-and-simd.md) explains it. The result is scaled so that a sine of amplitude 1 reads 1. `Window::None` uses the samples as they are; [Windows](#windows) covers the other choices.
- The loop looks for **peaks**: values larger than both neighbours and above a threshold.

## Bins

Each element of the result is called a **bin**, and bin `k` stands for the frequency `k * RATE / N`. Three facts follow:

| Fact | Here | Why |
| --- | --- | --- |
| Bins are `RATE / N` apart. | 7.8 Hz | Two tones closer than a bin or two cannot be told apart. |
| The last bin is one bin short of `RATE / 2`. | 3,992 Hz | A wave needs at least two samples per cycle to be seen at all, so nothing above half the sample rate can be measured. A tone above it does not vanish: it shows up as a lower one. |
| Bin 0 is the average of the samples. | 0 Hz | A constant offset is a wave that never repeats. |

Finer bins need a larger `N`, and a larger `N` covers a longer stretch of time, so the spectrum reacts more slowly. At 48,000 samples per second:

| `N` | Bin width | Sound it covers |
| ---: | ---: | ---: |
| 256 | 187.5 Hz | 5 ms |
| 1,024 | 46.9 Hz | 21 ms |
| 4,096 | 11.7 Hz | 85 ms |
| 16,384 | 2.9 Hz | 341 ms |

## Windows

The two tones in the first program were chosen to land exactly on bins 64 and 160. Real tones do not. Move the loud one to 505 Hz, between two bins, and replace the quiet one with a much quieter tone at 656.25 Hz. Then run `spectrum` once with each of the four `Window` values; what a window does is explained after the output:

```cpp file=math-tones/src/main.cpp
using namespace oat;
using namespace oat::math;

static constexpr u32 N = 1024;
static constexpr f32 RATE = 8000;
static constexpr f32 TAU = 6.2831853f;

int main() {
  Allocator h = heap();
  Fft fft = Fft::create(N, h);
  OAT_DEFER(fft.destroy(h));

  f32 samples[N];
  for (u32 i = 0; i < N; ++i) {
    f32 t = static_cast<f32>(i) / RATE;
    samples[i] = 0.8f * sinf(TAU * 505 * t) + 0.003f * sinf(TAU * 656.25f * t);
  }

  Complex work[N];
  f32 mags[N / 2];
  const Window windows[] = {Window::None, Window::Hann, Window::Hamming,
                            Window::Blackman};
  const char* names[] = {"None", "Hann", "Hamming", "Blackman"};
  print("window    loud tone reads  quiet tone reads\n");
  for (u32 w = 0; w < 4; ++w) {
    spectrum(fft, samples, windows[w], work, mags);
    // Bin 65 is 508 Hz, the nearest to the loud tone; bin 84 is 656.25 Hz exactly.
    print("%-9s %10.2f %17.4f\n", names[w], mags[65], mags[84]);
  }
  return 0;
}
```

```console run=math-tones
$ ./build/tones
window    loud tone reads  quiet tone reads
None            0.64            0.0124
Hann            0.74            0.0030
Hamming         0.72            0.0040
Blackman        0.75            0.0030
```

The true amplitudes are 0.80 and 0.0030. With `Window::None` the quiet tone reads four times too high, because most of what is in its bin belongs to the loud tone.

The transform treats the buffer as one turn of a loop that repeats for ever. A 500 Hz tone fits the buffer exactly 64 times, so the end of the buffer joins up with its start. A 505 Hz tone fits 64.64 times: where the loop closes, the wave jumps. That jump is not a 505 Hz tone, and its energy lands in every bin. This is called **leakage**.

A **window** multiplies the samples by a curve that fades to zero at both ends, so there is nothing left to jump. `spectrum` applies the window you name and corrects the scale for it.

![Without a window the buffer's end does not meet its start, and the spectrum of the loud tone is a wide skirt that covers the quiet tone. With a Hann window the samples fade to zero at both ends, the skirt falls away steeply, and the quiet tone stands clear.](../../images/guide/math-leakage.svg "The same 1,024 samples, with and without a Hann window. The vertical scale is in decibels, explained in the next section.")

A window has two side effects. It widens every peak: with `Window::Hann` a tone exactly on bin 64 reads 0.80 there and 0.40 on bins 63 and 65. A tone between two bins also still reads low, because it is shared between them: the 505 Hz tone reads 0.74 in the `Hann` row of the output above instead of 0.80, and 0.68 in the worst case, half-way between the two.

| Window | Use it when |
| --- | --- |
| `Window::Hann` | Almost always. The default for audio and for anything you draw. |
| `Window::Blackman` | A quiet signal must show three or more bins away from a loud one. The lowest leakage, the widest peaks. |
| `Window::Hamming` | Two tones a few bins apart must stay separate. It leaks less than Hann within four bins of a tone and far more beyond. |
| `Window::None` | Every tone falls on a bin, or the buffer holds one whole event that starts and ends in silence. |

## Decibels and display levels

The quiet tone is 267 times weaker than the loud one. Drawn as bars on a plain scale it would be a fraction of a pixel high, yet you would hear it easily: hearing works by ratios. **Decibels** (dB) put magnitudes on a ratio scale. A magnitude of 1 is 0 dB, and every division by ten takes away 20 dB.

<!-- prelude
using namespace oat::math;
-->

```cpp
f32 loud = decibels(0.8f);     // -1.9
f32 quiet = decibels(0.003f);  // -50.5
f32 silent = decibels(0);      // -120: the floor, as 0 has no logarithm

// Four magnitudes in, four levels out: 1, 0.667, 0.333 and 0.
f32 levels[4] = {1.0f, 0.1f, 0.01f, 0.001f};
to_levels(levels, -60);
```

`decibels` never returns less than its second argument, the floor, which is -120 unless you pass another. `to_levels` prepares magnitudes for drawing: it converts a whole span in place to values from 0 to 1, where 0 is the floor you pass, which must be negative, and 1 is a magnitude of 1, evenly spaced in decibels between. Everything in [the last chapter of this guide](03-spectrum-analyzer.md) is drawn from levels.

![Four magnitudes, 1, 0.1, 0.01 and 0.001, drawn as bars. On a plain scale only the first two are visible. As levels they are 1, two thirds, one third and nothing.](../../images/guide/math-decibels.svg "`to_levels(m, -60)` spreads sixty decibels evenly over the height of a bar.")

## When it goes wrong

`Fft::create` and `spectrum` check their arguments with asserts. A wrong size stops a debug build at once, with a line on the terminal that names a file and line in oat's source and then says `oat assert failed:` and one of these:

- **`Fft::create: the size must be a power of two`** comes from `Fft::create(1000, h)`, or any other size that is not 1, 2, 4, 8 and so on.
- **`samples.size() == n && work.size() >= n && out.size() >= n / 2`** means a buffer handed to `spectrum` has the wrong length: `samples` must be exactly `fft.n` long, `work` must be at least that long, and `out` must be at least half that long.

Only a debug build makes these checks. A release build leaves them out, so a wrong size is not reported there, and the transform reads and writes outside your buffers. Get the sizes right in a debug build before you build for release.

If your data is not a power of two long, analyse the last 1,024 (or 2,048) samples of it, or copy it into a larger buffer and fill the rest with zeros. Padding makes every peak read lower, in proportion to the share of the buffer that is zeros.

## When not to use it

`oat::math` holds the transform and the helpers for drawing a spectrum, and nothing else. There are no filters, no resampling and no `f64` transform, and sizes are powers of two only. If all you want is how loud a buffer is, average the squares of its samples: you do not need a spectrum for that.

## In short

| Call | What it does |
| --- | --- |
| `Fft::create(n, h)` | Builds the tables for transforms of `n` values, a power of two. Keep it; `destroy(h)` at the end. |
| `spectrum(fft, samples, w, work, out)` | `n` real samples in, `n / 2` magnitudes out. A sine of amplitude 1 on a bin reads 1. |
| `k * rate / n` | The frequency of bin `k`. The last bin is one bin short of `rate / 2`. |
| `Window::Hann` | Fades the buffer's ends so that a tone between bins does not leak into all of them. |
| `decibels(m)` | 20 log10(m): 1 is 0 dB, 0.1 is -20 dB, never below the floor. |
| `to_levels(span, floor_db)` | Magnitudes to 0..1 for drawing, in place. |

---

Next: [IQ data, threads and vector widths](02-iq-and-simd.md)
