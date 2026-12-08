# Strings and text

Read text through `Str` views, build it in a `StrBuf`, and turn lines of `key = value` into numbers with `split_once`, `trim` and `parse_int`.

Everything here is declared in [`oat/str.h`](../../../include/oat/str.h), except `Str` itself, which comes from [`oat/base.h`](../../../include/oat/base.h). The chapter builds a parser for a settings file.

## Str and StrBuf

| Type | What it is | Owns the characters | Ends with a zero byte |
| --- | --- | --- | --- |
| `Str` | A pointer and a length: a view of text that lives somewhere else | No | Not promised |
| `StrBuf` | A growable buffer you append to | Yes: you `free` it | Always |

Functions that read text take a `Str`. Functions that produce text append to a `StrBuf`, or return a `Str` into memory that an arena owns. No type does both: a `Str` never owns its characters, and a `StrBuf` always does.

## Str: a view

A `Str` is made from a string literal, from a `StrBuf`, or from part of another `Str`. None of these copies a character:

```cpp
Str name = "Bubble Run";
Str first = name.substr(0, 6);      // "Bubble": the same bytes, a shorter view
bool same = first == "Bubble";      // == compares the characters: true

printf("%.*s\n", static_cast<int>(first.size()), first.data());
```

`Str` is oat's name for the standard `string_view`, so it has that type's members: `size()`, `empty()`, `s[i]`, `substr(pos, count)`, `starts_with`, `ends_with`, and `==` and `<` between two of them.

The `printf` line shows the one awkward part. `first` views six bytes in the middle of a longer literal, so there is no zero byte after them, and `%s` would print on until it found one. `%.*s` takes a length and then a pointer and prints exactly that many bytes.

A view is only good while the characters it points at are. A `Str` into a file's contents dies when the file's memory is freed; a `Str` from `StrBuf::view()` dies at the buffer's next append. This is the same rule as [indices, not pointers](../2-thinking/04-indices-and-handles.md), for text.

## Printing a `Str`

`printf` and `%s` expect text that ends with a zero byte. A `Str` does not promise one, and `data()` is only a pointer to its first byte. This program cuts a key out of a line and prints it three ways:

<details>
<summary>The build file for this program</summary>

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
  Allocator h = heap();

  Str line = "title = Bubble Run";
  Str key, value;
  split_once(line, '=', &key, &value);
  key = trim(key);     // "title": five bytes at the start of the line
  value = trim(value); // "Bubble Run"

  // Wrong: %s does not know where the view ends.
  printf("wrong: key is [%s]\n", key.data());

  // Right: give printf the length.
  printf("right: key is [%.*s]\n", static_cast<int>(key.size()), key.data());

  // Right: build the text in a StrBuf, which copies exactly the view's bytes
  // and always ends with a zero byte.
  StrBuf out;
  OAT_DEFER(out.free(h));
  out.append("right: ", h);
  out.append(key, h);
  out.append(" is set to ", h);
  out.append(value, h);
  printf("%s\n", out.c_str());
  return 0;
}
```

```console run=core-print
$ ./build/print
wrong: key is [title = Bubble Run]
right: key is [title]
right: title is set to Bubble Run
```

The first `printf` compiles without a warning and prints the rest of the line, because `%s` reads on from `key.data()` until it meets a zero byte. Here that byte is the end of the string literal. When the text came from a file or a socket, there may be no zero byte at all, and `%s` reads past the end of the buffer: garbage on screen, or a crash, or a leak of whatever is in memory after it.

`%s` with `data()` looks right in a test whenever the `Str` is a whole literal, since a literal does end with a zero byte. It goes wrong later, when the same code is given a `Str` from `substr`, `trim`, `split_once` or a file. So treat it as wrong for every `Str`.

| To print or format a `Str` | Use |
| --- | --- |
| In a `printf` | `%.*s` with `static_cast<int>(s.size()), s.data()`. |
| Into text you are building | `buf.append(s, h)`. It copies `s.size()` bytes and needs no terminator. |
| With a function that needs zero-terminated text | `to_cstr(s, a)`, which makes a terminated copy in memory from `a`. Hand it an arena's allocator and there is nothing to free. |

> [!WARNING]
> Passing a `Str` itself to `%s` compiles with a warning, `format '%s' expects argument of type 'char*', but argument 2 has type 'oat::Str'`, and at run time prints garbage or crashes. Treat format warnings as errors.

`StrBuf::appendf` is `printf` formatting, so `appendf(h, "%s", s.data())` has the same fault. Inside `appendf` use `%.*s` too, or `append` the `Str` as its own call.

## Taking a line apart

Two functions do most parsing. `trim(s)` returns `s` without the spaces, tabs and line ends at either end. `split_once(s, sep, &left, &right)` cuts `s` at the first `sep`, which ends up in neither half:

![The line "title  = Bubble Run" as a row of bytes. split_once at the equals sign gives two views, one before it and one after. trim shortens each view to drop the spaces. The bytes themselves are never copied or changed.](../../images/guide/core-str-split.svg "`split_once` and `trim` hand back shorter views of the same bytes. Nothing is copied and nothing is allocated.")

If there is no separator, `split_once` returns `false`, puts the whole of `s` in `left` and leaves `right` empty. That makes it a loop over lines with no special case for a last line that has no newline:

```cpp
Str text = "first\nsecond\nthird";
for (bool more = true; more;) {
  Str line;
  more = split_once(text, '\n', &line, &text);   // one line off the front of text
  printf("[%.*s]\n", static_cast<int>(line.size()), line.data());
}
```

## Text to numbers

`parse_int(s)` returns a `Result<i64>` and `parse_float(s)` a `Result<f64>`. Both are strict: the whole of `s` must be the number.

| Input | `parse_int` | `parse_float` |
| --- | --- | --- |
| `"42"`, `"-7"`, `"+7"` | 42, -7, 7 | 42, -7, 7 |
| `"0.8"`, `"1e3"`, `".5"` | `InvalidArgument` | 0.8, 1000, 0.5 |
| `" 42"`, `"42 "`, `"42px"` | `InvalidArgument` | `InvalidArgument` |
| `""`, `"-"` | `InvalidArgument` | `InvalidArgument` |
| `"0x10"`, `"1,5"` | `InvalidArgument` | `InvalidArgument` |
| `"inf"`, `"nan"` | `InvalidArgument` | infinity, not-a-number |
| `"99999999999999999999"` | `OutOfRange` | 1e+20 |
| `"1e999"` | `InvalidArgument` | `OutOfRange` |

So `trim` first, then parse. Strictness is what you want from a settings file: `width = 12 80` is a typing mistake, and a parser that reads it as 12 hides it.

## The settings parser

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-config/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_config LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(config src/main.cpp)
oat_use(config LINT src)
target_precompile_headers(config PRIVATE <stdio.h>)
```

</details>

```cpp file=core-config/src/main.cpp
using namespace oat;

struct Settings {
  Str title = "untitled";
  i64 width = 640;
  i64 height = 480;
  f64 volume = 1.0;
};

// Stores one setting, or says what was wrong with it.
static Result<void> apply(Str key, Str value, Settings* out) {
  if (key == "title") {
    out->title = value;
  } else if (key == "width") {
    OAT_TRY(n, parse_int(value));
    out->width = n;
  } else if (key == "height") {
    OAT_TRY(n, parse_int(value));
    out->height = n;
  } else if (key == "volume") {
    OAT_TRY(v, parse_float(value));
    out->volume = v;
  } else {
    return err(Error::NotFound);
  }
  return {};
}

// Reads "key = value" lines. Blank lines and lines that start with # are
// skipped. Returns how many settings were read; on an error, `problem` says
// which line it was.
static Result<u32> parse_settings(Str text, Settings* out, StrBuf* problem,
                                  Allocator& a) {
  u32 count = 0;
  u32 line_no = 0;
  for (bool more = true; more;) {
    Str line;
    more = split_once(text, '\n', &line, &text);
    ++line_no;
    line = trim(line);
    if (line.empty() || line.starts_with('#')) continue;

    Str key, value;
    Result<void> r = err(Error::InvalidArgument);
    if (split_once(line, '=', &key, &value)) r = apply(trim(key), trim(value), out);
    if (!r) {
      problem->appendf(a, "line %u: %s: ", line_no, error_name(r.error()));
      problem->append(line, a);
      return err(r.error());
    }
    ++count;
  }
  return count;
}

static void load(Str text, Allocator& a) {
  Settings s;
  StrBuf problem;
  OAT_DEFER(problem.free(a));

  Result<u32> n = parse_settings(text, &s, &problem, a);
  if (!n) {
    printf("error on %s\n", problem.c_str());
    return;
  }
  printf("%u settings: \"%.*s\", %lld x %lld, volume %.2f\n", *n,
         static_cast<int>(s.title.size()), s.title.data(),
         static_cast<long long>(s.width), static_cast<long long>(s.height),
         s.volume);
}

int main() {
  Allocator h = heap();

  load("# display\n"
       "title  = Bubble Run\n"
       "width  = 1280\n"
       "height = 720\n"
       "\n"
       "# sound\n"
       "volume = 0.8\n",
       h);
  load("title = Tea\nwidth = 12 80\n", h);
  load("height = 99999999999999999999\n", h);
  load("colour = teal\n", h);
  load("fullscreen\n", h);
  return 0;
}
```

```console run=core-config
$ ./build/config
4 settings: "Bubble Run", 1280 x 720, volume 0.80
error on line 2: InvalidArgument: width = 12 80
error on line 1: OutOfRange: height = 99999999999999999999
error on line 1: NotFound: colour = teal
error on line 1: InvalidArgument: fullscreen
```

- The parser allocates nothing while the file is good. Every `Str` it handles is a view into `text`. The only allocation is the error message.
- `Settings::title` is such a view. It is valid for as long as the text it was parsed from is, and no longer. A program that frees the file's contents after loading must copy the title somewhere first, or [intern it](05-interning.md).
- `OAT_TRY(n, parse_int(value))` returns the error from `apply` if the parse failed, and otherwise names the number `n`. [Errors and asserts](../2-thinking/05-errors-and-asserts.md) covers it.
- The message is built in two calls. `appendf` formats the number and the error's name; `append(line, a)` adds the offending line, which as a `Str` has no zero byte for `%s` to stop at.

In a real program `text` comes from [`os::read_entire_file`](../4-os/02-files-and-paths.md) and the rest is the same.

## StrBuf: building text

A `StrBuf` is `data`, `len` and `cap`, like an `Array<char>`, and there is always a zero byte after the text, so `c_str()` can go straight to `printf` or any C function.

```cpp
StrBuf b;
OAT_DEFER(b.free(h));

b.append("score ", h);              // a Str or a literal
b.append_int(-12, h);
b.append_char(' ', h);
b.append_float(0.1, h);             // the shortest text that parses back to 0.1
b.appendf(h, " (%5.1f%%)", 99.5);   // printf formats; the allocator comes first

printf("%s\n", b.c_str());          // score -12 0.1 ( 99.5%)
```

| Call | What it does |
| --- | --- |
| `b.append(s, h)`, `b.append_char(c, h)` | Add a `Str`, a literal or one character. |
| `b.append_int(v, h)`, `append_uint`, `append_float` | Add a number as text, without a format string. |
| `b.appendf(h, "fmt", ...)` | Add formatted text. The compiler checks the arguments against the format, as it does for `printf`. |
| `b.view()` | A `Str` of the text so far. Dies at the next append. |
| `b.c_str()` | The text as a zero-terminated `const char*`. Safe on an empty buffer. |
| `b.len`, `b.is_empty()` | The length in bytes, not counting the terminator. |
| `b.clear()`, `b.free(h)` | Empty the text but keep the memory; give the memory back. |

To build many strings in a loop, declare one `StrBuf` outside it and `clear()` it each time round: after the first few rounds it stops allocating. Appending a buffer to itself, `b.append(b.view(), h)`, is the self-insertion bug from [the arrays chapter](02-arrays.md#what-goes-wrong) and asserts in a debug build.

## UTF-8 and byte lengths

oat treats text as UTF-8 and does not look inside it. `size()` and `len` count bytes, `s[i]` is a byte, and `substr` cuts at bytes. For English text a byte is a character and you never notice. For anything else, walk the characters with `utf8_decode`, which returns each one's code point, its number in Unicode:

```cpp
Str word = "caf\xc3\xa9";             // "café": the é is two bytes
u32 letters = 0;
for (u32 i = 0; i < word.size();) {
  u32 code_point = utf8_decode(word, &i);   // one character; i moves past it
  ++letters;
}
// word.size() is 5; letters is 4
```

Bytes that are not valid UTF-8 decode as U+FFFD, the replacement character, one byte at a time, so the loop always ends. `utf8_encode(code_point, out)` goes the other way: it writes one to four bytes into a `char[4]` and returns how many, or 0 for a number that is not a Unicode scalar value: a surrogate, or anything above U+10FFFF.

What a user thinks of as one character can still be several code points, and how wide it draws is another question again. [The terminal guide](../5-tui/03-drawing.md) deals with width.

## When not to use these

| Situation | Use instead |
| --- | --- |
| The same names compared or used as map keys over and over | [`Sym`](05-interning.md): a number that stands for the string. |
| File paths | The path functions of the [OS library](../4-os/02-files-and-paths.md), which know about separators. |
| A fixed set of choices read from text | Parse to an `enum` once at the edge; do not carry the `Str` around. |
| Text that must outlive the buffer it was read from | Copy it into an arena, or intern it. A `Str` alone keeps nothing alive. |

## In short

| Remember | Because |
| --- | --- |
| Take `Str`, return into a `StrBuf` or an arena | It is always clear who owns the characters. |
| Print a `Str` with `%.*s`, length first, or `append` it to a `StrBuf` | A view has no zero byte at its end, so `%s` with `data()` reads too far. |
| `split_once` in a `for (bool more = true; more;)` loop | Handles the last line with no newline. |
| `trim`, then `parse_int` or `parse_float` | The parsers reject spaces and trailing characters. |
| `appendf(h, ...)` puts the allocator first | The format's arguments follow it. |
| One `StrBuf`, `clear()` each round | Reuses its memory. |
| `size()` counts bytes | Walk characters with `utf8_decode`. |

---

Next: [Interned strings](05-interning.md)
