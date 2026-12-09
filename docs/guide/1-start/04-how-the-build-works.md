# What `oat_use` set up

See what the line `oat_use(hello LINT src)` does to a build, and add source files, headers and build types to it.

[Your first project](03-first-project.md) built a program without explaining why `main.cpp` has no `#include`, or what stopped the build when you added one. Both come from the line `oat_use(hello LINT src)` in `CMakeLists.txt`. This chapter takes that line apart and then grows the `hello` project by a second source file.

## What `oat_use` does

`oat_use` is a CMake function that comes with oat. Written out by hand, `oat_use(hello LINT src)` is these four lines:

```cmake
target_link_libraries(hello PRIVATE oat::core)
target_precompile_headers(hello PRIVATE <oat/oat.h>)
set_target_properties(hello PROPERTIES CXX_SCAN_FOR_MODULES OFF)
oat_enable_lint(hello ${CMAKE_CURRENT_SOURCE_DIR}/src)
```

You can write them yourself and get the same build. `hello` is what CMake calls a *target*: one thing it builds, here the program. Each line adds a step, or changes one, between your files and the finished program:

![The build as a pipeline. CMakeLists.txt is read once. On every build the lint checks the sources, the precompiled header is made from oat's headers, each source file is compiled with that header in front of it, and the objects are linked with liboat.a into the program.](../../images/guide/start-build-pipeline.svg "The steps of a build set up with oat_use. The lint runs first, and a failure there stops everything after it.")

### `oat_use` links the libraries

`oat::core` is always linked. Any other library you name after the target is linked too:

| You write | You get | oat must be built with |
| --- | --- | --- |
| `oat_use(app)` | `oat::core` | nothing extra |
| `oat_use(app tui)` | and the terminal UI | `set(OAT_BUILD_TUI ON)` |
| `oat_use(app math)` | and signal math | `set(OAT_BUILD_MATH ON)` |
| `oat_use(app os)` | and the OS backend of this build, whichever it is | `OAT_BUILD_OS` or `OAT_BUILD_POSIX`, one of them |
| `oat_use(app net)` | and networking | `OAT_BUILD_OS` and `OAT_BUILD_NET` |

The `set(...)` lines go before `FetchContent_MakeAvailable(oat)`, where `set(OAT_BUILD_OS OFF)` already is. Naming a library that was not built stops CMake with `this build of oat has no library oat::tui`.

### `oat_use` puts oat's headers in front of every file

A *precompiled header* is a header the compiler reads once, saves in a ready-to-use form, and then places in front of every source file of the target. `oat_use` makes one out of `<oat/oat.h>` (and `<oat/tui.h>` and the rest, for the libraries you named). That is why `Array` is known in a file that includes nothing.

Headers of your own choosing are added to the precompiled header with a line of their own after `oat_use`:

```cmake
target_precompile_headers(hello PRIVATE <math.h>)
```

`PRIVATE` says the headers are for this target alone. For a header of the C library, use its C name (`<math.h>`, not `<cmath>`) and call its functions without a prefix: `sqrtf`, `ceilf`. A third-party library's header goes in `target_precompile_headers` too.

### `oat_use` checks your sources

`LINT src` adds a check, called the lint, that runs at the start of every build, before the compiler. It reads every `.h` and `.cpp` file under `src` and stops the build if it finds one of four things:

| The lint rejects | Write this |
| --- | --- |
| `#include <vector>` | Nothing. A system header goes in `target_precompile_headers`. An oat header such as `<oat/oat.h>` is allowed, though never needed. |
| `#include "vector"` | The same: a quoted name with no extension is a standard header in disguise. Your own `#include "inventory.h"` is fine. |
| `std::string_view` | The oat name, here `Str`. Any `std::` is rejected, and so is `using namespace std`. |
| `count.value()` | `*count`, after `if (count)`. `->value()` is rejected too. |

The first three rules keep the standard library's own containers out of your code, so that there is one kind of array and one kind of string in the program. The `.value()` rule prevents a crash. A `Result` is what an oat function that can fail returns: a value or an error. On one that holds an error, `.value()` would throw an exception, and with exceptions off it ends the program instead.

`LINT` is optional: without it, `oat_use` does its other three jobs and checks nothing. Keep it for the code you write, and name only your own folder, so that a third-party library's sources are not held to oat's rules.

> [!WARNING]
> The lint reads text, not C++, so it reads comments too. A comment that says `// was a std::vector` fails the build exactly as the code would. Write `// was a vector`.

### `oat_use` turns module scanning off

Since C++20 a source file can be a *module*, and CMake checks every C++20 file to see whether it is one. That check needs a helper program that some compiler packages leave out. oat has no modules, so `oat_use` switches the check off for your target.

## Add a second file

Give `hello` a header and a second source file, both in `src`. The header is `src/inventory.h`:

```cpp file=hello/src/inventory.h
#pragma once
// No includes: oat's headers come from the precompiled header.

struct Item {
  oat::Str name;
  oat::u32 count;
  oat::f32 price;
};

// What every item in the list is worth together.
oat::f32 total_value(oat::Span<const Item> items);
```

The source file is `src/inventory.cpp`:

```cpp file=hello/src/inventory.cpp
#include "inventory.h"
using namespace oat;

f32 total_value(Span<const Item> items) {
  f32 sum = 0;
  for (const Item& item : items) sum += (f32)item.count * item.price;
  return sum;
}
```

The header spells out `oat::Str` where the `.cpp` file says `using namespace oat;` once and then writes `Str`. This is standard C++ practice: a `using namespace` in a header would leak into every file that includes it.

Three names are new. A `Str` is a piece of text that is stored somewhere else, here in the quoted strings of the new `main.cpp` below. An `f32` is a `float`. A `Span<const Item>` is a read-only view of a row of items, and an array's `span()` makes one.

The new `main.cpp` replaces the old one. It includes the header, with quotes, and uses it. `ceilf` comes from `<math.h>`:

```cpp file=hello/src/main.cpp
#include "inventory.h"
using namespace oat;

int main() {
  Allocator h = heap();

  Array<Item> items;
  OAT_DEFER(items.free(h));
  items.push(Item{"oat milk", 3, 2.5f}, h);
  items.push(Item{"tapioca", 12, 0.25f}, h);
  items.push(Item{"matcha", 1, 9.0f}, h);

  f32 total = total_value(items.span());
  print("%u items worth %.2f\n", items.len, total);
  print("rounded up: %.0f\n", ceilf(total));
  return 0;
}
```

CMake does not look for source files; you list them. Two lines of `CMakeLists.txt` change: `add_executable` gains the new source file, and a new last line brings in `<math.h>`.

```cmake file=hello/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(hello LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # the core only; the OS layer comes later
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(hello src/main.cpp src/inventory.cpp)
oat_use(hello LINT src)
target_precompile_headers(hello PRIVATE <math.h>)
```

Build with `cmake --build build` and run `./build/hello`. There is no need to repeat the first `cmake -S . -B build`: the build notices that `CMakeLists.txt` changed and reads it again.

```console run=hello
$ ./build/hello
3 items worth 19.50
rounded up: 20
```

## The flags you inherit

Linking `oat::core` also changes how your own files are compiled. This is the compiler command for `main.cpp`, as `cmake --build build --verbose` shows it, shortened and wrapped here:

```console
/usr/bin/g++-14 -I/home/you/hello/build/_deps/oat-src/include
    -std=gnu++23 -fno-exceptions -fno-rtti
    -include /home/you/hello/build/CMakeFiles/hello.dir/cmake_pch.hxx
    -o CMakeFiles/hello.dir/src/main.cpp.o -c /home/you/hello/src/main.cpp
```

Three of those came from oat:

- **`-std=gnu++23`**: your target is compiled as C++23, because oat's headers need it.
- **`-fno-exceptions`**: `throw`, `try` and `catch` are errors in your code. oat reports failure through return values, and [Errors and asserts](../2-thinking/05-errors-and-asserts.md) shows how.
- **`-fno-rtti`**: `dynamic_cast` and `typeid` are errors.

The `-include` is the precompiled header. oat adds no warning flags; those are yours to choose.

A third-party library that is built as a target of its own keeps its own flags. Only code compiled as part of your target gets oat's three flags. [The platform notes](../7-shipping/03-platforms.md) cover libraries that throw, and the one extra step Visual Studio needs.

## Debug and release

CMake builds a program in one of several ways, called *build types*. You pick one when you configure:

```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

With GCC and Clang the types differ like this:

| `CMAKE_BUILD_TYPE` | Your code | oat's code | `OAT_ASSERT` |
| --- | --- | --- | --- |
| not set | not optimized, no debugger information | the same | on |
| `Debug` | not optimized, `-g` for the debugger | optimized (`-O2`), `-g` | on |
| `Release` | optimized (`-O3`) | optimized (`-O3`) | off |

Two things in that table are oat's doing.

**oat is optimized in a Debug build.** Its `.cpp` files are compiled with `-O2` even when yours are not (the option is `OAT_OPTIMIZE_IN_DEBUG`, on by default). The work of growing an array or probing a map happens inside those files, so your Debug build steps through your code line by line and still runs oat's part at full speed.

**Asserts follow the build type.** oat checks its own preconditions with `OAT_ASSERT`: that an index is inside the array, for one. The checks are compiled in unless the build defines `NDEBUG`, which `Release` does. To see the difference, add a line to `main.cpp`, above `return 0;`, that reads an element that is not there:

<!-- prelude
struct Item { Str name; u32 count; f32 price; };
static Array<Item> items;
-->

```cpp
print("%.2f\n", items[7].price);
```

Built without a build type, or as `Debug`, the program stops at that line and says which check failed (the path is cut short here):

```console
$ ./build/hello
3 items worth 19.50
rounded up: 20
.../oat-src/include/oat/array.h:133: oat assert failed: i < len
Aborted
```

In a `Release` build the check is gone, and the program prints whatever was in memory past the end of the array:

```console
$ ./build-release/hello
3 items worth 19.50
rounded up: 20
0.00
```

Use a build with asserts while developing, and `Release` to ship. For everyday work `Debug` is the one to configure: unlike a build with no type, it gives a debugger the line numbers it needs and optimizes oat's side. Take the `items[7]` line out of `main.cpp` again.

<details>
<summary>On Windows</summary>

Visual Studio's build folders hold every build type at once, and you choose when you build, not when you configure:

```powershell
cmake --build build --config Release
.\build\Release\hello.exe
```

`OAT_OPTIMIZE_IN_DEBUG` has no effect with Visual Studio's compiler.

</details>

## The build folder

Everything the build makes is under `build`, and nothing outside it is touched:

```text
build/
├── hello                 the program (hello.exe on Windows)
├── CMakeCache.txt        what CMake found out, and your -D options
├── CMakeFiles/           objects, the precompiled header
└── _deps/
    ├── oat-src/          oat's source, as downloaded
    └── oat-build/        liboat.a
```

Starting over is therefore cheap: delete `build` and run the two `cmake` commands again. Start over when you change compiler, when a `-D` option does not seem to take, or when an error makes no sense. It is rarely needed otherwise.

## In short

| | |
| --- | --- |
| `oat_use(app LINT src)` | Links `oat::core`, precompiles `<oat/oat.h>`, checks the sources under `src` on every build |
| `oat_use(app tui math os)` | The same, with more libraries; each must be switched on before oat is fetched |
| `target_precompile_headers` | How a system header such as `<math.h>` reaches your sources |
| `#include "inventory.h"` | Allowed: your own headers, with quotes and an extension |
| `add_executable` | Where a new source file is listed |
| `-DCMAKE_BUILD_TYPE=` | `Debug`: asserts on, your code unoptimized. `Release`: asserts off, everything optimized |
| Delete `build` | Starts the build from nothing |

---

Next: [When it does not build](05-when-it-does-not-build.md)
