# Reference

What each header holds, the standard types oat is built on, the build options and the debugger visualizers. The rules every type and call site must follow are in [PRECONDITIONS.md](../PRECONDITIONS.md).

## Standard types under oat names

oat uses a few standard types. They are aliased in `oat/base.h`, and project code uses the oat names; the lint rejects any `std::`.

| oat | is | notes |
| --- | --- | --- |
| `Result<T>` | `std::expected<T, Error>` | `if (r)`, `*r`, `r.error()`. Return errors with `err(Error::NotFound)`. |
| `Expected<T, E>` | `std::expected<T, E>` | when the error is not an `oat::Error` |
| `Option<T>`, `none` | `std::optional<T>`, `std::nullopt` | |
| `Str` | `std::string_view` | not NUL-terminated |
| `Span<T>` | `std::span<T>` | |
| `Atomic<T>` | `std::atomic<T>` | |
| `oat::move`, `oat::forward` | `std::move`, `std::forward` | using-declarations, so compilers still treat them as built-ins |

`OAT_TRY(name, expr)` and `OAT_TRY_VOID(expr)` unwrap a `Result` or return its error. `OAT_DEFER(statement)` runs the statement when the enclosing scope ends.

## What is in it

**`base.h`** `u8`..`u64`, `i8`..`i64`, `f32`, `f64`, `usize`, `isize`; `OAT_ASSERT`, `OAT_ASSERT_MSG`, `OAT_UNREACHABLE`, `set_assert_handler`; `OAT_DEFER`; `is_relocatable<T>`; `Error`, `Result`; `min`, `max`, `clamp`, `swap`, `array_count`.

**`memory.h`** `Allocator` (a function pointer and a context), `heap()` with `heap_stats()`, `Arena` (chained blocks, marks, in-place growth of the last allocation, ASan poisoning), `ArenaScope`.

**`array.h`** `Array<T>`, `FixedArray<T, N>`, `RingBuffer<T>`, `BitSet`, `FixedBitSet<N>`.

**`map.h`** `Map<K, V>`, `Set<K>`: flat, linear probing, 75% load, backward-shift deletion. `KeyTraits<K>` is the customization point; the default hashes raw bytes, and `Str` keys hash their characters.

**`str.h`** `print`, `eprint`, `format_into` and `StrBuf::appendf`: `printf` directives where the argument gives the type, so `%s` takes a `Str`, a `StrBuf` or a `const char*` and `%d`, `%u` and `%x` take an integer of any width, checked against the format when it is compiled; `Fmt<Args...>` for a function that passes its arguments on, and `format` over a `FmtSink` for a format built at run time. `StrBuf` (always NUL-terminated), `trim`, `split_once`, `parse_int`, `parse_float`, `to_cstr`, `utf8_decode`, `utf8_encode`, `Sym` and `StrTable` (interning).

**`int128.h`** `u128`, `i128`: two 64-bit halves with every operator, the same layout on every compiler. They go through `__int128` where there is one and through the carry, multiply and divide intrinsics on MSVC; `%d`, `%u`, `%x` and `%b` print them.

**`uuid.h`** `Uuid`: one `u128` whose numeric order is the order of its bytes and text; `Uuid{0x0190a5c8, 0x7b1e, 0x7c3a, 0x9d2f, 0x4b6a8c0e1f23}`, `v4`, `v7`, `parse`, `text`, `from_bytes`, `to_bytes`, and `%s` prints it.

**`pool.h`** `Pool<T>` with generational `Handle<T>` (chunked, so addresses are stable), `IntrusiveList<T>` (elements derive from `ListNode<>`).

**`algo.h`** `sort` (introsort), `sort_stable`, `radix_sort`, `lower_bound`, `upper_bound`, `hash_bytes`, `hash_u64`, `hash_combine`, `Rng` (xoshiro256**).

**`os.h`** (both backends) `os::init`, `os::last_error_text`; `Thread`, `Mutex`, `MutexLock`, `CondVar`, `Semaphore`; `JobSystem`, `JobGroup`, `parallel_for`, `scratch_arena`; `read_entire_file`, `write_entire_file` (synced to disk, then renamed into place), `File`; `list_dir`, `path_info`, `create_dirs`, `remove`, `rename`, `exe_dir`, `user_data_dir`; `join`, `extension`, `stem`, `parent`, `normalize`; `now_ns`, `sleep_ns`, `wall_clock`, `to_calendar`; `random_bytes` and `OsRng` (the system's cryptographically secure generator, buffered) and `UuidGen` (version 7 ids, strictly increasing from one generator); `Library` with `load_copy`, and `FileChange` to poll for a rebuild that has stopped changing for 250 ms (the hot-reload recipe, including what to do when a load fails and the Windows PDB caveat, is at the top of `os/dylib.h`). The `sdl3` backend wraps SDL3 and guesses error codes from the path, because SDL reports text only; the `posix` backend uses `std::filesystem`, POSIX descriptors, pthreads and `dlopen`, and maps the real `errno`. `os::init()` routes SDL's allocations through `oat::heap()` on `sdl3` and does nothing on `posix`.

**`posix.h`** (posix backend only) `posix::listen_tcp` (a numeric address; empty listens on IPv6 and IPv4 at once; port 0 with `local_port`), `connect_tcp`, `accept` (the peer address as text), `read`, `write` (returns how much was written; nothing is queued), `set_nodelay`, `close`: non-blocking, close-on-exec sockets as plain `int` descriptors. `posix::Poller`: `watch`, `modify`, `unwatch`, one deadline in `os::now_ns()` time, and `wait`, over `poll(2)`, level-triggered, single-threaded. The poller only ever passes a descriptor to `poll`, so descriptors that belong to another library (libssh, for one) can share the loop; the pattern is at the top of `posix/poll.h`. oat's own writes never raise `SIGPIPE` (`MSG_NOSIGNAL` on Linux, `SO_NOSIGPIPE` on the sockets it creates on macOS), and oat never changes signal dispositions: a server that also writes through third-party descriptors should ignore `SIGPIPE` itself. oat implements no protocols: no HTTP, WebSocket or SSH.

**`tui.h`** Input is passed in as bytes, output goes to a `Sink`, and the time is an argument; only `Application` and `console` call the operating system.
- *Application* (`tui/app.h`): `Application` with `open` (raw mode, the alternate screen, detection; `AppOptions` has `mouse` and `tick_ns`), `wait`, `next`, `quit`, `close`, and `term`, `cols`, `rows`, `ready` to read. The program writes the loop itself. The terminal is restored by `close`, a failed assert, `exit` and a signal, and a program ended by a signal then exits with that signal. `console::open`, `close`, `size`, `wait`, `write`, `now_ns`, `env` (`tui/console.h`) are the layer under it: termios and a self-pipe on Linux and macOS, virtual terminal input read as UTF-16 records on Windows 10 1809 or later.
- *Drawing:* `Cell` (32 bytes: one grapheme cluster inline, width, colours, attributes), `Buffer` (`put`, `fill`, `set`), `Color` (default, indexed, RGB), `Style`; `codepoint_width`, `next_cluster`, `text_width` from a table generated from the Unicode Character Database by `tools/gen_width_table.py`.
- *Renderer:* `Terminal` with `begin_frame`, `end_frame` (diffs against what the terminal shows, wraps the frame in synchronized output, one sink call), `resize`, `invalidate`, `show_cursor`; `enter` and `leave` for the alternate screen, bracketed paste and mouse modes. RGB is sent as `38;2` or mapped to the 256-colour palette, by `Caps`.
- *Layout and widgets:* `Rect`, `split` with `Constraint::fixed/percent/min/fill`; `draw_block`, `draw_paragraph`, `draw_list`, `draw_table`, `draw_tabs`, `draw_gauge`, `draw_log`, `draw_sparkline` (blocks or braille), all free functions over plain structs.
- *Charts* (`tui/charts.h`), drawn from spans of `f32`: `draw_bar_chart` (vertical or horizontal, labels, values), `draw_chart` (line, dot and area series on braille, axes, legend), `draw_waveform`, `draw_spectrum` (bars with peak marks and a colour ramp), `draw_heatmap` (a waterfall, two values per cell), `draw_eye` (an eye diagram, coloured by how often a dot is crossed), `draw_histogram`, `draw_candles`; `plot_dot` and `plot_line` for anything else. Solid bar cells are drawn as reversed spaces, which leave no seam between rows in terminals that draw block glyphs short of the cell.
- *Input:* `Msg`, a trivially copyable tagged union (key, mouse, resize, tick, paste chunk, terminal reply, user event) to `switch` on; `Input` with `feed`, `next`, `flush`: UTF-8, control keys, CSI and SS3 keys with modifiers, SGR mouse, bracketed paste with a size cap, terminal replies, with fixed bounds on everything and no allocation.
- *Capabilities:* `Detect` sends its queries once (Kitty graphics, cell size, device attributes) and reads the replies from the same input stream, giving a `Caps` the caller can also fill in or override by hand.
- *Images:* `Terminal::add_image`, `place`, `move_placement`, `set_placement_image`, `remove_placement`; drawn through Kitty graphics, Sixel or half-block cells, and only placements that changed produce bytes. `scale_nearest` sizes pixel art to whole cells. The encoders (`kitty_upload`, `sixel_encode`, `halfblock`, ...) are public for callers that want the bytes alone.

`examples/tui_dashboard` uses all of it and `examples/sdr` the charts with `oat::math`.

**`math.h`** `Complex` is `std::complex<f32>`, the layout radio and DSP libraries exchange. `Fft` (a power-of-two size; `create` builds its tables, `forward` and `inverse` work in place, allocate nothing and may run on several threads), `Window` (Hann, Hamming, Blackman), `apply_window`, `spectrum` (real samples to n / 2 magnitudes), `spectrum_iq` (IQ samples to n magnitudes, 0 Hz in the middle), `decibels`, `to_levels`, `log_bands`, `peak_hold`. The kernels are written once over a vector type (`src/math/simd.h`) that is 4 floats of NEON or SSE2, 8 of AVX2, 16 of AVX-512, or plain C++. The two wide ones are each a small translation unit of their own, the only ones built with that instruction set on, and `Fft::create` picks by what the processor has: `simd_lanes()` returns which, and lowering `Fft::lanes` runs a narrower one.

**`net.h`** `net::resolve` (with a timeout), `TcpListener` (all addresses or one), `TcpStream` (`drain` before `close`, or queued data is dropped), `UdpSocket`, `wait_for_input`. Writes queue without limit, so backpressure is the caller's job (`pending_writes`). A received datagram's sender address must be released; `net::live_address_count()` shows a missing release in debug builds.

## Build options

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
| `OAT_BUILD_EXAMPLES` | top-level only | The sample consumer, and the terminal examples for the libraries that are built. |
| `OAT_BUILD_BENCH` | `OFF` | Benchmarks; downloads EASTL unless `OAT_BENCH_EASTL=OFF`. |
| `OAT_BUILD_FUZZ` | `OFF` | The libFuzzer harnesses in `tests/fuzz`; needs Clang. |
| `OAT_OPTIMIZE_IN_DEBUG` | `ON` | Build the oat libraries with `-O2` in Debug (GCC, Clang). |
| `OAT_SANITIZE` | empty | `address,undefined` or `thread`, for a top-level build. |
| `OAT_WERROR` | `OFF` | Warnings as errors for oat and its tests. |

`oat_use(<target> [tui] [math] [net] [os | sdl3 | posix] [LINT <dir>])` sets a target up to use oat: it links `oat::core` and the libraries named, precompiles their umbrella headers, turns off module scanning for the target, and with `LINT` runs the lint over `<dir>` on every build. `os`, and the target `oat::os`, is the OS backend when the build of oat has exactly one. `oat_enable_lint(<target> <dir>)` is the lint alone. The oat targets require C++23 of whatever links them.

`CMakePresets.json` has a preset per platform (`linux-gcc`, `linux-clang`, `macos`, `windows-msvc`) that builds everything the platform supports, with SDL3 found through `CMAKE_PREFIX_PATH`, and a `-vcpkg` variant of each that takes SDL3 from the `vcpkg.json` at the root through `$VCPKG_ROOT`. CLion and Visual Studio pick them up as they are.

The exception and RTTI flags are `PUBLIC`, so everything that links oat builds the same way. On MSVC, remove `/EHsc` from `CMAKE_CXX_FLAGS` in your top-level project (oat does this itself when it is the top-level project).

## Debugger visualizers

In `debug/`, covering `Array`, `FixedArray`, `RingBuffer`, `Map`, `Set`, `StrBuf`, `Pool` and `Handle`. `oat_visualizer_demo` has one of each to try them on.

| Debugger | File | Load with |
| --- | --- | --- |
| LLDB | `oat_lldb.py` | `command script import path/to/oat_lldb.py` |
| GDB | `oat_gdb.py` | `source path/to/oat_gdb.py` |
| Visual Studio | `oat.natvis` | add the file to the project |

[Back to the README](../README.md)
