# CMake options and functions

The options that decide what a build of oat contains, and the functions that set a target up to use it.

The guide chapter [Three ways to add oat to a build](../guide/7-shipping/01-integration.md) shows them in use.

## Options

Set an option before `FetchContent_MakeAvailable(oat)` or `add_subdirectory`, or with `-D` on the `cmake` command line.

### Libraries

| Option | Default | Effect |
| --- | --- | --- |
| `OAT_BUILD_OS` | `ON` | Builds `oat_os`, the `sdl3` backend of the operating system layer. It needs SDL3, found with `find_package(SDL3 CONFIG)`. |
| `OAT_BUILD_POSIX` | `OFF` | Builds `oat_posix`, the `posix` backend, for Linux and macOS. Configuring stops with an error on Windows. |
| `OAT_BUILD_TUI` | `OFF` | Builds `oat_tui`. |
| `OAT_BUILD_MATH` | `OFF` | Builds `oat_math`. |
| `OAT_BUILD_NET` | `OFF` | Builds `oat_net`. It needs SDL3_net and `OAT_BUILD_OS`. |
| `OAT_SIMD` | `ON` | `oat_math` uses NEON on arm64. On x86-64 it uses SSE2, AVX2 or AVX-512, whichever the processor that runs the program has. `OFF` builds only the plain C++ kernels. |

### How oat is compiled

| Option | Default | Effect |
| --- | --- | --- |
| `OAT_OPTIMIZE_IN_DEBUG` | `ON` | Compiles the oat libraries with `-O2` in a Debug build. GCC and Clang only. |
| `OAT_WERROR` | `OFF` | Treats warnings in oat and its tests as errors. |
| `OAT_SANITIZE` | empty | Sanitizers for a build in which oat is the top-level project: `address,undefined` or `thread`. |

### Parts for working on oat itself

"Top level" in this table means `ON` when oat is the project being built and `OFF` when another project includes it.

| Option | Default | Effect |
| --- | --- | --- |
| `OAT_INSTALL` | Top level | Generates the install rules and the CMake package. |
| `OAT_BUILD_TESTS` | Top level | Builds the tests, the tests that must fail to compile and the lint tests. |
| `OAT_BUILD_EXAMPLES` | Top level | Builds the examples for the libraries that are built. |
| `OAT_BUILD_BENCH` | `OFF` | Builds the benchmarks. It downloads EASTL unless `OAT_BENCH_EASTL` is `OFF`. |
| `OAT_BUILD_FUZZ` | `OFF` | Builds the libFuzzer harnesses in `tests/fuzz`. It needs Clang. |

## Targets

| Target | Library | Built when |
| --- | --- | --- |
| `oat::core` | The containers, strings, memory and algorithms. | Always. |
| `oat::sdl3` | The operating system layer on SDL3. | `OAT_BUILD_OS` |
| `oat::posix` | The operating system layer on POSIX, with sockets and the poller. | `OAT_BUILD_POSIX` |
| `oat::os` | An alias for the backend, when the build has exactly one. | One of the two above. |
| `oat::tui` | The terminal UI. | `OAT_BUILD_TUI` |
| `oat::math` | Signal processing. | `OAT_BUILD_MATH` |
| `oat::net` | TCP and UDP on SDL3_net. | `OAT_BUILD_NET` |

Every target requires C++23 of whatever links it. The flags that turn off exceptions and RTTI are `PUBLIC`, so everything that links oat is compiled the same way. With MSVC, remove `/EHsc` from `CMAKE_CXX_FLAGS` in your top-level project.

## oat_use

```cmake
oat_use(<target> [tui] [math] [net] [os | sdl3 | posix] [LINT <dir>])
```

Sets `<target>` up to use oat.

| Argument | Effect |
| --- | --- |
| `<target>` | Links `oat::core`, precompiles `<oat/oat.h>` and turns off module scanning for the target. |
| `tui`, `math`, `net` | Links that library and precompiles its umbrella header. |
| `os` | Links `oat::os` and precompiles `<oat/os.h>`. It is an error if the build of oat has both backends. |
| `sdl3`, `posix` | Links that backend and precompiles `<oat/os.h>`. `posix` also precompiles `<oat/posix.h>`. |
| `LINT <dir>` | Runs the lint over the sources in `<dir>` on every build. A relative `<dir>` is taken from the current source directory. |

Naming a library that the build of oat does not have stops the configure step with an error.

## oat_enable_lint

```cmake
oat_enable_lint(<target> <dir>)
```

Runs the lint over the sources in `<dir>` each time `<target>` is built, and does nothing else.

## Presets

`CMakePresets.json` in the repository has one preset for each platform: `linux-gcc`, `linux-clang`, `macos` and `windows-msvc`. Each builds everything that the platform supports and finds SDL3 through `CMAKE_PREFIX_PATH`. Each also has a variant whose name ends in `-vcpkg`, which takes SDL3 from the `vcpkg.json` at the root of the repository through `$VCPKG_ROOT`.
