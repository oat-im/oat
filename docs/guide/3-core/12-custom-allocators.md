# Writing an allocator

Write an allocator of your own: first one that puts a budget on the heap, then a buddy allocator that serves a fixed pool of memory.

Every oat container gets its memory through an `Allocator`. The library comes with two, `heap()` and the one an `Arena` gives you, and this chapter shows how to write a third. It is the most advanced chapter of this guide, and most programs never need it. It assumes you have read [Allocators](../2-thinking/01-allocators.md), [Arenas and lifetimes](../2-thinking/02-arenas.md) and [Arrays, rings and bit sets](02-arrays.md).

## Why a program brings its own

On a desktop computer, `malloc` asks the operating system for memory, and the operating system has a great deal to give: when the machine runs short, it moves memory that is not in use out to a disk. Three kinds of program have never had that.

- **A program on a machine with fixed memory.** A games console of the mid-1990s had a few megabytes of memory and no way to move any of it out to a disk. A game that asked for one byte more than the machine had stopped. It was common to decide before the game shipped how many bytes the sound, the level and the effects each got, and to give each of them an allocator that held it to that number.
- **A program with no operating system.** The program on a microcontroller, the small computer inside an appliance, may have only a few kilobytes of memory, and has nothing beneath it to ask. If it allocates at all, the allocator is part of the program and the memory is an array in the program.
- **The operating system.** A kernel, the core of an operating system, cannot call `malloc`, because the kernel is what `malloc` asks. It manages the machine's memory with allocators of its own. Linux hands out pages of memory with the buddy method that the second half of this chapter builds.

Those reasons still hold for a game that must fit a console's memory and for firmware, the program in a device. There are two more. A program that runs for weeks and frees blocks of many sizes can end with its free memory in pieces that are each too small to use, which is called **fragmentation**. An allocator of your own can also count, log or limit what one part of a program allocates, which the general heap does not do.

## One function does three jobs

An `Allocator` is a pointer to a function, `fn`, and a pointer to that function's own data, `ctx`. The calls `alloc`, `resize` and `free` all end in `fn`, and its arguments say which job it has:

| Call | `old_ptr` | `new_size` | The function must |
| --- | --- | --- | --- |
| `a.alloc(size, align)` | `nullptr` | Above 0 | Return a block of that size. |
| `a.resize(p, old_size, new_size, align)` | The block | Above 0 | Return a block of the new size that holds the old contents, at the same address or at another. |
| `a.free(p, size)` | The block | 0 | Take the block back and return `nullptr`. |

Three rules come with it.

- **The caller says how big the block was.** `old_size` is the size the block was allocated or last resized with. Your allocator does not have to store a size in front of every block, as `malloc` does because `free` in C is given only a pointer.
- **The address is a multiple of `align`.** `align` is a power of two, and it is 0 when the call is a free.
- **There is no failure to report.** For a size above 0 the function never returns `nullptr`. An allocator that has no memory left stops the program with `OAT_CHECK`, which tests its condition in every build.

## A budget on top of another allocator

The smallest useful allocator does none of the work itself. This one counts the bytes that pass through it, refuses to go over a limit, and hands every call on to the allocator it was given:

```cpp decl
struct Budget {
  Allocator backing;
  usize limit = 0;
  usize used = 0;
};

static void* budget_fn(void* ctx, void* old_ptr, usize old_size, usize new_size,
                       usize align) {
  Budget* b = static_cast<Budget*>(ctx);
  usize used = b->used - old_size + new_size;
  OAT_CHECK(used <= b->limit);
  b->used = used;
  return b->backing.fn(b->backing.ctx, old_ptr, old_size, new_size, align);
}
```

`ctx` arrives as a `void*`, and the function casts it back to the struct that it points to. One line of arithmetic covers all three jobs, because `old_size` is 0 on an allocation and `new_size` is 0 on a free.

```cpp
Budget sound{h, 64 * 1024};
Allocator a{budget_fn, &sound};

Array<f32> samples;
for (u32 i = 0; i < 1000; ++i) samples.push(0.0f, a);
OAT_ASSERT(sound.used == 1024 * sizeof(f32));   // the capacity, not the length

samples.free(a);
OAT_ASSERT(sound.used == 0);
```

Code that is given `a` cannot hold more than 64 KB at once, and `sound.used` says at any moment how much it holds. The `Budget` must live for as long as any allocator that points to it.

## A fixed pool, split in halves

The budget still takes its memory from the heap. The second allocator takes it from one array inside the program, which is what a machine without a heap needs. It has to do what `malloc` does: hand out blocks of any size, take them back in any order and use the returned memory again.

A **buddy allocator** does that with blocks whose sizes are powers of two. The pool starts as one free block. To serve a request, the allocator rounds the size up to a power of two, takes the smallest free block that is big enough, and splits it in half until one half is the size it wants. The two halves of a split are **buddies**. When a block is freed and its buddy is free too, the two merge into the block they were split from, and that block may merge with its own buddy in turn. The method dates from the 1960s.

![A pool of 512 bytes is one free block. A request for 100 bytes splits it into two blocks of 256, then splits the first of those into two of 128, and the request gets the first 128 bytes. When that block is freed, it merges with the free 128 beside it into a block of 256, which merges with the other 256 into the whole pool.](../../images/guide/core-buddy.svg "A split makes two buddies. A free merges a block with its buddy whenever the buddy is free.")

The allocator keeps two records. The first is a list of the free blocks of each size. The links of a list are written into the free blocks themselves, since nothing else is using those bytes. The second is one bit for every block of every size, set while that block is free, so that a free can ask about a buddy without searching a list.

## The pool and its records

The program is shown in five parts. The first is the data:

```cpp file=core-buddy/src/main.cpp append
using namespace oat;

constexpr u32 MIN_SHIFT = 6;    // order 0 is 64 bytes
constexpr u32 MAX_ORDER = 19;   // order 19 is the whole pool
constexpr usize POOL_SIZE = usize{1} << (MIN_SHIFT + MAX_ORDER);

// A free block keeps the links of its free list in its own bytes.
struct FreeBlock {
  FreeBlock* prev;
  FreeBlock* next;
};

struct Buddy {
  alignas(4096) u8 pool[POOL_SIZE];
  FreeBlock* free_lists[MAX_ORDER + 1];   // one list per order
  FixedBitSet<2u << MAX_ORDER> is_free;   // one bit per block of every order
};

static Buddy g_buddy;
```

A block's **order** says how many times it has been doubled from the smallest block: order 0 is 64 bytes, order 1 is 128, and order 19 is the whole pool of 32 MB. `g_buddy` is a global that starts as zeros. Such a global takes no room in the executable file: its memory is set aside when the program is loaded.

<details>
<summary>The build file for this program</summary>

```cmake file=core-buddy/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_buddy LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(buddy src/main.cpp)
oat_use(buddy LINT src)
```

</details>

The second part is the arithmetic and the two list operations:

```cpp file=core-buddy/src/main.cpp append
static usize block_size(u32 order) { return usize{1} << (MIN_SHIFT + order); }

// The smallest order whose block holds `size` bytes.
static u32 order_of(usize size) {
  if (size <= block_size(0)) return 0;
  return static_cast<u32>(bit_width(size - 1)) - MIN_SHIFT;
}

// The bit in is_free for the block of `order` at `offset`.
static u32 bit_of(u32 order, usize offset) {
  return (1u << (MAX_ORDER - order)) + static_cast<u32>(offset >> (MIN_SHIFT + order));
}

static void list_push(Buddy& b, u32 order, usize offset) {
  FreeBlock* f = reinterpret_cast<FreeBlock*>(b.pool + offset);
  f->prev = nullptr;
  f->next = b.free_lists[order];
  if (f->next) f->next->prev = f;
  b.free_lists[order] = f;
  b.is_free.set(bit_of(order, offset));
}

static void list_remove(Buddy& b, u32 order, usize offset) {
  FreeBlock* f = reinterpret_cast<FreeBlock*>(b.pool + offset);
  if (f->prev) f->prev->next = f->next;
  else b.free_lists[order] = f->next;
  if (f->next) f->next->prev = f->prev;
  b.is_free.unset(bit_of(order, offset));
}
```

`bit_width(n)` is the number of bits needed to write `n`, so `bit_width(size - 1)` is the exponent of the smallest power of two that holds `size` bytes. `bit_of` numbers the blocks from the largest down: the whole pool is bit 1, its two halves are bits 2 and 3, and the four quarters are bits 4 to 7.

## Splitting and merging

```cpp file=core-buddy/src/main.cpp append
static void* buddy_take(Buddy& b, u32 order) {
  u32 k = order;
  while (k <= MAX_ORDER && !b.free_lists[k]) ++k;
  OAT_CHECK(k <= MAX_ORDER);   // the pool is full
  usize offset = static_cast<usize>(reinterpret_cast<u8*>(b.free_lists[k]) - b.pool);
  list_remove(b, k, offset);
  while (k > order) {          // split, and keep the lower half
    --k;
    list_push(b, k, offset + block_size(k));
  }
  return b.pool + offset;
}

static void buddy_give(Buddy& b, void* p, u32 order) {
  usize offset = static_cast<usize>(static_cast<u8*>(p) - b.pool);
  while (order < MAX_ORDER) {  // merge for as long as the buddy is free
    usize buddy = offset ^ block_size(order);
    if (!b.is_free.test(bit_of(order, buddy))) break;
    list_remove(b, order, buddy);
    if (buddy < offset) offset = buddy;
    ++order;
  }
  list_push(b, order, offset);
}
```

`buddy_take` looks for a free block of the order it wants, then of each larger order. It splits what it finds, puts the upper half of every split on a free list and keeps the lower half. `buddy_give` works out where the buddy is with `offset ^ block_size(order)`: the offsets of two buddies differ in exactly one bit. While the buddy is free, the function takes the buddy off its list and carries on one order up with the merged block.

## The function, and a run

```cpp file=core-buddy/src/main.cpp append
static void* buddy_fn(void* ctx, void* old_ptr, usize old_size, usize new_size,
                      usize align) {
  Buddy& b = *static_cast<Buddy*>(ctx);
  if (new_size == 0) {
    buddy_give(b, old_ptr, order_of(old_size));
    return nullptr;
  }
  u32 order = order_of(new_size);
  OAT_CHECK(order <= MAX_ORDER);
  OAT_CHECK(align <= block_size(order) && align <= 4096);
  if (!old_ptr) return buddy_take(b, order);
  if (order == order_of(old_size)) return old_ptr;   // it still fits its block
  void* p = buddy_take(b, order);
  memcpy(p, old_ptr, min(old_size, new_size));
  buddy_give(b, old_ptr, order_of(old_size));
  return p;
}

// Call once for each Buddy: the whole pool starts as one free block.
static Allocator buddy_create(Buddy& b) {
  list_push(b, MAX_ORDER, 0);
  return Allocator{buddy_fn, &b};
}
```

The function finds a block's order from the size the caller passes, so a block has no header and the caller gets every byte of it. A resize that still fits the block returns the same pointer. The second `OAT_CHECK` states what this pool can align: a block is aligned to its own size, and the pool itself to 4,096 bytes.

The last part uses the allocator the way any other is used, and prints the free lists as it goes:

```cpp file=core-buddy/src/main.cpp append
struct Particle {
  f32 x, y, dx, dy;
};

static void report(Str when, Buddy& b) {
  usize bytes = 0;
  u32 blocks = 0;
  for (u32 k = 0; k <= MAX_ORDER; ++k) {
    for (FreeBlock* f = b.free_lists[k]; f; f = f->next) {
      bytes += block_size(k);
      blocks += 1;
    }
  }
  print("%s %u bytes free in %u block(s)\n", when, bytes, blocks);
}

int main() {
  Allocator a = buddy_create(g_buddy);
  report("at the start: ", g_buddy);

  Array<Particle> particles;
  for (u32 i = 0; i < 1000; ++i) particles.push(Particle{0, 0, 1, 1}, a);
  report("1000 particles:", g_buddy);

  StrBuf note;
  note.appendf(a, "%u particles", particles.len);
  report("and a note:   ", g_buddy);

  note.free(a);
  particles.free(a);
  report("all freed:    ", g_buddy);
  return 0;
}
```

```console run=core-buddy
$ ./build/buddy
at the start:  33554432 bytes free in 1 block(s)
1000 particles: 33538048 bytes free in 11 block(s)
and a note:    33537984 bytes free in 18 block(s)
all freed:     33554432 bytes free in 1 block(s)
```

The array ends with room for 1,024 particles, which is 16,384 bytes and a block of order 8. Reaching that order from order 19 took eleven splits, and each split left one free block. The smaller blocks that the array had while it grew have all merged back. The note's few bytes take a whole block of 64, cut from the free block of order 8 by eight more splits. After the two frees every block has merged with its buddy, and the pool is one block again.

## What it costs, and when not to write one

- **A block is rounded up to a power of two.** A request for 65 bytes takes 128, so up to half of a block can go unused. In exchange, a freed block has one known neighbour to merge with, and one line of arithmetic finds it.
- **This one is for one thread.** `heap()` may be called from several threads at once and `buddy_fn` may not. To share it, take a lock at the top of `buddy_fn`.
- **An arena is usually the better tool.** Things that are made together and thrown away together belong in an `Arena`, and `Arena::create(a)` takes its blocks from any allocator, this one included. Objects of one type that come and go belong in a [`Pool`](07-pools-and-handles.md).
- **A desktop program rarely needs any of this.** Use `heap()` and arenas until a measurement or a hard limit says otherwise.

## In short

| You write | It means |
| --- | --- |
| `Allocator a{my_fn, &my_state};` | An allocator is your function and a pointer to your data. |
| `old_ptr == nullptr` | The call is an allocation. |
| `new_size == 0` | The call is a free. Return `nullptr`. |
| Both set | The call is a resize. Keep the contents, at the same address or a new one. |
| `old_size` | The size the caller got last time. No header is needed to remember it. |
| `OAT_CHECK(...)` when memory runs out | Out of memory stops the program. The function never returns `nullptr` for a size above 0. |
| `memcpy`, `bit_width` | The byte copy and the power-of-two arithmetic an allocator needs, under oat's names. |

---

Next: [The operating system](../4-os/README.md)
