# oat

A fast-compiling, game-ready replacement for the parts of the C++ standard library a game uses.

- **`oat`** (core, no dependencies): containers, memory, strings, algorithms, errors.
- **An OS backend**: threads, jobs, files, paths, time, library loading, behind one header, `<oat/os.h>`. A program links exactly one:
  - **`oat_os`** (the `sdl3` backend, over SDL3), for games, on Linux, macOS and Windows.
  - **`oat_posix`** (the `posix` backend, no dependencies), for headless servers on Linux and macOS. It adds non-blocking TCP sockets and a `poll` loop in `<oat/posix.h>`.
- **`oat_tui`** (needs only the core): a terminal UI that does no I/O. Cells, a diffing renderer, layout, widgets, an input parser, terminal capability detection, and images through Kitty graphics, Sixel or half blocks.
- **`oat_net`** (over SDL3_net, with the `sdl3` backend): TCP and UDP sockets, address resolution.

Each is a static library made of one umbrella header and one unity `.cpp`. Templates are thin typed wrappers; growth, rehashing and formatting live in non-template code that compiles once and is optimized even in your debug build. No SDL or system header is ever included from an oat header, and the OS headers read the same for both backends, so code above `<oat/os.h>` compiles unchanged against either.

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

For vcpkg there is an overlay port in `packaging/vcpkg/ports/oat`, made to be copied into another repository. Its features are `sdl3`, `posix` (not on Windows) and `tui`; with none, it installs the core alone.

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
| `OAT_BUILD_NET` | `OFF` | Build `oat_net`. Needs SDL3_net and `OAT_BUILD_OS`. |
| `OAT_INSTALL` | top-level only | Install rules and the CMake package. |
| `OAT_BUILD_TESTS` | top-level only | Tests, compile-fail tests, lint tests. |
| `OAT_BUILD_EXAMPLES` | top-level only | The sample consumer. |
| `OAT_BUILD_BENCH` | `OFF` | Benchmarks; downloads EASTL unless `OAT_BENCH_EASTL=OFF`. |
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
- *Input:* `Msg`, a trivially copyable tagged union (key, mouse, resize, tick, paste chunk, terminal reply, user event) to `switch` on; `Input` with `feed`, `next`, `flush`: UTF-8, control keys, CSI and SS3 keys with modifiers, SGR mouse, bracketed paste with a size cap, terminal replies, with fixed bounds on everything and no allocation.
- *Capabilities:* `Detect` asks the terminal once (Kitty graphics, cell size, device attributes) and reads the answers from the same input stream, giving a `Caps` the caller can also fill in or override by hand.
- *Images:* `Terminal::add_image`, `place`, `move_placement`, `set_placement_image`, `remove_placement`; drawn through Kitty graphics, Sixel or half-block cells, and only placements that changed produce bytes. `scale_nearest` sizes pixel art to whole cells. The encoders (`kitty_upload`, `sixel_encode`, `halfblock`, ...) are public for callers that want the bytes alone.

`examples/tui_dashboard` runs all of it on a real terminal, with the console code (raw mode, resize, Windows console) in the example.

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

## Tests

```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DOAT_BUILD_NET=ON
cmake --build build && ctest --test-dir build
```

- `oat_tests`, `oat_os_tests`, `oat_posix_tests`, `oat_posix_net_tests`, `oat_tui_tests`, `oat_net_tests`: one `test_*.cpp` per module on a 50-line runner (`tests/test.h`). Containers are checked against a brute-force model under random operations.
- The OS tests are the specification for a backend: `oat_os_tests` and `oat_posix_tests` are the same `test_os_*.cpp` sources linked against each. They run in a temporary directory next to the executable. `oat_posix_net_tests` uses loopback with port 0 and `socketpair`; `oat_net` tests use loopback ports 47631-47639.
- `oat_tui_tests` compares emitted bytes with golden strings (renderer, encoders, placements under each graphics protocol), feeds the input corpus whole and split at every byte, scripts terminal replies for detection, and runs 100,000 random buffers through the parser.
- **Packaging**: `tests/vcpkg_consumer` is a separate project that finds oat with `find_package`, through the vcpkg overlay port or a plain install, and calls into each library.
- **Compile-fail tests** (`tests/compile_fail`): every static-assert and compiler-flag rule has a file that must not compile, checked at configure time with `try_compile`.
- **Lint tests**: the lint must accept one directory and reject six.
- Sanitizers: `-DOAT_SANITIZE=address,undefined` or `-DOAT_SANITIZE=thread`.

## Debugger visualizers

In `debug/`, covering `Array`, `FixedArray`, `RingBuffer`, `Map`, `Set`, `StrBuf`, `Pool` and `Handle`. `oat_visualizer_demo` has one of each to try them on.

| Debugger | File | Load with |
| --- | --- | --- |
| LLDB | `oat_lldb.py` | `command script import path/to/oat_lldb.py` |
| GDB | `oat_gdb.py` | `source path/to/oat_gdb.py` |
| Visual Studio | `oat.natvis` | add the file to the project |

## Status

What has been run, and where. Linux and Windows results are from CI (`.github/workflows/ci.yml`); macOS was also run locally.

| | macOS (Apple Clang) | Linux (GCC 14, Clang 19) | Windows (MSVC) |
| --- | --- | --- | --- |
| Build warning-free (`-Werror` / `/WX`), all three libraries | yes | yes | yes |
| All tests, Debug; core tests also in Release | yes | yes | yes |
| ASan and UBSan | yes (local) | yes | n/a |
| TSan (threads, jobs) | yes (local) | yes | n/a |
| Lint on oat and the sample consumer | yes | yes | yes |
| Benchmarks against std and EASTL | yes | yes | yes |
| Compile-time gate, baseline recorded | | yes (Clang 19) | |
| LLDB visualizers | yes (local) | | |
| GDB visualizers, natvis | | written, not yet run | written, not yet run |

The benchmark tables above are from one Apple Silicon machine. The benchmarks CI job prints the same tables for each platform in its run summary; on hosted runners the map and debug-build results hold on all four compilers, and plain `push` at `-O2` is level with or ahead of `std` on Linux and MSVC.

Things verified against the plan's open questions:

- Every SDL3 and SDL3_net function oat calls was checked against the installed headers (SDL 3.4, SDL_net 3.2).
- `SDL_RenamePath` is documented to replace an existing file, and the Windows tests that overwrite one pass. `write_entire_file` calls `SDL_FlushIO` before the rename, which SDL implements as `fdatasync`, `F_FULLFSYNC` on Apple systems and `FlushFileBuffers` on Windows (read from SDL's source; `SDL_CloseIO` alone does not sync). So a power cut leaves the old file or the new one, never an empty one. Whether the rename itself is durable at that instant is up to the file system.
- SDL's file, time, thread and library functions work without `SDL_Init`; the tests never call it. `os::init()` only installs the allocator.
- On Windows, paths over 260 characters fail unless long paths are enabled (found by CI), and a load of a file that is not a library can open a system dialog unless the application calls `SetErrorMode` (see `os/dylib.h`).
- SDL3_net rejects empty datagrams; `UdpSocket::send` returns `InvalidArgument` for one, and for anything over the 65,507-byte UDP payload limit.
- Error codes from `oat_os` are a best guess, because SDL only reports text: see the note at the top of `os/fs.h`.
- SDL3_net has no call to read back the port chosen for port 0.
- `hash_bytes` is wyhash (final version 4.3, public domain under The Unlicense), transcribed without changes and checked against the reference code on 120,000 random inputs plus fixed vectors in the tests. `hash_u64` is the splitmix64 finalizer. Nothing was ported from EASTL.
- Minimum compilers: GCC 14, Visual Studio 2022 17.8, and Clang 19 when Clang is used with libstdc++ (Clang 18 does not enable libstdc++'s `<expected>`). On GCC, `__has_trivial_destructor` is used where Clang and MSVC have `__is_trivially_destructible`.

## License

oat is under the BSD 3-Clause license; see [LICENSE](LICENSE).

SDL3 and SDL3_net are zlib-licensed and linked `PRIVATE`. EASTL (BSD 3-Clause) is fetched only for the benchmarks and is not part of oat.
