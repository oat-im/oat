# Allocators

Learn where memory comes from in oat and why every call that can grow takes an allocator, and find a leak.

In most C++ you have seen, memory comes from `new`, which you write or a `vector` calls for you. In oat, the source of memory is a value that you hold and pass to the calls that need it. The chapter assumes you have built [your first project](../1-start/03-first-project.md).

## An allocator is two pointers

An `Allocator` is a small struct: a pointer to a function, and a pointer to whatever that function needs. `heap()` returns the ordinary one, which calls `malloc`.

```cpp
Allocator h = heap();

void* block = h.alloc(64, 16);        // 64 bytes, aligned to 16
block = h.resize(block, 64, 256, 16); // grow it; it may move
h.free(block, 256);                   // you say how big it was
```

Those three calls are the whole interface. The second number given to `alloc` is the alignment: the block's address will be a multiple of it. You will rarely write these calls yourself: containers make them for you. Any function that handles all three, paired with its context, is an allocator, and every container works with any allocator. [Writing an allocator](../3-core/12-custom-allocators.md) shows how to write one.

## Calls that can grow take the allocator

![The same push call is shown twice. Given the allocator h, the array's block comes from the heap. Given the allocator temp, it comes from inside an arena's block. The array itself is the same 16 bytes both times.](../../images/guide/thinking-allocator.svg "The array holds no allocator. The call that grows it is told where to get memory.")

An `Array` is three fields: a pointer to its elements, a length and a capacity. There is no allocator inside it, so a call that may need more room is given one as its last argument, and a call that cannot grow is not:

```cpp
Array<u32> scores;
scores.push(70, h);       // may need a bigger block
scores.push(85, h);

u32 first = scores[0];    // a read: no allocator
u32 count = scores.len;   // a field: no allocator
scores.clear();           // keeps the block: no allocator
```

Passing the allocator to each call that can grow, instead of storing it in the container, has three benefits.

**You can see where memory is used.** A container call with an allocator on it may allocate. One without it cannot. When a frame of your game, one redraw of the screen, takes too long, the suspects are the lines that mention an allocator, and a text search finds them.

**The container stays small.** An `Array` is 16 bytes whatever it holds and wherever its memory comes from. It can sit inside another struct, or inside another array, without carrying a hidden pointer along.

**One container works on any memory.** The same `Array<u32>` type holds a list that lives as long as the program and a list that lives for one frame. Only the allocator you pass differs. [The next chapter](02-arenas.md) uses that to make most frees unnecessary.

A few long-lived objects are given an allocator once, when they are made, and keep it: an `Arena`, which the next chapter is about, and a `StrTable`, a table of strings, are two. Their `create` function takes it, so the allocator is visible in the code as well.

> [!NOTE]
> The parameter is a reference, `Allocator&`, so it needs a variable: `scores.push(70, heap())` does not compile. Make the `Allocator` once, near the top of `main`, and pass it down to the functions that need it.

## Freeing a container

Because the array does not store its allocator, it cannot give its block back by itself, and it has no destructor that would try. You free a container with a call, and you pass the allocator that grew it:

```cpp cont
scores.free(h);
```

Forget the call and the block stays allocated until the program ends. That is a leak, and here is a program with one. Make a project folder as you did for `hello` in [Your first project](../1-start/03-first-project.md), with this in `src/main.cpp`:

```cpp file=thinking-leak/src/main.cpp
using namespace oat;

static void report(Allocator& h) {
  Array<u32> scores;
  for (u32 i = 1; i <= 100; ++i) scores.push(i * 3, h);

  StrBuf line;
  line.appendf(h, "%u scores, the best is %u", scores.len,
               scores.last());
  print("%s\n", line);

  scores.free(h);
}

int main() {
  Allocator h = heap();
  report(h);

  HeapStats stats = heap_stats();
  print("still allocated: %u block(s), %u bytes\n",
        stats.live_count, stats.live_bytes);
  return 0;
}
```

<details>
<summary>The build file</summary>

Every program in this guide is built the way `hello` was. Only the name changes.

```cmake file=thinking-leak/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(leak LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(leak src/main.cpp)
oat_use(leak LINT src)
```

</details>

`heap_stats()` says what the heap allocator has handed out and not had back. Build the program and run it:

```console run=thinking-leak
$ ./build/leak
100 scores, the best is 300
still allocated: 1 block(s), 28 bytes
```

One block of 28 bytes is still out. `scores` was freed; `line` was not, and 28 bytes is its text plus the zero byte that ends it.

## Free where you declare

The fix is one line for `line`. `OAT_DEFER` takes a statement and runs it when the enclosing `{ }` ends, on every way out: the closing brace, an early `return`, or a `return` added later. Write it on the line after the declaration, while you are still thinking about the variable. The listing below does that for `line`, and moves the free of `scores` up to its declaration in the same way:

```cpp file=thinking-leak/src/main.cpp
using namespace oat;

static void report(Allocator& h) {
  Array<u32> scores;
  OAT_DEFER(scores.free(h));
  for (u32 i = 1; i <= 100; ++i) scores.push(i * 3, h);

  StrBuf line;
  OAT_DEFER(line.free(h));
  line.appendf(h, "%u scores, the best is %u", scores.len,
               scores.last());
  print("%s\n", line);
}

int main() {
  Allocator h = heap();
  report(h);

  HeapStats stats = heap_stats();
  print("still allocated: %u block(s), %u bytes\n",
        stats.live_count, stats.live_bytes);
  return 0;
}
```

```console run=thinking-leak
$ ./build/leak
100 scores, the best is 300
still allocated: 0 block(s), 0 bytes
```

Deferred statements in one scope run newest first, so `line` is freed before `scores`. Freeing an empty container is allowed and does nothing, which is why the defer can come before the first `push`.

Do not defer the free of something that outlives the function. A container you return, or one you were passed to fill, belongs to the caller, and the caller frees it.

![A function body with two declarations, each followed by its OAT_DEFER line. When the function reaches its closing brace, the deferred frees run in reverse order: line first, then scores, and the count of live blocks goes from two to zero.](../../images/guide/thinking-defer.svg "Deferred statements run when the scope ends, newest first.")

## Checking for leaks

The two lines at the end of `main` in the leak program, the call to `heap_stats()` and the `print` of its counts, are a leak check you can keep in any program. Do the work in a function, and when it returns, look at the count:

```cpp decl
void run(Allocator& h);   // the whole program

int main() {
  Allocator h = heap();
  run(h);
  OAT_ASSERT(heap_stats().live_count == 0);
  return 0;
}
```

`OAT_ASSERT` stops the program with a message when its condition is false; [Errors and asserts](05-errors-and-asserts.md) covers it. The check has to come after `run` returns, because that is when the deferred frees inside it have run.

> [!IMPORTANT]
> The statistics are kept only in a debug build of oat, which is what you get unless you ask CMake for `-DCMAKE_BUILD_TYPE=Release`. In a release build `heap_stats()` returns zeros, and the leak check's `OAT_ASSERT` is compiled out with every other `OAT_ASSERT`.

The counter says how many blocks are out, not which line took them. To find the line, [build with AddressSanitizer](../7-shipping/02-debugging.md), a compiler feature that watches how the program uses memory while it runs: on Linux its leak report names the call that allocated each block.

## What goes wrong

**Freeing with a different allocator.** The block goes back to an allocator that never handed it out. A heap block freed through an arena is never given back, which is a leak. An arena block freed through the heap is passed to the C library's `free`, which is a crash. Keep one allocator per container, and when a function fills a container it was passed, pass the allocator beside it.

**Running out.** oat treats a failed allocation as the end of the program. It prints a line and aborts:

```console
.../oat-src/src/core/memory.cpp:112: oat assert failed: out of memory
Aborted
```

If `push` could fail, every `push` would need its result checked, and almost no program has anything useful to do when it cannot get 16 more bytes. A program that must survive it works within a fixed budget instead, with containers such as `FixedArray` that hold their elements inside themselves and never allocate.

**Using the heap for everything.** `heap()` is the right allocator for things that live a long time and are freed one by one. For the hundreds of small, short-lived things a program makes while it works, use an arena, the subject of [the next chapter](02-arenas.md).

## In short

| Write | What it means |
| --- | --- |
| `Allocator h = heap();` | The `malloc` allocator. Make it once and pass it down. It is safe to use from several threads. |
| `a.push(v, h)` | A call that can grow takes the allocator, by reference, as an argument. |
| `a.free(h)` | Containers have no destructor. Free with the allocator that grew it. |
| `OAT_DEFER(a.free(h));` | Runs the statement when the scope ends. Write it straight after the declaration. |
| `heap_stats().live_count` | Blocks still allocated from the heap. Zero at the end means no leaks. Debug builds only. |
| Out of memory | Fatal by design: `push` returns no error to check. |

---

Next: [Arenas and lifetimes](02-arenas.md)
