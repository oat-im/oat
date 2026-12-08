# Choosing a container

Pick the container that fits the job: what each one is for, what its operations cost, and what moves when it changes.

oat has eleven containers and no more. This chapter is the map: it does not teach any of them in depth, it tells you which chapter to read. It assumes you know what an `Allocator` is and why growing calls take one, from [Memory is an argument](../2-thinking/01-memory-is-an-argument.md).

## Start from what you have

![A chart from four questions to the types that answer them. A list of things leads to Array, FixedArray and RingBuffer; finding by key leads to Map, Set and BitSet; things that others refer to lead to Pool with Handle and to IntrusiveList; text leads to Str, StrBuf and StrTable with Sym.](../../images/guide/core-choose.svg "Four questions cover nearly every case. When two answers fit, take the one higher up: it is the plainer one.")

The same chart as a table, with the chapter that covers each:

| You have | Use | Chapter |
| --- | --- | --- |
| A list that grows, read by position or from start to end | `Array<T>` | [Arrays](02-arrays.md) |
| A short list whose largest size you know when you write the code | `FixedArray<T, N>` | [Arrays](02-arrays.md) |
| A queue, or "the last N of something" | `RingBuffer<T>` | [Arrays](02-arrays.md) |
| A yes or no for each of many numbered things | `BitSet`, `FixedBitSet<N>` | [Arrays](02-arrays.md) |
| Values you find by a key: a name, an id, a grid position | `Map<K, V>` | [Maps and sets](03-maps-and-sets.md) |
| Only the question "have I seen this key?" | `Set<K>` | [Maps and sets](03-maps-and-sets.md) |
| Text you are reading | `Str` | [Strings](04-strings.md) |
| Text you are building | `StrBuf` | [Strings](04-strings.md) |
| Names that are compared and used as keys all the time | `StrTable`, `Sym` | [Interned strings](05-interning.md) |
| Objects that are created and removed while other objects refer to them | `Pool<T>`, `Handle<T>` | [Pools](06-pools-and-lists.md) |
| Pool objects that also need an order, or membership in a group | `IntrusiveList<T>` | [Pools](06-pools-and-lists.md) |

If you are unsure, use an `Array`. Most data in most programs is a list that is filled and then walked, and no other container is walked faster. Move to something else when you can say which row of the table you are in.

## They are all small structs

Every container is a few fields that you can see. This program prints how large each one is:

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-sizes/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_sizes LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(sizes src/main.cpp)
oat_use(sizes LINT src)
target_precompile_headers(sizes PRIVATE <stdio.h>)
```

</details>

```cpp file=core-sizes/src/main.cpp
using namespace oat;

struct Enemy : ListNode<> {
  u32 hp;
};

int main() {
  printf("Array<u32>            %3zu bytes\n", sizeof(Array<u32>));
  printf("FixedArray<u32, 8>    %3zu bytes\n", sizeof(FixedArray<u32, 8>));
  printf("RingBuffer<u32>       %3zu bytes\n", sizeof(RingBuffer<u32>));
  printf("BitSet                %3zu bytes\n", sizeof(BitSet));
  printf("FixedBitSet<64>       %3zu bytes\n", sizeof(FixedBitSet<64>));
  printf("Map<u32, u32>         %3zu bytes\n", sizeof(Map<u32, u32>));
  printf("Set<u32>              %3zu bytes\n", sizeof(Set<u32>));
  printf("Pool<Enemy>           %3zu bytes\n", sizeof(Pool<Enemy>));
  printf("Handle<Enemy>         %3zu bytes\n", sizeof(Handle<Enemy>));
  printf("IntrusiveList<Enemy>  %3zu bytes\n", sizeof(IntrusiveList<Enemy>));
  printf("Str                   %3zu bytes\n", sizeof(Str));
  printf("StrBuf                %3zu bytes\n", sizeof(StrBuf));
  printf("Sym                   %3zu bytes\n", sizeof(Sym));
  printf("StrTable              %3zu bytes\n", sizeof(StrTable));
  return 0;
}
```

```console run=core-sizes
$ ./build/sizes
Array<u32>             16 bytes
FixedArray<u32, 8>     36 bytes
RingBuffer<u32>        24 bytes
BitSet                 16 bytes
FixedBitSet<64>         8 bytes
Map<u32, u32>          24 bytes
Set<u32>               24 bytes
Pool<Enemy>            32 bytes
Handle<Enemy>           8 bytes
IntrusiveList<Enemy>   16 bytes
Str                    16 bytes
StrBuf                 16 bytes
Sym                     4 bytes
StrTable              112 bytes
```

Two things follow from those numbers.

The growable ones (`Array`, `RingBuffer`, `BitSet`, `Map`, `Set`, `Pool`, `StrBuf`) hold a pointer and some counts. The elements are in a block that an allocator handed out. Copying the struct copies the pointer, not the elements, and nothing frees the block for you: [Plain data that moves](../2-thinking/03-plain-data.md) covers both.

The two `Fixed` ones hold their elements inside themselves: eight `u32` and a length make 36 bytes. They need no allocator and no `free`, they can be a field of another struct or a local variable, and copying one copies its elements.

## What each operation costs

"One step" below means the time does not depend on how many elements there are. "Shifts" means every element after that position is moved by one place. A hash is a number worked out from a key, which is how a map finds the key's place without searching.

| Container | Add | Remove | Find | Walk all |
| --- | --- | --- | --- | --- |
| `Array` | End: one step. Middle: shifts. | `remove_swap`: one step. `remove_ordered`: shifts. | By position: one step. By value: a loop you write. | Fastest there is: one block of memory. |
| `FixedArray` | As `Array`, and never allocates. | As `Array`. | As `Array`. | As `Array`. |
| `RingBuffer` | At the back only: one step. | Either end's pop: one step. | By position from the oldest: one step. | Oldest to newest. |
| `BitSet` | `set`: one step. | `unset`: one step. | `test`: one step. | `find_set` skips 64 clear bits at a time. |
| `Map`, `Set` | One hash and a short walk. | The same. | The same. | Every slot, used or not; no useful order. |
| `Pool` | One step. | One step. | By `Handle`: one step. | Live elements, in slot order. |
| `IntrusiveList` | Either end: one step. | Any element you hold: one step. | A walk. | In list order, following pointers. |
| `StrBuf` | Append: one step per character. | `clear` only. | | |

A growing call on `Array`, `Map`, `BitSet` or `StrBuf` now and then has to move everything to a larger block. Averaged over many calls it is still one step each, but one call in a long while is slow. When you know the size, `reserve` on an `Array`, a `Map` or a `StrBuf` does that work up front. A `Pool` grows by adding a block and moves nothing.

## What moves

What moves decides more designs than speed does. A pointer or reference to an element is only good while the element stays where it is.

| Container | An element moves when | So keep |
| --- | --- | --- |
| `Array`, `StrBuf` | Any call that takes an `Allocator` runs, or an earlier element is inserted or removed. | The index. |
| `FixedArray` | An earlier element is inserted or removed, or the struct that holds the `FixedArray` moves. | The index. |
| `RingBuffer` | Never, until `free`: its capacity is fixed at `create`. | Nothing for long: a position counts from the oldest element, so it changes with every `pop_front`. |
| `Map`, `Set` | Any insert or remove runs, of any key. | The key, and look it up again. |
| `Pool` | Never while it is live. | A `Handle`, or a pointer for as long as you know it is live. |
| `StrTable` | Never, until `destroy`. | The `Sym`, or the `Str` it gave you. |

[Indices, not pointers](../2-thinking/04-indices-not-pointers.md) shows the bug that the middle column causes and the habits in the right-hand column that prevent it.

## Two together

One container often is not the answer; two small ones are. The example program in [`examples/consumer`](../../../examples/consumer) keeps an inventory as an `Array` of items, which gives it an order and a fast walk, and a `Map` from an item's name to its position in that array, which gives it a fast lookup:

```cpp decl
struct Item {
  Sym name;
  u32 count;
};

struct Inventory {
  Array<Item> items;              // in the order they were picked up
  Map<Sym, u32> index_by_name;    // name -> position in `items`

  void add(Sym name, u32 count, Allocator& a) {
    if (u32* at = index_by_name.find(name)) {
      items[*at].count += count;
      return;
    }
    index_by_name.insert(name, items.len, a);
    items.push(Item{name, count}, a);
  }
};
```

The map stores positions, not pointers, so it stays right when the array grows.

## What is not here

oat has no linked list of separately allocated nodes, no sorted tree and no double-ended queue that grows. What to use instead:

| You wanted | Use |
| --- | --- |
| A sorted map you can walk in key order | An `Array` kept sorted with [`lower_bound`](07-algorithms.md), or a `Map` whose keys you sort when you need the order. |
| A queue with no fixed limit | An `Array` with a read position that you `clear()` when the queue runs empty, or a `RingBuffer` sized for the worst case. |
| A list with cheap removal from the middle | `Pool` plus `IntrusiveList`, or an `Array` with `remove_swap` if order does not matter. |
| A container of containers | It works (`Array<Array<u32>>`), but you free the inner ones yourself. An arena that is reset as a whole is usually less code: see [Arenas and lifetimes](../2-thinking/02-arenas.md). |

## In short

| Rule | Why |
| --- | --- |
| Unsure: `Array`. | Lists that are filled and walked are most of the data in a program. |
| Known small maximum: `FixedArray`. | No allocator, no `free`, lives inside its owner. |
| Find by key: `Map`. Find by position: `Array`. | A map costs a hash for each lookup; an index costs nothing. |
| Others refer to it and it can go away: `Pool` and `Handle`. | A stale `Handle` resolves to `nullptr`; a stale pointer does not. |
| Names: intern them into `Sym`. | Comparing and hashing a number is cheaper than a string. |
| Keep indices, keys and handles across calls that grow. | Growth moves elements; pointers to them dangle. |
| `len` is a field on `Array`, `FixedArray`, `RingBuffer` and `StrBuf`; `len()` is a function on `Map`, `Set`, `Pool` and `BitSet`. | Guess wrong and the compiler says `expression cannot be used as a function`, or that it cannot convert a function to `u32`. |

---

Next: [Arrays, rings and bit sets](02-arrays.md)
