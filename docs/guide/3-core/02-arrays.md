# Arrays, rings and bit sets

Use `Array` for lists, `FixedArray` when the size has a known limit, `RingBuffer` for queues and histories, and `BitSet` for flags.

Everything in this chapter is declared in [`oat/array.h`](../../../include/oat/array.h). This chapter assumes you have met `Allocator h = heap();` and `OAT_DEFER` in [Your first project](../1-start/03-first-project.md).

## Array

An `Array<T>` is a list of values of one type, `T`, that grows as you add to it. The values are its **elements**. It is three fields: `data` points at a block of memory that holds the elements, `len` says how many are in use and `cap` says how many the block has room for.

Here is the smallest use, a line at a time:

```cpp
Array<u32> scores;                        // empty: no memory yet
OAT_DEFER(scores.free(h));                // give the memory back when this scope ends

scores.push(70, h);                       // add at the end; may need memory, so it takes h
scores.push(90, h);

u32 first = scores[0];                    // by position, counted from 0
u32 count = scores.len;                   // how many: a field, no brackets
for (u32 s : scores) print("%u\n", s);    // every element, in order
```

`h` is the heap allocator from [Your first project](../1-start/03-first-project.md). `Array` has no constructor and no destructor, which is why the second line is there: nothing frees the block unless you say so.

The next program runs through the calls that change an array, and prints the array after each. `show` is a helper that prints a label and the elements:

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-arrays/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_arrays LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(arrays src/main.cpp)
oat_use(arrays LINT src)
```

</details>

```cpp file=core-arrays/src/main.cpp
using namespace oat;

static void show(const char* what, Span<const u32> items) {
  print("%-20s", what);
  for (u32 v : items) print(" %u", v);
  print("\n");
}

int main() {
  Allocator h = heap();

  Array<u32> a;
  OAT_DEFER(a.free(h));

  for (u32 i = 1; i <= 6; ++i) a.push(i * 10, h);
  show("six pushes", a.span());

  a.insert(1, 15, h);
  show("insert(1, 15)", a.span());

  a.remove_ordered(2);
  show("remove_ordered(2)", a.span());

  a.remove_swap(0);
  show("remove_swap(0)", a.span());

  u32 last = a.pop();
  print("%-20s %u\n", "pop() returned", last);

  a.resize(7, h);
  show("resize(7)", a.span());

  a.clear();
  print("after clear(): len %u, cap %u\n", a.len, a.cap);
  return 0;
}
```

```console run=core-arrays
$ ./build/arrays
six pushes           10 20 30 40 50 60
insert(1, 15)        10 15 20 30 40 50 60
remove_ordered(2)    10 15 30 40 50 60
remove_swap(0)       60 15 30 40 50
pop() returned       50
resize(7)            60 15 30 40 0 0 0
after clear(): len 0, cap 8
```

Read the output a line at a time against the call named at its left.

`show` takes a `Span<const u32>`. A **span** is a pointer and a length that view elements stored somewhere else; it owns nothing. `a.span()` makes one over an array's elements. A function that only reads a list should take a `Span`, because then it works for an `Array`, a `FixedArray`, a plain C array or part of any of them.

Calls that can need more room (`push`, `insert`, `resize`) end with the allocator. Calls that cannot (`remove_ordered`, `remove_swap`, `pop`, `clear`) do not take one.

`clear()` set `len` to 0 and kept the block: `cap` is still 8. An array you refill every frame should be cleared, not freed, so that it stops allocating after the first frame. `free(h)` is what gives the block back.

## The calls you will use

| Call | What it does |
| --- | --- |
| `a.push(v, h)` | Adds `v` at the end and returns a reference to the new element. |
| `a.push_many(span, h)` | Adds a whole span at the end. This is how you copy an array: `b.push_many(a.span(), h)`. |
| `a.pop()` | Removes the last element and returns it. |
| `a.insert(i, v, h)` | Puts `v` at position `i` and moves the rest up by one. |
| `a.remove_ordered(i)`, `a.remove_swap(i)` | Remove the element at `i`. `remove_ordered` keeps the order; `remove_swap` moves one element and does not. |
| `a[i]`, `a.last()` | The element at `i`; the last element. |
| `a.len`, `a.is_empty()` | How many elements; whether there are none. `len` is a field: no brackets. |
| `for (T& v : a)` | Walks the elements in order. |
| `a.span()` | A `Span<T>` over the elements, for functions and for [`sort`](09-sorting-and-searching.md). |
| `a.reserve(n, h)` | Makes room for `n` elements in total, without changing `len`. |
| `a.resize(n, h)` | Sets `len` to `n`. New elements are zero bytes. |
| `a.clear()`, `a.free(h)` | Forget the elements but keep the block; give the block back. |

Positions and lengths are `u32`, so write `for (u32 i = 0; i < a.len; ++i)`. An `Array` cannot hold more than 4,294,967,295 elements, and a program that tries stops with an assert.

A new array has no block. The first `push` asks for one, and each time the block fills up the array asks for a larger one and moves the elements into it. If you know you are about to add a thousand elements, `a.reserve(1000, h)` first makes one request instead of several.

## Two ways to remove

![Removing the element at position 1 of the array 10 20 30 40 50. remove_ordered moves 30, 40 and 50 down one place each and keeps the order. remove_swap moves 50, the last element, into the hole and changes the order.](../../images/guide/core-remove.svg "`remove_ordered` keeps the order and moves every later element. `remove_swap` moves one element and gives up the order.")

`remove_ordered(i)` closes the gap by moving every later element down. `remove_swap(i)` moves the last element into the gap, which is one copy however long the array is. Use `remove_swap` whenever the order of the list means nothing: a list of live particles, of open connections, of enemies to update. The element that was last now has the index `i`, so nothing else may be holding its old index.

To remove while you walk, use an index and do not step forward after a removal, because a different element is now at `i`:

```cpp
i32 start[] = {12, 0, 7, -3, 9};
Array<i32> hp;
OAT_DEFER(hp.free(h));
hp.push_many(start, h);

for (u32 i = 0; i < hp.len;) {
  if (hp[i] <= 0) hp.remove_swap(i);
  else ++i;
}
```

A `for (i32& v : hp)` loop cannot remove as it walks: it has no index to hand to `remove_swap`.

## What goes wrong

**Reading past the end.** `a[i]` with `i >= a.len` is a bug, and a debug build says where:

```console
$ ./build/arrays
/tmp/arrays/build/_deps/oat-src/include/oat/array.h:133: oat assert failed: i < len
Aborted
```

The same goes for `pop()` and `last()` on an empty array. A release build has these checks compiled out and reads whatever memory is there, so test in debug.

**Keeping a pointer across a growing call.** `u32& first = a[0]; a.push(1, h);` leaves `first` pointing into a block that may have been given back. [Indices and handles](../2-thinking/04-indices-and-handles.md) is about this one bug. The reference that `push` returns has the same limit: use it straight away, do not store it.

**Pushing an element of the array into itself.** `a.push(a[0], h)` passes a reference into the block that `push` is about to replace. A debug build stops with `pushing an element of an Array into itself`. Copy it out first: `u32 v = a[0]; a.push(v, h);`.

**Elements that need a constructor or destructor run.** `resize` fills new elements with zero bytes and nothing ever runs a destructor, so element types must be plain data. [Plain-data containers](../2-thinking/03-plain-data.md) explains the two compile errors you get otherwise.

## FixedArray

A `FixedArray<T, N>` holds up to `N` elements inside itself. It has the calls of `Array` without the allocator argument, except three it does not have at all: `reserve`, `free` and `push_many`.

```cpp
FixedArray<u32, 4> hand;
for (u32 card = 1; !hand.is_full(); ++card) hand.push(card);
// hand.len is 4, hand.capacity() is 4
```

Use it for a list with a small limit that the design itself guarantees: the four players of a match, the eight neighbours of a tile, the buttons of a gamepad. It can be a local variable or a field, costs no allocation, and copying it copies the elements.

A push onto a full `FixedArray` stops the program, in release builds too, with `oat assert failed: len < N`. `N` must therefore be a real limit, not a guess. Where the limit is a guess, test `is_full()` before each push, or use an `Array`.

## RingBuffer

A `RingBuffer<T>` is a queue with a capacity fixed when it is created. Elements go in at the back and come out at the front, and neither end moves anything:

![A ring buffer of four slots. Three pushes fill slots 0 to 2, a fourth fills it, and a fifth with push_back_overwrite drops the oldest element and writes over its slot, so the newest elements wrap round to the start of the block.](../../images/guide/core-ring.svg "`head` marks the oldest element. A push past the last slot wraps to the first; `push_back_overwrite` on a full ring drops the oldest to make room.")

This program keeps the last four frame times and prints their average:

```cpp file=core-arrays/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();

  // The last four frame times, in milliseconds.
  RingBuffer<f32> recent = RingBuffer<f32>::create(4, h);
  OAT_DEFER(recent.free(h));

  f32 frames[] = {16.0f, 17.0f, 16.0f, 33.0f, 16.0f, 15.0f};
  for (f32 ms : frames) {
    recent.push_back_overwrite(ms);

    f32 sum = 0;
    for (f32 v : recent) sum += v;
    f32 average = sum / static_cast<f32>(recent.len);
    print("frame %4.1f ms   average of last %u: %5.2f ms\n", ms, recent.len,
          average);
  }

  print("oldest %.1f, newest %.1f\n", recent.front(), recent.back());
  return 0;
}
```

```console run=core-arrays
$ ./build/arrays
frame 16.0 ms   average of last 1: 16.00 ms
frame 17.0 ms   average of last 2: 16.50 ms
frame 16.0 ms   average of last 3: 16.33 ms
frame 33.0 ms   average of last 4: 20.50 ms
frame 16.0 ms   average of last 4: 20.50 ms
frame 15.0 ms   average of last 4: 20.00 ms
oldest 16.0, newest 15.0
```

There are two ways to push, and which one you call decides what a full buffer means:

| Call | When the ring is full |
| --- | --- |
| `r.push_back(v)` | Stores nothing and returns `false`. For a queue of work: the caller must slow down or drop the item knowingly. |
| `r.push_back_overwrite(v)` | Drops the oldest element, then stores `v`. For a history: only the latest N matter. |

`pop_front()` removes and returns the oldest element, and `pop_back()` removes and returns the newest. `r[0]` is the oldest and `r[r.len - 1]` is the newest, and a range-`for` walks in that order. A ring never grows: when you need a queue with no limit, see [Choosing a container](01-choosing-a-container.md#what-is-not-here).

## BitSet and FixedBitSet

A `BitSet` is one bit for each of a run of numbered things: has this tile been seen, is this slot in use, did this entity move this frame. It takes an eighth of the memory of an `Array<bool>`, and counting or searching it works on 64 bits at a time.

```cpp
// One bit for each tile of a 10 x 4 map: has the player seen it?
BitSet seen;
OAT_DEFER(seen.free(h));
seen.resize(40, h);          // 40 bits, all clear

seen.set(3);
seen.set(12);
seen.set(13);
seen.set(39);
seen.unset(12);

print("%u of %u tiles seen:", seen.count(), seen.len());
for (u32 i = seen.find_set(); i != U32_MAX; i = seen.find_set(i + 1)) {
  print(" %u", i);
}
```

That prints `3 of 40 tiles seen: 3 13 39`. The loop at the end is the way to visit the set bits: `find_set(from)` returns the position of the first set bit at or after `from`, or `U32_MAX` when there are no more.

The other `BitSet` calls are `test(i)`, `toggle(i)`, `assign(i, on)`, `set_all()` and `clear_all()`. `resize` keeps the bits that are still in range and clears the new ones. `FixedBitSet<N>` is the same with the size in the type: no allocator, no `free`, and it fits in a struct.

A `BitSet` is the wrong tool when the numbers are sparse. To remember which of a billion possible ids you have seen, a [`Set`](03-maps-and-sets.md) of the ids uses memory for the ones present; a bit set uses it for all billion.

## In short

| Remember | Because |
| --- | --- |
| `push(v, h)`, `a[i]`, `a.len`, `for (T& v : a)` | Most code needs nothing else. |
| `remove_swap` unless order matters | One copy instead of a shift of everything after `i`. |
| `clear()` to reuse, `free(h)` to give back | `clear` keeps `cap`, so a refilled array stops allocating. |
| `reserve(n, h)` before a known burst | One block request instead of several. |
| Take `Span<const T>` in functions that read | Works for every kind of array. |
| `FixedArray<T, N>` aborts when full | The `len < N` check stays on in release builds. |
| `push_back` refuses, `push_back_overwrite` drops the oldest | Pick by whether old data still matters. |
| `find_set(i + 1)` in a loop until `U32_MAX` | Visits the set bits of a `BitSet`. |

---

Next: [Maps and sets](03-maps-and-sets.md)
