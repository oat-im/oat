# Errors are values

How an oat function says it failed, how you pass a failure up in one line, and what an assert is for.

A file that is missing, text that is not a number, a connection that drops: these happen in correct programs, and a function has to be able to say so. oat has no exceptions. A function that can fail returns a `Result`, which holds either its answer or the reason there is none. This chapter covers `Result`, its small relative `Option`, and the separate tool for mistakes in the code itself: the assert.

## A result is a value or an error

`parse_int` turns text into a number. Its return type is `Result<i64>`: an `i64` if the text was a number, an `Error` if it was not. You test it, then read whichever half is there.

```cpp
Result<i64> parsed = parse_int("42");
if (parsed) {
  printf("the number is %d\n", static_cast<int>(*parsed));
} else {
  printf("not a number: %s\n", error_name(parsed.error()));
}
```

![A function that can fail returns a Result. If the test succeeds there is a value, read with a star. If it fails there is an error, read with error(), which is usually returned to the caller. OAT_TRY does the test, the return and the read in one line.](../../images/guide/result-flow.svg "Test it, then read the value with `*r` or the reason with `r.error()`.")

That is the whole interface: `if (r)`, `*r` (or `r->field`), and `r.error()`. `error_name` turns an error into text to print. Reading `*r` without testing first is a bug, in the same way as following a pointer without checking it.

> [!IMPORTANT]
> `Result` is the standard `std::expected` under another name, so it also has a `.value()` function. Never call it. On an error it would throw an exception, and with exceptions off that ends the program. The lint that `oat_use` sets up rejects any source file that contains it.

## Writing a function that can fail

To fail, return `err(...)` with one of the `Error` codes. To succeed, return the answer. This program, the `src/main.cpp` of a new project, turns `"640x480"` into a count of pixels and refuses everything else. `split_once` cuts a `Str` in two at the first `x`, and returns false if there is none.

```cpp file=thinking-errors/src/main.cpp
using namespace oat;

// "640x480" becomes 307200. Anything else is an error.
static Result<u32> pixel_count(Str text) {
  Str left, right;
  if (!split_once(text, 'x', &left, &right)) {
    return err(Error::InvalidArgument);
  }

  OAT_TRY(width, parse_int(left));
  OAT_TRY(height, parse_int(right));
  bool sane = width >= 1 && width <= 16384 &&
              height >= 1 && height <= 16384;
  if (!sane) return err(Error::OutOfRange);

  return static_cast<u32>(width * height);
}

int main() {
  const char* inputs[] = {"640x480", "640", "640xabc", "0x480",
                          "640x99999999999999999999"};
  for (const char* input : inputs) {
    Result<u32> pixels = pixel_count(input);
    if (pixels) {
      printf("%-26s %u pixels\n", input, *pixels);
    } else {
      printf("%-26s error: %s\n", input,
             error_name(pixels.error()));
    }
  }
  return 0;
}
```

<details>
<summary>The build file</summary>

```cmake file=thinking-errors/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(pixels LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(pixels src/main.cpp)
oat_use(pixels LINT src)
target_precompile_headers(pixels PRIVATE <stdio.h>)
```

</details>

```console run=thinking-errors
$ ./build/pixels
640x480                    307200 pixels
640                        error: InvalidArgument
640xabc                    error: InvalidArgument
0x480                      error: OutOfRange
640x99999999999999999999   error: OutOfRange
```

`pixel_count` fails in four places and has one line of error handling per place. Two of them it wrote itself. The other two are the `OAT_TRY` lines.

## Passing a failure up: `OAT_TRY`

Most of the time a function cannot do anything about a failure below it except stop and report the same failure to its own caller. `OAT_TRY(name, expression)` is that, in one line:

- it evaluates the expression, which must be a `Result`;
- if it holds an error, the enclosing function returns that error at once;
- otherwise `name` is declared and refers to the value.

So after `OAT_TRY(width, parse_int(left));` the next line can use `width` as a plain `i64`. In the last row of the output, `parse_int` found a number too big for 64 bits, and its `OutOfRange` travelled through `pixel_count` to `main` without `pixel_count` saying a word about it. When a function can do something about a failure, such as fall back to a default, it tests the result with `if` instead.

![main calls pixel_count with the text 640xabc, which calls parse_int on abc. parse_int returns an InvalidArgument error. The OAT_TRY line in pixel_count returns that same error to main, skipping the rest of the function, and main tests the result and prints it.](../../images/guide/thinking-try-chain.svg "An error travels up through each `OAT_TRY` until a function decides what to do about it.")

`OAT_TRY` expands to several statements, which gives it two restrictions.

**The enclosing function must itself return a `Result`.** In `main`, or in any function that returns something else, the hidden `return` does not fit, and GCC says so with `cannot convert 'std::unexpected<oat::Error>' to 'int' in return`:

```cpp decl fails
int pixels_or_zero(Str text) {
  OAT_TRY(n, parse_int(text));
  return static_cast<int>(n);
}
```

The usual shape is a `main` that does nothing but call a function returning `Result<void>` and report what came back.

**It cannot be the whole body of an `if` or a loop without braces.** `if (ready) OAT_TRY(n, parse_int(text));` puts only the first of its statements under the `if`. Write the braces.

## Functions with nothing to return

A function that can fail and has no answer returns `Result<void>`. Success is `return {};`. Its caller passes a failure up with `OAT_TRY_VOID`, which has no name to declare:

```cpp decl
[[nodiscard]] static Result<void> check_name(Str name) {
  if (name.empty()) return err(Error::InvalidArgument);
  if (name.size() > 32) return err(Error::OutOfRange);
  return {};   // success, with nothing to hand back
}

static Result<u32> add_player(Str name) {
  OAT_TRY_VOID(check_name(name));
  return 1;    // the new player's number
}
```

The `[[nodiscard]]` in front of `check_name` asks the compiler to warn when a caller drops the result on the floor. Every oat function that returns a `Result` has it; put it on yours. Then make the warning an error with one more line at the end of `CMakeLists.txt`, and a forgotten check cannot be built:

```cmake
# GCC and Clang
target_compile_options(pixels PRIVATE -Werror=unused-result)
```

```cpp fails
check_name("Ada");
```

When a failure really does not matter, say so with `(void)`, which reads as "I know, and I mean it":

```cpp
(void)check_name("Ada");
```

## The error codes

`Error` is a short, fixed list, not a class hierarchy and not a string. `error_name` gives its text.

| Code | Typical meaning |
| --- | --- |
| `InvalidArgument` | The input is malformed: text that is not a number, a bad path. |
| `OutOfRange` | Well formed, but too big or too small. |
| `NotFound`, `AlreadyExists` | The file, key or name is not there, or already is. |
| `PermissionDenied`, `Io` | The operating system refused, or the device failed. |
| `EndOfStream` | There is no more to read. |
| `Timeout`, `WouldBlock` | Not finished yet: try again later. |
| `Unsupported`, `Unknown` | This platform cannot do it, or the cause is unclear. |

A small code is enough for a program to decide what to do next. When a person needs the detail, the OS library keeps the system's own message for the last failure; [Choosing a backend](../4-os/01-backends.md) shows where.

## Something or nothing: `Option`

When the absence of an answer is ordinary and needs no reason, the type is `Option<T>`: a value, or `none`.

```cpp decl
static Option<u32> index_of(Span<const u32> values, u32 want) {
  for (u32 i = 0; i < values.size(); ++i) {
    if (values[i] == want) return i;
  }
  return none;
}
```

```cpp
u32 primes[] = {2, 3, 5, 7};
Option<u32> where = index_of(primes, 5);
if (where) printf("found at index %u\n", *where);
```

It is tested and read like a `Result`, without the `error()`. Functions that look something up in a container return a pointer for the same purpose: `Map::find` and `Pool::get` give `nullptr` for "not there".

## Why not exceptions

oat is compiled with exceptions switched off, and so is every program that links it. `throw`, `try` and `catch` do not compile:

```cpp fails
throw Error::Io;
```

```console
error: exception handling disabled, use '-fexceptions' to enable
```

The reason is the first chapter of this guide. Nothing in oat frees itself, so cleanup is a line you write, and a line you write only runs if control reaches it. With exceptions, any call might leave the function by a path that is not in its text. Without them, the only ways out are the `return` statements you can see, including the one inside `OAT_TRY`, and `OAT_DEFER` covers all of them. The function's type also tells the whole truth: if it can fail it returns a `Result`, and the compiler notices when you ignore one.

## Asserts are for bugs

A `Result` is for things that can happen when the program is right. An assert is for things that can happen only when the program is wrong: an index past the end, an empty list where the caller promised one element. There is no sensible error to return for those, so an assert stops the program on the spot, where a debugger can show you why.

```cpp decl
static u32 average(Span<const u32> values) {
  OAT_ASSERT(!values.empty());   // an empty list is a bug
  u32 sum = 0;
  for (u32 v : values) sum += v;
  return sum / static_cast<u32>(values.size());
}
```

```console
/home/you/stats/src/main.cpp:4: oat assert failed: !values.empty()
Aborted
```

| Macro | Checked in | Use it for |
| --- | --- | --- |
| `OAT_ASSERT(cond)` | Debug builds | What must be true if the code is right. Costs nothing in a release build. |
| `OAT_ASSERT_MSG(cond, "text")` | Debug builds | The same, printing your text instead of the condition. |
| `OAT_CHECK(cond)` | Every build | Checks that must never be skipped. oat uses it for sizes past 32 bits. |
| `OAT_UNREACHABLE()` | Debug builds | "Control cannot get here", after a `switch` that covers every case. A release build takes your word for it. |

oat's own asserts are the same kind: `a[i]` with `i` past the end stops a debug build with the file and line. To send assert messages somewhere other than the terminal, such as a log file or a dialog, install a function with `set_assert_handler`. Running out of memory goes through the same handler, and the program aborts after it returns.

## In short

| Write | Meaning |
| --- | --- |
| `Result<T> f(...)` | `f` can fail. It returns a `T` or an `Error`. |
| `return err(Error::NotFound);` | Fail. |
| `if (r)`, `*r`, `r.error()` | Test, read the value, read the reason. Never `.value()`. |
| `OAT_TRY(x, f());` | `x` is the value, or this function returns the error. Only in a function that returns a `Result`. |
| `Result<void>`, `return {};`, `OAT_TRY_VOID(f());` | The same for functions with no answer. |
| `Option<T>`, `none` | Something or nothing, with no reason needed. |
| `OAT_ASSERT(cond);` | A bug detector, not error handling. |

---

Next: [The standard library, as oat spells it](06-oat-names.md)
