# Arenas and lifetimes

Give memory a lifetime instead of an owner: allocate from an arena, then release everything in it with one call.

[The last chapter](01-memory-is-an-argument.md) ended with a chore: every container gets a `free`, and a missed one is a leak. An arena removes most of that chore. This chapter shows what an arena is, how to decide what goes in one, and the few things it cannot do.

## An arena moves one pointer

An `Arena` gets a large block from another allocator and hands out pieces of it from front to back. Allocating is adding to a number. Nothing is searched and nothing is recorded per piece, so there is nothing to free piece by piece either: `reset()` moves the number back to zero and every piece is gone.

![An arena's block starts empty. Three allocations each take the next free bytes and move the used pointer forward. A reset moves the pointer back to the start and all three are gone at once.](../../images/guide/arena-bump.svg "Three allocations and a reset. The pointer is the arena's only bookkeeping.")

You make an arena from a backing allocator, ask it for an `Allocator`, and pass that wherever an allocator goes:

```cpp
Allocator h = heap();
Arena frame = Arena::create(h);      // its blocks come from h
Allocator temp = frame.allocator();  // takes from the arena

Array<u32> visible;
visible.push(7, temp);               // the same Array and push

frame.reset();     // all of it is gone; the block stays
frame.destroy();   // the block goes back to h
```

`visible` is never freed, and that is correct. Its memory belongs to the arena, and the arena gives it up as a whole.

## A frame loop

The classic use is work that repeats: a frame of a game, a request to a server, a line of a file. Each pass makes temporary things, uses them, and wants none of them afterwards. This program is the `src/main.cpp` of a new project folder, set up like `leak` in the last chapter; its build file is folded away under it.

```cpp file=thinking-arena/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();
  Arena frame = Arena::create(h);
  OAT_DEFER(frame.destroy());
  Allocator temp = frame.allocator();

  for (u32 n = 1; n <= 3; ++n) {
    Array<u32> visible;   // no free: the arena owns the memory
    for (u32 i = 0; i < n * 1000; ++i) visible.push(i, temp);

    StrBuf label;
    label.appendf(temp, "frame %u: %u visible", n, visible.len);

    printf("%s | arena holds %u bytes | heap blocks: %u\n",
           label.c_str(), u32(frame.used),
           u32(heap_stats().live_count));
    frame.reset();
  }

  printf("after the loop: arena holds %u bytes\n",
         u32(frame.used));
  return 0;
}
```

<details>
<summary>The build file</summary>

```cmake file=thinking-arena/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(frames LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(frames src/main.cpp)
oat_use(frames LINT src)
target_precompile_headers(frames PRIVATE <stdio.h>)
```

</details>

```console run=thinking-arena
$ ./build/frames
frame 1: 1000 visible | arena holds 4118 bytes | heap blocks: 1
frame 2: 2000 visible | arena holds 8214 bytes | heap blocks: 1
frame 3: 3000 visible | arena holds 16406 bytes | heap blocks: 1
after the loop: arena holds 0 bytes
```

Read the last column. Thousands of pushes and three strings were made, and the heap was asked for one block, once. `reset()` keeps that block, so from the second frame on the loop makes no calls to `malloc` at all. There is also no `free` in the loop to forget.

![A loop of four stages: begin the frame, allocate from the arena while working, use the results, reset. A bar under it shows the arena filling during each frame and dropping to empty at each reset, three times, on the same block.](../../images/guide/thinking-frame-loop.svg "Each frame fills the same block again. The heap is not involved after the first.")

## Think in lifetimes

With the heap you ask "who owns this, and when do they free it" about every object. With arenas you ask one question about a group: "when is all of this finished". Most of a program's memory falls into a few such groups.

| The memory is needed until | Use | Give it back with |
| --- | --- | --- |
| The end of this frame, request or loop pass | A frame arena | `reset()` once per pass |
| This level, document or connection is closed | An arena made when it opens | `destroy()` when it closes |
| The end of this function or block | An `ArenaScope` on an arena you already have | Nothing: the scope does it |
| Some later time nobody can name yet | `heap()` | A `free` call per container |

A function that returns something it allocated should not make this choice. It takes an `Allocator&` and uses it, and the caller, who knows how long the result is needed, passes a heap or an arena. That is why oat's own functions that build a path or read a file take an allocator.

## Give back part of an arena

`reset()` empties the arena. To undo only the recent allocations, take a mark first and return to it. `ArenaScope` does both ends for you: it takes a mark where it is declared and returns to it when its scope ends.

```cpp
{
  ArenaScope scope(frame);      // remembers where the arena is
  StrBuf path;
  path.appendf(temp, "saves/slot%u.sav", 3u);
  printf("writing %s\n", path.c_str());
}                               // back to there: path is gone

ArenaMark before = frame.mark();    // the same thing by hand
u32* scratch = frame.alloc_array<u32>(1024);
scratch[0] = 1;
frame.reset_to(before);
```

Use this for scratch work inside a function that was handed a longer-lived arena. Once you use threads, `os::scratch_arena()` gives each thread an arena meant for exactly this; [Threads and jobs](../4-os/03-threads-and-jobs.md) covers it.

## Growth inside an arena

When a container outgrows its block, it asks the allocator to resize it. An arena can do that for free in one case: when the block is the last thing it handed out, it moves the pointer further. In every other case it copies the elements to the end of the arena and leaves the old block behind as a hole until the next reset.

Replace `main.cpp` with this program, which fills two arrays three ways and prints how much of the arena each way used:

```cpp file=thinking-arena/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();
  Arena frame = Arena::create(h);
  OAT_DEFER(frame.destroy());
  Allocator temp = frame.allocator();

  Array<u32> a, b;
  for (u32 i = 0; i < 1000; ++i) a.push(i, temp);
  for (u32 i = 0; i < 1000; ++i) b.push(i, temp);
  printf("one after the other: %5u bytes\n", u32(frame.used));

  frame.reset();
  a = {};
  b = {};
  for (u32 i = 0; i < 1000; ++i) {
    a.push(i, temp);
    b.push(i, temp);
  }
  printf("taking turns:        %5u bytes\n", u32(frame.used));

  frame.reset();
  a = {};
  b = {};
  a.reserve(1000, temp);
  b.reserve(1000, temp);
  for (u32 i = 0; i < 1000; ++i) {
    a.push(i, temp);
    b.push(i, temp);
  }
  printf("reserved first:      %5u bytes\n", u32(frame.used));
  return 0;
}
```

```console run=thinking-arena
$ ./build/frames
one after the other:  8192 bytes
taking turns:        16320 bytes
reserved first:       8000 bytes
```

Taking turns costs twice the memory, because each array keeps growing while it is not the last allocation. Nothing is lost for good: the next `reset()` reclaims the holes. When you know roughly how many elements are coming, `reserve` first.

Note the `a = {};` lines. After `reset()` the arrays still hold pointers into memory the arena has taken back. Assigning an empty array makes them safe to use again.

## What an arena cannot do

**Free one thing in the middle.** Calling `free` on a container whose allocator is an arena is allowed, and unless that container was the last allocation it does nothing. If objects must come and go one at a time for as long as the program runs, an arena only ever fills up: use the heap, or a [`Pool`](../3-core/06-pools-and-lists.md).

**Keep things past a reset.** A pointer, a `Str` or a container that was allocated from the arena is invalid after `reset()`, and no compiler will tell you. Copy what has to survive into memory that lives longer, before the reset.

> [!WARNING]
> Reading arena memory after a reset usually appears to work, because the old bytes are still there until something else is allocated over them. A build with AddressSanitizer catches it: oat marks reset arena memory as off limits, so the first stray read stops the program with a report.

**Be shared between threads.** An arena has no lock. In a debug build, using one from a thread that did not create it stops the program with `Arena used from a thread that does not own it`. Give each thread its own arena, or hand one over with `adopt_thread()`.

**Move.** `frame.allocator()` records the address of `frame`. Copying the `Arena` struct somewhere else, or returning it from a function, leaves that allocator pointing at the old place. Make the arena where it will stay, then ask for its allocator.

## In short

| Write | What it does |
| --- | --- |
| `Arena a = Arena::create(h);` | An arena whose blocks come from `h`: 64 KB each, or pass a size as the second argument. |
| `Allocator temp = a.allocator();` | An allocator that takes from the arena. Pass it like any other. |
| `a.reset();` | Everything allocated from the arena is gone. The blocks are kept for reuse. |
| `ArenaScope scope(a);` | Undoes, at the end of the scope, every allocation made after this line. |
| `a.mark()`, `a.reset_to(m)` | The same by hand. |
| `a.destroy();` | Gives the blocks back to `h`. Pair it with `create` using `OAT_DEFER`. |
| No `free` | Containers filled from an arena are not freed one by one. |

---

Next: [Plain data that moves](03-plain-data.md)
