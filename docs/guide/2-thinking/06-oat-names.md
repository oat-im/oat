# The standard library, as oat spells it

The few standard types oat keeps, the names it gives them, and what to reach for in place of everything else.

By now you have seen the ideas: memory is passed in, lifetimes come in groups, containers are plain data, indices outlive pointers, errors are values. This last chapter of the guide is the practical summary. If you have used `std::vector` and `std::string`, it tells you what each familiar thing is called here, and why your source files never say `std::` at all.

## The names oat keeps

oat does not replace all of the standard library. A handful of standard types are exactly right as they are, and oat uses them under names of its own:

| oat name | What it is | Use it for |
| --- | --- | --- |
| `Result<T>`, `err(...)` | `std::expected<T, Error>` | A value or an error. [Errors are values](05-errors-are-values.md) |
| `Expected<T, E>` | `std::expected<T, E>` | The same with an error type of your own |
| `Option<T>`, `none` | `std::optional<T>`, `std::nullopt` | A value or nothing |
| `Str` | `std::string_view` | A view of characters owned elsewhere. Not NUL-terminated |
| `Span<T>` | `std::span<T>` | A view of elements owned elsewhere |
| `Atomic<T>` | `std::atomic<T>` | A value several threads may change |
| `oat::move`, `oat::forward` | `std::move`, `std::forward` | Rarely needed: plain data is copied |

These are other names for the same types, not copies of them. A `Str` *is* a `string_view`: it has `size()`, `substr()`, `starts_with()` and the rest, and it can be handed to any library that takes one.

The numeric types are spelled the short way as well: `u8`, `u16`, `u32`, `u64`, the signed `i8` to `i64`, `f32`, `f64`, and `usize` for a size the width of a pointer.

## Why your sources never say `std::`

With `LINT` on the `oat_use` line, a build stops if a source file contains `std::`, an `#include` of a system header, or `.value()`. There are three reasons, and none of them is taste.

**One vocabulary.** A codebase where half the functions take `std::vector<Enemy>&` and half take `Array<Enemy>&` has two of everything, and code to convert between them. The lint keeps a project on one set of types.

**The standard containers break oat's rules.** They allocate with `new` out of sight, they run constructors and destructors, and they report failure by throwing, which this program cannot do. Each one that slips in is a place where the ideas of this guide stop being true.

**Build time.** Every standard header a file includes is thousands of lines for the compiler to read. oat's headers pull in only the few they are built on, once, in the precompiled header.

The lint is a text search, not a compiler. It does not skip comments, so `// like std::vector` fails the build too: write "like a vector". It can be fooled by a macro, and it only reads the folder you name, so code from other libraries is left alone.

## Thin templates

`std::vector<T>` is written entirely as templates, so the compiler builds a fresh copy of its growth logic for every element type, in every source file that uses it, and in a debug build none of it is optimized. oat puts as little as possible in the template. You do not need to follow every line of this; look at how short the first part is:

```cpp nocheck
// include/oat/array.h, trimmed. The part that depends on T:
T& push(const T& v, Allocator& a) {
  if (len == cap) grow(static_cast<u64>(len) + 1, a);
  T* p = ::new (static_cast<void*>(data + len)) T(v);
  ++len;
  return *p;
}

// The part that does not: compiled once, into the oat library.
void* array_grow(void* data, u32* cap, u64 min_cap,
                 usize elem_size, usize align, Allocator& a);
```

`array_grow` works on raw bytes and an element size, so one copy serves every `Array` in the program. It can do that only because elements are plain data that moves with `memcpy`: the rule from [chapter 3](03-plain-data.md) is what pays for this. Hashing and rehashing in `Map`, and formatting in `StrBuf`, are built the same way.

![On the left, three Array types each have a small push function, and all three call the single array_grow that lives in the oat library, compiled once with optimization. On the right, three vector types each carry their own full copy of the growth code, compiled again in every file. Below, two bars compare compile time: 324 milliseconds for oat and 3,190 for the equivalent std code.](../../images/guide/thinking-thin-templates.svg "The typed part is a few lines. The work is in one function that is compiled once.")

Two things follow, and the repository measures both.

**Your code compiles faster.** A file that uses every oat container with 20 element types compiles in 324 ms at `-O0`, the compiler's setting for no optimization; the equivalent `std` code takes 3,190 ms.

**Your debug build runs faster.** In a `Debug` build (`-DCMAKE_BUILD_TYPE=Debug`) the oat library is compiled with optimization even though your program is not, so the heavy part of every call is fast code. Pushing a million `u64` in an unoptimized build costs 2.80 ns per element with oat and 21.47 ns with `std::vector`; inserting into a map, 47.23 ns against 251.71.

It is not free. In an optimized build `std::vector::push_back` is inlined completely and wins: 0.32 ns against oat's 0.60. If the innermost loop of a release build is a `push`, `reserve` first and write through `push_uninitialized`, or use a plain C array. [The measurements](../../benchmarks.md) have every number and how it was taken.

## Coming from `std`

| You would write | In oat | Notes |
| --- | --- | --- |
| `vector<T>` | [`Array<T>`](../3-core/02-arrays.md) | Growing calls take an allocator |
| `array<T, N>` | `FixedArray<T, N>` | A length and inline storage: never allocates |
| `deque`, `queue` | `RingBuffer<T>` | Capacity fixed when created |
| `bitset`, `vector<bool>` | `FixedBitSet<N>`, `BitSet` | |
| `unordered_map`, `unordered_set` | [`Map<K, V>`, `Set<K>`](../3-core/03-maps-and-sets.md) | No pointer stability; `find` returns a pointer or `nullptr` |
| `map`, `set` (sorted) | A sorted `Array` and [`lower_bound`](../3-core/07-algorithms.md) | |
| `string` | [`StrBuf`](../3-core/04-strings.md) | Build with `append` and `appendf` |
| `string_view` | `Str` | |
| `optional`, `expected` | `Option`, `Result` | |
| `unique_ptr<T>` | A value, or a `T*` with an explicit `free` | Ownership is a convention you write down |
| `shared_ptr`, `weak_ptr` | [`Handle<T>` into a `Pool<T>`](../3-core/06-pools-and-lists.md) | A stale handle resolves to `nullptr` |
| `list` | `IntrusiveList<T>` | The links live inside the elements |
| `function<void()>` | A function pointer and a `void* ctx` | No capturing lambdas across an API |
| `sort`, `lower_bound` | `sort`, `sort_stable`, `radix_sort`, `lower_bound` | Take a `Span` |
| `cout`, `format`, `to_string` | `printf`, `StrBuf::appendf` | The compiler checks the format |
| `stoi`, `from_chars` | `parse_int`, `parse_float` | Return a `Result` |
| `thread`, `mutex`, `condition_variable` | [`os::Thread`, `os::Mutex`, `os::CondVar`](../4-os/03-threads-and-jobs.md) | |
| `filesystem`, `fstream` | [`os::` file and path functions](../4-os/02-files-and-paths.md) | |
| `mt19937` | `Rng` | |
| `throw`, `try`, `dynamic_cast` | `Result`, `OAT_TRY`; a tag field and a `switch` | Exceptions and RTTI are off |

Here is the translation at work. This program, again the `src/main.cpp` of a project of its own, counts the words in a sentence and prints them, most frequent first. The comments name the `std` type each container replaces:

```cpp file=thinking-names/src/main.cpp
using namespace oat;

struct Row {
  Str word;
  u32 count;
};

int main() {
  Allocator h = heap();
  // string_view
  Str text = "the cat and the hat and the bat";

  // unordered_map<string_view, int>
  Map<Str, u32> counts;
  OAT_DEFER(counts.free(h));
  Str word, rest = text;
  while (!rest.empty()) {
    split_once(rest, ' ', &word, &rest);
    counts.get_or_insert(word, h) += 1;   // counts[word] += 1
  }

  // vector<Row>
  Array<Row> rows;
  OAT_DEFER(rows.free(h));
  for (auto& entry : counts) {
    rows.push({entry.key, entry.value}, h);
  }

  sort(rows.span(), [](const Row& a, const Row& b) {
    if (a.count != b.count) return a.count > b.count;
    return a.word < b.word;
  });

  for (const Row& row : rows) {
    printf("%-4.*s %u\n", static_cast<int>(row.word.size()),
           row.word.data(), row.count);
  }
  return 0;
}
```

<details>
<summary>The build file</summary>

```cmake file=thinking-names/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(words LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(words src/main.cpp)
oat_use(words LINT src)
target_precompile_headers(words PRIVATE <stdio.h>)
```

</details>

```console run=thinking-names
$ ./build/words
the  3
and  2
bat  1
cat  1
hat  1
```

Each idea of this guide is on the page. The two growing calls carry `h`. The two containers are freed where they are declared. The map's keys are views into `text`, which outlives the map; nothing was copied. The rows are plain data, sorted in place. And a `Str` is printed with `%.*s` and its length, because it does not end with a zero byte.

## When you need something oat does not have

oat is small on purpose. It has no regular expressions, no JSON and no big-number arithmetic, and you will link other libraries for those. Two things to know when you do:

- The lint only reads the folders you give it. Third-party code is not checked.
- The compiler flags that turn off exceptions and RTTI apply to every file of a target that links oat. A library that throws exceptions needs care: [the platform notes](../7-shipping/03-platforms.md) cover it.

## The rules on one page

Everything in this guide that is a rule, and what enforces it. The repository's [list of preconditions](../../../PRECONDITIONS.md) is the full table, with the test that proves each check.

| Rule | Enforced by | Chapter |
| --- | --- | --- |
| Calls that grow take an `Allocator&`, and it must be a variable | The compiler | [1](01-memory-is-an-argument.md) |
| Free what you allocate, with the same allocator | `heap_stats()`, ASan | [1](01-memory-is-an-argument.md) |
| An arena is used by one thread and does not move | A debug assert; you | [2](02-arenas.md) |
| Elements are plain data: no copy constructor, no destructor | `static_assert` | [3](03-plain-data.md) |
| One struct owns a block | You | [3](03-plain-data.md) |
| No pointer into a container across a growing call | ASan | [4](04-indices-not-pointers.md) |
| No element pushed into its own container | A debug assert | [4](04-indices-not-pointers.md) |
| A `Result` is tested before it is read, and never dropped | `[[nodiscard]]`; the lint, for `.value()` | [5](05-errors-are-values.md) |
| No exceptions, no RTTI | Compiler flags | [5](05-errors-are-values.md) |
| No `std::`, no system includes | The lint | This one |

## In short

| Remember | Why |
| --- | --- |
| `Str`, `Span`, `Option`, `Result`, `Atomic` | Standard types under oat's names. Use these names. |
| `u32`, `i64`, `f32`, `usize` | The numeric types. |
| No `std::` in your sources | The lint stops the build, comments included. |
| Templates are thin | The work is compiled once, with optimization, in the library. |
| 324 ms against 3,190 ms | What that buys at compile time. |
| The table above | What to use in place of each `std` type. |

---

Next: [The core library](../3-core/README.md)
