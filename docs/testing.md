# Tests and status

How oat is tested, what has been run on which platform, and what has not.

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
| Compile-time gate | | job runs (Clang 19); see the note under this table | |
| LLDB visualizers | yes (local) | | |
| GDB visualizers, natvis | | written, not yet run | written, not yet run |

The compile-time gate compares against a baseline that CI records on the default branch. The posix, tui and packaging work changed no core header and no probe file, so the measured ratio is the same as before it.

The benchmark tables in [benchmarks.md](benchmarks.md) are from one Apple Silicon machine. The benchmarks CI job prints the same tables for each platform in its run summary; on hosted runners the map and debug-build results hold on all four compilers, and plain `push` at `-O2` is level with or ahead of `std` on Linux and MSVC.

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

[Back to the README](../README.md)
