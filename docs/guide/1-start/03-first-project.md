# Your first project

Make a folder with two files, run three commands, and get a program that builds against oat and prints a line.

This chapter assumes you have installed the tools from [Install the tools](02-tools.md). Everything here is typed by hand so that you see each piece once; nothing is generated for you.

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
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(hello src/main.cpp)
oat_use(hello LINT src)
```

Here is what each line does:

| Line | What it does |
| --- | --- |
| `cmake_minimum_required`, `project` | Every CMake project starts with these two. The version is the oldest CMake oat accepts. |
| `set(OAT_BUILD_OS OFF)` | oat is several libraries. This turns off the one that needs SDL3, so there is nothing else to install. [The operating system](../4-os/README.md) shows when to turn it back on. |
| `FetchContent_...` | Downloads the oat release named by `GIT_TAG` into the build folder and adds it to this build. |
| `add_executable` | The program is called `hello` and is made from `src/main.cpp`. |
| `oat_use(hello LINT src)` | Sets `hello` up to use oat. [The next chapter](04-how-the-build-works.md) takes this line apart. |

> [!IMPORTANT]
> Leave out `set(OAT_BUILD_OS OFF)` and `cmake -S . -B build` stops with `Could not find a package configuration file provided by "SDL3"`. That is the most common first error with oat, and [the troubleshooting chapter](05-when-it-does-not-build.md) starts with it.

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

  print("hello from oat: %s\n", line);
  return 0;
}
```

There is no `#include` at the top: `oat_use` already put oat's headers in front of every source file of `hello`.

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

`cmake --build build` prints a line for each step. On Linux and macOS it looks like this:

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

The program prints one line:

```console run=hello
$ ./build/hello
hello from oat: 1 4 9 16 25
```

If you got that line, oat works on your machine. If you got an error instead, find it in [When it does not build](05-when-it-does-not-build.md).

## What the program did

![The array squares is three fields on the stack that point at eight slots on the heap; five of them hold 1, 4, 9, 16 and 25.](../../images/guide/hello-memory.svg "After the loop: squares is 16 bytes on the stack, and its elements live in a block that h handed out.")

The program uses four of oat's conventions.

**`Allocator h = heap();`** An `Allocator` hands out memory, and `heap()` is the ordinary one, backed by `malloc`. You make it once and pass it along.

**`squares.push(i * i, h);`** An `Array<u32>` is a growable list of `u32`, oat's name for an unsigned 32-bit number. Because `push` may need more room, it takes the allocator as its last argument. Every oat call that can grow something takes one, so a glance at a line tells you whether it can allocate.

**`OAT_DEFER(squares.free(h));`** oat's containers have no destructor: nothing is freed when a variable goes out of scope. You free a container with a call, and `OAT_DEFER` schedules that call for the end of the enclosing `{ }`, however the function leaves it. Writing the `OAT_DEFER` on the line after the declaration is the habit to form.

**`line.appendf(h, "%u ", n);`** A `StrBuf` is a growable string, and `appendf` adds to it with the same `%` formats as `printf`. Here the allocator comes first, because the values to format have to come last. `print` writes to the terminal with the same formats and takes the `StrBuf` itself for `%s`.

[Thinking in oat](../2-thinking/README.md) explains why the library is built this way.

## Three things to try

<!-- prelude
static Array<u32> squares;
-->

Change one thing at a time, then run `cmake --build build` and `./build/hello` again.

**1. Watch the array grow.** Print the array's `len` (how many elements it holds) and `cap` (how many it has room for) after the loop, then change the `5` in the loop to `9`:

```cpp
print("len %u, cap %u\n", squares.len, squares.cap);
```

With five elements you will see something like `len 5, cap 8`. With nine, `cap` is larger again: the array asked `h` for a bigger block when an element did not fit.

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

The `LINT src` part of `oat_use` asked for that check, called the lint, which reads the files under `src` before they are compiled. Remove the `#include` line again. [What `oat_use` set up](04-how-the-build-works.md) says what the lint checks, and why.

---

Next: [What `oat_use` set up](04-how-the-build-works.md)
