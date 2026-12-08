// oat/math/signal.h - from samples to a spectrum: the Fourier transform,
// windows, magnitudes, decibels and bands.
//
// IQ data is Complex, an alias of std::complex<f32>: two f32, real then
// imaginary, the layout radio and DSP libraries exchange, so a buffer from
// one of them is a Span<Complex> without a copy.
//
// Nothing here allocates except Fft::create. The callers pass the scratch.
#pragma once

/// @header
/// `Fft` is the discrete Fourier transform for one size. The other functions here apply windows and turn samples into a spectrum of magnitudes, decibels, display levels and bands.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/math/signal.h>`, or `<oat/math.h>` for all of oat_math |
/// | Source | [`include/oat/math/signal.h`](../../../include/oat/math/signal.h) |
/// | Library | `oat::math` |
/// | Namespace | `oat::math` |
/// | Guide | [From samples to a spectrum](../../guide/6-math/01-spectrum.md) |
///
/// Nothing in this header allocates except [`Fft::create`](signal/Fft/create.md). The caller passes every buffer.
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Complex`](signal/Complex.md) | A complex number of two `f32`, the layout of IQ samples. |
/// | [`Fft`](signal/Fft.md) | The tables of the Fourier transform for one size. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`simd_lanes`](signal/simd_lanes.md) | Returns the width of the widest transform kernels that this processor runs. |
/// | [`window_at`](signal/window_at.md) | Returns one value of a window. |
/// | [`apply_window`](signal/apply_window.md) | Multiplies samples by a window, in place. |
/// | [`spectrum`](signal/spectrum.md) | Computes the magnitude spectrum of real samples. |
/// | [`spectrum_iq`](signal/spectrum_iq.md) | Computes the magnitude spectrum of IQ samples. |
/// | [`decibels`](signal/decibels.md) | Converts a magnitude to decibels, with a floor. |
/// | [`to_levels`](signal/to_levels.md) | Replaces magnitudes with display levels from 0 to 1. |
/// | [`log_bands`](signal/log_bands.md) | Groups the bins of a spectrum into bands of equal width in octaves. |
/// | [`peak_hold`](signal/peak_hold.md) | Updates peak marks that fall slowly. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`Window`](signal/Window.md) | The windows that can be applied before a transform. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/memory.h`](../memory.md) | `Allocator`, which `Fft::create` allocates from. |
/// | [`oat/base.h`](../base.md) | `Span`, which every function here takes. |

#include "../memory.h"

#include <complex>

namespace oat::math {

/// @page Complex  math::Complex
/// A complex number made of two `f32`: the real part and then the imaginary part. [`Fft`](Fft.md) transforms arrays of `Complex`, and [`spectrum_iq`](spectrum_iq.md) reads IQ samples as `Complex`.
///
/// ## Notes
///
/// IQ data from radio and signal processing libraries uses the same layout of two floats, real then imaginary. A buffer from one of those libraries can be read as a `Span<Complex>` without a copy.
///
/// ## Example
///
/// ```cpp
/// math::Complex iq[2] = {{1, 0}, {0, -1}};
/// OAT_ASSERT(iq[1].imag() == -1);
/// OAT_ASSERT(sizeof(math::Complex) == 2 * sizeof(f32));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Fft::forward`](Fft/forward.md) | Transforms an array of `Complex` in place. |
/// | [`spectrum_iq`](spectrum_iq.md) | Computes the spectrum of `Complex` samples. |
using Complex = std::complex<f32>;

/// @page Fft  math::Fft
/// An `Fft` holds the tables of the discrete Fourier transform for one size `n`, which is a power of two. [`create`](Fft/create.md) builds the tables once. [`forward`](Fft/forward.md) and [`inverse`](Fft/inverse.md) then transform data of that size in place.
///
/// A default-constructed `Fft` is empty: its pointers are `nullptr` and its size is 0.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `f32* twiddles` | The table of roots of unity, `2 * n` values. Defaults to `nullptr`. |
/// | `u32* swaps` | Pairs of indexes to exchange to put the data in bit-reversed order, or `nullptr` for the sizes that do not use them. Defaults to `nullptr`. |
/// | `u32 swap_count` | The number of values in `swaps`, two for each pair. Defaults to 0. |
/// | `u32 n` | The size of a transform. Defaults to 0. |
/// | `u32 lanes` | How many `f32` the kernels work on at a time. `create` sets it to [`simd_lanes()`](simd_lanes.md). A lower value selects narrower kernels, and 0 selects the plain C++ ones. The results are the same to within rounding. Defaults to 0. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Fft/create.md) | Builds the tables for transforms of `n` values. |
/// | [`destroy`](Fft/destroy.md) | Frees the tables and empties the `Fft`. |
/// | [`forward`](Fft/forward.md) | Transforms data in place, without scaling. |
/// | [`inverse`](Fft/inverse.md) | Transforms data back in place, divided by `n`. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`spectrum`](spectrum.md) | Computes the magnitude spectrum of real samples with an `Fft`. |
/// | [`spectrum_iq`](spectrum_iq.md) | Computes the magnitude spectrum of IQ samples with an `Fft`. |
///
/// ## Notes
///
/// The caller frees the tables with `destroy`, passing the allocator that was given to `create`.
///
/// `forward` and `inverse` change nothing in the `Fft`. Several threads may call them on the same `Fft` at the same time.
///
/// A kernel wider than `simd_lanes()` is never used, whatever `lanes` holds. Lowering `lanes` is a way to tell the kernels apart when a result looks wrong.
///
/// ## Example
///
/// ```cpp
/// math::Fft fft = math::Fft::create(16, h);
/// OAT_ASSERT(fft.n == 16);
///
/// math::Complex data[16] = {};
/// data[0] = 1;
/// fft.forward(Span<math::Complex>(data));   // every bin is 1
/// fft.inverse(Span<math::Complex>(data));   // data[0] is 1 again, the rest 0
///
/// fft.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Complex`](Complex.md) | The type of the values an `Fft` transforms. |
/// | [`simd_lanes`](simd_lanes.md) | The value that `create` puts in `lanes`. |
/// | [`Allocator`](../../memory/Allocator.md) | Where the tables come from. |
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

  /// @page Fft/create  math::Fft::create
  /// Builds the tables of the transform for `n` values, allocating them from `a`. The returned [`Fft`](../Fft.md) can then transform any number of arrays of `n` values.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The size of a transform. |
  /// | `a` | The allocator that the tables come from. |
  ///
  /// ## Return value
  ///
  /// An `Fft` whose `n` is `n` and whose `lanes` is [`simd_lanes()`](../simd_lanes.md).
  ///
  /// ## Preconditions
  ///
  /// Asserts that `n` is a power of two.
  ///
  /// ## Notes
  ///
  /// `create` allocates `2 * n` values of `f32` for `twiddles`. For sizes from 16 up to 8192 it also allocates `n` values of `u32` for `swaps`. Smaller and larger sizes leave `swaps` as `nullptr`.
  ///
  /// `create` is the only function in the header that allocates. Free the tables with [`destroy`](destroy.md) and the same allocator.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// math::Fft fft = math::Fft::create(1024, h);
  /// OAT_ASSERT(fft.n == 1024 && fft.twiddles != nullptr);
  /// OAT_ASSERT(fft.lanes == math::simd_lanes());
  /// fft.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Frees what `create` allocates. |
  /// | [`Allocator`](../../../memory/Allocator.md) | The type of `a`. |
  static Fft create(u32 n, Allocator& a);
  /// @page Fft/destroy  math::Fft::destroy
  /// Frees the tables of the [`Fft`](../Fft.md) to `a` and resets the `Fft` to its empty state, in which the pointers are `nullptr` and every count is 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that was given to [`create`](create.md). The function does not check that it is the same one. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// math::Fft fft = math::Fft::create(256, h);
  /// fft.destroy(h);
  /// OAT_ASSERT(fft.twiddles == nullptr && fft.n == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Allocates the tables that `destroy` frees. |
  void destroy(Allocator& a);

  /// @page Fft/forward  math::Fft::forward
  /// Transforms `data` in place with the discrete Fourier transform, without scaling. Bin `k` becomes the sum over `i` of `data[i] * e^(-2 pi i k / n)`, and the bins come out in their natural order, from bin 0 to bin `n - 1`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `data` | The values to transform. They are replaced by the bins. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `data.size()` is `n`.
  ///
  /// ## Notes
  ///
  /// `forward` changes nothing in the [`Fft`](../Fft.md). Several threads may call it on the same `Fft` at the same time, each with its own `data`.
  ///
  /// Sizes below 16 are computed from the definition of the transform. Larger sizes use the kernels that `lanes` selects, never wider than [`simd_lanes()`](../simd_lanes.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// math::Fft fft = math::Fft::create(16, h);
  ///
  /// math::Complex data[16];
  /// for (u32 i = 0; i < 16; ++i) data[i] = 1;
  /// fft.forward(Span<math::Complex>(data));
  /// // A constant goes into bin 0: data[0] is 16 and every other bin is 0.
  /// print("%f\n", data[0].real());   // 16.000000
  ///
  /// fft.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`inverse`](inverse.md) | Undoes `forward`. |
  /// | [`spectrum`](../spectrum.md) | Windows real samples, transforms them and returns the magnitudes. |
  void forward(Span<Complex> data) const;
  /// @page Fft/inverse  math::Fft::inverse
  /// Transforms `data` in place with the inverse discrete Fourier transform and divides every value by `n`. Calling `inverse` after [`forward`](forward.md) gives back the input, to within rounding.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `data` | The bins to transform, in the order that `forward` writes them. They are replaced by the values. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `data.size()` is `n`.
  ///
  /// ## Notes
  ///
  /// `inverse` changes nothing in the [`Fft`](../Fft.md). Several threads may call it on the same `Fft` at the same time, each with its own `data`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// math::Fft fft = math::Fft::create(16, h);
  ///
  /// math::Complex data[16] = {};
  /// data[3] = {2, -1};
  /// fft.forward(Span<math::Complex>(data));
  /// fft.inverse(Span<math::Complex>(data));
  /// // data[3] is (2, -1) again and the rest are 0, to within rounding.
  /// OAT_ASSERT(fabsf(data[3].real() - 2) < 1e-5f);
  ///
  /// fft.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`forward`](forward.md) | The transform that `inverse` undoes. |
  void inverse(Span<Complex> data) const;
};

/// @page simd_lanes  math::simd_lanes
/// Returns the width, in `f32`, of the widest transform kernels that this build of oat_math has and this processor runs.
///
/// ## Return value
///
/// | Value | When |
/// | --- | --- |
/// | 16 | The build has the AVX kernels and the processor has AVX-512. |
/// | 8 | The build has the AVX kernels and the processor has AVX2 with FMA. |
/// | 4 | The processor has NEON or SSE2. |
/// | 0 | Only the plain C++ kernels are available, as on other targets and when oat was configured with `OAT_SIMD=OFF`. |
///
/// ## Notes
///
/// The processor is examined on the first call, and later calls return the same value.
///
/// [`Fft::create`](Fft/create.md) stores this value in `Fft::lanes`.
///
/// ## Example
///
/// ```cpp
/// u32 lanes = math::simd_lanes();
/// print("transform kernels: %u lanes\n", lanes);   // for example, 8 on a processor with AVX2
///
/// math::Fft fft = math::Fft::create(64, h);
/// fft.lanes = 0;   // use the plain C++ kernels
/// fft.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Fft`](Fft.md) | Holds the width in `lanes`. |
u32 simd_lanes();

/// @page Window  math::Window
/// Names the windows that can be applied to samples before a transform. The windows are periodic, the kind meant for a transform. In the table, `x` is `2 pi i / n` for index `i` of `n` samples.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `None` | No window: every value is 1. |
/// | `Hann` | The Hann window, `0.5 - 0.5 cos(x)`. |
/// | `Hamming` | The Hamming window, `0.54 - 0.46 cos(x)`. |
/// | `Blackman` | The Blackman window, `0.42 - 0.5 cos(x) + 0.08 cos(2x)`. |
///
/// ## Example
///
/// ```cpp
/// f32 samples[8] = {1, 1, 1, 1, 1, 1, 1, 1};
/// math::apply_window(Span<f32>(samples), math::Window::Hann);
/// OAT_ASSERT(samples[0] == 0);   // a periodic Hann window starts at 0
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`window_at`](window_at.md) | Returns one value of a window. |
/// | [`apply_window`](apply_window.md) | Multiplies samples by a window. |
/// | [`spectrum`](spectrum.md) | Applies a window before the transform. |
enum class Window : u8 { None, Hann, Hamming, Blackman };

/// @page window_at  math::window_at
/// Returns the value of window `w` at index `i` of a block of `n` samples. With `x = 2 pi i / n`, the value is the formula that [`Window`](Window.md) gives for `w`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `w` | The window. |
/// | `i` | The index of the sample. The function does not check that it is below `n`. |
/// | `n` | The number of samples in the block. When `n` is 0, `x` is taken as 0. |
///
/// ## Return value
///
/// The value of the window. For `Window::None` it is always 1.
///
/// ## Example
///
/// ```cpp
/// f32 first = math::window_at(math::Window::Hann, 0, 8);    // 0
/// f32 middle = math::window_at(math::Window::Hann, 4, 8);   // 1
/// OAT_ASSERT(first == 0 && middle == 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`apply_window`](apply_window.md) | Multiplies a whole block of samples by the window. |
/// | [`Window`](Window.md) | The windows and their formulas. |
f32 window_at(Window w, u32 i, u32 n);
/// @page apply_window  math::apply_window
/// ```cpp nocheck
/// void apply_window(Span<f32> samples, Window w);       // (1)
/// void apply_window(Span<Complex> samples, Window w);   // (2)
/// ```
///
/// Multiplies each sample by the value of window `w` at its index, in place. The size of the block, `n`, is `samples.size()`.
///
/// 1. Works on real samples.
/// 2. Works on complex samples. Both the real and the imaginary part are multiplied by the same value.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `samples` | The samples to multiply. |
/// | `w` | The window. With `Window::None` the samples are left as they are. |
///
/// ## Complexity
///
/// Linear in `samples.size()`.
///
/// ## Notes
///
/// [`spectrum`](spectrum.md) and [`spectrum_iq`](spectrum_iq.md) apply the window themselves, so samples passed to them need no call to `apply_window` first.
///
/// ## Example
///
/// ```cpp
/// f32 samples[4] = {2, 2, 2, 2};
/// math::apply_window(Span<f32>(samples), math::Window::Hann);
/// // Hann over 4 samples is 0, 0.5, 1, 0.5: samples are now 0, 1, 2, 1.
/// OAT_ASSERT(samples[2] == 2);
///
/// math::Complex iq[4] = {{1, 1}, {1, 1}, {1, 1}, {1, 1}};
/// math::apply_window(Span<math::Complex>(iq), math::Window::Hann);
/// OAT_ASSERT(iq[0] == math::Complex(0, 0));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`window_at`](window_at.md) | Returns one value of a window. |
/// | [`Window`](Window.md) | The windows and their formulas. |
void apply_window(Span<f32> samples, Window w);
void apply_window(Span<Complex> samples, Window w);

/// @page spectrum  math::spectrum
/// Computes the magnitude spectrum of `fft.n` real samples. The function applies window `w` to a copy of the samples in `work`, transforms the copy with `fft`, and writes the magnitude of each of the first `n / 2` bins to `out`.
///
/// `out[k]` is the bin at `k * sample_rate / n` Hz, where `sample_rate` is the rate at which the samples were taken. The values are scaled so that a sine of amplitude 1 whose frequency falls on a bin reads 1, whichever window is used.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fft` | The transform for the number of samples. |
/// | `samples` | The samples. They are not changed. |
/// | `w` | The window applied to the samples before the transform. |
/// | `work` | Scratch for the transform. Its contents are overwritten. |
/// | `out` | Receives the magnitudes, `fft.n / 2` of them. Values past that are not written. |
///
/// ## Preconditions
///
/// Asserts that `samples.size()` is `fft.n`, that `work.size()` is at least `fft.n`, and that `out.size()` is at least `fft.n / 2`.
///
/// ## Notes
///
/// `out[0]`, the bin at 0 Hz, is scaled by half as much as the other bins, so a constant signal of value `c` reads `c` there.
///
/// ## Example
///
/// ```cpp
/// constexpr u32 N = 64;
/// math::Fft fft = math::Fft::create(N, h);
///
/// // A sine of amplitude 0.5 on bin 4.
/// f32 samples[N];
/// for (u32 i = 0; i < N; ++i) samples[i] = 0.5f * sinf(6.2831853f * 4 * i / N);
///
/// math::Complex work[N];
/// f32 mags[N / 2];
/// math::spectrum(fft, Span<const f32>(samples), math::Window::Hann, Span<math::Complex>(work),
///                Span<f32>(mags));
/// print("%f\n", mags[4]);   // about 0.5
///
/// fft.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`spectrum_iq`](spectrum_iq.md) | The same for IQ samples. |
/// | [`decibels`](decibels.md) | Converts a magnitude to decibels. |
/// | [`log_bands`](log_bands.md) | Groups the bins that `spectrum` writes into bands. |
/// | [`Fft`](Fft.md) | The transform that `spectrum` runs. |
void spectrum(const Fft& fft, Span<const f32> samples, Window w, Span<Complex> work, Span<f32> out);

/// @page spectrum_iq  math::spectrum_iq
/// Computes the magnitude spectrum of `fft.n` IQ samples, in which every bin is a frequency of its own. The function applies window `w` to a copy of the samples in `work`, transforms the copy with `fft`, and writes the magnitude of all `n` bins to `out`.
///
/// `out` holds the bins ordered from `-sample_rate / 2` Hz upwards, with 0 Hz at `out[n / 2]`, where `sample_rate` is the rate at which the samples were taken. Each bin is `sample_rate / n` Hz wide. The values are scaled so that a complex tone of amplitude 1 whose frequency falls on a bin reads 1, whichever window is used.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `fft` | The transform for the number of samples. |
/// | `samples` | The samples. They are not changed. |
/// | `w` | The window applied to the samples before the transform. |
/// | `work` | Scratch for the transform. Its contents are overwritten. |
/// | `out` | Receives the magnitudes, `fft.n` of them. Values past that are not written. |
///
/// ## Preconditions
///
/// Asserts that `samples.size()` is `fft.n`, that `work.size()` is at least `fft.n`, and that `out.size()` is at least `fft.n`.
///
/// ## Example
///
/// ```cpp
/// constexpr u32 N = 64;
/// math::Fft fft = math::Fft::create(N, h);
///
/// // A complex tone 3 bins below 0 Hz.
/// math::Complex samples[N];
/// for (u32 i = 0; i < N; ++i) {
///   f32 phase = -6.2831853f * 3 * i / N;
///   samples[i] = math::Complex(cosf(phase), sinf(phase));
/// }
///
/// math::Complex work[N];
/// f32 mags[N];
/// math::spectrum_iq(fft, Span<const math::Complex>(samples), math::Window::Hann,
///                   Span<math::Complex>(work), Span<f32>(mags));
/// print("%f\n", mags[N / 2 - 3]);   // about 1
///
/// fft.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`spectrum`](spectrum.md) | The same for real samples. |
/// | [`Complex`](Complex.md) | The type of an IQ sample. |
/// | [`Fft`](Fft.md) | The transform that `spectrum_iq` runs. |
void spectrum_iq(const Fft& fft, Span<const Complex> samples, Window w, Span<Complex> work, Span<f32> out);

/// @page decibels  math::decibels
/// Converts a magnitude to decibels, `20 log10(magnitude)`, and returns `floor_db` in place of any lower result.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `magnitude` | The magnitude, such as a value that [`spectrum`](spectrum.md) writes. |
/// | `floor_db` | The lowest value returned. |
///
/// ## Return value
///
/// `20 log10(magnitude)`, or `floor_db` if that is lower. When `magnitude` is not above 0, including when it is NaN, the result is `floor_db`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(math::decibels(1) == 0);
/// print("%f\n", math::decibels(0.5f));        // about -6.02
/// OAT_ASSERT(math::decibels(0) == -120);
/// OAT_ASSERT(math::decibels(1e-9f, -90) == -90);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`to_levels`](to_levels.md) | Turns magnitudes into display levels by way of decibels. |
/// | [`spectrum`](spectrum.md) | Computes the magnitudes. |
f32 decibels(f32 magnitude, f32 floor_db = -120);

/// @page to_levels  math::to_levels
/// Replaces each magnitude with a display level from 0 to 1, in place. A magnitude at or below `floor_db` decibels becomes 0, and a magnitude of 1 or more becomes 1. Between them the level is linear in decibels.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `magnitudes` | The magnitudes, replaced by the levels. |
/// | `floor_db` | The level in decibels that maps to 0. |
///
/// ## Preconditions
///
/// Asserts that `floor_db` is below 0.
///
/// ## Complexity
///
/// Linear in `magnitudes.size()`.
///
/// ## Example
///
/// ```cpp
/// f32 values[3] = {1, 0.001f, 0};   // 0 dB, -60 dB and nothing
/// math::to_levels(Span<f32>(values), -120);
/// // values are now 1, about 0.5, and 0.
/// OAT_ASSERT(values[0] == 1 && values[2] == 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`decibels`](decibels.md) | Converts one magnitude to decibels. |
/// | [`log_bands`](log_bands.md) | Groups bins into bands before they become levels. |
/// | [`peak_hold`](peak_hold.md) | Keeps peak marks over the levels. |
void to_levels(Span<f32> magnitudes, f32 floor_db);

/// @page log_bands  math::log_bands
/// Groups the bins of a spectrum from [`spectrum`](spectrum.md) into bands that are equally wide in octaves, from `lo_hz` to `hi_hz`. Each band receives the largest magnitude among its bins.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `magnitudes` | The bins, as `spectrum` writes them: bin `k` is at `k * sample_rate / (2 * magnitudes.size())` Hz. |
/// | `sample_rate` | The rate at which the samples were taken, in Hz. |
/// | `lo_hz`, `hi_hz` | The lower edge of the first band and the upper edge of the last, in Hz. |
/// | `bands` | Receives one value for each band. Its size sets the number of bands. |
///
/// ## Preconditions
///
/// Asserts that `sample_rate` and `lo_hz` are above 0 and that `hi_hz` is above `lo_hz`.
///
/// ## Notes
///
/// A band narrower than one bin, as the low bands often are, reads a value between the two bins around its centre. A band that starts above the last bin reads 0, and every band reads 0 when `magnitudes` is empty.
///
/// ## Example
///
/// ```cpp
/// f32 mags[512] = {};
/// mags[64] = 0.5f;   // 3000 Hz at a sample rate of 48000 Hz
///
/// f32 bands[10];
/// math::log_bands(Span<const f32>(mags), 48000, 20, 20480, Span<f32>(bands));
/// // 10 bands over the 10 octaves from 20 Hz to 20480 Hz, one octave each.
/// // The band from 2560 Hz to 5120 Hz holds 3000 Hz.
/// OAT_ASSERT(bands[7] == 0.5f);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`spectrum`](spectrum.md) | Computes the bins that `log_bands` reads. |
/// | [`to_levels`](to_levels.md) | Turns the bands into display levels. |
void log_bands(Span<const f32> magnitudes, f32 sample_rate, f32 lo_hz, f32 hi_hz, Span<f32> bands);

/// @page peak_hold  math::peak_hold
/// Updates peak marks that fall slowly. Each value of `held` is lowered by `fall`, but not below 0, and is then raised to `now[i]` where that is higher.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `held` | The peak marks, updated in place. |
/// | `now` | The current values, such as levels from [`to_levels`](to_levels.md). The levels are expected to be 0 or more. |
/// | `fall` | How much each mark falls in one call. |
///
/// ## Notes
///
/// Values of `held` past the end of `now` only fall. Values of `now` past the end of `held` are ignored.
///
/// ## Complexity
///
/// Linear in `held.size()`.
///
/// ## Example
///
/// ```cpp
/// f32 held[3] = {0.8f, 0.8f, 0.01f};
/// f32 now[2] = {0.9f, 0.2f};
/// math::peak_hold(Span<f32>(held), Span<const f32>(now), 0.05f);
/// // held is now 0.9, 0.75 and 0.
/// OAT_ASSERT(held[0] == 0.9f && held[2] == 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`to_levels`](to_levels.md) | Makes the levels that peak marks usually follow. |
void peak_hold(Span<f32> held, Span<const f32> now, f32 fall);

} // namespace oat::math
