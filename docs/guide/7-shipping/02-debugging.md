# Debugging: asserts, leaks, sanitizers and visualizers

Read an assert, find a leak, catch a stale pointer with AddressSanitizer, and see inside a container in a debugger.

Which of oat's checks run depends on the build type. This chapter covers asserts, leak counts, sanitizers and debugger visualizers, in the order you will reach for them. It assumes you know what an arena is ([Arenas and lifetimes](../2-thinking/02-arenas.md)) and what a Debug build is ([What `oat_use` set up](../1-start/04-how-the-build-works.md)).

## Which build has the checks

| Build | Asserts and heap statistics |
| --- | --- |
| `-DCMAKE_BUILD_TYPE=Debug`, or no build type at all | On: `OAT_DEBUG` is 1. |
| `Release`, `RelWithDebInfo`, `MinSizeRel` | Off: these define `NDEBUG`, and `OAT_DEBUG` follows it. |

Do your daily work with `-DCMAKE_BUILD_TYPE=Debug`. With GCC and Clang, oat's own libraries are compiled with `-O2` there, so the work inside oat runs at full speed, and the program carries what a debugger needs. With no build type the checks are on too, but nothing is optimized and there is no debugger information. To hand testers an optimized build that still has the checks, put `add_compile_definitions(OAT_DEBUG=1)` in your `CMakeLists.txt` before oat is added, so that oat and your program both see it.

## Reading an assert

This program sums three scores and then reads a fourth that is not there:

```cmake file=shipping-scores/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(scores LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(scores src/main.cpp)
oat_use(scores LINT src)
target_precompile_headers(scores PRIVATE <stdio.h>)
```

```cpp file=shipping-scores/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();
  Array<u32> scores;
  OAT_DEFER(scores.free(h));
  scores.push(40, h);
  scores.push(55, h);
  scores.push(70, h);

  print("total: %u\n", scores[0] + scores[1] + scores[2]);
  print("fourth: %u\n", scores[3]);
  return 0;
}
```

```console
$ ./build/scores
total: 165
/home/you/scores/build/_deps/oat-src/include/oat/array.h:133: oat assert failed: i < len
Aborted
```

The assert line has three parts: a file and line, the words `oat assert failed`, and the condition that was false. The condition is the useful part: `i < len` says an index was not below the length. The file and line are where the check is written, inside oat's `operator[]`, not where your mistake is.

To find your line, run the program in a debugger and ask for the call stack when it stops. Configure with `-DCMAKE_BUILD_TYPE=Debug` first, so that the program carries the line numbers a debugger needs. With GDB that is one command (with LLDB, run `lldb ./build/scores`, then `run` and `bt`). The output is shortened here to the three frames that matter:

```console
$ gdb -q -batch -ex run -ex bt ./build/scores
...
Program received signal SIGABRT, Aborted.
...
#5  oat::assert_fail (expr=..., file=..., line=...) at .../core/base.cpp:24
#6  oat::Array<unsigned int>::operator[] (this=..., i=3) at .../array.h:133
#7  main () at /home/you/scores/src/main.cpp:12
```

Read upwards from the bottom: `main.cpp:12` called `operator[]` with `i=3`. That is the bug.

There are two kinds of check. `OAT_ASSERT` guards mistakes in your code, such as an index past the end, `pop` on an empty array, or an arena used from the wrong thread, and exists only when `OAT_DEBUG` is 1. `OAT_CHECK` is always on and guards what no test can rule out: running out of memory, a size past 32 bits, a full `FixedArray`. In a Release build `scores[3]` is not checked at all. It reads whatever is next in memory and the program carries on with a wrong number.

## Your own assert handler

A game wants the message in a log file, not on a terminal nobody is looking at. `set_assert_handler` replaces the function that reports a failed assert. Add a handler above `main` and install it first thing:

```cpp file=shipping-scores/src/main.cpp
using namespace oat;

static void report(const char* expr, const char* file, int line) {
  eprint("scores stopped: %s\n", expr);
  FILE* log = fopen("crash.txt", "w");
  if (!log) return;
  fprintf(log, "%s:%d: %s\n", file, line, expr);
  fclose(log);
}

int main() {
  set_assert_handler(report);

  Allocator h = heap();
  Array<u32> scores;
  OAT_DEFER(scores.free(h));
  scores.push(40, h);
  scores.push(55, h);
  scores.push(70, h);

  print("total: %u\n", scores[0] + scores[1] + scores[2]);
  print("fourth: %u\n", scores[3]);
  return 0;
}
```

```console run=shipping-scores exit=-6
$ ./build/scores
total: 165
scores stopped: i < len
```

The process still ends: when the handler returns, oat calls `abort`. A handler reports; it does not recover. The handler is also called when memory runs out, so it must not count on getting any: this one gives up quietly if `fopen` fails.

## Finding a leak

[Allocators](../2-thinking/01-allocators.md) showed `heap_stats()`: the number of blocks the heap has handed out and not had back. Print it at the end of `main`: anything above 0 is a leak. This program frees its array and still leaks:

```cmake file=shipping-leak/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(leak LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(leak src/main.cpp)
oat_use(leak LINT src)
```

```cpp file=shipping-leak/src/main.cpp
using namespace oat;

static StrBuf greeting(const char* name, Allocator& a) {
  StrBuf text;
  text.appendf(a, "hello, %s", name);
  return text;
}

static void greet_everyone(Allocator& h) {
  Array<StrBuf> lines;
  OAT_DEFER(lines.free(h));
  lines.push(greeting("ada", h), h);
  lines.push(greeting("grace", h), h);
  for (StrBuf& line : lines) print("%s\n", line);
}

int main() {
  Allocator h = heap();
  greet_everyone(h);

  HeapStats stats = heap_stats();
  print("still allocated: %u blocks, %u bytes\n", stats.live_count,
        stats.live_bytes);
  return 0;
}
```

```console run=shipping-leak
$ ./build/leak
hello, ada
hello, grace
still allocated: 2 blocks, 24 bytes
```

The two blocks, of 11 and 13 bytes, are the two strings. `lines.free(h)` gave back the array's own block, and containers never run anything for their elements, so each `StrBuf` inside kept its text. Free the elements first:

```cpp file=shipping-leak/src/main.cpp
using namespace oat;

static StrBuf greeting(const char* name, Allocator& a) {
  StrBuf text;
  text.appendf(a, "hello, %s", name);
  return text;
}

static void greet_everyone(Allocator& h) {
  Array<StrBuf> lines;
  OAT_DEFER(lines.free(h));
  lines.push(greeting("ada", h), h);
  lines.push(greeting("grace", h), h);
  for (StrBuf& line : lines) print("%s\n", line);
  for (StrBuf& line : lines) line.free(h);
}

int main() {
  Allocator h = heap();
  greet_everyone(h);

  HeapStats stats = heap_stats();
  print("still allocated: %u blocks, %u bytes\n", stats.live_count,
        stats.live_bytes);
  return 0;
}
```

```console run=shipping-leak
$ ./build/leak
hello, ada
hello, grace
still allocated: 0 blocks, 0 bytes
```

In a large program the count tells you that something leaks, not what leaks. Narrow it down by reading `heap_stats().live_count` before and after one part of the program, such as loading a level and unloading it again: the part that does not return to its starting count holds the leak. For the exact line, use AddressSanitizer, covered next: on Linux it prints where every leaked block was allocated.

> [!TIP]
> Memory taken from an arena cannot leak one block at a time, and `heap_stats()` sees an arena as the few large blocks it took from the heap. Had `greet_everyone` built its array and its strings from an arena, it would need neither the loop of frees nor `lines.free(h)`.

## Sanitizers

A sanitizer is a compiler option that adds checks to every memory access. AddressSanitizer (ASan) finds reads and writes of memory you no longer own, which is the bug that oat's rule "keep an index, not a pointer" is about. Here is that bug:

```cmake file=shipping-stale/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(stale LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(stale src/main.cpp)
oat_use(stale LINT src)
```

```cpp file=shipping-stale/src/main.cpp
using namespace oat;

struct Reading {
  f32 celsius;
  u32 sensor;
};

int main() {
  Allocator h = heap();
  Arena frame = Arena::create(h);
  OAT_DEFER(frame.destroy());
  Allocator temp = frame.allocator();

  Array<Reading> readings;
  readings.push(Reading{21.5f, 1}, temp);
  Reading* first = &readings[0];
  print("before reset: %.1f\n", first->celsius);

  frame.reset(); // everything from `temp` is gone
  print("after reset:  %.1f\n", first->celsius);
  return 0;
}
```

```console run=shipping-stale
$ ./build/stale
before reset: 21.5
after reset:  21.5
```

The right number is printed only because the bytes have not been reused yet: after `reset` the arena will hand those bytes to the next thing that asks, and `first` will then read someone else's data. Nothing crashes, because the memory still belongs to the program.

![An arena block holding one reading, with a pointer to it. After reset the bytes are marked as poisoned while the pointer still points there. Reading through the pointer stops the program with a use-after-poison report.](../../images/guide/shipping-arena-poison.svg "oat tells AddressSanitizer which arena bytes are not in use, so a read through a stale pointer stops the program.")

Turn ASan on for the whole build by adding two lines before oat is added:

```cmake file=shipping-stale/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(stale LANGUAGES CXX)

add_compile_options(-fsanitize=address -fno-omit-frame-pointer -g)
add_link_options(-fsanitize=address)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(stale src/main.cpp)
oat_use(stale LINT src)
```

```console run=shipping-stale exit=1
$ ./build/stale
before reset: 21.5
...
```

The second line, `after reset`, never prints. In its place is a long report, and these are the lines that matter:

```console
==14529==ERROR: AddressSanitizer: use-after-poison on address ...
READ of size 4 at 0x531000014810 thread T0
    #0 0x55a5ea09fa84 in void oat::print<float>(...) .../include/oat/str.h
    #1 0x55a5ea09f8c0 in main /home/you/stale/src/main.cpp:20
...
SUMMARY: AddressSanitizer: use-after-poison .../include/oat/str.h in void oat::print<float>(...)
```

The read is inside `print`, and the frame under it, `main.cpp:20`, is the second `print` in the program. "Poison" is ASan's word for bytes a program has declared off limits: when oat is compiled with ASan, it poisons arena memory on `reset`, and when a container in an arena grows and leaves its old storage behind.

> [!IMPORTANT]
> The `add_compile_options` and `add_link_options` lines must come before oat is added, so that oat is compiled with them too. With ASan on your program alone, this bug is not reported: the run above prints `21.5` twice. oat's own `OAT_SANITIZE` option does the same job only when oat is the top-level project.

In your own project, wrap the `add_compile_options` and `add_link_options` lines in `if(SANITIZE)` with `-fsanitize=${SANITIZE}` and keep a second build folder configured with `-DSANITIZE=address`; a sanitized program runs slower and uses more memory. The value of `SANITIZE` then picks one of three sanitizer builds:

| Configure with | Finds |
| --- | --- |
| `-DSANITIZE=address` | Stale pointers into arenas (`use-after-poison`) and into the heap (`heap-use-after-free`), writes past the end of a block, and, on Linux, every leaked block with the call stack that allocated it. |
| `-DSANITIZE=address,undefined` | The same, plus undefined arithmetic such as signed overflow. |
| `-DSANITIZE=thread` | Data races between threads. It cannot be combined with `address`. |

A race is two threads using the same memory at once, at least one of them writing. This report is from a program whose two threads add to one global counter with no lock. ThreadSanitizer names each thread as `os::Thread::start` was told to, and ends with the line to look at:

```console
WARNING: ThreadSanitizer: data race (pid=4331)
  Read of size 4 at 0x55a03305c04c by thread T2:
    #0 count_hits /home/you/race/src/main.cpp:6
...
  Thread T2 'count-b' (tid=4335, running) created by main thread at:
...
SUMMARY: ThreadSanitizer: data race /home/you/race/src/main.cpp:6 in count_hits
```

The `-fsanitize` options are GCC and Clang options. [Tests and status](../../testing.md) lists where oat's own tests are run under them.

## Seeing inside containers

Build the fixed `leak` program with `-DCMAKE_BUILD_TYPE=Debug`, so that it has debugger information. Stop it in a debugger on the line that frees the strings, print `lines`, and you get the three fields of the struct:

```console
$ gdb -q ./build/leak
(gdb) break main.cpp:15
(gdb) run
(gdb) print lines
$1 = {data = 0x55555556f2d0, len = 2, cap = 8}
```

The folder [`debug/`](../../../debug) in oat holds scripts that make a debugger print the elements. Load the one for your debugger and print again:

```console
(gdb) source build/_deps/oat-src/debug/oat_gdb.py
(gdb) print lines
$2 = len=2 cap=8 = {"hello, ada", "hello, grace"}
```

![Two debugger sessions. Without the visualizers an Array prints as a pointer, a length and a capacity, and a Map as two pointers; with them the same variables print their elements.](../../images/guide/shipping-visualizers.svg "Three variables of the visualizer demo in GDB, before and after loading the script.")

The scripts cover `Array`, `FixedArray`, `RingBuffer`, `Map`, `Set`, `StrBuf`, `Pool` and `Handle`. A `Pool` shows its live slots by index and a null `Handle` prints as `null`.

| File | Debugger | Load it with |
| --- | --- | --- |
| `oat_gdb.py` | GDB | `source path/to/oat_gdb.py`, typed or as a line in `~/.gdbinit` |
| `oat_lldb.py` | LLDB | `command script import path/to/oat_lldb.py`, typed or as a line in `~/.lldbinit` |
| `oat.natvis` | Visual Studio | Add the file to the project |

Build oat itself with its tests and you also get `oat_visualizer_demo`, a program with one of each container and a marked line to break on. [Tests and status](../../testing.md) lists which of the three files have been tried, and where.

## In short

| Tool | What it tells you |
| --- | --- |
| `file:line: oat assert failed: i < len` | The condition is the clue; the line is inside oat. Get your line from the debugger's call stack. |
| `OAT_ASSERT` / `OAT_CHECK` | Debug builds only / always on. |
| `set_assert_handler(fn)` | Your own report. The process aborts when `fn` returns. |
| `heap_stats().live_count` | Blocks not yet freed. Zero at exit means no heap leaks. Debug builds only. |
| Free the elements, then the container | An `Array<StrBuf>` does not free its strings. |
| `-fsanitize=address` before oat is added | Catches stale pointers, including into reset arenas. |
| `-fsanitize=thread` | Catches data races. A separate build. |
| `debug/oat_gdb.py`, `oat_lldb.py`, `oat.natvis` | Make a debugger show a container's elements. |

---

Next: [Windows, macOS and Linux](03-platforms.md)
