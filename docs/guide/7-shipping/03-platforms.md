# Windows, macOS and Linux

What changes between the three systems: the compiler, the OS backend, where files go, and the traps each one has.

oat's containers, strings and terminal UI are the same code on all three systems. The differences are at the edges: which compiler is new enough, which backend can be built, and a handful of habits each system forces on you. Everything below is taken from what oat's CI builds and from its header comments; where something has not been run, this chapter says so.

![A grid of oat's six libraries against Linux, macOS and Windows. Core, the terminal UI and signal math are available on all three; the posix backend on Linux and macOS only; the sdl3 backend and networking on all three with SDL3 installed.](../../images/guide/shipping-platforms.svg "Green builds with nothing else installed; amber needs SDL3, and SDL3_net for `oat::net`. The posix backend is the one library a system refuses.")

## What you need on each

The figure has the libraries and the compilers. Three more things differ:

| | Linux | macOS | Windows |
| --- | --- | --- | --- |
| OS backend with nothing to install | `posix` | `posix` | none |
| Sanitizers | run in oat's CI | run by hand | not run |
| Debugger visualizers | GDB and LLDB | LLDB | Visual Studio (`oat.natvis`, not yet tried) |

CMake 3.29 or newer is needed everywhere.

## Linux

**The distribution's compiler may be too old.** Ubuntu 24.04 ships GCC 13, Clang 18 and CMake 3.28, and oat wants newer versions of all three. The compilers are one package away (`g++-14`, `clang-19`), and you then name the one to use when you configure: `cmake -S . -B build -DCMAKE_CXX_COMPILER=g++-14`. [Install the tools](../1-start/02-tools.md) covers CMake.

**The posix backend has no dependencies.** `set(OAT_BUILD_POSIX ON)` gives you files, threads, jobs and sockets with nothing to install, which is what a server or a command-line tool wants. The `sdl3` backend works as well, for a game that needs SDL3 anyway.

**Per-user files** from `os::user_data_dir("org", "app", a)` go to `$XDG_DATA_HOME/org/app/`, which is `~/.local/share/org/app/` unless the user set the variable.

Linux is also where the debugging tools of [the last chapter](02-debugging.md) are at their best: oat's CI runs every test under AddressSanitizer there, and the tests that use threads under ThreadSanitizer.

## macOS

**Apple Clang 21 is the floor.** Both backends are available, and everything said about `posix` on Linux holds here.

**Bundles move `exe_dir()`.** Inside a `.app` bundle the `sdl3` backend returns the bundle's `Resources` folder from `os::exe_dir()`, not the folder the executable is in. Load your assets relative to `exe_dir()` and the same code finds them in a bundle and in a plain build folder.

**Per-user files** go to `~/Library/Application Support/org/app/`.

## Linux and macOS alike

**Sockets and `SIGPIPE`.** Writing to a socket whose other end has closed normally kills a program with the signal `SIGPIPE`. The posix backend's own writes never raise it, but that covers only writes made through oat, and on macOS only on sockets oat made. If another library in your program writes to sockets of its own, ignore `SIGPIPE` yourself.

**Backslashes.** A backslash is a legal character in a file name on these systems, while oat's path helpers treat it as a separator. `os::list_dir` and the file functions pass such a name through untouched; `os::join` and `os::normalize` would turn it into `/`.

## Windows

Windows has the most to remember, so this section is a list.

**Remove `/EHsc`.** CMake turns exceptions on for Visual Studio by default, and oat is built with them off. Put this after `project(...)` in your top-level `CMakeLists.txt`, as oat's own build does:

```cmake
if(MSVC)
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()
```

**Debug and Release share one build folder.** Visual Studio's generator ignores `CMAKE_BUILD_TYPE`. You choose when you build, and the program lands in a folder named after the choice:

```powershell
cmake -S . -B build
cmake --build build --config Debug
.\build\Debug\app.exe
```

**The only OS backend is `sdl3`.** `OAT_BUILD_POSIX` stops the configure step with `OAT_BUILD_POSIX is unavailable on Windows`. So a program that uses `<oat/os.h>` needs SDL3, and `SDL3.dll` must be next to the program or on `PATH` when it runs. The vcpkg port from [the first chapter](01-integration.md) with the `sdl3` feature fetches and builds SDL3 for you.

**Paths are UTF-8 with `/`, here too.** Write `"saves/slot1.txt"`; the backend converts. Paths longer than 260 characters fail unless long paths are enabled for the machine and in your application's manifest.

**Format strings are not checked.** This line passes a number where the format asks for a string:

```cpp
StrBuf line;
line.appendf(h, "%s points", 42);
```

GCC and Clang warn about it when you compile; GCC's words are `format '%s' expects argument of type 'char*', but argument 4 has type 'int'`. oat cannot ask Visual Studio's compiler for this check, so there the same line compiles silently and goes wrong when it runs. If Windows is your main platform, build on Linux or macOS in CI as well.

**Hot reload needs two extra steps.** Windows locks a loaded DLL, which `os::Library::load_copy` already works around by loading a copy. The steps that are yours: with a debugger attached the `.pdb` file is locked too, and the next build fails on that, so give each build its own name with `/PDB:game_%RANDOM%.pdb` on the link line. And call `SetErrorMode(SEM_FAILCRITICALERRORS)` once at start-up, because loading a half-written library can otherwise open a system dialog. Both are from the comments in [`<oat/os/dylib.h>`](../../../include/oat/os/dylib.h); [Hot reload](../4-os/04-hot-reload.md) has the whole recipe.

**Debug builds of oat are not optimized.** `OAT_OPTIMIZE_IN_DEBUG` does nothing with Visual Studio's compiler. And none of the sanitizer runs of the last chapter have been done on Windows.

> [!NOTE]
> Visual Studio and CLion open a folder that has a `CMakeLists.txt` directly, and read `CMakePresets.json` if there is one. No solution file needs to be generated by hand.

## A library that throws

oat's flags are attached to its targets as `PUBLIC`, so every target that links oat is compiled with exceptions and RTTI off. This does not compile in such a target:

```cpp fails
try {
  printf("risky\n");
} catch (...) {
  printf("caught\n");
}
```

GCC says `exception handling disabled, use '-fexceptions' to enable`. That is a problem the day you need a library that reports errors by throwing. The answer is a boundary: put the library, and a small wrapper that catches everything, in a target of its own that does *not* link oat. That target keeps the compiler's default flags. The rest of the program sees only the wrapper's plain function.

```cmake file=shipping-wrap/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(wrap LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

# Exceptions stay on here: this target does not link oat.
add_library(legacy STATIC legacy/legacy.cpp)
target_include_directories(legacy PUBLIC legacy)

add_executable(wrap src/main.cpp)
oat_use(wrap LINT src)
target_link_libraries(wrap PRIVATE legacy)
target_precompile_headers(wrap PRIVATE <stdio.h>)
```

```cpp file=shipping-wrap/legacy/legacy.h
// True and a port number, or false. Never throws.
bool legacy_parse_port(const char* text, int* port);
```

```cpp file=shipping-wrap/legacy/legacy.cpp
#include "legacy.h"

#include <stdexcept>
#include <string>

// Stands in for a library that reports errors by throwing.
static int parse_port(const std::string& text) {
  int port = std::stoi(text);
  if (port < 1 || port > 65535) throw std::out_of_range("port");
  return port;
}

bool legacy_parse_port(const char* text, int* port) {
  try {
    *port = parse_port(text);
    return true;
  } catch (const std::exception&) {
    return false;
  }
}
```

```cpp file=shipping-wrap/src/main.cpp
#include "legacy.h"

using namespace oat;

static Result<u32> parse_port(const char* text) {
  int port = 0;
  if (!legacy_parse_port(text, &port)) return err(Error::InvalidArgument);
  return static_cast<u32>(port);
}

int main() {
  const char* inputs[] = {"8080", "http", "70000"};
  for (const char* text : inputs) {
    Result<u32> port = parse_port(text);
    if (port) {
      printf("%-5s is port %u\n", text, *port);
    } else {
      printf("%-5s is not a port: %s\n", text, error_name(port.error()));
    }
  }
  return 0;
}
```

```console run=shipping-wrap
$ ./build/wrap
8080  is port 8080
http  is not a port: InvalidArgument
70000 is not a port: InvalidArgument
```

Two exceptions were thrown and caught inside `legacy`, and the oat side saw two `Result`s. The folder `legacy` is outside `src`, so the lint does not read it and its `std::` is allowed. An exception that the wrapper lets through cannot be caught anywhere else. Take the `try` and `catch` out of `legacy_parse_port` and the program ends at the second input with `terminate called after throwing an instance of 'std::invalid_argument'`.

This project is checked on Linux with GCC. On Windows the `legacy` target would need `/EHsc` put back with `target_compile_options(legacy PRIVATE /EHsc)`; that has not been tried for this guide.

## Before you ship

| Where | Check |
| --- | --- |
| Every platform | Your tests pass in a Release build as well as in Debug. Asserts are off there, so code that relied on one to stop a bad index now carries on. |
| Every platform | Assets are found through `os::exe_dir()` and saves through `os::user_data_dir()`, never through the current directory. |
| Linux | The machine that builds has GCC 14 or Clang 19. oat is linked in statically; `ldd ./app` lists what the program still needs at run time, which for these guides' programs is the C and C++ runtime libraries. |
| macOS | Assets are in the bundle's `Resources` folder if you use the `sdl3` backend. |
| Windows | `/EHsc` is removed, `SDL3.dll` ships next to the program, and no path of yours approaches 260 characters. |

## In short

| Topic | What to know |
| --- | --- |
| GCC 14, Clang 19, Apple Clang 21, VS 2022 17.8 | The oldest compilers that build oat. |
| `posix` backend | Linux and macOS, nothing to install. Refused on Windows. |
| `sdl3` backend | All three systems; needs SDL3. The only OS backend on Windows. |
| `string(REPLACE "/EHsc" "" ...)` | Required in your top-level project with Visual Studio. |
| `cmake --build build --config Debug` | How Visual Studio picks Debug or Release. |
| Paths | UTF-8 with `/` on every system. |
| A library that throws | Its own target, not linked to oat, behind a function that catches. |

---

Next: [All guides](../README.md)
