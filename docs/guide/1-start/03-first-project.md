# Your first project

A folder, two files and three commands: a program that builds against oat and prints a line.

This chapter assumes the tools from [the last one](02-tools.md) are installed. Everything here is typed by hand so that you see each piece once; nothing is generated for you.

## Make the folder

Create a folder called `hello` anywhere you like, with a `src` folder inside it. When this chapter is done it will hold two files:

```text
hello/
├── CMakeLists.txt     how to build the program
└── src/
    └── main.cpp       the program
```

## The build file

`CMakeLists.txt` tells CMake where to get oat and what to build. Make a file of that name in the `hello` folder and type this in:

```cmake file=hello/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(hello LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)   # the core only; the OS layer comes later
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(hello src/main.cpp)
oat_use(hello LINT src)
target_precompile_headers(hello PRIVATE <stdio.h>)
```

Line by line:

| Line | What it does |
| --- | --- |
| `cmake_minimum_required`, `project` | Every CMake project starts with these two. `3.29` is the oldest CMake oat accepts. |
| `set(OAT_BUILD_OS OFF)` | oat is several libraries. This turns off the one that needs SDL3, so there is nothing else to install. [The operating system](../4-os/README.md) shows when to turn it back on. |
| `FetchContent_...` | Downloads oat at the release `v0.2.4` into the build folder and adds it to this build. |
| `add_executable` | The program is called `hello` and is made from `src/main.cpp`. |
| `oat_use(hello LINT src)` | Sets `hello` up to use oat. [The next chapter](04-how-the-build-works.md) takes this line apart. |
| `target_precompile_headers` | Makes `printf` available to the program. Also explained in the next chapter. |

> [!IMPORTANT]
> Leave out `set(OAT_BUILD_OS OFF)` and the first command below stops with `Could not find a package configuration file provided by "SDL3"`. That is the most common first error with oat, and [the troubleshooting chapter](05-when-it-does-not-build.md) starts with it.

## The program

The program is one file, `main.cpp`, in the `src` folder:

```cpp file=hello/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();

  Array<u32> squares;
  OAT_DEFER(squares.free(h));
  for (u32 i = 1; i <= 5; ++i) squares.push(i * i, h);

  StrBuf line;
  OAT_DEFER(line.free(h));
  for (u32 n : squares) line.appendf(h, "%u ", n);

  printf("hello from oat: %s\n", line.c_str());
  return 0;
}
```

There is no `#include` at the top, and that is not a mistake: `oat_use` already put oat's headers in front of every source file of `hello`.

## Build it and run it

Open a terminal in the `hello` folder and run three commands. The first reads `CMakeLists.txt` and downloads oat, which is called *configuring*; the second compiles; the third runs the program.

```bash
cmake -S . -B build
cmake --build build
./build/hello
```

<details>
<summary>On Windows</summary>

Visual Studio puts the program in a folder named after the kind of build, so the last command is different:

```powershell
cmake -S . -B build
cmake --build build
.\build\Debug\hello.exe
```

Visual Studio also needs exceptions turned off by hand. Add these three lines to `CMakeLists.txt`, straight after the `project(...)` line; [the platform notes](../7-shipping/03-platforms.md) say why.

```cmake
if(MSVC)
  string(REPLACE "/EHsc" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
endif()
```

</details>

The second command prints a line for each step. On Linux and macOS it looks like this:

```console
$ cmake --build build
[ 14%] oat lint: /home/you/hello/src
[ 14%] Built target hello_oat_lint
[ 28%] oat lint: include/oat
[ 28%] Built target oat_self_lint
[ 42%] Building CXX object _deps/oat-build/CMakeFiles/oat.dir/src/oat.cpp.o
[ 57%] Linking CXX static library liboat.a
[ 57%] Built target oat
[ 71%] Building CXX object CMakeFiles/hello.dir/cmake_pch.hxx.gch
[ 85%] Building CXX object CMakeFiles/hello.dir/src/main.cpp.o
[100%] Linking CXX executable hello
[100%] Built target hello
```

And the program prints one line:

```console run=hello
$ ./build/hello
hello from oat: 1 4 9 16 25
```

If you got that line, oat works on your machine. If you got an error instead, find it in [When it does not build](05-when-it-does-not-build.md).

## What the program did

![The array squares is three fields on the stack that point at eight slots on the heap; five of them hold 1, 4, 9, 16 and 25.](../../images/guide/hello-memory.svg "After the loop: squares is 16 bytes on the stack, and its elements live in a block that h handed out.")

Ten lines, and four of oat's ideas are already in them.

**`Allocator h = heap();`** Nothing in oat gets memory on its own. An `Allocator` is where memory comes from, and `heap()` is the ordinary one, backed by `malloc`. You make it once and pass it along.

**`squares.push(i * i, h);`** An `Array<u32>` is a growable list of `u32`, oat's name for an unsigned 32-bit number. Because `push` may need more room, it takes the allocator as its last argument. Every oat call that can grow something does, so a glance at a line tells you whether it can allocate.

**`OAT_DEFER(squares.free(h));`** oat's containers have no destructor: nothing is freed behind your back when a variable goes out of scope. You free a container with a call, and `OAT_DEFER` schedules that call for the end of the enclosing `{ }`, however the function leaves it. Writing the `OAT_DEFER` on the line after the declaration is the habit to form.

**`line.appendf(h, "%u ", n);`** A `StrBuf` is a growable string, and `appendf` adds to it with the same `%` formats as `printf`. Here the allocator comes first, because the values to format have to come last. The text is read back with `c_str()`.

[Thinking in oat](../2-thinking/README.md) is a whole guide about why the library is built this way. For now it is enough to have seen it work.

## Three things to try

<!-- prelude
static Array<u32> squares;
-->

Change one thing at a time, then run `cmake --build build` and `./build/hello` again.

**1. Watch the array grow.** Print the array's `len` (how many elements it holds) and `cap` (how many it has room for) after the loop, then change the `5` in the loop to `9`:

```cpp
printf("len %u, cap %u\n", squares.len, squares.cap);
```

With five elements you will see `len 5, cap 8`; with nine, `len 9, cap 16`. The array asked `h` for a bigger block when the ninth did not fit.

**2. Pass the allocator the wrong way.** Change the `push` line to call `heap()` in place of naming `h`:

```cpp fails="cannot bind non-const lvalue reference"
for (u32 i = 1; i <= 5; ++i) squares.push(i * i, heap());
```

The compiler refuses, with `cannot bind non-const lvalue reference of type 'oat::Allocator&' to an rvalue`. Calls that grow take the allocator by reference, so it has to be a variable: that is why the program starts with `Allocator h = heap();`. Put `h` back.

**3. Break a rule.** Add `#include <vector>` as the first line of `main.cpp` and build. The build stops before the compiler even runs:

```console
$ cmake --build build
/home/you/hello/src/main.cpp:1: oat lint: #include <vector>
CMake Error at build/_deps/oat-src/tools/check_oat.cmake:51 (message):
  oat lint: 1 violation(s); use oat's names instead of std:: (Str, Span,
  Option, none, Result, err, Expected, Atomic, oat::move, oat::forward)
```

That is the `LINT src` part of `oat_use` at work. Remove the line again. What the lint checks, and why, is the subject of the next chapter.

---

Next: [What `oat_use` set up](04-how-the-build-works.md)
