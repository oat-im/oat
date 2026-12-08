<a href="https://github.com/oat-im/oat/releases">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/oat-dark.svg">
    <img src="docs/images/oat-light.svg" alt="oat: animated feature slideshow">
  </picture>
</a>

[![CI](https://github.com/oat-im/oat/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/oat-im/oat/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/tag/oat-im/oat?label=release&color=6f7d2c)](https://github.com/oat-im/oat/releases)
[![License](https://img.shields.io/badge/license-BSD--3--Clause-b6a282)](LICENSE)
[![C++23](https://img.shields.io/badge/C%2B%2B-23-2d2d1f)](docs/testing.md#status)

**oat** is a fast-compiling, game-ready replacement for the parts of the C++ standard library a game uses: containers, memory, strings, files, threads, a terminal UI and signal math, on Linux, macOS and Windows.

- [Design goals](#design-goals)
- [A quick look](#a-quick-look)
- [Libraries](#libraries)
- [Integration](#integration)
  - [CMake](#cmake)
  - [Installed package](#installed-package)
  - [vcpkg](#vcpkg)
- [Performance](#performance)
- [Terminal UI and charts](#terminal-ui-and-charts)
- [Testing](#testing)
- [Supported compilers](#supported-compilers)
- [Documentation](#documentation)
- [License](#license)

## Design goals

- **Builds fast.** Templates are thin typed wrappers. Growth, rehashing and formatting live in non-template code that compiles once.
- **Fast in a debug build.** The library is optimized even when your game is not, so pushing to an array or inserting into a map at `-O0` is several times faster than `std`.
- **Says where memory comes from.** An `Allocator` is passed to the calls that can grow. Containers are plain structs that never run destructors, and elements move with `memcpy`.
- **Errors are values.** No exceptions and no RTTI. Functions that can fail return `Result<T>`.
- **Small pieces.** Each library is a static library with one umbrella header. No SDL or system header is ever included from an oat header.

oat is not a drop-in for `std`. Types must be relocatable, containers are freed by a call and not by a destructor, and nothing holds a pointer across growth. The rules are in [PRECONDITIONS.md](PRECONDITIONS.md).

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/oat-shots-dark.svg">
  <img src="docs/images/oat-shots-light.svg" alt="oat: animated screenshots of the terminal UI">
</picture>

## A quick look

```cpp
using namespace oat;

Allocator h = heap();
Arena frame = Arena::create(h);
Allocator temp = frame.allocator();

Array<Enemy> enemies;                 // 16 bytes; the allocator is passed to calls that can grow
OAT_DEFER(enemies.free(h));           // runs when the scope ends
enemies.push(Enemy{.hp = 10}, h);

Map<Sym, u32> score;                  // flat, open addressing
score.get_or_insert(names.intern("eric"), h) += 100;

Result<Span<u8>> file = os::read_entire_file("levels/1.txt", temp);
if (!file) return err(file.error());

frame.reset();                        // everything from `temp` is gone
```

oat is built on a handful of standard types under its own names: `Result<T>` is `std::expected<T, Error>`, `Option<T>` is `std::optional<T>`, `Str` is `std::string_view`, `Span<T>` is `std::span<T>`. Project code uses the oat names, and a lint that ships with the library rejects any `std::`.

## Libraries

| Library | Target | Needs | What it is |
| --- | --- | --- | --- |
| core | `oat::core` | nothing | `Array`, `Map`, `Set`, `Pool`, `Arena`, `StrBuf`, interning, sorting, hashing, `Rng` |
| OS, for games | `oat::sdl3` | SDL3 | threads, jobs, files, paths, time and library loading behind `<oat/os.h>` |
| OS, for servers | `oat::posix` | nothing | the same `<oat/os.h>` on Linux and macOS, plus non-blocking sockets and a `poll` loop |
| terminal UI | `oat::tui` | core | a diffing renderer, layout, widgets, charts, an input parser, images, and `Application` to run them on a console |
| signal math | `oat::math` | core | a Fourier transform on NEON, SSE2, AVX2 or AVX-512, windows, spectra and bands |
| networking | `oat::net` | SDL3_net | TCP and UDP sockets and address resolution for the `sdl3` backend |

A program links exactly one OS backend. Code written above `<oat/os.h>` compiles unchanged against either.

## Integration

### CMake

```cmake
add_subdirectory(third_party/oat)
add_executable(game src/main.cpp)
oat_use(game os LINT src)
```

`oat_use` links `oat::core` and the libraries you name (`tui`, `math`, `net`, and `os` for the OS backend), precompiles their umbrella headers so game sources include nothing, and with `LINT` checks the sources in that directory on every build. The targets can also be linked by hand with `target_link_libraries`. [`examples/consumer`](examples/consumer) is a complete project set up this way.

Only the core and the `sdl3` backend are built by default. A server turns the others on:

```cmake
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_POSIX ON)
set(OAT_BUILD_TUI ON)
set(OAT_BUILD_MATH ON)
add_subdirectory(third_party/oat)
oat_use(server os tui math LINT src)
```

Every option is listed in the [reference](docs/reference.md#build-options).

### Installed package

`cmake --install` gives a CMake package with the same targets:

```cmake
find_package(oat CONFIG REQUIRED)          # or: COMPONENTS core posix tui math
oat_use(server os tui math LINT src)
```

### vcpkg

oat is not in the vcpkg registry; it comes as an overlay port that you copy into your project. Its features are `sdl3`, `posix` (not on Windows), `tui` and `math`; with none it installs the core alone.

1. Copy the directory [`packaging/vcpkg/ports/oat`](packaging/vcpkg/ports/oat) to `ports/oat` in your project.
2. Next to your `CMakeLists.txt`, tell vcpkg where the port is and what you want from it:

   ```jsonc
   // vcpkg-configuration.json
   { "overlay-ports": ["ports"] }
   // vcpkg.json
   { "dependencies": [{ "name": "oat", "features": ["posix", "tui", "math"] }] }
   ```

3. Configure with vcpkg's toolchain file. Without it CMake never runs vcpkg, and `find_package(oat)` fails with "Could not find a package configuration file provided by oat".

   ```
   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
   ```

   In CLion and Visual Studio the same `-DCMAKE_TOOLCHAIN_FILE=...` goes in the CMake options of the build profile.

4. Use it as an installed package:

   ```cmake
   find_package(oat CONFIG REQUIRED)
   oat_use(server os tui math LINT src)
   ```

The copied port builds the tag `v0.2.5`. [`tests/vcpkg_consumer`](tests/vcpkg_consumer) is a complete project that uses it.

## Performance

**Compile time.** Every container instantiated for 20 element types, one translation unit, `-O0`, Apple clang 21:

| | Time |
| --- | ---: |
| oat | 324 ms |
| `std`, the equivalent code | 3,190 ms |

CI fails if this gets more than 20% slower.

**Containers.** Nanoseconds per element over one million `u64`, on an Apple M4 Pro:

| | oat | `std` | EASTL |
| --- | ---: | ---: | ---: |
| push, `-O0` | 2.80 | 21.47 | 13.46 |
| map insert, `-O0` | 47.23 | 251.71 | 188.20 |
| map insert, `-O2` | 24.50 | 103.81 | 68.25 |
| push, `-O2` | 0.60 | 0.32 | 0.35 |
| sort, `-O2` | 39.38 | 40.15 | 40.35 |

**Fourier transform.** Microseconds for 4,096 complex `f32`:

| Machine | oat | Compared with |
| --- | ---: | ---: |
| Core i9-11900F, GCC 15 | 4.4 (AVX-512) | FFTW 3.3.10 (`f64`): 8.0 |
| Xeon Gold 6154, GCC 12 | 8.7 (AVX-512) | SciPy: 45 |
| Apple M4 Pro, Apple clang 21 | 4.6 (NEON) | vDSP: 2.2 |

Every size and kernel width is in [docs/benchmarks.md](docs/benchmarks.md).

## Terminal UI and charts

`oat::tui` has a diffing renderer, layout, widgets, an input parser, terminal capability detection, and images through Kitty graphics, Sixel or half blocks. `tui::Application` runs them on the console, on Linux, macOS and Windows:

```cpp
tui::Application app;
if (!app.open({.tick_ns = 33'000'000}, h)) return 1;

tui::Msg msg;
while (app.wait()) {
  while (app.next(msg)) update(model, msg);   // keys, mouse, paste, resize, tick
  view(model, app.term.begin_frame());
  app.term.end_frame(h);
}
app.close();
```

`open` takes the terminal (raw mode, the alternate screen, what it can draw) and `close`, a failed assert, `exit` or a signal gives it back. Under `Application` everything is bytes in and bytes out through a `Sink`, so the same `update` and `view` run over an SSH channel or in a test.

Charts are drawn from spans of `f32`, which is what `oat::math` produces:

```cpp
math::Fft fft = math::Fft::create(1024, h);
math::spectrum(fft, samples, math::Window::Hann, work, mags);   // 512 magnitudes
math::log_bands(mags, 48000, 60, 18000, levels);
math::to_levels(levels, -70);                                   // decibels to 0..1

tui::SpectrumData spec;
spec.levels = levels;
tui::draw_spectrum(frame, area, spec);
```

There are bar, line, area and dot charts, a waveform, a spectrum analyzer, a waterfall heatmap, an eye diagram, a histogram and candles.

[`examples/sdr`](examples/sdr) is the receiver display, one file, and [`examples/tui_dashboard`](examples/tui_dashboard) the dashboard with images.

## Testing

- Unit tests for every library; containers are checked against a brute-force model under random operations.
- The OS tests are the specification for a backend: the same sources are linked against `sdl3` and against `posix`.
- ASan and UBSan over every test executable, TSan over the threaded ones.
- Seven libFuzzer harnesses for everything that reads bytes from outside the process.
- Every static-assert rule has a file that must fail to compile.
- CI builds warning-free with GCC, Clang, Apple Clang and MSVC, and gates on compile time.

[docs/testing.md](docs/testing.md) lists what has been run on each platform.

## Supported compilers

C++23 with exceptions and RTTI off.

| Compiler | Minimum |
| --- | --- |
| GCC | 14 |
| Clang, with libstdc++ | 19 |
| Apple Clang | 21 |
| MSVC | Visual Studio 2022 17.8 |

The exception and RTTI flags are `PUBLIC`, so everything that links oat builds the same way. On MSVC, remove `/EHsc` from `CMAKE_CXX_FLAGS` in your top-level project.

## Documentation

- [Guides](docs/guide/README.md): learn oat from an empty folder, one short chapter at a time. Also at [library.oat.im](https://library.oat.im).
- [Reference](docs/reference.md): what each header holds, the standard types under oat's names, build options, debugger visualizers.
- [Preconditions](PRECONDITIONS.md): the rules every type and call site must follow.
- [Measurements](docs/benchmarks.md): compile time, containers, the Fourier transform.
- [Tests and status](docs/testing.md): how it is tested and what has been run where.
- [Fuzzing](tests/fuzz/README.md): how to run the harnesses.

## License

oat is under the BSD 3-Clause license; see [LICENSE](LICENSE).

SDL3 and SDL3_net are zlib-licensed and linked `PRIVATE`. The width table in `src/tui/width_table.cpp` is derived from the Unicode Character Database, under the Unicode License. EASTL (BSD 3-Clause) is fetched only for the benchmarks and is not part of oat.
