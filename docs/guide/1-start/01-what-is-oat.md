# What oat is

What the library is for, the six pieces it comes in, what it asks of your code, and where to read next.

oat is a C++ library that stands in for the parts of the standard library a game or a small server uses every day: lists, hash tables, strings, files, threads. This chapter has no commands to type. It is the map; [the next chapter](02-tools.md) starts the work.

## What it is for

A C++ program usually gets its growable arrays, strings and hash tables (containers that find a value by its key) from the standard library, under the name `std`. oat gives you the same kinds of thing, built for a different set of priorities:

- **The build is quick.** A file that uses every oat container for 20 element types compiles in 324 ms, where the same code on `std` takes 3,190 ms ([measurements](../../benchmarks.md)).
- **Debug builds stay fast.** oat's own code is optimized even when yours is not. Pushing a million numbers onto an array in an unoptimized build takes 2.80 ns each with oat and 21.47 ns with `std`.
- **You can see where memory comes from.** Every call that can ask for memory takes an `Allocator` as an argument. No container allocates behind your back, and none frees itself.
- **Failure is a return value.** There are no exceptions, C++'s `throw` and `catch`. A function that can fail returns a `Result`, and the compiler warns when you ignore one.

Here is a fragment in that style, from the middle of a function: `h` is an allocator and `names` a table of strings, both made earlier. Every line of it is explained in the guides that follow; for now, notice the `h` that travels with each call that grows something.

```cpp decl
struct Enemy {
  u32 hp;
};
```

```cpp
Array<Enemy> enemies;                 // a growable list
OAT_DEFER(enemies.free(h));           // freed when this scope ends
enemies.push(Enemy{.hp = 10}, h);     // h: where the memory comes from

Map<Sym, u32> score;                  // a hash table, name to number
OAT_DEFER(score.free(h));
score.get_or_insert(names.intern("eric"), h) += 100;

Result<i64> lives = parse_int("3");   // a value or an error
if (!lives) return;
```

## Is it right for your project

oat suits a project when most of these are true:

- You are starting a game, a tool or a server in C++23, the 2023 edition of the language, or you own enough of an existing one to choose its containers.
- Build time and the speed of debug builds matter to you.
- Your data is, or can be, plain structs: numbers, fixed arrays, indices, and other plain structs.
- You are willing to free what you allocate with a call, or to group allocations in an [arena](../2-thinking/02-arenas.md) and free them together.

Look elsewhere, or use oat only at the edges, when:

- The code base is built on exceptions, or on types that manage themselves in constructors and destructors, the functions C++ runs by itself when a value is made and when it goes away (`std::string`, `std::shared_ptr`). Those types cannot be stored in oat's containers.
- You need a library that other `std`-based libraries can exchange containers with. An `oat::Array` is not a `std::vector`, and nothing converts one to the other for you.
- Your compiler is older than the ones in [the table below](#where-it-runs).

## Six libraries

oat is not one library but six small ones. You build and link only what you use: to link a library is to join its compiled code to your program. The first of them needs nothing but a compiler.

![The six oat libraries. oat::core is at the bottom and needs nothing. On it stand oat::tui, oat::math and the two OS backends, oat::sdl3 and oat::posix, of which a program links one. oat::net stands on oat::sdl3.](../../images/guide/start-libraries.svg "Everything stands on the core. A program links at most one of the two OS backends.")

| Library | CMake name | Needs | What is in it | Guide |
| --- | --- | --- | --- | --- |
| core | `oat::core` | nothing | Arrays, maps, sets, pools, arenas, strings, sorting, hashing, random numbers | [The core library](../3-core/README.md) |
| OS, for games | `oat::sdl3` | [SDL3](https://libsdl.org) | Files, paths, clocks, threads, jobs, hot reload | [The operating system](../4-os/README.md) |
| OS, for servers | `oat::posix` | nothing | The same, on Linux and macOS only, plus sockets | [The operating system](../4-os/README.md) |
| terminal UI | `oat::tui` | core | Full-screen terminal programs: layout, widgets, charts, images | [Terminal UI](../5-tui/README.md) |
| signal math | `oat::math` | core | The Fourier transform, windows, spectra | [Signal math](../6-math/README.md) |
| networking | `oat::net` | `oat::sdl3`, SDL3_net | TCP and UDP for the `sdl3` backend | [The operating system](../4-os/06-net.md) |

The two OS libraries are two implementations of one header, `<oat/os.h>`, and are called *backends*. Code written against that header compiles with either, and a program picks one. [Choosing a backend](../4-os/01-backends.md) says how.

> [!NOTE]
> Out of the box oat builds the core and the `sdl3` backend, so a first build on a machine without SDL3, the library that backend uses to reach the operating system, fails. [Your first project](03-first-project.md) turns the backend off with one line, and you will not need SDL3 until the fourth guide, if at all.

## What oat is not

oat is not a drop-in replacement for `std`. You cannot rename `std::vector` to `oat::Array` and rebuild. It asks three things of your code that `std` does not, and the compiler checks the first:

1. **Elements are plain data.** A container moves its elements with `memcpy`, a raw copy of their bytes, and never runs a destructor on them. A struct of numbers qualifies. A type that owns memory and frees it in its destructor does not, and will not compile as an element.
2. **You free containers yourself.** An `Array` that goes out of scope frees nothing. You call `free` on it, usually through `OAT_DEFER`, or you allocate from an arena and reset the arena.
3. **No pointer survives growth.** When a container grows, its elements may move to a new block of memory. A pointer or reference you took before that is now wrong. You keep an index or a `Handle` instead.

On top of those, a program that links oat is compiled without exceptions and without run-time type information, so `throw`, `try` and `dynamic_cast` are not available in your own code either.

All of it is different from `std`, and [Thinking in oat](../2-thinking/README.md) spends a chapter on each. The complete list, each rule with the check that enforces it, is in [PRECONDITIONS.md](../../../PRECONDITIONS.md).

## Where it runs

oat is written in C++23 and tested on three platforms.

| Platform | Compiler | Oldest version |
| --- | --- | --- |
| Linux | GCC | 14 |
| Linux | Clang, using GCC's standard library | 19 |
| macOS | Apple Clang | 21 |
| Windows | Visual Studio 2022 (MSVC) | 17.8 |

CMake, the build tool that [the next chapter](02-tools.md) installs, has to be 3.29 or newer. The `posix` backend does not exist on Windows; everything else is the same on all three. [Tests and status](../../testing.md) lists what is run where.

## Twenty names

Twenty of oat's names carry most programs. You do not need to learn them now. This table is here so that you can come back to it.

| Name | What it is | Taught in |
| --- | --- | --- |
| `Allocator` | Where memory comes from, passed to every call that can grow | [Memory is an argument](../2-thinking/01-memory-is-an-argument.md) |
| `heap()` | The ordinary allocator, backed by `malloc` | [Memory is an argument](../2-thinking/01-memory-is-an-argument.md) |
| `Arena` | An allocator that frees everything it handed out at once | [Arenas and lifetimes](../2-thinking/02-arenas.md) |
| `OAT_DEFER` | Runs a statement when the enclosing `{ }` ends | [Memory is an argument](../2-thinking/01-memory-is-an-argument.md) |
| `Array<T>` | A growable list | [Arrays, rings and bit sets](../3-core/02-arrays.md) |
| `Map<K, V>` | A hash table | [Maps and sets](../3-core/03-maps-and-sets.md) |
| `Span<T>` | A pointer and a length: a view of elements someone else owns | [The standard library, as oat spells it](../2-thinking/06-oat-names.md) |
| `Str` | A view of text someone else owns | [Strings and text](../3-core/04-strings.md) |
| `StrBuf` | A growable string that owns its text | [Strings and text](../3-core/04-strings.md) |
| `Sym` | A string turned into a number, cheap to compare and to use as a key | [Interned strings](../3-core/05-interning.md) |
| `StrTable` | The table that turns strings into `Sym`s and back | [Interned strings](../3-core/05-interning.md) |
| `Pool<T>` | Storage whose elements never move | [Pools, handles and lists](../3-core/06-pools-and-lists.md) |
| `Handle<T>` | A reference into a `Pool` that knows when its element is gone | [Pools, handles and lists](../3-core/06-pools-and-lists.md) |
| `Result<T>` | A `T`, or the reason there is none | [Errors are values](../2-thinking/05-errors-are-values.md) |
| `err(...)` | Returns an error from a function that returns a `Result` | [Errors are values](../2-thinking/05-errors-are-values.md) |
| `OAT_TRY` | Unwraps a `Result`, or returns its error to the caller | [Errors are values](../2-thinking/05-errors-are-values.md) |
| `Option<T>` | A `T`, or nothing | [Errors are values](../2-thinking/05-errors-are-values.md) |
| `OAT_ASSERT` | Stops a debug build when something that must be true is not | [Errors are values](../2-thinking/05-errors-are-values.md) |
| `os::read_entire_file` | A whole file as bytes, in one call | [Files, paths and time](../4-os/02-files-and-paths.md) |
| `tui::Application` | A terminal program's window: input in, frames out | [Your first terminal app](../5-tui/01-first-app.md) |

## Which guide next

Read this guide to the end first: it is short, and it leaves you with a project that builds. After that:

| If you want to | Read |
| --- | --- |
| Understand why oat code looks the way it does | [Thinking in oat](../2-thinking/README.md), in order. Everything else assumes it. |
| Store and look up data | [The core library](../3-core/README.md) |
| Read files, start threads, reload code while it runs | [The operating system](../4-os/README.md) |
| Draw a full-screen program in a terminal | [Terminal UI](../5-tui/README.md) |
| Turn audio or radio samples into a spectrum | [Signal math](../6-math/README.md) |
| Add oat to an existing build, debug it, or port it | [Shipping it](../7-shipping/README.md) |

## In short

| | |
| --- | --- |
| What it is | Containers, memory, strings, files, threads, a terminal UI and signal math for C++23 |
| What it buys | Quick builds, fast debug builds, visible allocation, errors as values |
| What it costs | Plain-data elements, freeing by hand or by arena, no pointers across growth, no exceptions |
| The pieces | `oat::core`, one of `oat::sdl3` or `oat::posix`, and `oat::tui`, `oat::math`, `oat::net` as needed |
| The floor | CMake 3.29; GCC 14, Clang 19, Apple Clang 21 or Visual Studio 2022 17.8 |

---

Next: [Install the tools](02-tools.md)
