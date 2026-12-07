# oat

A fast-compiling, game-ready replacement for the parts of the C++ standard library a game uses.

- **`oat`** (core, no dependencies): containers, memory, strings, algorithms, errors.
- **An OS backend**: threads, jobs, files, paths, time, library loading, behind one header, `<oat/os.h>`. A program links exactly one:
  - **`oat_os`** (the `sdl3` backend, over SDL3), for games, on Linux, macOS and Windows.
  - **`oat_posix`** (the `posix` backend, no dependencies), for headless servers on Linux and macOS. It adds non-blocking TCP sockets and a `poll` loop in `<oat/posix.h>`.
- **`oat_tui`** (needs only the core): a terminal UI that does no I/O. Cells, a diffing renderer, layout, widgets, an input parser, terminal capability detection, and images through Kitty graphics, Sixel or half blocks.
- **`oat_math`** (needs only the core): signal math. A Fourier transform on NEON, SSE2, AVX2 or AVX-512, windows, spectra, decibels and bands, for IQ data as `std::complex<f32>`.
- **`oat_net`** (over SDL3_net, with the `sdl3` backend): TCP and UDP sockets, address resolution.

Each is a static library made of one umbrella header and one unity `.cpp` (`oat_math` has two more on x86-64, for its AVX2 and AVX-512 kernels). Templates are thin typed wrappers; growth, rehashing and formatting live in non-template code that compiles once and is optimized even in your debug build. No SDL or system header is ever included from an oat header, and the OS headers read the same for both backends, so code above `<oat/os.h>` compiles unchanged against either.

C++23, exceptions and RTTI off, Linux, macOS and Windows.

## Using it

```cmake
add_subdirectory(third_party/oat)
target_link_libraries(game PRIVATE oat oat_os)
target_precompile_headers(game PRIVATE <oat/oat.h> <oat/os.h>)
oat_enable_lint(game ${CMAKE_SOURCE_DIR}/src)
```

With the umbrella headers in the precompiled header, game sources include nothing. `examples/consumer` is a complete project set up this way.

Every library also has a namespaced name, which is what an installed oat exports, so a project written against one works with the other:

| Target | Also | Built when | Default |
| --- | --- | --- | --- |
| `oat` | `oat::core` | always | |
| `oat_os` | `oat::sdl3` | `OAT_BUILD_OS` | `ON` |
| `oat_posix` | `oat::posix` | `OAT_BUILD_POSIX` | `OFF` |
| `oat_tui` | `oat::tui` | `OAT_BUILD_TUI` | `OFF` |
| `oat_math` | `oat::math` | `OAT_BUILD_MATH` | `OFF` |
| `oat_net` | `oat::net` | `OAT_BUILD_NET` | `OFF` |

A server links the posix backend instead of SDL3:

```cmake
set(OAT_BUILD_OS OFF)
set(OAT_BUILD_POSIX ON)
set(OAT_BUILD_TUI ON)
add_subdirectory(third_party/oat)
target_link_libraries(server PRIVATE oat::core oat::posix oat::tui)
```

Both backends can be built in one tree, which is how oat's own tests run the same sources against each. Linking both into one target is refused by CMake (`INTERFACE_OAT_OS_BACKEND ... does not agree`); past CMake it would be a duplicate-symbol link error, because both define all of `oat::os`.

### Installed, or from vcpkg

`cmake --install` gives a CMake package with the same targets, and `oat_enable_lint`:

```cmake
find_package(oat CONFIG REQUIRED)          # or: COMPONENTS core posix tui
target_link_libraries(server PRIVATE oat::core oat::posix oat::tui)
```

For vcpkg there is an overlay port in `packaging/vcpkg/ports/oat`, made to be copied into another repository. Its features are `sdl3`, `posix` (not on Windows), `tui` and `math`; with none, it installs the core alone. Inside an oat checkout the port builds that tree; copied elsewhere it downloads the tag `v0.2.0`.

```jsonc
// vcpkg-configuration.json
{ "overlay-ports": ["ports"] }             // the directory that holds oat/
// vcpkg.json
{ "dependencies": [{ "name": "oat", "features": ["posix", "tui"] }] }
```

Inside an oat checkout the port builds that checkout; anywhere else it downloads the release it pins. `tests/vcpkg_consumer` is a complete project that uses it, and CI builds it on all three platforms.

```cpp
using namespace oat;

Allocator h = heap();
Arena frame = Arena::create(h);
Allocator temp = frame.allocator();

Array<Enemy> enemies;                 // 16 bytes; the allocator is passed to calls that can grow
enemies.push(Enemy{.hp = 10}, h);

Map<Sym, u32> score;                  // flat, open addressing
score.get_or_insert(names.intern("eric"), h) += 100;

Result<Span<u8>> file = os::read_entire_file("levels/1.txt", temp);
if (!file) return err(file.error());  // os::last_error_text() has SDL's message

frame.reset();                        // everything from `temp` is gone
enemies.free(h);
```

### Options

| Option | Default | |
| --- | --- | --- |
| `OAT_BUILD_OS` | `ON` | Build `oat_os`, the `sdl3` backend. Needs SDL3 (`find_package(SDL3 CONFIG)`). |
| `OAT_BUILD_POSIX` | `OFF` | Build `oat_posix`, the `posix` backend. Linux and macOS; configuring it on Windows stops with an error. |
| `OAT_BUILD_TUI` | `OFF` | Build `oat_tui`. |
| `OAT_BUILD_MATH` | `OFF` | Build `oat_math`. |
| `OAT_SIMD` | `ON` | `oat_math` uses NEON on arm64, and on x86-64 SSE2, AVX2 or AVX-512, whichever the processor it runs on has. `OFF` builds only the plain C++ kernels, which are always there as the fallback for other targets. |
| `OAT_BUILD_NET` | `OFF` | Build `oat_net`. Needs SDL3_net and `OAT_BUILD_OS`. |
| `OAT_INSTALL` | top-level only | Install rules and the CMake package. |
| `OAT_BUILD_TESTS` | top-level only | Tests, compile-fail tests, lint tests. |
| `OAT_BUILD_EXAMPLES` | top-level only | The sample consumer. |
| `OAT_BUILD_BENCH` | `OFF` | Benchmarks; downloads EASTL unless `OAT_BENCH_EASTL=OFF`. |
| `OAT_BUILD_FUZZ` | `OFF` | The libFuzzer harnesses in `tests/fuzz`; needs Clang. |
| `OAT_OPTIMIZE_IN_DEBUG` | `ON` | Build the oat libraries with `-O2` in Debug (GCC, Clang). |
| `OAT_SANITIZE` | empty | `address,undefined` or `thread`, for a top-level build. |
| `OAT_WERROR` | `OFF` | Warnings as errors for oat and its tests. |

`CMakePresets.json` has a preset per platform (`linux-gcc`, `linux-clang`, `macos`, `windows-msvc`) that builds everything the platform supports, with SDL3 found through `CMAKE_PREFIX_PATH`, and a `-vcpkg` variant of each that takes SDL3 from the `vcpkg.json` at the root through `$VCPKG_ROOT`. CLion and Visual Studio pick them up as they are.

The exception and RTTI flags are `PUBLIC`, so everything that links oat builds the same way. On MSVC, remove `/EHsc` from `CMAKE_CXX_FLAGS` in your top-level project (oat does this itself when it is the top-level project).

## The standard library, as oat spells it

oat is built on a handful of standard types. They are aliased in `oat/base.h`, and project code uses the oat names; the lint rejects any `std::`.

| oat | is | notes |
| --- | --- | --- |
| `Result<T>` | `std::expected<T, Error>` | `if (r)`, `*r`, `r.error()`. Return errors with `err(Error::NotFound)`. |
| `Expected<T, E>` | `std::expected<T, E>` | when the error is not an `oat::Error` |
| `Option<T>`, `none` | `std::optional<T>`, `std::nullopt` | |
| `Str` | `std::string_view` | not NUL-terminated |
| `Span<T>` | `std::span<T>` | |
| `Atomic<T>` | `std::atomic<T>` | |
| `oat::move`, `oat::forward` | `std::move`, `std::forward` | using-declarations, so compilers still treat them as built-ins |

`OAT_TRY(name, expr)` and `OAT_TRY_VOID(expr)` unwrap a `Result` or return its error.

## What is in it

**`base.h`** `u8`..`u64`, `i8`..`i64`, `f32`, `f64`, `usize`, `isize`; `OAT_ASSERT`, `OAT_ASSERT_MSG`, `OAT_UNREACHABLE`, `set_assert_handler`; `is_relocatable<T>`; `Error`, `Result`; `min`, `max`, `clamp`, `swap`, `array_count`.

**`memory.h`** `Allocator` (a function pointer and a context), `heap()` with `heap_stats()`, `Arena` (chained blocks, marks, in-place growth of the last allocation, ASan poisoning), `ArenaScope`.

**`array.h`** `Array<T>`, `FixedArray<T, N>`, `RingBuffer<T>`, `BitSet`, `FixedBitSet<N>`.

**`map.h`** `Map<K, V>`, `Set<K>`: flat, linear probing, 75% load, backward-shift deletion. `KeyTraits<K>` is the customization point; the default hashes raw bytes, and `Str` keys hash their characters.

**`str.h`** `StrBuf` (always NUL-terminated, `appendf` is compiler-checked), `trim`, `split_once`, `parse_int`, `parse_float`, `to_cstr`, `utf8_decode`, `utf8_encode`, `Sym` and `StrTable` (interning).

**`pool.h`** `Pool<T>` with generational `Handle<T>` (chunked, so addresses are stable), `IntrusiveList<T>` (elements derive from `ListNode<>`).

**`algo.h`** `sort` (introsort), `sort_stable`, `radix_sort`, `lower_bound`, `upper_bound`, `hash_bytes`, `hash_u64`, `hash_combine`, `Rng` (xoshiro256**).

**`os.h`** (both backends) `os::init`, `os::last_error_text`; `Thread`, `Mutex`, `MutexLock`, `CondVar`, `Semaphore`; `JobSystem`, `JobGroup`, `parallel_for`, `scratch_arena`; `read_entire_file`, `write_entire_file` (synced to disk, then renamed into place), `File`; `list_dir`, `path_info`, `create_dirs`, `remove`, `rename`, `exe_dir`, `user_data_dir`; `join`, `extension`, `stem`, `parent`, `normalize`; `now_ns`, `sleep_ns`, `wall_clock`, `to_calendar`; `Library` with `load_copy`, and `FileChange` to poll for a rebuild that has stopped changing for 250 ms (the hot-reload recipe, including what to do when a load fails and the Windows PDB caveat, is at the top of `os/dylib.h`). The `sdl3` backend wraps SDL3 and guesses error codes from the path, because SDL reports text only; the `posix` backend uses `std::filesystem`, POSIX descriptors, pthreads and `dlopen`, and maps the real `errno`. `os::init()` routes SDL's allocations through `oat::heap()` on `sdl3` and does nothing on `posix`.

**`posix.h`** (posix backend only) `posix::listen_tcp` (a numeric address; empty listens on IPv6 and IPv4 at once; port 0 with `local_port`), `connect_tcp`, `accept` (the peer address as text), `read`, `write` (returns how much was written; nothing is queued), `set_nodelay`, `close`: non-blocking, close-on-exec sockets as plain `int` descriptors. `posix::Poller`: `watch`, `modify`, `unwatch`, one deadline in `os::now_ns()` time, and `wait`, over `poll(2)`, level-triggered, single-threaded. The poller only ever passes a descriptor to `poll`, so descriptors that belong to another library (libssh, for one) can share the loop; the pattern is at the top of `posix/poll.h`. oat's own writes never raise `SIGPIPE` (`MSG_NOSIGNAL` on Linux, `SO_NOSIGPIPE` on the sockets it creates on macOS), and oat never changes signal dispositions: a server that also writes through third-party descriptors should ignore `SIGPIPE` itself. Protocols stay out: no HTTP, WebSocket or SSH.

**`tui.h`** No I/O at all: bytes in, bytes out through a `Sink`, time as an argument.
- *Drawing:* `Cell` (32 bytes: one grapheme cluster inline, width, colours, attributes), `Buffer` (`put`, `fill`, `set`), `Color` (default, indexed, RGB), `Style`; `codepoint_width`, `next_cluster`, `text_width` from a table generated from Unicode 18.0.0 by `tools/gen_width_table.py`.
- *Renderer:* `Terminal` with `begin_frame`, `end_frame` (diffs against what the terminal shows, wraps the frame in synchronized output, one sink call), `resize`, `invalidate`, `show_cursor`; `enter` and `leave` for the alternate screen, bracketed paste and mouse modes. RGB is sent as `38;2` or mapped to the 256-colour palette, by `Caps`.
- *Layout and widgets:* `Rect`, `split` with `Constraint::fixed/percent/min/fill`; `draw_block`, `draw_paragraph`, `draw_list`, `draw_table`, `draw_tabs`, `draw_gauge`, `draw_log`, `draw_sparkline` (blocks or braille), all free functions over plain structs.
- *Charts* (`tui/charts.h`), drawn from spans of `f32`: `draw_bar_chart` (vertical or horizontal, labels, values), `draw_chart` (line, dot and area series on braille, axes, legend), `draw_waveform`, `draw_spectrum` (bars with peak marks and a colour ramp), `draw_heatmap` (a waterfall, two values per cell), `draw_eye` (an eye diagram, coloured by how often a dot is crossed), `draw_histogram`, `draw_candles`; `plot_dot` and `plot_line` for anything else. Solid bar cells are drawn as reversed spaces, which leave no seam between rows in terminals that draw block glyphs short of the cell.
- *Input:* `Msg`, a trivially copyable tagged union (key, mouse, resize, tick, paste chunk, terminal reply, user event) to `switch` on; `Input` with `feed`, `next`, `flush`: UTF-8, control keys, CSI and SS3 keys with modifiers, SGR mouse, bracketed paste with a size cap, terminal replies, with fixed bounds on everything and no allocation.
- *Capabilities:* `Detect` asks the terminal once (Kitty graphics, cell size, device attributes) and reads the answers from the same input stream, giving a `Caps` the caller can also fill in or override by hand.
- *Images:* `Terminal::add_image`, `place`, `move_placement`, `set_placement_image`, `remove_placement`; drawn through Kitty graphics, Sixel or half-block cells, and only placements that changed produce bytes. `scale_nearest` sizes pixel art to whole cells. The encoders (`kitty_upload`, `sixel_encode`, `halfblock`, ...) are public for callers that want the bytes alone.

`examples/tui_dashboard` runs all of it on a real terminal, with the console code (raw mode, resize, Windows console) in the example.

**`math.h`** `Complex` is `std::complex<f32>`, the layout radio and DSP libraries exchange. `Fft` (a power-of-two size; `create` builds its tables, `forward` and `inverse` work in place, allocate nothing and may run on several threads), `Window` (Hann, Hamming, Blackman), `apply_window`, `spectrum` (real samples to n / 2 magnitudes), `spectrum_iq` (IQ samples to n magnitudes, 0 Hz in the middle), `decibels`, `to_levels`, `log_bands`, `peak_hold`. The kernels are written once over a vector type (`src/math/simd.h`) that is 4 floats of NEON or SSE2, 8 of AVX2, 16 of AVX-512, or plain C++. The two wide ones are each a small translation unit of their own, the only ones built with that instruction set on, and `Fft::create` picks by what the processor has: `simd_lanes()` says which, and lowering `Fft::lanes` runs a narrower one.

**`net.h`** `net::resolve` (with a timeout), `TcpListener` (all addresses or one), `TcpStream` (`drain` before `close`, or queued data is dropped), `UdpSocket`, `wait_for_input`. Writes queue without limit, so backpressure is the caller's job (`pending_writes`). A received datagram's sender address must be released; `net::live_address_count()` shows a missing release in debug builds.

The rules every type and call site must follow are in [PRECONDITIONS.md](PRECONDITIONS.md). The short version: elements are moved with `memcpy`, containers never run destructors, and nothing holds a pointer across growth.

## Compile time

Measured with `tools/compile_time.py` (Clang `-ftime-trace`, fastest of several runs, `-O0`) on an Apple Silicon MacBook Pro with Apple clang 21.

| Translation unit | Time |
| --- | ---: |
| `#include <oat/oat.h>` only | 84 ms |
| `<vector>`, `<unordered_map>`, `<string>`, `<algorithm>` only | 174 ms |
| The same four from EASTL only | 88 ms |
| oat: every container instantiated for 20 element types | 324 ms |
| std: the equivalent code (`bench/compile_time/std_instantiate.cpp`) | 3,190 ms |

Including the headers is cheap for all three; the difference is in what each instantiation costs, which is where a game's build time goes. With oat in a precompiled header the include cost disappears as well. There is no EASTL version of the instantiation probe, so that comparison is not made here.

Read the 10x as the upper end, not as a typical figure. The probe is written to stress instantiation, and its std side uses some of the heaviest templates in the library for each of the 20 types: `std::deque`, `std::stable_sort`, `unique_ptr` and three unordered containers. A game that mostly uses `std::vector` would see a smaller gap. On CI the same probe measured 6x on Linux with both GCC and Clang, and 11x on macOS.

CI fails if the oat probe gets more than 20% slower than its recorded baseline. Because runners differ in speed from run to run, what is recorded and compared is the oat probe's time divided by the std probe's time in the same run.

## Benchmarks

`bench/bench.cpp`, nanoseconds per element, best of 7 runs after a warm-up, one million `u64`. Same machine and compiler as above; EASTL 3.27.01. Run them yourself:

```
cmake -S . -B build/bench -G Ninja -DCMAKE_BUILD_TYPE=Release -DOAT_BUILD_BENCH=ON
cmake --build build/bench --target oat_bench_O0 oat_bench_O2
./build/bench/bench/oat_bench_O0 && ./build/bench/bench/oat_bench_O2
```

Benchmark code built with `-O0` (a debug build of the game):

| benchmark | oat | std | EASTL |
| --- | ---: | ---: | ---: |
| push 1M u64 | 2.80 | 21.47 | 13.46 |
| iterate 1M u64 | 0.60 | 2.53 | 0.59 |
| map insert 1M u64 -> u64 | 47.23 | 251.71 | 188.20 |
| map find 1M (all hits) | 43.82 | 96.97 | 58.26 |
| sort 1M u64 | 90.03 | 100.35 | 105.96 |

Benchmark code built with `-O2`:

| benchmark | oat | std | EASTL |
| --- | ---: | ---: | ---: |
| push 1M u64 | 0.60 | 0.32 | 0.35 |
| iterate 1M u64 | 0.07 | 0.07 | 0.07 |
| map insert 1M u64 -> u64 | 24.50 | 103.81 | 68.25 |
| map find 1M (all hits) | 6.64 | 10.65 | 9.32 |
| sort 1M u64 | 39.38 | 40.15 | 40.35 |

Reading these:

- In a debug build oat is several times faster than `std` at pushing and at map work, because the growth and rehash code is in the always-optimized library.
- The map is faster in both builds: one flat allocation instead of a node per entry.
- **`push` without `reserve` is slower than `std` and EASTL at `-O2`**, by well under a nanosecond per element. Run to run it varies between about 0.6 and 1.2 ns. Calling `reserve` first removes the difference.
- Sorting and iterating are a wash at `-O2`.

### The Fourier transform

Microseconds for one in-place transform of n complex `f32` (the mean of a forward and an inverse one, best of 7 runs), built with `-O3`.

Apple M4 Pro, Apple clang 21, against vDSP (`vDSP_fft_zip`) from Accelerate:

| n | oat (NEON) | oat, plain kernels | vDSP |
| ---: | ---: | ---: | ---: |
| 256 | 0.23 | 0.53 | 0.12 |
| 1,024 | 1.0 | 2.8 | 0.6 |
| 4,096 | 4.6 | 13.4 | 2.2 |
| 65,536 | 108 | 316 | 49 |
| 1,048,576 | 2,180 | 6,430 | 1,490 |

vDSP is 1.5 to 2.2 times faster. Its kernels on this processor are written by hand for SME2 and its matrix register, sixteen floats to a row, where NEON has four to a register. oat has no SME2 kernels: vector code of the ordinary kind, run in SME's streaming mode, measured 2 to 14 times slower than NEON on this machine. Both give the same values, within 2.4e-5 of the transform computed in `f64` at n = 4,096.

Xeon Gold 6154, GCC 12, each width of kernel on the same processor, against pocketfft as numpy 1.24 (`f64`) and scipy 1.10 (`f32`) call it, which adds the cost of a Python call to the small sizes:

| n | AVX-512 | AVX2 | SSE2 | plain kernels | numpy.fft | scipy.fft |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 0.41 | 0.60 | 0.69 | 2.1 | 3.4 | 5.5 |
| 1,024 | 1.8 | 2.5 | 3.2 | 11.3 | 9.7 | 10.8 |
| 4,096 | 8.7 | 12.9 | 15.1 | 58 | 39 | 45 |
| 65,536 | 191 | 270 | 312 | 1,334 | 1,622 | 911 |
| 1,048,576 | 5,170 | 6,120 | 6,930 | 28,200 | 38,500 | 21,200 |

Core i9-11900F, GCC 15, against FFTW 3.3.10 with a measured plan. Only its double-precision build was on the machine, so FFTW moves twice the bytes and fits half as many values in a register; its `f32` build would be faster than this column:

| n | AVX-512 | AVX2 | SSE2 | plain kernels | FFTW (`f64`) |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 256 | 0.23 | 0.30 | 0.33 | 1.1 | 0.32 |
| 1,024 | 0.90 | 1.3 | 1.5 | 5.6 | 1.3 |
| 4,096 | 4.4 | 6.2 | 7.4 | 28.7 | 8.0 |
| 65,536 | 104 | 133 | 155 | 552 | 211 |
| 1,048,576 | 2,530 | 2,890 | 3,250 | 9,510 | 8,450 |

Not compared: FFTW in single precision, KissFFT and PFFFT, none of which were on these machines.

Building it: on that Xeon `src/oat_math.cpp` takes 1.2 s at `-O3`, most of it `<complex>` and `<cmath>`, and the AVX2 and AVX-512 units 0.4 s each, alongside it. They get their vectors from the compiler's own vector types on GCC and Clang, so `<immintrin.h>`, which alone costs 0.4 s there, is read only by MSVC.

## Tests

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DOAT_BUILD_NET=ON
cmake --build build && ctest --test-dir build
```

- `oat_tests`, `oat_os_tests`, `oat_posix_tests`, `oat_posix_net_tests`, `oat_tui_tests`, `oat_math_tests`, `oat_net_tests`: one `test_*.cpp` per module on a 50-line runner (`tests/test.h`). Containers are checked against a brute-force model under random operations.
- The OS tests are the specification for a backend: `oat_os_tests` and `oat_posix_tests` are the same `test_os_*.cpp` sources linked against each. They run in a temporary directory next to the executable. `oat_posix_net_tests` holds what only the posix backend can be asked (`test_posix_*.cpp`): the sockets and the poller, on loopback with port 0 and `socketpair`, and the backend's own behaviour around threads and file names; `oat_net` tests use loopback ports 47631-47639.
- `oat_tui_tests` compares emitted bytes with golden strings (renderer, encoders, placements under each graphics protocol), feeds the input corpus whole and split at every byte, scripts terminal replies for detection, and runs 100,000 random buffers through the parser.
- `oat_math_tests` checks the transform against its definition computed in `f64`, for sizes that take every path through the kernels; runs every width of kernel the build and the processor have against the plain ones, which must give the same values; and in Release builds times the widest against the plain ones on 65,536 values, which it must beat.
- **Packaging**: `tests/vcpkg_consumer` is a separate project that finds oat with `find_package`, through the vcpkg overlay port or a plain install, and calls into each library.
- **Compile-fail tests** (`tests/compile_fail`): every static-assert and compiler-flag rule has a file that must not compile, checked at configure time with `try_compile`.
- **Lint tests**: the lint must accept one directory and reject six.
- Sanitizers: `-DOAT_SANITIZE=address,undefined` or `-DOAT_SANITIZE=thread`.
- **Fuzzing** (`tests/fuzz`, `-DOAT_BUILD_FUZZ=ON`, Clang): seven libFuzzer harnesses for what reads bytes from outside the process: the input parser, detection, text measuring and wrapping, the renderer and widgets, placements, the image encoders, and the socket address checks. Each checks properties, not only crashes: the parser's output does not depend on how the bytes were split, emitted Sixel and Kitty streams decode back to the pixels, and a model terminal fed the renderer's bytes shows what the buffer holds. `tests/fuzz/README.md` says how to run them.

## Debugger visualizers

In `debug/`, covering `Array`, `FixedArray`, `RingBuffer`, `Map`, `Set`, `StrBuf`, `Pool` and `Handle`. `oat_visualizer_demo` has one of each to try them on.

| Debugger | File | Load with |
| --- | --- | --- |
| LLDB | `oat_lldb.py` | `command script import path/to/oat_lldb.py` |
| GDB | `oat_gdb.py` | `source path/to/oat_gdb.py` |
| Visual Studio | `oat.natvis` | add the file to the project |

## Status

What has been run, and where. Results are from CI (`.github/workflows/ci.yml`) unless marked; the macOS results were also run locally, and for 0.2.0 the macOS backends job (`sdl3`, `posix`, `net`, install) is local only: it did not get a runner.

| | macOS (Apple Clang) | Linux (GCC 14, Clang 19) | Windows (MSVC) |
| --- | --- | --- | --- |
| Build warning-free (`-Werror` / `/WX`): core, `sdl3`, `tui`, `math`, `net`, the examples | yes | yes | yes |
| Build warning-free: `posix` | yes | yes | refused, by design |
| All tests, Debug; core, tui and math tests also in Release | yes | yes | yes |
| `oat_math` on its plain C++ kernels (`OAT_SIMD=OFF`), Release | yes | yes | yes |
| `oat_math` AVX2 and AVX-512 kernels, run on a processor that has them | n/a | yes (local: Xeon Gold 6154 with GCC 12, Core i9-11900F with GCC 15); CI runs what its runner has | builds; CI runs what its runner has |
| The OS tests against both backends | yes | yes | `sdl3` only |
| Sockets, poll loop and posix-only behaviour (`oat_posix_net_tests`) | yes | yes | n/a |
| `posix` with no SDL3 on the machine | yes | yes | n/a |
| ASan and UBSan, every test executable | yes (local) | yes | n/a |
| TSan (threads, jobs, both backends; sockets) | yes (local) | yes | n/a |
| Fuzzing, seven harnesses under ASan and UBSan | | yes: five minutes each on four cores (local), and a short run in CI | |
| Lint on oat and the sample consumer | yes | yes | yes |
| CMake package: install, then `find_package` from another project | yes | yes | yes |
| vcpkg overlay port: `tests/vcpkg_consumer`, binary caching off | yes (`posix`, `tui`, `math`) | yes (`posix`, `tui`, `math`) | yes (`sdl3`, `tui`, `math`) |
| The port copied out of the checkout, building the tag it pins from GitHub | yes (local, `v0.2.0`) | yes (local, `v0.1.0`) | |
| `oat[posix]` and `OAT_BUILD_POSIX` refused with a clear message | n/a | n/a | yes |
| `CMakePresets.json` | `macos` | `linux-gcc`, `linux-clang` | `windows-msvc`, `windows-msvc-vcpkg` |
| `examples/tui_dashboard` builds | yes | yes | yes |
| `examples/tui_dashboard` driven through a pseudo-terminal (scripted Kitty, Sixel, plain and silent terminals) | | yes (local) | |
| `examples/tui_dashboard` in real terminals | not yet run | not yet run | not yet run |
| Benchmarks against std and EASTL | yes | yes | yes |
| Compile-time gate | | job runs (Clang 19); see below | |
| LLDB visualizers | yes (local) | | |
| GDB visualizers, natvis | | written, not yet run | written, not yet run |

The compile-time gate compares against a baseline that CI records on the default branch. The posix, tui and packaging work changed no core header and no probe file, so the measured ratio is the same as before it.

The benchmark tables above are from one Apple Silicon machine. The benchmarks CI job prints the same tables for each platform in its run summary; on hosted runners the map and debug-build results hold on all four compilers, and plain `push` at `-O2` is level with or ahead of `std` on Linux and MSVC.

Things verified against the plan's open questions:

- Every SDL3 and SDL3_net function oat calls was checked against the installed headers (SDL 3.4, SDL_net 3.2).
- `SDL_RenamePath` is documented to replace an existing file, and the Windows tests that overwrite one pass. `write_entire_file` calls `SDL_FlushIO` before the rename, which SDL implements as `fdatasync`, `F_FULLFSYNC` on Apple systems and `FlushFileBuffers` on Windows (read from SDL's source; `SDL_CloseIO` alone does not sync). So a power cut leaves the old file or the new one, never an empty one. Whether the rename itself is durable at that instant is up to the file system.
- SDL's file, time, thread and library functions work without `SDL_Init`; the tests never call it. `os::init()` only installs the allocator.
- On Windows, paths over 260 characters fail unless long paths are enabled (found by CI), and a load of a file that is not a library can open a system dialog unless the application calls `SetErrorMode` (see `os/dylib.h`).
- SDL3_net rejects empty datagrams; `UdpSocket::send` returns `InvalidArgument` for one, and for anything over the 65,507-byte UDP payload limit.
- Error codes from the `sdl3` backend are a best guess, because SDL only reports text: see the note at the top of `os/fs.h`.
- SDL3_net has no call to read back the port chosen for port 0.
- `hash_bytes` is wyhash (final version 4.3, public domain under The Unlicense), transcribed without changes and checked against the reference code on 120,000 random inputs plus fixed vectors in the tests. `hash_u64` is the splitmix64 finalizer. Nothing was ported from EASTL.
- `std::chrono::file_clock::to_sys` is what the posix backend uses for `modified_ns`. In libc++ it is a header-inline template with no availability annotation, and the macOS CI job compiles it and passes the modified-time tests.
- `user_data_dir` on the posix backend was matched against SDL 3.2's `SDL_GetPrefPath` source: `$XDG_DATA_HOME` or `$HOME/.local/share` on Linux, `~/Library/Application Support` on macOS, then `org/app/` (or `app/` alone), each directory created with mode 0700. On Linux both backends were run with the same arguments and gave the same path. Two deliberate differences: an `XDG_DATA_HOME` that is set but empty counts as unset (SDL reads out of bounds there), and a failed `mkdir` is returned as an error on macOS.
- The posix backend takes its error codes from `errno`, except where the OS tests pin something else: `create_dirs` over a file is `AlreadyExists`, and opening a directory is `InvalidArgument` in every mode.
- `inet_pton` on macOS accepts address forms that glibc refuses (found by CI), so `oat::posix` checks the shape of a literal itself before calling it. Linux reports a closed TCP peer to `poll` only through `POLLRDHUP`, which the poller asks for and reports as `hangup`.
- The width table is generated from Unicode 18.0.0 (`EastAsianWidth.txt` and `DerivedGeneralCategory.txt` dated 2026-06-29, `emoji-data.txt` dated 2026-01-30). The files came from the unicode-org/unicodetools mirror on GitHub, whose development directory has already moved on to 19.0; unicode.org was not reachable from the machine that generated the table, so the release announcement itself was not read.
- Colour depth: truecolor is assumed when a graphics protocol is detected. No Sixel- or Kitty-capable terminal was found that rejects `38;2` colours; xterm was checked in source (it renders them directly or maps them to its palette), the others from their documentation.
- Windows Terminal answers `CSI 16 t` with `CSI 6 ; 20 ; 10 t` whatever the font, and lists `4` in its device attributes (read from its source, `adaptDispatch.cpp` and `SixelParser.cpp`, main branch). xterm.js with the image addon answers device attributes with `?62;4;9;22c` and reports the cell size when `enableSizeReports` is on; its Kitty support is described as alpha in its own README. Both reply strings are in the detection tests.
- Kitty and Ghostty scale a placed image with linear filtering (read from both sources), which blurs pixel art; `scale_nearest` to the placement's pixel size first, as `examples/tui_dashboard` does.
- A Sixel that ends exactly on the bottom screen row does not scroll the screen in Windows Terminal or in xterm.js's image addon, and both leave the cursor on the image's last row (read from both sources), so placements are not clipped at the bottom row. This has not been watched in a real terminal yet.
- Fuzzing found eight defects in `oat::tui`, all fixed, each with a regression test in `tests/test_tui_*.cpp`: malformed UTF-8 reaching the terminal from a cell, rectangles wrapping past column 65535 in `intersect`, `split` and `draw_block`, an empty SGR that reset colours, an emoji modifier joining the cell before it, a too-long wide cluster leaving a stale column, and a cell size reported by the terminal large enough to trip an assert in the Sixel path. The detection replies, the encoders and the address checks came through with nothing found.
- What fuzzing did not find, a review did, six defects, all fixed with regression tests. The harnesses cover `oat::tui` and the socket address checks, call the API only as documented, run single-threaded and ran on Linux, and they report only what a check in them names. So they could not see: an over-long string or CSI whose end never came, after which the input parser skipped every later key (the parser stayed well behaved, and the one check that might have noticed asked `has_pending()`, which did not count that state; `flush` now gives up on such a sequence, and the harness now types a key after every run and expects it back); `Buffer::set` storing control characters from a cluster made by hand (the harness only passed clusters from `next_cluster`; it now makes its own); and, in the posix backend, `Semaphore::signal` touching the semaphore after a waiter could have destroyed it, long thread names left unset on macOS, `list_dir` turning a backslash in a file name into `/`, and `getpwuid` in `user_data_dir` on macOS. TSan reports the old semaphore code in its test on every run; the `getpwuid` change has a test that runs it from four threads, which could only fail under TSan on macOS, and CI has none.
- vcpkg enforces a feature's `"supports"` by itself: asking for `oat[posix]` on Windows stops with "oat[posix] is only supported on '!windows'". With `--allow-unsupported` the port's own check stops the build with "oat[posix] is unavailable on Windows; use oat[sdl3]". CI checks both.
- GitHub's Windows runners now carry Visual Studio 2026 (MSVC 19.52), which builds everything warning-free; the Windows preset names no Visual Studio version for that reason.
- Minimum compilers: GCC 14, Visual Studio 2022 17.8, and Clang 19 when Clang is used with libstdc++ (Clang 18 does not enable libstdc++'s `<expected>`). On GCC, `__has_trivial_destructor` is used where Clang and MSVC have `__is_trivially_destructible`.

## License

oat is under the BSD 3-Clause license; see [LICENSE](LICENSE).

SDL3 and SDL3_net are zlib-licensed and linked `PRIVATE`. The width table in `src/tui/width_table.cpp` is derived from the Unicode Character Database, under the Unicode License. EASTL (BSD 3-Clause) is fetched only for the benchmarks and is not part of oat.
