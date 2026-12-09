# When it does not build

Find the error you are looking at, read what caused it in one sentence, and fix it.

Every message in this chapter was produced by doing the wrong thing on purpose, with GCC; Clang and Visual Studio word the compiler's own messages differently, but the text that comes from oat is the same everywhere. Long lines are wrapped here, and long paths cut short with `...`. Search the page for a few words of your error, or start from the table below.

## Which stage stopped

![A build has four stages, and each prints a different prefix when it fails. CMake configuring prints CMake Error at. The lint prints oat lint with a file and a line. The compiler prints a file, a line, a column and error. The running program prints oat assert failed.](../../images/guide/start-error-stages.svg "The first words of an error say which stage stopped, and so which section of this chapter to read.")

Read the *first* error, not the last. One mistake often produces a screen of follow-on messages, and the lines from `gmake` or `ninja` at the bottom only repeat that something failed.

| The output contains | Go to |
| --- | --- |
| `configuration file provided by "SDL3"` | [SDL3 was not found](#sdl3-was-not-found) |
| `CMake 3.29 or higher is required` | [CMake is too old](#cmake-is-too-old) |
| `Unknown CMake command "oat_use"` | [`oat_use` is not known](#oat_use-is-not-known) |
| `this build of oat has no library` | [A library was not built](#a-library-was-not-built) |
| `no single OS backend`, `INTERFACE_OAT_OS_BACKEND`, `unavailable on Windows` | [The OS backend](#the-os-backend) |
| `oat lint:` | [The lint](#the-lint) |
| `no template named 'expected'` | [The compiler is too old](#the-compiler-is-too-old) |
| `was not declared in this scope` | [A C function is not declared](#a-c-function-is-not-declared) |
| `cannot bind non-const lvalue reference` | [The allocator is not a variable](#the-allocator-is-not-a-variable) |
| `must be movable with memcpy`, `never run element destructors` | [The element type is not plain data](#the-element-type-is-not-plain-data) |
| `raw-byte hash keys` | [The key type has padding or a float](#the-key-type-has-padding-or-a-float) |
| `exception handling disabled`, `not permitted with '-fno-rtti'` | [Exceptions and RTTI are off](#exceptions-and-rtti-are-off) |
| `cannot convert 'std::unexpected<oat::Error>'` | [`OAT_TRY` outside a `Result` function](#oat_try-outside-a-result-function) |
| `ignoring return value` | [A `Result` was dropped](#a-result-was-dropped) |
| `cannot be used as a function`, `invalid use of non-static member function` | [`len` or `len()`](#len-or-len) |
| `oat assert failed: out of memory` | [Out of memory](#out-of-memory) |
| any other `oat assert failed:` | [An assert fired](#an-assert-fired) |

## CMake stops

These errors come from `cmake -S . -B build`, before anything is compiled. They start with `CMake Error`.

### SDL3 was not found

```console
CMake Error at build/_deps/oat-src/CMakeLists.txt:113 (find_package):
  Could not find a package configuration file provided by "SDL3" with
  any of the following names:

    SDL3Config.cmake
    sdl3-config.cmake
```

oat builds its `sdl3` OS backend unless told otherwise, and that needs SDL3 installed. If you do not use `<oat/os.h>`, put `set(OAT_BUILD_OS OFF)` above `FetchContent_Declare`. If you do, [Choosing a backend](../4-os/01-backends.md) shows how to install SDL3 or switch to the `posix` backend.

### CMake is too old

```console
CMake Error at CMakeLists.txt:1 (cmake_minimum_required):
  CMake 3.29 or higher is required.  You are running version 3.28.3
```

Install a newer CMake; [Install the tools](02-tools.md#ubuntu-2404-two-tools-are-one-version-short) has the commands. Lowering the number in your own `CMakeLists.txt` only moves the error into oat's.

### `oat_use` is not known

```console
CMake Error at CMakeLists.txt:5 (oat_use):
  Unknown CMake command "oat_use".
```

`oat_use` exists once oat has been added to the build. Move the line below `FetchContent_MakeAvailable(oat)`.

### A library was not built

```console
CMake Error at build/_deps/oat-src/cmake/oatUse.cmake:18 (message):
  oat_use(hello tui): this build of oat has no library oat::tui
```

`oat_use(hello tui)` names a library that is off. Turn it on above `FetchContent_Declare`, here with `set(OAT_BUILD_TUI ON)`. The same message with a name such as `oat::core` means the word is not one `oat_use` takes: the words it takes are `tui`, `math`, `net`, `os`, `sdl3` and `posix`.

### The OS backend

```console
  oat_use(hello os): this build of oat has no single OS backend; name
  sdl3 or posix
```

`os` means "the one backend this build has", and this build has none, or both. Turn on exactly one of `OAT_BUILD_OS` and `OAT_BUILD_POSIX`.

```console
CMake Error: The INTERFACE_OAT_OS_BACKEND property of "oat_posix" does
not agree with the value of OAT_OS_BACKEND already determined
for "hello".
```

The target links both `oat::sdl3` and `oat::posix`. A program has one OS backend; remove the other.

```console
  OAT_BUILD_POSIX is unavailable on Windows: the posix backend is for
  Linux and macOS.  Use the sdl3 backend (OAT_BUILD_OS) instead.
```

On Windows, turn on `OAT_BUILD_OS` in place of `OAT_BUILD_POSIX`. A project that must build everywhere chooses its backend by platform, and [Choosing a backend](../4-os/01-backends.md) shows how.

## The lint

The lint is the check of your sources that `LINT src` in `oat_use` turns on. It runs before the compiler and names a file and a line. It prints the offending line with any `;` shown as `_`.

```console
/home/you/hello/src/main.cpp:1: oat lint: #include <vector>
/home/you/hello/src/main.cpp:4: oat lint: // was: std::vector<int> v_
/home/you/hello/src/main.cpp:8: oat lint:   return (int)n.value()_
CMake Error at build/_deps/oat-src/tools/check_oat.cmake:54 (message):
  oat lint: 3 violation(s); use oat's names instead of std:: (Str, Span,
  Option, none, Result, err, Expected, Atomic, oat::move, oat::forward,
  memcpy, bit_width)
```

| The line has | Cause | Fix |
| --- | --- | --- |
| `#include <...>` | Sources include nothing: oat's headers are already there. | Delete it. For a system header, add it to `target_precompile_headers`. |
| `#include "name"` with no extension | It is a standard header in quotes. | Delete it, as for `#include <...>`. |
| `std::` or `using namespace std` | Project code uses oat's names. | `Str` for `std::string_view`, `Array` for `std::vector`; the whole list is in [the reference for `oat/base.h`](../../reference/base.md#standard-library-aliases). |
| `std::` in a comment | The lint reads comments too. | Reword the comment. |
| `.value()` or `->value()` | On an error it would end the program. | `if (n)` first, then `*n`. |

## The compiler stops

These errors start with `file:line:column: error:`. Template errors arrive with a stack of `required from` lines; the one that names your file is where to look.

### The compiler is too old

```console
include/oat/base.h:166:23: error: no template named 'expected' in
namespace 'std'
```

The compiler or its standard library predates C++23's `std::expected`: here it is Clang 18. Use a compiler from [the table of supported versions](01-what-is-oat.md#where-it-runs), and check which one CMake picked on the first line of its output.

### A C function is not declared

```console
src/main.cpp:4:13: error: 'sqrtf' was not declared in this scope
```

oat's headers do not bring in the C library's. Add the header to the precompiled ones in `CMakeLists.txt`, with `target_precompile_headers(hello PRIVATE <math.h>)`. Do not add an `#include` to the source file: the lint would reject it.

### The allocator is not a variable

```cpp fails="cannot bind non-const lvalue reference"
Array<u32> squares;
squares.push(1, heap());
```

```console
error: cannot bind non-const lvalue reference of type 'oat::Allocator&'
to an rvalue of type 'oat::Allocator'
```

Calls that grow take the allocator by reference. Make it a variable once, `Allocator h = heap();`, and pass `h`.

### The element type is not plain data

```cpp decl
struct Texture {
  u32 id;
  ~Texture() { }
};
```

```cpp fails="oat containers never run element destructors"
Array<Texture> textures;
textures.push(Texture{1}, h);
```

```console
error: static assertion failed: oat container elements must be movable
with memcpy (see oat::is_relocatable)
error: static assertion failed: oat containers never run element
destructors; give the type an explicit destroy()
```

A container moves its elements as raw bytes and never calls a destructor, so it refuses a type that has a destructor, a copy constructor of its own, or a member that has one. GCC reports a destructor with both messages. Remove the destructor and release the resource with a function you call; [Plain-data containers](../2-thinking/03-plain-data.md) shows the pattern.

### The key type has padding or a float

```cpp decl
struct Tile {
  u8 layer;
  u32 x;
};
```

```cpp fails="raw-byte hash keys must have no padding and no floats"
Map<Tile, u32> cost;
cost.insert(Tile{0, 1}, 5, h);
```

```console
error: static assertion failed: raw-byte hash keys must have no padding
and no floats; specialize oat::KeyTraits for this key type
```

A `Map` hashes the bytes of its key. `Tile` has three unused bytes between `layer` and `x`, and their contents are not defined, so two equal tiles could hash differently. Make the fields fill the struct (`u32 layer`), or specialize `oat::KeyTraits` for the type, as [Maps and sets](../3-core/03-maps-and-sets.md) shows.

### Exceptions and RTTI are off

```cpp fails="exception handling disabled"
throw 1;
```

```console
error: exception handling disabled, use '-fexceptions' to enable
error: 'dynamic_cast' not permitted with '-fno-rtti'
```

Everything that links oat is compiled without exceptions and without run-time type information. Do not add `-fexceptions` or `-frtti` back. Return a `Result` in place of throwing, and keep a kind field in the struct in place of `dynamic_cast`.

### `OAT_TRY` outside a `Result` function

```cpp decl fails="cannot convert"
int main() {
  OAT_TRY(n, parse_int("42"));
  return (int)n;
}
```

```console
error: cannot convert 'std::unexpected<oat::Error>' to 'int' in return
```

`OAT_TRY` returns the error to the caller, so it only fits in a function that itself returns a `Result`; [Errors and asserts](../2-thinking/05-errors-and-asserts.md) explains `OAT_TRY` and `Result`. In `main`, test the result with `if`:

```cpp
Result<i64> n = parse_int("42");
if (n) print("%d\n", *n);
```

### A `Result` was dropped

```cpp fails="ignoring return value"
parse_int("42");
```

```console
warning: ignoring return value of 'oat::Result<long int>
oat::parse_int(Str)', declared with attribute 'nodiscard'
[-Wunused-result]
```

This is a warning. Build with `-Werror=unused-result` to make it an error. The call can fail, and its result was not checked. Store the result and test it, or write `(void)` in front of the call to say that you mean it.

### `len` or `len()`

```cpp fails="cannot be used as a function"
Array<u32> squares;
u32 n = squares.len();
```

```console
error: expression cannot be used as a function
error: invalid use of non-static member function 'oat::u32
oat::Map<K, V>::len() const'
```

`Array` and `StrBuf` have a field, `squares.len`. `Map`, `Set`, `Pool` and `BitSet` have a function: `ages.len()`, for a `Map` called `ages`. The first message comes from a `()` too many, the second from a `()` too few.

## The program stops

These errors appear when the program runs, on its error output, and the program ends at once.

### An assert fired

```console
.../oat-src/include/oat/array.h:133: oat assert failed: i < len
Aborted
```

An `OAT_ASSERT` found a broken precondition and stopped the program: here, an index past the end of an array. The file and line are where the check is, inside oat, not where your mistake is. A debugger shows the way back to your code, if the build was configured with `-DCMAKE_BUILD_TYPE=Debug` so that it has line numbers. With GDB, type `gdb ./build/hello`, then `run`, then `bt` (LLDB on macOS takes the same three commands). Here are the last three frames, shortened:

```console
#5  oat::assert_fail (...) at .../oat-src/src/core/base.cpp:24
#6  oat::Array<unsigned int>::operator[] (this=..., i=5)
    at .../oat-src/include/oat/array.h:133
#7  main () at /home/you/hello/src/main.cpp:8
```

Frame 7 is the line to fix, and frame 6 says the index was 5. Asserts exist only in builds without `NDEBUG`; [What `oat_use` set up](04-how-the-build-works.md#debug-and-release) shows what a Release build does with the same bug. [Debugging](../7-shipping/02-debugging.md) goes further.

### Out of memory

```console
.../oat-src/src/core/memory.cpp:112: oat assert failed: out of memory
```

The system refused an allocation. oat treats that as fatal in every build, so no call ever hands you a null pointer to check. Check the requested size first: a count that went below zero wraps round to four billion. The `bt` command shown in [An assert fired](#an-assert-fired) shows what was asked for.

## In short

| When | Do |
| --- | --- |
| Anything fails | Read the first error, and note which stage printed it |
| `CMake Error` | Fix `CMakeLists.txt` or the tools; nothing has been compiled yet |
| `oat lint:` | Go to the file and line it names; the rule is one of four |
| `static assertion failed: oat ...` | The message is a rule of oat's; the `required from` line with your file is the place |
| `oat assert failed:` | Run it in a debugger and read the backtrace up to your own code |
| Nothing makes sense | Delete `build` and configure again |

---

Next: [Thinking in oat](../2-thinking/README.md)
