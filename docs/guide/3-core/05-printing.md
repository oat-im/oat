# Printing and formatting

Print values with `print`, build text with `appendf` and `format_into`, and see why a `Str` must not go to C's `printf`.

oat formats text with the directives of C's `printf`: `%s`, `%d`, `%5.2f`. What differs is where the type comes from. In C the directive states the type and the argument has to match it. Here the argument's own type is used, and the compiler checks that the directive fits it. The functions are in [`oat/str.h`](../../../include/oat/str.h). This chapter assumes [Strings and text](04-strings.md).

## The smallest use

```cpp
Str name = "Mina";
u64 score = 4200;
f32 seconds = 61.25f;
print("%s scored %u in %.1f s\n", name, score, seconds);   // Mina scored 4200 in 61.2 s
```

![The call print with the format "%s scored %u in %.1f s" and the arguments name, score and seconds. Each directive takes the next argument: %s takes name, a Str, and prints exactly size() bytes; %u takes score, a u64, with no length letters; %.1f takes seconds, an f32, with one digit after the point.](../../images/guide/core-print.svg "Each directive takes the next argument, and the argument's type decides how it is read.")

`print` writes to standard output. Each directive in the format takes the next argument, in order.

## What each directive takes

| Directive | Takes | Prints |
| --- | --- | --- |
| `%s` | `Str`, `StrBuf`, `const char*` | The text. For a `Str`, exactly `size()` bytes. |
| `%s` | `bool` | `true` or `false`. |
| `%d`, `%i`, `%u` | An integer of any width, `bool`, `char` | The number in decimal. |
| `%x`, `%X`, `%o`, `%b` | An integer of any width | Hexadecimal, octal or binary. |
| `%c` | `char`, or an integer | The character. An integer is a Unicode code point and is written as UTF-8. |
| `%f`, `%e`, `%g` | `f32`, `f64` | The number, as `printf` prints it. |
| `%p` | A pointer | The address. |
| `%%` | Nothing | A percent sign. |

An integer directive needs no length letters. `%u` prints a `u8` and a `u64` alike, so the `%llu`, `%zu` and `PRIu64` of C are not needed. They are accepted and ignored, so a format copied from C code still works.

`%d` and `%u` both print a signed value with its sign and an unsigned value without one. Which of the two you write does not change the output.

## Width, precision and flags

What goes between the `%` and the letter is what `printf` has. The program prints one row for each:

<details>
<summary>The build file for this program</summary>

```cmake file=core-format/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_format LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(format src/main.cpp)
oat_use(format LINT src)
```

</details>

```cpp file=core-format/src/main.cpp
using namespace oat;

int main() {
  Str name = "Mina";
  u32 score = 4200;
  f64 ratio = 0.98765;

  print("[%8s]   a width pads on the left\n", name);
  print("[%-8s]   a minus pads on the right\n", name);
  print("[%.2s]         a precision cuts text short\n", name);
  print("[%8u]   numbers take a width too\n", score);
  print("[%08u]   a zero pads with zeros\n", score);
  print("[%+d]      a plus always shows the sign\n", score);
  print("[%x] [%#X]  hexadecimal, and # adds the prefix\n", score, score);
  print("[%b]  binary\n", u8{0xa5});
  print("[%.2f] [%8.3f]  digits after the point, then a width\n", ratio, ratio);
  print("[%*u]     a * takes the width from an argument\n", 6, score);
  print("[%5.1f%%]     %%%% prints a percent sign\n", ratio * 100);
  return 0;
}
```

```console run=core-format
$ ./build/format
[    Mina]   a width pads on the left
[Mina    ]   a minus pads on the right
[Mi]         a precision cuts text short
[    4200]   numbers take a width too
[00004200]   a zero pads with zeros
[+4200]      a plus always shows the sign
[1068] [0X1068]  hexadecimal, and # adds the prefix
[10100101]  binary
[0.99] [   0.988]  digits after the point, then a width
[  4200]     a * takes the width from an argument
[ 98.8%]     %% prints a percent sign
```

## Three places for the text

| Call | Where the text goes | Allocates |
| --- | --- | --- |
| `print(fmt, ...)`, `eprint(fmt, ...)` | Standard output, standard error | No |
| `buf.appendf(a, fmt, ...)` | The end of a `StrBuf` | From `a`, when the buffer has to grow |
| `format_into(out, fmt, ...)` | An array of `char` that you supply | No |

`format_into` is for text that is used at once: a label, a file name, a line for a log. It returns a `Str` that views what it wrote:

```cpp
char label[32];
Str text = format_into(label, "%u of %u", 3, 12);   // "3 of 12", a view of `label`
```

If the text does not fit, it is cut short: `format_into` never writes past the array. The array always ends up with a zero byte after the text. The `Str` is good for as long as the array is, so do not return it from the function that declares the array.

`appendf` is for text that is kept, or whose length is not known:

```cpp
StrBuf report;
OAT_DEFER(report.free(h));
report.appendf(h, "%s: %u points\n", "Mina", 4200);
report.appendf(h, "%s: %u points\n", "Theo", 3100);
print("%s", report);
```

Put the diagnostics of a program on `eprint`, so that they stay on the terminal when its output is sent to a file.

## The compiler checks the format

A directive that does not fit its argument stops the build:

```cpp fails="fmt_error_argument_type_does_not_fit_directive"
print("%d\n", Str("seven"));
```

The compiler's message names what is wrong in the function it could not call. There is one for each mistake:

| In the error | The mistake |
| --- | --- |
| `fmt_error_argument_type_does_not_fit_directive` | `%d` for text, `%s` for a number, `%f` for an integer. |
| `fmt_error_more_directives_than_arguments` | An argument is missing. |
| `fmt_error_more_arguments_than_directives` | An argument has no directive. |
| `fmt_error_unknown_directive` | A letter that is not a directive, or a `%` at the end. |
| `fmt_error_star_needs_an_integer_argument` | The argument for a `*` is not an integer. |

For this the format has to be a string literal. A format that is only known when the program runs, such as one read from a translation file, goes to `format`, which takes the arguments as a span of `FmtArg` and checks them as it runs.

## Why not `printf`

`printf` and its `%s` expect text that ends with a zero byte. A `Str` does not promise one, and `data()` is only a pointer to its first byte. This program cuts a key out of a line and prints it with both:

<details>
<summary>The build file for this program</summary>

The last line makes `printf` available. Programs that use `print` do not need it.

```cmake file=core-print/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_print LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(print src/main.cpp)
oat_use(print LINT src)
target_precompile_headers(print PRIVATE <stdio.h>)
```

</details>

```cpp file=core-print/src/main.cpp
using namespace oat;

int main() {
  Str line = "title = Bubble Run";
  Str key, value;
  split_once(line, '=', &key, &value);
  key = trim(key);     // "title": five bytes at the start of the line
  value = trim(value); // "Bubble Run"

  // Wrong: C's %s does not know where the view ends.
  printf("printf: key is [%s]\n", key.data());
  fflush(stdout);

  // Right: print is given the Str, and writes size() bytes of it.
  print("print:  key is [%s]\n", key);
  print("print:  %s is set to %s\n", key, value);
  return 0;
}
```

```console run=core-print
$ ./build/print
printf: key is [title = Bubble Run]
print:  key is [title]
print:  title is set to Bubble Run
```

The `printf` line compiles without a warning and prints the rest of the line, because C's `%s` reads on from `key.data()` until it meets a zero byte. Here that byte is the end of the string literal. When the text came from a file or a socket there may be no zero byte at all, and `%s` reads past the end of the buffer: garbage on screen, a crash, or a leak of whatever is in memory after it.

It looks right in a test whenever the `Str` is a whole literal, since a literal does end with a zero byte. It goes wrong later, when the same code is given a `Str` from `substr`, `trim`, `split_once` or a file.

> [!WARNING]
> Never pass `s.data()` of a `Str` to a `%s`, in `printf` or in `print`. Pass the `Str` to `print`. For a C function that needs zero-terminated text, make a terminated copy with `to_cstr(s, a)`.

## A function that passes its arguments on

A function of your own can take a format and arguments and hand them to `print` or `appendf`. Its format parameter has the type `Fmt<Args...>`, which is what makes the compiler check the caller's format:

```cpp decl
template <class... Args>
void warn(Fmt<Args...> fmt, const Args&... args) {
  eprint("warning: ");
  eprint(fmt, args...);
  eprint("\n");
}
```

```cpp
warn("%s is %u bytes, the limit is %u", Str("save.dat"), 5000, 4096);
```

## When not to use these

| Situation | Use instead |
| --- | --- |
| Appending text that needs no formatting | `buf.append(s, a)`, `append_char`, `append_uint`. They skip reading a format. |
| A format that is not a literal | `format` with a `FmtSink`. |
| Thousands of short `print` calls in a loop | Build the text in one `StrBuf` and print it once. Each `print` is a write to the stream. |

## In short

| You write | It means |
| --- | --- |
| `print("%s: %u\n", name, n)` | To standard output. `%s` takes the `Str` itself. |
| `eprint(...)` | The same, to standard error. |
| `buf.appendf(a, fmt, ...)` | Onto the end of a `StrBuf`. |
| `format_into(array, fmt, ...)` | Into your own array, cut short if it does not fit. Returns a `Str`. |
| `%u`, `%d`, `%x` with any integer | No `ll`, `z` or casts. |
| A build that stops at `fmt_error_...` | The directive and the argument do not fit. |
| `Fmt<Args...> fmt, const Args&... args` | The parameters of a function that passes a format on. |

---

Next: [Interned strings](06-interning.md)
