# Tests and status

How oat is tested and what has been run on each platform.

## Tests

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DOAT_BUILD_NET=ON
cmake --build build && ctest --test-dir build
```

- `oat_tests`, `oat_os_tests`, `oat_posix_tests`, `oat_posix_net_tests`, `oat_tui_tests`, `oat_math_tests`, `oat_net_tests`: one `test_*.cpp` per module on a 50-line runner (`tests/test.h`). Containers are checked against a brute-force model under random operations.
- The OS tests are the specification for a backend: `oat_os_tests` and `oat_posix_tests` are the same `test_os_*.cpp` sources linked against each. They run in a temporary directory next to the executable. `oat_posix_net_tests` holds the tests for what only the posix backend has (`test_posix_*.cpp`): the sockets and the poller, on loopback with port 0 and `socketpair`, and the backend's own behaviour around threads and file names; `oat_net` tests use loopback ports 47631-47639.
- `oat_tui_tests` compares emitted bytes with golden strings (renderer, encoders, placements under each graphics protocol), feeds the input corpus whole and split at every byte, scripts terminal replies for detection, and runs 100,000 random buffers through the parser.
- `oat_math_tests` checks the transform against its definition computed in `f64`, for sizes that take every path through the kernels; runs every width of kernel the build and the processor have against the plain ones, which must agree to within rounding; and in Release builds times the widest against the plain ones on 65,536 values, which it must beat.
- **Packaging**: `tests/vcpkg_consumer` is a separate project that finds oat with `find_package`, through the vcpkg overlay port or a plain install, and calls into each library.
- **Compile-fail tests** (`tests/compile_fail`): every static-assert and compiler-flag rule has a file that must not compile, checked at configure time with `try_compile`.
- **Lint tests**: the lint must accept `tests/lint_cases/good` and reject every other directory in `tests/lint_cases`.
- Sanitizers: `-DOAT_SANITIZE=address,undefined` or `-DOAT_SANITIZE=thread`.
- **Fuzzing** (`tests/fuzz`, `-DOAT_BUILD_FUZZ=ON`, Clang): libFuzzer harnesses for the code that reads bytes from outside the process: the input parser, detection, text measuring and wrapping, the renderer and widgets, placements, the image encoders, and the socket address checks. Each checks properties as well as crashes: the parser's output does not depend on how the bytes were split, emitted Sixel and Kitty streams decode back to the pixels, and a model terminal fed the renderer's bytes shows what the buffer holds. `tests/fuzz/README.md` says how to run them.

## Status

Results are from CI (`.github/workflows/ci.yml`) unless marked local.

| | macOS (Apple Clang) | Linux (GCC 14, Clang 19) | Windows (MSVC) |
| --- | --- | --- | --- |
| Build warning-free (`-Werror` / `/WX`): core, `sdl3`, `tui`, `math`, `net`, the examples | yes | yes | yes |
| Build warning-free: `posix` | yes | yes | refused, by design |
| All tests, Debug; core, tui and math tests also in Release | yes | yes | yes |
| `oat_math` on its plain C++ kernels (`OAT_SIMD=OFF`), Release | yes | yes | yes |
| `oat_math` AVX2 and AVX-512 kernels, run on a processor that has them | n/a | yes | builds |
| The OS tests against both backends | yes | yes | `sdl3` only |
| Sockets, poll loop and posix-only behaviour (`oat_posix_net_tests`) | yes | yes | n/a |
| `posix` with no SDL3 on the machine | yes | yes | n/a |
| ASan and UBSan, every test executable | yes (local) | yes | n/a |
| TSan (threads, jobs, both backends; sockets) | yes (local) | yes | n/a |
| Fuzzing, every harness under ASan and UBSan | | yes | |
| Lint on oat and the sample consumer | yes | yes | yes |
| CMake package: install, then `find_package` from another project | yes | yes | yes |
| vcpkg overlay port: `tests/vcpkg_consumer`, binary caching off | yes (`posix`, `tui`, `math`) | yes (`posix`, `tui`, `math`) | yes (`sdl3`, `tui`, `math`) |
| The port building the tag it pins | yes (local) | yes (local) | |
| `oat[posix]` and `OAT_BUILD_POSIX` refused with a clear message | n/a | n/a | yes |
| `CMakePresets.json` | `macos` | `linux-gcc`, `linux-clang` | `windows-msvc`, `windows-msvc-vcpkg` |
| `examples/tui_dashboard` and `examples/sdr` build | yes | yes | yes |
| `tui::Application` on a pseudo-terminal: both examples draw, quit on a key and give the terminal back, also on `SIGTERM` | yes | yes | n/a |
| `examples/tui_dashboard` driven through a pseudo-terminal (scripted Kitty, Sixel, plain and silent terminals) | | yes (local) | |
| Benchmarks against std and EASTL | yes | yes | yes |
| Compile-time gate | | yes (Clang 19) | |
| LLDB visualizers | yes (local) | | |
| GDB visualizers, natvis | | not run | not run |

[Back to the README](../README.md)
