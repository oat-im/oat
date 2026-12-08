# Indices, not pointers

Why a pointer into a container goes stale when the container grows, and the three things to keep in its place.

This is the rule that bites newcomers hardest, because breaking it often seems to work. The chapter shows the bug running, shows how to make it visible, and then gives the habits that make it impossible. It builds on [Plain data that moves](03-plain-data.md).

## Growth moves the elements

An `Array` keeps its elements in one block. When a `push` finds the block full, the array gets a block twice the size, the elements are copied across, and the old block goes back to the allocator. The elements now live at a different address, unless the allocator was able to extend the old block where it stood.

![An array of four elements is full. A push asks for a block twice the size, copies the four elements into it with memcpy, frees the old block and stores the fifth element. A pointer that was taken to the fourth element before the push still points into the old, freed block.](../../images/guide/array-growth.svg "A push that does not fit moves every element. A pointer taken earlier is left behind.")

Anything that remembered the old address is now wrong: a pointer, a reference, a `Span` or `Str` that views the storage, or the hidden pointer inside a range-`for` loop (`for (Enemy& e : enemies)`).

## The bug, running

This is the `src/main.cpp` of a new project, `dangle`:

```cpp file=thinking-dangle/src/main.cpp
using namespace oat;

struct Enemy {
  u32 id;
  u32 hp;
};

int main() {
  Allocator h = heap();

  Array<Enemy> enemies;
  OAT_DEFER(enemies.free(h));
  for (u32 i = 0; i < 8; ++i) enemies.push({i, 100}, h);

  Array<u32> scores;
  OAT_DEFER(scores.free(h));
  scores.push(0, h);

  Enemy* boss = &enemies[3];   // a pointer into the block
  enemies.push({8, 100}, h);   // no room: the block moves
  boss->hp -= 25;              // writes into the block it left

  printf("boss hp: %u\n", enemies[3].hp);
  return 0;
}
```

<details>
<summary>The build file</summary>

```cmake file=thinking-dangle/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(dangle LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(dangle src/main.cpp)
oat_use(dangle LINT src)
target_precompile_headers(dangle PRIVATE <stdio.h>)
```

</details>

The boss should end with 75. On the Linux machine this chapter was written on, the program prints:

```console
$ ./build/dangle
boss hp: 100
```

No crash and no warning: the hit landed in memory that no longer belongs to the array, and the boss is untouched. It gets stranger. Delete the three `scores` lines and the same program prints `boss hp: 75`, because `malloc` then happens to have room to extend the block where it stands and the old address stays good. The bug is still there. Whether you see it depends on what else the program allocated, which is why it tends to appear weeks after the line that caused it was written.

## Make it visible

AddressSanitizer is a compiler feature that watches every read and write and stops the program at the first one that touches freed memory. GCC and Clang have it built in. From the project folder, configure a second build folder with it turned on, for oat and for your program alike:

```bash
cmake -S . -B build-asan -DCMAKE_CXX_FLAGS="-fsanitize=address -g"
cmake --build build-asan
./build-asan/dangle
```

```console
==20826==ERROR: AddressSanitizer: heap-use-after-free ...
READ of size 4 at 0x50600000003c thread T0
    #0 0x55644ee83d32 in main /home/you/dangle/src/main.cpp:21
    ...
freed by thread T0 here:
    #0 0x7f06304fc778 in realloc
    ...
    #5 0x55644ee87033 in oat::detail::array_grow(...)
    #6 0x55644ee848e1 in oat::Array<Enemy>::grow(...)
    #7 0x55644ee8420c in oat::Array<Enemy>::push(...)
    #8 0x55644ee83ce0 in main /home/you/dangle/src/main.cpp:20
```

The report, shortened here, names both ends of the bug: line 21 used the memory, and the `push` on line 20 freed it by growing the array. [The debugging chapter](../7-shipping/02-debugging.md) has more on sanitizers. Running your tests in an ASan build is the single most useful habit for catching this.

## Keep an index

The fix is to remember *which* element, not *where* it is. An index says "the fourth one", and that stays true when the block moves:

```cpp file=thinking-dangle/src/main.cpp
using namespace oat;

struct Enemy {
  u32 id;
  u32 hp;
};

int main() {
  Allocator h = heap();

  Array<Enemy> enemies;
  OAT_DEFER(enemies.free(h));
  for (u32 i = 0; i < 8; ++i) enemies.push({i, 100}, h);

  Array<u32> scores;
  OAT_DEFER(scores.free(h));
  scores.push(0, h);

  u32 boss = 3;              // which element, not where it is
  enemies.push({8, 100}, h);
  enemies[boss].hp -= 25;    // looked up in the block as it is

  printf("boss hp: %u\n", enemies[boss].hp);
  return 0;
}
```

```console run=thinking-dangle
$ ./build/dangle
boss hp: 75
```

![After a push moves the array, a pointer saved earlier still aims at the freed block, while the index 3 is looked up in the new block and finds the right element.](../../images/guide/thinking-keep-index.svg "A pointer remembers an address. An index is looked up again each time it is used.")

An index is also half the size of a pointer, can be written to a save file, and means the same thing in a copy of the array.

## The rule, and three ways to follow it

**Any call that takes an `Allocator&` may move the container's storage. Do not hold a pointer, reference or view into a container across such a call on it.**

Between those calls, pointers are fine. `Enemy& e = enemies[i];` at the top of a loop body that pushes nothing is ordinary, good code. What you keep *across* a growing call is one of these:

| Keep | When | Cost |
| --- | --- | --- |
| An index (`u32`) | Elements are only added at the end, or you fix the index up when you remove | One add per use |
| A `Handle<T>` into a `Pool<T>` | Things come and go, and something else refers to them | A check per use |
| Nothing: look it up again | The thing has a key, in a `Map` | A lookup per use |

A `Pool` stores its elements in chunks that never move, and hands out a `Handle` instead of a pointer. The handle also knows when its element has been removed, which a pointer or an index cannot:

<!-- prelude
struct Enemy {
  u32 id;
  u32 hp;
};
-->

```cpp
Pool<Enemy> pool;
Handle<Enemy> boss = pool.add({3, 100}, h);

// A thousand more are added, and nothing moves.
for (u32 i = 0; i < 1000; ++i) pool.add({i, 100}, h);

// get gives nullptr once the boss has been removed.
if (Enemy* e = pool.get(boss)) e->hp -= 25;
pool.free(h);
```

[Pools, handles and lists](../3-core/06-pools-and-lists.md) covers them. A `Map` is stricter than an `Array`: any insert *or remove* can move its entries, so a pointer from `find` is good only until the next one.

```cpp
Map<u32, Enemy> by_id;
by_id.insert(7, {7, 100}, h);

Enemy* e = by_id.find(7);       // good until the next insert
by_id.insert(8, {8, 100}, h);   // may rebuild the table
e = by_id.find(7);              // so look it up again
e->hp -= 25;
by_id.free(h);
```

## Three places the rule hides

**A loop that adds to what it loops over.** A range-`for` holds a pointer to the current element. Loop by index when the body can push:

```cpp
Array<Enemy> enemies;
enemies.push({0, 0}, h);

for (u32 i = 0; i < enemies.len; ++i) {
  if (enemies[i].hp == 0) {
    enemies.push({100 + i, 50}, h);   // a replacement spawns
  }
}
enemies.free(h);
```

**Pushing an element of an array into the same array.** `a.push(a[0], h)` passes a reference to `a[0]`, and growth would free it before it is copied. A debug build stops with a message naming the mistake (the full path to `array.h` is left out here):

```console
array.h:44: oat assert failed: pushing an element of an Array into itself
Aborted
```

Copy the element out first:

```cpp
Array<u32> a;
a.push(1, h);

u32 first = a[0];      // a copy, on the stack
a.push(first, h);
a.free(h);
```

**Text.** `buf.view()` and `buf.c_str()` point into a `StrBuf`'s block, and a `Str` is a pointer and a length. Appending to the buffer can move it, so take the view after the last append.

> [!CAUTION]
> In an arena the bug is quieter still. Growth there does not free the old block, so a stale pointer reads the old copy of the element: valid memory, wrong data. An ASan build catches that too, because oat tells the sanitizer which arena bytes have been abandoned.

## Sizes are 32-bit

Lengths, capacities and indices in oat are `u32`. That is what makes an `Array` 16 bytes instead of 24, a `Handle` 8, and an index 4. The limit is 4,294,967,295 elements per container, and it is checked in every build: a container that would pass it stops the program with `oat container exceeds 2^32 - 1 elements`.

Write loops with `u32`. When a size comes from elsewhere as a `usize`, the 64-bit unsigned type the standard library uses, say so with a cast:

```cpp
Str name = "harbour";
u32 length = static_cast<u32>(name.size());
```

## In short

| Rule | Why |
| --- | --- |
| A call with an `Allocator&` may move the container | Growth copies the elements to a new block. |
| Keep a `u32` index across such calls | It is looked up in the block as it is now. |
| Keep a `Handle` when elements are removed too | A `Pool` never moves elements, and a stale handle resolves to `nullptr`. |
| Re-`find` after any `Map` insert or remove | Both can move entries. |
| Loop by index if the body pushes | A range-`for` holds a pointer. |
| Copy out before `a.push(a[i], h)` | The argument would be freed mid-call. |
| Test with `-fsanitize=address` | The bug is silent without it. |

---

Next: [Errors are values](05-errors-are-values.md)
