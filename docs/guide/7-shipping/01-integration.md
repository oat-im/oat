# Three ways to add oat to a build

Get oat by download, as a folder in your repository or as an installed package, and know which one fits your project.

Every project in these guides so far let CMake download oat. That is one way of three. They differ in where oat's source lives and when it is compiled, and in nothing else: whichever you pick, the build file ends with the same `oat_use(...)` line. This chapter assumes you have read [What `oat_use` set up](../1-start/04-how-the-build-works.md).

![Three columns: FetchContent downloads oat into the build folder, add_subdirectory reads it from a folder in your repository, find_package finds a copy that was compiled earlier. All three arrive at the same oat_use line.](../../images/guide/shipping-three-ways.svg "Where oat comes from changes. The targets it gives you, and the line that uses them, do not.")

## One program, three build files

The program stays the same through the chapter, so that only the build file changes. It reports how it was built, which will matter in the third way. Make a folder `about` with this in `src/main.cpp`:

```cpp file=shipping-about/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();
  StrBuf name;
  OAT_DEFER(name.free(h));
  name.append("oat", h);

  u32 blocks = static_cast<u32>(heap_stats().live_count);
  printf("%s is linked; asserts are %s; heap blocks in use: %u\n",
         name.c_str(), OAT_DEBUG ? "on" : "off", blocks);
  return 0;
}
```

`OAT_DEBUG` is 1 when asserts are compiled in, and `heap_stats()` counts the blocks the heap has handed out and not got back. One block is in use here: the three characters of `name`.

## 1. Download it: FetchContent

This is the build file from [Your first project](../1-start/03-first-project.md):

```cmake file=shipping-about/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(about LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(about src/main.cpp)
oat_use(about LINT src)
target_precompile_headers(about PRIVATE <stdio.h>)
```

```console run=shipping-about
$ ./build/about
oat is linked; asserts are on; heap blocks in use: 1
```

Three things to know about it:

- **The pin.** `GIT_TAG` names the release you get. Write a release tag, or the full hash of a commit. Never write a branch such as `main`: the build would change whenever oat does.
- **The options.** oat's switches are ordinary CMake variables, set before `FetchContent_MakeAvailable`. The table further down lists them.
- **The download.** oat lands in `build/_deps/oat-src` and is compiled as part of your project. Delete `build` and the next configure needs the network again.

oat's own tests, examples and install rules switch themselves off when oat is not the top-level project, so none of them are built here.

## 2. Keep it in your repository: add_subdirectory

Put oat's source in a folder of your project and CMake reads it from there. With Git, make the folder a submodule: a second repository inside yours, of which yours records one exact commit.

```bash
git submodule add https://github.com/oat-im/oat.git third_party/oat
git -C third_party/oat checkout v0.2.4
git add .gitmodules third_party/oat
git commit -m "Add oat 0.2.4"
```

Without Git, unpack a release of oat into `third_party/oat`; the result is the same to CMake. The `FetchContent` lines give way to one `add_subdirectory`:

```cmake file=shipping-about/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(about LANGUAGES CXX)

set(OAT_BUILD_OS OFF)
add_subdirectory(third_party/oat)

add_executable(about src/main.cpp)
oat_use(about LINT src)
target_precompile_headers(about PRIVATE <stdio.h>)
```

```console run=shipping-about
$ ./build/about
oat is linked; asserts are on; heap blocks in use: 1
```

The build needs no network, and a change you make under `third_party/oat` is compiled like any other source file, which is what you want when you are trying a fix in oat itself.

> [!WARNING]
> A submodule is an empty folder until it is fetched. Someone who clones your project without `--recurse-submodules` gets `The source directory .../third_party/oat does not contain a CMakeLists.txt file`, followed by `Unknown CMake command "oat_use"`. The cure is `git submodule update --init`.

## 3. Build it once: an installed package

The third way compiles oat on its own, copies the libraries and headers to a folder, and lets any number of projects find them there. Build and install it once:

```bash
git clone --branch v0.2.4 --depth 1 https://github.com/oat-im/oat.git
cmake -S oat -B oat/build -DCMAKE_BUILD_TYPE=Debug -DOAT_BUILD_OS=OFF \
      -DOAT_BUILD_TESTS=OFF -DOAT_BUILD_EXAMPLES=OFF
cmake --build oat/build
cmake --install oat/build --prefix ~/oat-0.2.4
```

`Debug` keeps oat's asserts and, with GCC and Clang, still compiles it with `-O2`. `~/oat-0.2.4` now holds `lib/liboat.a`, the headers under `include/oat/`, and `lib/cmake/oat/`, the files that tell CMake what was installed. (Some Linux distributions name the folder `lib64`; CMake finds either.) In your project, one line replaces the two from before:

```cmake file=shipping-about/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(about LANGUAGES CXX)

find_package(oat 0.2 CONFIG REQUIRED)

add_executable(about src/main.cpp)
oat_use(about LINT src)
target_precompile_headers(about PRIVATE <stdio.h>)
```

Tell CMake where to look when you configure:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=$HOME/oat-0.2.4
cmake --build build
```

```console run=shipping-about
$ ./build/about
oat is linked; asserts are on; heap blocks in use: 1
```

`0.2` accepts any 0.2.x and refuses 0.3. Leave out `CMAKE_PREFIX_PATH` and the configure stops with `Could not find a package configuration file provided by "oat"`. To insist on particular libraries at that point, name them: `find_package(oat 0.2 CONFIG REQUIRED COMPONENTS tui math)`. The component names are `core`, `sdl3`, `posix`, `tui`, `math` and `net`.

An installed oat is fixed in two ways that the other two are not.

**Its libraries were chosen at install time.** There is no `set(OAT_BUILD_TUI ON)` to write in your project any more: if the install was made without it, `oat_use(about tui)` stops with `this build of oat has no library oat::tui`. Pass the options you need (`-DOAT_BUILD_TUI=ON` and so on) when you configure oat, in the second command above. An install with the `sdl3` backend also needs SDL3 findable by your project, because a static library's dependencies are linked into your program, not into oat.

**Its debug setting was chosen at install time.** Install oat with `-DCMAKE_BUILD_TYPE=Release` instead, build the program as above, and it prints:

```console
$ ./build/about
oat is linked; asserts are on; heap blocks in use: 0
```

The two halves disagree. Your code was compiled with asserts on, so the checks in oat's headers work; the library was compiled with them off, so the heap counts nothing and the checks inside the library are gone. `OAT_DEBUG` must have the same value on both sides. Keep two installs, one made with `-DCMAKE_BUILD_TYPE=Debug` and one with `Release`, each under its own `--prefix`, and point each build of your program at the matching one. The first two ways cannot go wrong like this: oat is compiled together with your program, with the same settings.

## vcpkg

vcpkg is a package manager: it does the third way's build and install for you, along with SDL3 if you ask for the `sdl3` backend. oat is not in vcpkg's registry. It comes as a port, a small folder of instructions, that you copy from [`packaging/vcpkg/ports/oat`](../../../packaging/vcpkg/ports/oat) to `ports/oat` in your project. Two files next to your `CMakeLists.txt` tell vcpkg where the port is and which of its features you want (`sdl3`, `posix`, `tui`, `math`; none gives the core alone). The port has no feature for `oat::net`.

```json file=shipping-vcpkg/vcpkg-configuration.json nobuild
{ "overlay-ports": ["ports"] }
```

```json file=shipping-vcpkg/vcpkg.json nobuild
{ "dependencies": [{ "name": "oat", "features": ["tui", "math"] }] }
```

The build file is the one from the third way, and the configure command names vcpkg's toolchain file:

```bash
cmake -S . -B build \
      -DCMAKE_TOOLCHAIN_FILE=$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake
```

> [!IMPORTANT]
> Without the toolchain file CMake never runs vcpkg, and you get the same `Could not find a package configuration file provided by "oat"` as above. In CLion and Visual Studio the `-DCMAKE_TOOLCHAIN_FILE=...` goes in the CMake options of the build profile.

The copied port builds the tag `v0.2.4`. This is the one set-up in these guides that the guides' own checker does not build. oat's CI builds a project set up the same way, [`tests/vcpkg_consumer`](../../../tests/vcpkg_consumer), on Linux, macOS and Windows.

## The options

With the first two ways you `set()` these before oat is added; with the third you pass them as `-D` when you build oat.

| Option | Default | Turn it on (or off) when |
| --- | --- | --- |
| `OAT_BUILD_OS` | `ON` | Off unless you want the `sdl3` backend, which needs SDL3 installed. |
| `OAT_BUILD_POSIX` | `OFF` | On for the `posix` backend: files, threads and sockets on Linux and macOS with nothing to install. |
| `OAT_BUILD_TUI` | `OFF` | On for the terminal UI. |
| `OAT_BUILD_MATH` | `OFF` | On for the Fourier transform and the signal helpers. |
| `OAT_BUILD_NET` | `OFF` | On for `oat::net`. Needs SDL3_net and `OAT_BUILD_OS`. |
| `OAT_OPTIMIZE_IN_DEBUG` | `ON` | Off only to step through oat's own code in a debugger; it compiles the oat libraries with `-O2` in Debug builds. |
| `OAT_SIMD` | `ON` | Off to build `oat::math` on its plain C++ kernels alone. |

The [reference](../../reference.md#build-options) lists the rest, which are for working on oat itself.

## Presets and linking by hand

A `CMakePresets.json` next to `CMakeLists.txt` gives names to configure commands, so that nobody has to remember the `-D` flags. CLion and Visual Studio read the file and offer the names in a menu.

```json file=shipping-about/CMakePresets.json
{
  "version": 6,
  "configurePresets": [
    { "name": "debug", "binaryDir": "${sourceDir}/build-debug",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Debug" } },
    { "name": "release", "binaryDir": "${sourceDir}/build-release",
      "cacheVariables": { "CMAKE_BUILD_TYPE": "Release" } }
  ],
  "buildPresets": [
    { "name": "debug", "configurePreset": "debug" },
    { "name": "release", "configurePreset": "release" }
  ]
}
```

`cmake --preset debug` followed by `cmake --build --preset debug` builds into `build-debug`. For the third way, add `"CMAKE_PREFIX_PATH"` to each preset's `cacheVariables`, pointing at the matching install. oat's own [`CMakePresets.json`](../../../CMakePresets.json) is for building oat with everything on; it is not something your project inherits.

`oat_use` is a convenience. A target can also link oat like any other library, which suits an existing program that has includes and `std::` code of its own:

```cmake file=shipping-plain/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(plain LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(plain src/main.cpp)
target_link_libraries(plain PRIVATE oat::core)
set_target_properties(plain PROPERTIES CXX_SCAN_FOR_MODULES OFF)
```

```cpp file=shipping-plain/src/main.cpp
#include <oat/oat.h>
#include <stdio.h>

int main() {
  oat::Allocator h = oat::heap();
  oat::Array<int> numbers;
  OAT_DEFER(numbers.free(h));
  numbers.push(7, h);
  printf("%d\n", numbers[0]);
  return 0;
}
```

```console run=shipping-plain
$ ./build/plain
7
```

You write the includes yourself and nothing checks the rules. The last line of the build file stops CMake scanning the sources for C++ modules, which oat does not use; `oat_use` does the same. What you cannot opt out of is the flags: C++23 with exceptions and RTTI off comes with `oat::core` and applies to the whole target. The other libraries are `oat::tui`, `oat::math`, `oat::net`, and the backends `oat::sdl3` and `oat::posix`, or `oat::os` for whichever one was built. `oat_enable_lint(plain ${CMAKE_CURRENT_SOURCE_DIR}/src)` adds the lint alone. It needs the full path: given a bare `src` it looks in the build folder and finds nothing to check.

## Which one

| Your situation | Use |
| --- | --- |
| One project, and you want the least to maintain | FetchContent |
| Builds must work with no network, or you want to change oat | `add_subdirectory` with a submodule or a copy |
| Several projects share one oat, or your team already has a place for installed libraries | An installed package |
| You already use vcpkg, or want it to fetch SDL3 on Windows | The vcpkg port |

Compile time is not a reason to choose: each oat library is at most three source files, so building it inside your project costs little.

## In short

| Write | What it does |
| --- | --- |
| `FetchContent` with `GIT_TAG v0.2.4` | Downloads a pinned release into the build folder. |
| `add_subdirectory(third_party/oat)` | Builds the copy in your repository. |
| `find_package(oat 0.2 CONFIG REQUIRED)` | Finds an installed oat through `CMAKE_PREFIX_PATH`. |
| `set(OAT_BUILD_...)` before oat is added | Chooses the libraries, for the first two ways. |
| An installed oat | Has its libraries and its `OAT_DEBUG` fixed; match your build to it. |
| `-DCMAKE_TOOLCHAIN_FILE=...vcpkg.cmake` | Required for the vcpkg port to be seen at all. |
| `target_link_libraries(app PRIVATE oat::core)` | oat without `oat_use`: your includes, no lint, the same flags. |

---

Next: [Debugging: asserts, leaks, sanitizers and visualizers](02-debugging.md)
