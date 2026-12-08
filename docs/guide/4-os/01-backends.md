# Choosing a backend

Pick the `sdl3` or the `posix` backend, turn it on in CMake, and run a program that asks the operating system three questions.

Everything so far ran on the core library, which never talks to the operating system: no files, no clock, no threads. Those live in a second library, the OS layer, and it comes in two versions. This chapter assumes you have built [your first project](../1-start/03-first-project.md).

## One header, two implementations

The OS layer is one set of declarations, `<oat/os.h>`, in the namespace `oat::os`. Two libraries implement it, and a program links exactly one of them. They are called backends.

![Your program calls the functions declared in oat/os.h. Below the header are two libraries that implement it: oat::sdl3, which calls SDL3 and runs on Windows, macOS and Linux, and oat::posix, which calls the system directly and runs on Linux and macOS. A program links one of them.](../../images/guide/os-backends.svg "The same call compiles against either backend. Which one runs is decided in `CMakeLists.txt`, not in your code.")

| | `sdl3` | `posix` |
| --- | --- | --- |
| Made for | games and tools with a window | servers and command-line programs |
| Runs on | Windows, macOS, Linux | Linux, macOS |
| Needs | [SDL3](https://libsdl.org) installed | nothing |
| CMake option | `OAT_BUILD_OS` (on by default) | `OAT_BUILD_POSIX` |
| Target | `oat::sdl3` | `oat::posix` |
| Network | `oat::net`, over SDL3_net ([chapter 6](06-net.md)) | sockets and a poll loop ([chapter 5](05-sockets.md)) |
| Error codes | a best guess: SDL reports text only | the system's own error number, mapped |

Use `sdl3` if the program opens a window with SDL3, needs `oat::net`, or must run on Windows. Use `posix` for a server or a command-line program on Linux or macOS: there is nothing to install, and it has the sockets and the poll loop of [chapter 5](05-sockets.md). Code that sticks to `<oat/os.h>` compiles unchanged against either, so the choice is not permanent.

## The build file

[Your first project](../1-start/03-first-project.md) turned the `sdl3` backend off with `set(OAT_BUILD_OS OFF)`. The projects in this guide keep it off on Linux and macOS and turn `posix` on in its place, so that there is nothing to install. On Windows, where `sdl3` is the only backend, they turn it back on. Make a folder `os-hello` with this in it:

```cmake file=os-hello/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_hello LANGUAGES CXX)

include(FetchContent)
if(WIN32)
  set(OAT_BUILD_OS ON)      # the sdl3 backend: SDL3 must be installed
else()
  set(OAT_BUILD_OS OFF)
  set(OAT_BUILD_POSIX ON)   # the posix backend: nothing to install
endif()
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(os-hello src/main.cpp)
oat_use(os-hello os LINT src)
target_precompile_headers(os-hello PRIVATE <stdio.h>)
```

Two things differ from the first project. The `set` lines turn exactly one backend on, and `oat_use` has a new word, `os`. It means "the OS backend of this build of oat, whichever one that is": it links the backend and puts `<oat/os.h>` in front of every source file, next to `<oat/oat.h>`. You can also name the backend outright with `sdl3` or `posix`; `os` saves you from repeating the `if(WIN32)` further down.

A game that uses SDL3 on every platform drops the `if` and keeps the default:

```cmake
set(OAT_BUILD_OS ON)
```

<details>
<summary>Installing SDL3</summary>

oat finds SDL3 with `find_package(SDL3 CONFIG)`, so any installation that CMake can find will do. oat's own tests build it from source, on all three systems:

```bash
git clone --depth 1 --branch release-3.2.0 \
    https://github.com/libsdl-org/SDL.git
cmake -S SDL -B SDL/build -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=$HOME/sdl3
cmake --build SDL/build --config Release --parallel
cmake --install SDL/build --config Release
```

Then tell your own project where it went: `cmake -S . -B build -DCMAKE_PREFIX_PATH=$HOME/sdl3`. SDL3 is a shared library, a separate file that is loaded when the program starts, so the program has to find it again when it runs: add `$HOME/sdl3/lib` to `LD_LIBRARY_PATH` on Linux and to `DYLD_LIBRARY_PATH` on macOS, or `$HOME/sdl3/bin` to `PATH` on Windows.

On Linux, SDL3 wants the development packages of X11 or Wayland before it will configure. oat's tests open no window, so they add `-DSDL_UNIX_CONSOLE_BUILD=ON` to the first `cmake` line, which lets SDL3 build without them. That is enough for `<oat/os.h>` and not for a game.

A package manager is quicker where it has SDL3. On Windows, oat's CI also takes SDL3 from vcpkg (`vcpkg install sdl3`, then configure with vcpkg's toolchain file). The other names are the packagers' own and were not tried for this guide: `brew install sdl3` on macOS; `libsdl3-dev` on Debian and Ubuntu, `SDL3-devel` on Fedora, `sdl3` on Arch. Ubuntu 24.04 has no SDL3 package.

</details>

## The program

```cpp file=os-hello/src/main.cpp
using namespace oat;

int main() {
  Result<void> ready = os::init();
  printf("os::init: %s\n", ready ? "ok" : error_name(ready.error()));

  u64 start = os::now_ns();
  os::sleep_ns(20 * 1000 * 1000);   // 20 milliseconds
  bool moved = os::now_ns() - start >= 15 * 1000 * 1000;   // timers are not exact
  printf("slept 20 ms, and the clock moved on: %s\n", moved ? "yes" : "no");

  Result<os::File> file = os::File::open("no-such-file.txt", os::OpenMode::Read);
  if (!file) {
    Str why = os::last_error_text();
    printf("open failed: %s (%.*s)\n", error_name(file.error()),
           static_cast<int>(why.size()), why.data());
  }
  return 0;
}
```

Build and run it the way you built `hello`:

```console run=os-hello
$ ./build/os-hello
os::init: ok
slept 20 ms, and the clock moved on: yes
open failed: NotFound (No such file or directory)
```

Three calls, one from each corner of the OS layer: start-up, the clock, and a file that is not there.

<details>
<summary>On Windows</summary>

This build was not run on Windows for this guide. What the repository says it needs: SDL3 installed, the three `if(MSVC)` lines from [Your first project](../1-start/03-first-project.md) after `project(...)`, and `SDL3.dll` next to the program or on `PATH` when it runs. The program is then `.\build\Debug\os-hello.exe`. The text in brackets on the last line is SDL's wording, not the one above.

</details>

## `os::init()` and what it is for

Call `os::init()` first thing in `main`. On the `sdl3` backend it sends SDL's own memory allocations through `oat::heap()`, so they are counted by `heap_stats()` with everything else. SDL cannot switch allocators once it has allocated, so `init` must run before any other SDL call, and returns `InvalidArgument` if it is too late. On the `posix` backend it does nothing and succeeds.

The rest of `oat::os` works without it. Calling it anyway costs nothing and means the program is ready for either backend.

## Errors have a code and a text

Every `oat::os` function that can fail returns a `Result`, as in [Errors are values](../2-thinking/05-errors-are-values.md). The `Error` inside is one of eleven codes, and it is what your program branches on: `NotFound` means "start a new save", anything else means "tell the player".

The code is oat's reading of what happened. `os::last_error_text()` is what the system itself said, as a `Str`, and it is for people: print it or log it. It belongs to the calling thread and is replaced by that thread's next `oat::os` call, so read it straight away, as the program does.

The two backends differ here. `posix` maps the system's error number, so the code is exact and the text is the system's (`No such file or directory`, above). SDL reports failures as text only, so `sdl3` picks the code by looking at the path afterwards: a file that exists but cannot be opened says `PermissionDenied`, whatever the real reason was. Branch on the common codes; trust the text.

> [!NOTE]
> `Str` is not NUL-terminated, which is why the program prints it with `%.*s` and a length. [Strings and text](../3-core/04-strings.md) explains the idiom.

## One backend per program

Both backends define the same functions, so a program cannot hold both. CMake stops you before the linker would. Naming `os` when oat was built with neither backend, or with both, ends the configure step like this:

```console
CMake Error at build/_deps/oat-src/cmake/oatUse.cmake:16 (message):
  oat_use(app os): this build of oat has no single OS backend; name sdl3 or
  posix
```

The fix is in the `set` lines above `FetchContent_Declare`: exactly one of `OAT_BUILD_OS` and `OAT_BUILD_POSIX` is `ON`. Three more messages you can meet here:

| What happened | CMake says | Fix |
| --- | --- | --- |
| `OAT_BUILD_OS` is on, which is the default, and SDL3 is not installed where CMake looks. | `Could not find a package configuration file provided by "SDL3"` | Install SDL3 and pass `CMAKE_PREFIX_PATH`, or switch to `posix`. |
| The `posix` backend was turned on in a Windows build. | `OAT_BUILD_POSIX is unavailable on Windows` | Use `sdl3` there, as the `if(WIN32)` above does. |
| One target links both `oat::sdl3` and `oat::posix`. | `The INTERFACE_OAT_OS_BACKEND property of "oat_posix" does not agree` | Link one. Two programs in one build may use different backends; one program may not. |

[When it does not build](../1-start/05-when-it-does-not-build.md) lists these with the rest.

## When you do not need a backend

A program that only computes, or that draws a terminal interface with `oat::tui`, needs neither: the terminal UI reads the keyboard and the clock on its own. Keep the first project's `set(OAT_BUILD_OS OFF)`, leave `OAT_BUILD_POSIX` alone, and add a backend on the day you want a file, a thread or a socket.

## In short

| You want | Write |
| --- | --- |
| The `posix` backend | `set(OAT_BUILD_OS OFF)` and `set(OAT_BUILD_POSIX ON)` before fetching oat |
| The `sdl3` backend | no `set(OAT_BUILD_OS OFF)`: it is on by default. SDL3 must be installed. |
| To link whichever was built | `oat_use(app os LINT src)` |
| Start-up | `os::init()` at the top of `main`; required only for SDL memory tracking |
| To branch on a failure | `if (!r)` and `r.error()`: `Error::NotFound`, `Error::PermissionDenied`, ... |
| To show a failure to a person | `os::last_error_text()`, read before the next `oat::os` call |
| Both backends in one program | not possible, and CMake says so |

---

Next: [Files, paths and time](02-files-and-paths.md)
