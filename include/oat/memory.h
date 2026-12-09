// oat/memory.h - the Allocator interface, the heap, and Arena.
#pragma once

/// @header
/// `Allocator` is the interface through which every oat container gets memory. `heap` returns the allocator backed by `malloc`, and `Arena` hands out memory from large blocks and gives all of it back at once.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/memory.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/memory.h`](../../include/oat/memory.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Allocators](../guide/2-thinking/01-allocators.md), [Arenas and lifetimes](../guide/2-thinking/02-arenas.md), [Writing an allocator](../guide/3-core/12-custom-allocators.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Allocator`](memory/Allocator.md) | A function pointer and a context that allocate, resize and free memory. |
/// | [`HeapStats`](memory/HeapStats.md) | Counts of the memory that the heap has handed out. |
/// | [`Arena`](memory/Arena.md) | An allocator that hands out memory from the front of large blocks. |
/// | [`ArenaMark`](memory/ArenaMark.md) | A position in an `Arena` to return to later. |
/// | [`ArenaScope`](memory/ArenaScope.md) | Returns an `Arena` to a mark when the scope ends. |
/// | [`ArenaBlock`](memory/ArenaBlock.md) | One block of an `Arena`, declared but not defined in the header. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`alloc_array`](memory/alloc_array.md) | Allocates uninitialized storage for a number of objects from an `Allocator`. |
/// | [`heap`](memory/heap.md) | Returns the thread-safe allocator backed by `malloc`. |
/// | [`heap_stats`](memory/heap_stats.md) | Returns the heap's counts at the moment of the call. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/base.h`](base.md) | `OAT_DEBUG`, `assert_fail` and `set_assert_handler`. |
/// | [`oat/array.h`](array.md) | `Array<T>`, which takes an `Allocator`. |
/// | [`oat/os/thread.h`](os/thread.md) | Threads, each of which needs its own `Arena`. |

#include "base.h"

namespace oat {

/// @page Allocator
/// An `Allocator` is a function pointer, `fn`, and a context pointer, `ctx`, that is passed to `fn` on every call. Every oat container gets its memory through an `Allocator`. The one function allocates, resizes and frees, and it tells the three apart by its arguments:
///
/// | Operation | `old_ptr` | `new_size` | `align` |
/// | --- | --- | --- | --- |
/// | Allocate | `nullptr` | more than 0 | the alignment |
/// | Resize | the block | more than 0 | the alignment |
/// | Free | the block | 0 | 0 |
///
/// A resize keeps the contents of the block up to the smaller of the two sizes. Running out of memory is fatal, so `fn` never returns `nullptr` for a size above zero.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `void* (*fn)(void* ctx, void* old_ptr, usize old_size, usize new_size, usize align) = nullptr` | The function that does the work. |
/// | `void* ctx = nullptr` | The context, passed to `fn` as its first argument. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`alloc`](Allocator/alloc.md) | Allocates a block of a size and an alignment. |
/// | [`resize`](Allocator/resize.md) | Changes the size of a block and keeps its contents. |
/// | [`free`](Allocator/free.md) | Gives a block back. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`alloc_array`](alloc_array.md) | Allocates storage for a number of objects of one type. |
/// | [`heap`](heap.md) | Returns the allocator backed by `malloc`. |
/// | [`Arena::allocator`](Arena/allocator.md) | Returns an allocator that takes its memory from an arena. |
///
/// ## Notes
///
/// An `Allocator` is a plain value. Copying one copies the two pointers, and the copy uses the same memory source.
///
/// The caller passes the size of a block back on every resize and free, so an allocator does not need to record the size. The size passed must be the size that the block was allocated or last resized with.
///
/// The member functions do not check that `fn` is set. A default-constructed `Allocator` has no function to call.
///
/// ## Example
///
/// ```cpp decl
/// struct Counting {
///   Allocator inner;
///   usize calls = 0;
/// };
///
/// static void* counting_fn(void* ctx, void* old_ptr, usize old_size, usize new_size, usize align) {
///   Counting* c = static_cast<Counting*>(ctx);
///   c->calls += 1;
///   return c->inner.fn(c->inner.ctx, old_ptr, old_size, new_size, align);
/// }
/// ```
///
/// ```cpp
/// Counting counting{h};
/// Allocator a{counting_fn, &counting};
///
/// void* p = a.alloc(64, 16);
/// p = a.resize(p, 64, 128, 16);
/// a.free(p, 128);
/// OAT_ASSERT(counting.calls == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`heap`](heap.md) | The allocator most programs start from. |
/// | [`Arena`](Arena.md) | An allocator that gives back all its memory at once. |
/// | [`Array`](../array/Array.md) | A container that takes an `Allocator`. |
struct Allocator {
  void* (*fn)(void* ctx, void* old_ptr, usize old_size, usize new_size, usize align) = nullptr;
  void* ctx = nullptr;

  /// @page Allocator/alloc
  /// Allocates `size` bytes aligned to `align` by calling `fn` with `old_ptr` set to `nullptr`. If `size` is 0, `alloc` returns `nullptr` without calling `fn`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `size` | The number of bytes to allocate. |
  /// | `align` | The alignment of the block in bytes. The heap and the arena assert that it is a power of two. |
  ///
  /// ## Return value
  ///
  /// The address of the block, or `nullptr` if `size` is 0. For a size above zero the result is never `nullptr`, because running out of memory is fatal.
  ///
  /// ## Notes
  ///
  /// Give the block back with [`free`](free.md) and the same `size`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u8* bytes = static_cast<u8*>(h.alloc(256, 16));
  /// OAT_ASSERT(reinterpret_cast<usize>(bytes) % 16 == 0);
  /// bytes[0] = 1;
  /// h.free(bytes, 256);
  ///
  /// OAT_ASSERT(h.alloc(0, 16) == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the block back. |
  /// | [`resize`](resize.md) | Changes the size of the block. |
  /// | [`alloc_array`](../alloc_array.md) | Allocates storage for objects of a type, with the size and alignment worked out. |
  void* alloc(usize size, usize align) { return size ? fn(ctx, nullptr, 0, size, align) : nullptr; }

  /// @page Allocator/resize
  /// Changes the size of the block at `p` from `old_size` to `new_size` bytes and returns its address, which may differ from `p`. The contents of the block are kept up to the smaller of the two sizes.
  ///
  /// If `p` is `nullptr`, `resize` allocates `new_size` bytes as [`alloc`](alloc.md) does and ignores `old_size`. If `new_size` is 0, `resize` frees the block and passes 0 to `fn` as the alignment.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `p` | The block, or `nullptr` to allocate a new one. |
  /// | `old_size` | The size that the block was allocated or last resized with. |
  /// | `new_size` | The size that the block should have, or 0 to free it. |
  /// | `align` | The alignment of the block in bytes, the same as when it was allocated. |
  ///
  /// ## Return value
  ///
  /// The address of the block after the change. After the call, use only this address. The result is `nullptr` if `new_size` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// char* text = static_cast<char*>(h.alloc(4, 1));
  /// text[0] = 'o';
  /// text[1] = 'a';
  /// text[2] = 't';
  /// text = static_cast<char*>(h.resize(text, 4, 64, 1));
  /// OAT_ASSERT(text[0] == 'o' && text[2] == 't');
  /// h.free(text, 64);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`alloc`](alloc.md) | Allocates a block. |
  /// | [`free`](free.md) | Gives a block back. |
  /// | [`Arena::allocator`](../Arena/allocator.md) | Says when a resize in an arena happens in place. |
  void* resize(void* p, usize old_size, usize new_size, usize align) {
    if (!p) return alloc(new_size, align);
    return fn(ctx, p, old_size, new_size, new_size ? align : 0);
  }

  /// @page Allocator/free
  /// Gives the block at `p` back by calling `fn` with `new_size` and `align` set to 0. If `p` is `nullptr`, `free` does nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `p` | The block, or `nullptr`. |
  /// | `size` | The size that the block was allocated or last resized with. The function does not check the size. |
  ///
  /// ## Notes
  ///
  /// The heap uses `size` only for the counts that [`heap_stats`](../heap_stats.md) returns. An arena uses `size` to tell whether the block is its most recent allocation, which is the only kind whose bytes it takes back.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// u32* values = alloc_array<u32>(h, 8);
  /// values[7] = 7;
  /// h.free(values, 8 * sizeof(u32));
  ///
  /// h.free(nullptr, 0);   // does nothing
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`alloc`](alloc.md) | Allocates the block. |
  /// | [`resize`](resize.md) | Also frees a block when the new size is 0. |
  void free(void* p, usize size) {
    if (p) fn(ctx, p, size, 0, 0);
  }
};

/// @page alloc_array
/// Allocates room for `count` objects of type `T` from `a`, aligned to `alignof(T)`. The objects are not constructed, so write each element before reading it.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the objects. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `a` | The allocator to take the memory from. |
/// | `count` | The number of objects. |
///
/// ## Return value
///
/// A pointer to the first object, or `nullptr` if `count` is 0.
///
/// ## Notes
///
/// Free the storage with `a.free(p, count * sizeof(T))`.
///
/// ## Example
///
/// ```cpp
/// f32* samples = alloc_array<f32>(h, 4);
/// for (u32 i = 0; i < 4; i++) samples[i] = 0.25f * static_cast<f32>(i);
/// OAT_ASSERT(samples[3] == 0.75f);
/// h.free(samples, 4 * sizeof(f32));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Allocator::alloc`](Allocator/alloc.md) | Allocates a number of bytes. |
/// | [`Allocator::free`](Allocator/free.md) | Gives the storage back. |
/// | [`Arena::alloc_array`](Arena/alloc_array.md) | Does the same from an arena. |
template <class T>
T* alloc_array(Allocator& a, u32 count) {
  return static_cast<T*>(a.alloc(sizeof(T) * static_cast<usize>(count), alignof(T)));
}

/// @page heap
/// Returns an [`Allocator`](Allocator.md) that gets its memory from the C library. Any thread may use the heap.
///
/// On Windows the heap calls `_aligned_malloc`, `_aligned_realloc` and `_aligned_free`, and every block is aligned to at least 16 bytes. Elsewhere it calls `malloc`, `realloc` and `free`, and `posix_memalign` for an alignment larger than `alignof(std::max_align_t)`.
///
/// ## Return value
///
/// The heap allocator. Its `ctx` is `nullptr`, so every call returns the same value.
///
/// ## Preconditions
///
/// Asserts that `align` is a power of two on every allocate and resize.
///
/// ## Notes
///
/// If the system has no memory to give, the heap calls [`assert_fail`](../base.md) with the message `"out of memory"`. That call is made in every build.
///
/// When the oat library is built with `OAT_DEBUG` set to 1, the heap counts the blocks it hands out. [`heap_stats`](heap_stats.md) returns the counts.
///
/// ## Example
///
/// ```cpp
/// Allocator mem = heap();
/// u64* big = static_cast<u64*>(mem.alloc(1024, 64));
/// OAT_ASSERT(reinterpret_cast<usize>(big) % 64 == 0);
/// mem.free(big, 1024);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`heap_stats`](heap_stats.md) | The heap's counts of live blocks. |
/// | [`Arena::create`](Arena/create.md) | Makes an arena, often with the heap behind it. |
Allocator heap();

/// @page HeapStats
/// `HeapStats` holds the counts that [`heap_stats`](heap_stats.md) returns. The heap keeps the counts only when the oat library is built with `OAT_DEBUG` set to 1. Otherwise every field is 0.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 live_bytes = 0` | The bytes in blocks that the heap has handed out and that are not yet freed. |
/// | `u64 live_count = 0` | The number of those blocks. |
/// | `u64 peak_bytes = 0` | The largest value that `live_bytes` has had since the program started. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`heap_stats`](heap_stats.md) | Returns the heap's counts at the moment of the call. |
///
/// ## Example
///
/// ```cpp
/// HeapStats stats = heap_stats();
/// print("%u bytes in %u blocks, peak %u\n", stats.live_bytes, stats.live_count, stats.peak_bytes);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`heap`](heap.md) | The allocator that the counts describe. |
struct HeapStats {
  u64 live_bytes = 0;
  u64 live_count = 0;
  u64 peak_bytes = 0;
};

/// @page heap_stats
/// Returns the counts of the memory that [`heap`](heap.md) has handed out, at the moment of the call. All three counts are 0 when the oat library is built with `OAT_DEBUG` set to 0.
///
/// ## Return value
///
/// A [`HeapStats`](HeapStats.md) with the bytes and the number of live blocks and the peak of the live bytes.
///
/// ## Notes
///
/// The counts use the sizes that callers pass to `resize` and `free`. A wrong size passed to `free` makes `live_bytes` wrong.
///
/// The three counts are read one after another. While other threads allocate or free, the counts in one `HeapStats` may not agree with each other.
///
/// An arena whose backing allocator is the heap shows up as one heap block for each of its blocks.
///
/// ## Example
///
/// ```cpp
/// HeapStats before = heap_stats();
/// void* p = heap().alloc(100, 8);
/// HeapStats during = heap_stats();
/// heap().free(p, 100);
///
/// if (OAT_DEBUG) print("%u more bytes live\n", during.live_bytes - before.live_bytes);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`HeapStats`](HeapStats.md) | The three counts. |
/// | [`heap`](heap.md) | The allocator that is counted. |
HeapStats heap_stats();

/// @page ArenaBlock
/// `ArenaBlock` is the header of one block of memory in an [`Arena`](Arena.md). The header file declares the name only, and the members are defined in the library, so code outside oat can hold an `ArenaBlock*` but cannot look inside one.
///
/// ## Notes
///
/// In the library, each block's header holds a link to the block before it and the number of usable bytes that follow the header.
///
/// ## Example
///
/// ```cpp
/// Arena arena = Arena::create(h);
/// OAT_DEFER(arena.destroy());
///
/// OAT_ASSERT(arena.mark().block == nullptr);
/// arena.alloc(8, 8);
/// ArenaBlock* first = arena.mark().block;
/// OAT_ASSERT(first != nullptr && first == arena.current);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ArenaMark`](ArenaMark.md) | Holds a pointer to a block. |
struct ArenaBlock;

/// @page ArenaMark
/// An `ArenaMark` records how far an [`Arena`](Arena.md) has been filled. [`Arena::mark`](Arena/mark.md) returns one, and [`Arena::reset_to`](Arena/reset_to.md) returns the arena to it. An empty `ArenaMark` is the position of an arena with nothing allocated.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ArenaBlock* block = nullptr` | The arena's newest block when the mark was taken. |
/// | `usize used = 0` | The bytes used in that block when the mark was taken. |
///
/// ## Example
///
/// ```cpp
/// ArenaMark m = frame.mark();
/// f64* temp = frame.alloc_array<f64>(64);
/// temp[0] = 1.0;
/// frame.reset_to(m);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ArenaScope`](ArenaScope.md) | Holds a mark and resets to it when a scope ends. |
/// | [`ArenaBlock`](ArenaBlock.md) | The type of `block`. |
struct ArenaMark {
  ArenaBlock* block = nullptr;
  usize used = 0;
};

/// @page Arena
/// An `Arena` gets blocks of memory from a backing allocator and hands out pieces of the newest block from front to back. Nothing is freed piece by piece. [`reset`](Arena/reset.md) or [`reset_to`](Arena/reset_to.md) gives back everything allocated after a point, and [`destroy`](Arena/destroy.md) returns the blocks to the backing allocator. The arena itself makes no calls to the operating system.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Allocator backing = {}` | The allocator that the blocks come from. |
/// | `ArenaBlock* current = nullptr` | The newest block. Each block links to the block before it. |
/// | `ArenaBlock* spare = nullptr` | Blocks of the standard size that a reset gave back, kept to be used again. |
/// | `usize used = 0` | The bytes used in `current`. |
/// | `usize block_size = 0` | The size of a standard block. |
/// | `usize owner = 0` | A number that identifies the thread that owns the arena. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Arena/create.md) | Makes an empty arena on a backing allocator. |
/// | [`destroy`](Arena/destroy.md) | Returns every block to the backing allocator. |
/// | [`alloc`](Arena/alloc.md) | Hands out a number of bytes with an alignment. |
/// | [`alloc_array`](Arena/alloc_array.md) | Hands out storage for a number of objects of one type. |
/// | [`mark`](Arena/mark.md) | Records the current position. |
/// | [`reset_to`](Arena/reset_to.md) | Gives back everything allocated since a mark. |
/// | [`reset`](Arena/reset.md) | Gives back everything. |
/// | [`allocator`](Arena/allocator.md) | Returns an `Allocator` that takes its memory from the arena. |
/// | [`adopt_thread`](Arena/adopt_thread.md) | Makes the calling thread the owner. |
///
/// ## Notes
///
/// The arena does not free its blocks by itself. Call `destroy` when the arena is no longer needed.
///
/// An `Arena` belongs to one thread at a time. In a debug build, `alloc`, `mark`, `reset_to`, `reset` and the arena's `Allocator` assert that the calling thread is the owner, which is the thread that called `create` or, later, `adopt_thread`. `destroy` may be called from any thread once no other thread uses the arena.
///
/// Every pointer into memory that a reset gives back becomes invalid. The memory is used again by the allocations that follow.
///
/// The `Allocator` from `allocator` records the address of the arena. Do not copy or move the `Arena` while such an `Allocator` is in use, because the `Allocator` would still point at the old address.
///
/// When oat is built with AddressSanitizer, the arena marks the memory that it has given back as poisoned, so a read or write through an old pointer is reported.
///
/// ## Example
///
/// ```cpp
/// Arena arena = Arena::create(h);
/// OAT_DEFER(arena.destroy());
///
/// u32* ids = arena.alloc_array<u32>(100);
/// ids[0] = 1;
///
/// {
///   ArenaScope scope(arena);
///   f32* samples = arena.alloc_array<f32>(256);
///   samples[0] = 0.5f;
/// }   // samples is given back here; ids is still valid
///
/// OAT_ASSERT(ids[0] == 1);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ArenaScope`](ArenaScope.md) | Resets an arena when a scope ends. |
/// | [`ArenaMark`](ArenaMark.md) | A position to reset to. |
/// | [`Allocator`](Allocator.md) | The interface that `allocator` returns. |
/// | [`oat/os/thread.h`](../os/thread.md) | Threads, each of which needs its own `Arena`. |
struct Arena {
  Allocator backing = {};
  ArenaBlock* current = nullptr; // newest block; older ones through ->prev
  ArenaBlock* spare = nullptr;   // standard-size blocks kept for reuse by reset
  usize used = 0;                // bytes used in `current`
  usize block_size = 0;
  usize owner = 0;               // token of the owning thread

  /// @page Arena/create
  /// Makes an empty [`Arena`](../Arena.md) whose blocks come from `backing`. The calling thread becomes the owner of the arena. No block is allocated until the first [`alloc`](alloc.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `backing` | The allocator that the blocks come from. The arena keeps a copy of the `Allocator` value, so the memory source behind it must outlive the arena. |
  /// | `block_size` | The number of usable bytes in a standard block. A value below 256 is raised to 256. |
  ///
  /// ## Return value
  ///
  /// The empty arena.
  ///
  /// ## Notes
  ///
  /// Each block is allocated from `backing` with an alignment of 16 and a small header in front of the usable bytes.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h, 4096);
  /// OAT_DEFER(arena.destroy());
  /// OAT_ASSERT(arena.block_size == 4096 && arena.current == nullptr);
  ///
  /// Arena tiny = Arena::create(h, 10);
  /// OAT_ASSERT(tiny.block_size == 256);
  /// tiny.destroy();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Returns the blocks to `backing`. |
  /// | [`heap`](../heap.md) | The usual backing allocator. |
  static Arena create(Allocator& backing, usize block_size = 64 * 1024);
  /// @page Arena/destroy
  /// Returns every block of the arena, including the spare blocks, to `backing`, and sets `used` to 0. The arena keeps `backing` and `block_size`, so after `destroy` the arena is empty and can be used again.
  ///
  /// ## Notes
  ///
  /// Every pointer into the arena becomes invalid.
  ///
  /// `destroy` does not check which thread calls it. It may be called from any thread once no other thread uses the arena.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h);
  /// void* p = arena.alloc(1000, 8);
  /// OAT_ASSERT(p != nullptr && arena.current != nullptr);
  ///
  /// arena.destroy();
  /// OAT_ASSERT(arena.current == nullptr && arena.spare == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the arena. |
  /// | [`reset`](reset.md) | Gives back every allocation but keeps blocks of the standard size. |
  void destroy();

  /// @page Arena/alloc
  /// Returns `size` bytes aligned to `align` from the newest block of the arena. If the newest block has too little room left, the arena takes a spare block or allocates a new block from `backing`, and the rest of the old block stays unused until a reset.
  ///
  /// A request that does not fit in a standard block gets a block of its own, of the size that the request needs. For an alignment above 16, a request that starts a new block needs `size + align` bytes of it.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `size` | The number of bytes. |
  /// | `align` | The alignment in bytes. |
  ///
  /// ## Return value
  ///
  /// The address of the bytes, or `nullptr` if `size` is 0.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena.
  ///
  /// Asserts that `align` is a power of two.
  ///
  /// ## Notes
  ///
  /// The bytes stay valid until the arena is reset to a point before them or destroyed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h);
  /// OAT_DEFER(arena.destroy());
  ///
  /// char* a = static_cast<char*>(arena.alloc(3, 1));
  /// u64* b = static_cast<u64*>(arena.alloc(sizeof(u64), alignof(u64)));
  /// OAT_ASSERT(reinterpret_cast<usize>(b) % alignof(u64) == 0);
  /// OAT_ASSERT(reinterpret_cast<char*>(b) > a);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`alloc_array`](alloc_array.md) | Allocates storage for objects of a type. |
  /// | [`reset_to`](reset_to.md) | Gives the bytes back. |
  /// | [`Allocator::alloc`](../Allocator/alloc.md) | The same call through the `Allocator` interface. |
  void* alloc(usize size, usize align);
  /// @page Arena/mark
  /// Records how far the arena has been filled: its newest block and the bytes used in that block.
  ///
  /// ## Return value
  ///
  /// An [`ArenaMark`](../ArenaMark.md) to pass to [`reset_to`](reset_to.md).
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// ArenaMark start = frame.mark();
  /// u8* scratch = frame.alloc_array<u8>(512);
  /// scratch[0] = 0;
  /// frame.reset_to(start);
  ///
  /// OAT_ASSERT(frame.current == start.block && frame.used == start.used);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`reset_to`](reset_to.md) | Returns the arena to the mark. |
  /// | [`ArenaScope`](../ArenaScope.md) | Takes a mark and resets to it when the scope ends. |
  ArenaMark mark();
  /// @page Arena/reset_to
  /// Gives back every allocation made since the mark was taken. The blocks made after the mark's block are released: blocks of the standard size go to `spare`, and larger blocks go back to `backing`. In the mark's block, `used` returns to the value that the mark recorded.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | (the mark) | A mark that [`mark`](mark.md) returned for this arena. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena.
  ///
  /// Asserts that the mark belongs to this arena, which means that its block is one of the arena's current blocks.
  ///
  /// Asserts that the mark's `used` is no larger than the capacity of its block.
  ///
  /// ## Notes
  ///
  /// Every pointer into memory allocated after the mark becomes invalid.
  ///
  /// A mark taken after the point that the arena was last reset to is no longer valid, because its block may have been released. In a build without asserts, a mark whose block is not found makes the arena release every block and end empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h, 1024);
  /// OAT_DEFER(arena.destroy());
  ///
  /// u32* kept = arena.alloc_array<u32>(4);
  /// kept[0] = 42;
  ///
  /// ArenaMark m = arena.mark();
  /// void* big = arena.alloc(4096, 16);    // a block of its own
  /// OAT_ASSERT(big != nullptr);
  /// arena.reset_to(m);                    // the large block goes back to h
  ///
  /// OAT_ASSERT(kept[0] == 42);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`mark`](mark.md) | Takes the mark. |
  /// | [`reset`](reset.md) | Gives back everything. |
  /// | [`ArenaScope`](../ArenaScope.md) | Calls `reset_to` when a scope ends. |
  void reset_to(ArenaMark);
  /// @page Arena/reset
  /// Gives back every allocation, as [`reset_to`](reset_to.md) with an empty [`ArenaMark`](../ArenaMark.md) does. Blocks of the standard size go to `spare` to be used again, and larger blocks go back to `backing`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena.
  ///
  /// ## Notes
  ///
  /// Every pointer into the arena becomes invalid. Unlike [`destroy`](destroy.md), `reset` keeps the blocks of the standard size, so the allocations that follow need no calls to `backing` until the spare blocks run out.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h);
  /// OAT_DEFER(arena.destroy());
  ///
  /// for (u32 round = 0; round < 3; round++) {
  ///   u32* work = arena.alloc_array<u32>(1000);
  ///   work[0] = round;
  ///   arena.reset();
  /// }
  /// OAT_ASSERT(arena.current == nullptr && arena.spare != nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`reset_to`](reset_to.md) | Gives back only what came after a mark. |
  /// | [`destroy`](destroy.md) | Also returns the spare blocks to `backing`. |
  void reset();
  /// @page Arena/allocator
  /// Returns an [`Allocator`](../Allocator.md) that takes its memory from this arena. Its `ctx` is the address of the arena.
  ///
  /// Through this `Allocator`, an allocation calls [`alloc`](alloc.md). Resizing the most recent allocation grows or shrinks the allocation in place while the block has room. Shrinking any other allocation returns the same pointer. Growing any other allocation copies the contents to a new allocation and leaves the old bytes unused until the next reset. Freeing the most recent allocation gives its bytes back to the arena; freeing any other allocation gives nothing back.
  ///
  /// ## Return value
  ///
  /// The `Allocator`.
  ///
  /// ## Preconditions
  ///
  /// Asserts on every call through the `Allocator` that the calling thread owns the arena.
  ///
  /// ## Notes
  ///
  /// Do not copy or move the `Arena` while the `Allocator` is in use, because the `Allocator` would still point at the old address.
  ///
  /// A reset of the arena also gives back what was allocated through the `Allocator`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h);
  /// OAT_DEFER(arena.destroy());
  ///
  /// Allocator a = arena.allocator();
  /// char* text = static_cast<char*>(a.alloc(32, 1));
  /// char* same = static_cast<char*>(a.resize(text, 32, 64, 1));
  /// OAT_ASSERT(same == text);   // the most recent allocation grows in place
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Allocator::resize`](../Allocator/resize.md) | The call whose behaviour is described above. |
  /// | [`Array`](../../array/Array.md) | A container that can take this `Allocator`. |
  Allocator allocator();

  /// @page Arena/adopt_thread
  /// Makes the calling thread the owner of the arena. Call `adopt_thread` on a thread that takes over an arena made on another thread, before the thread's first use of the arena.
  ///
  /// ## Notes
  ///
  /// `adopt_thread` does not check which thread owned the arena before. The thread that gives the arena away must stop using it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Arena arena = Arena::create(h);
  /// OAT_DEFER(arena.destroy());
  ///
  /// // On the thread that takes the arena over:
  /// arena.adopt_thread();
  /// void* p = arena.alloc(16, 8);
  /// OAT_ASSERT(p != nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the calling thread the first owner. |
  /// | [`oat/os/thread.h`](../../os/thread.md) | Starts threads. |
  void adopt_thread();

  /// @page Arena/alloc_array
  /// Allocates room for `count` objects of type `T` from the arena, aligned to `alignof(T)`, by calling [`alloc`](alloc.md). The objects are not constructed, so write each element before reading it.
  ///
  /// ## Template parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `T` | The type of the objects. |
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `count` | The number of objects. |
  ///
  /// ## Return value
  ///
  /// A pointer to the first object, or `nullptr` if `count` is 0.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena.
  ///
  /// ## Notes
  ///
  /// The storage is given back by a reset or by `destroy`, never one array at a time.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// ArenaScope scope(frame);
  /// i32* squares = frame.alloc_array<i32>(10);
  /// for (i32 i = 0; i < 10; i++) squares[i] = i * i;
  /// OAT_ASSERT(squares[9] == 81);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`alloc_array`](../alloc_array.md) | Does the same from any `Allocator`. |
  /// | [`alloc`](alloc.md) | Allocates a number of bytes. |
  template <class T>
  T* alloc_array(u32 count) {
    return static_cast<T*>(alloc(sizeof(T) * static_cast<usize>(count), alignof(T)));
  }
};

/// @page ArenaScope
/// An `ArenaScope` takes a mark of an [`Arena`](Arena.md) when it is constructed and resets the arena to that mark when it is destroyed. Every allocation made from the arena during the scope is given back at the end of the scope.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Arena& arena` | The arena to reset. |
/// | `ArenaMark saved` | The mark taken at construction. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [(constructor)](ArenaScope/ArenaScope.md) | Takes a mark of an arena. The copy constructor is deleted. |
/// | [(destructor)](ArenaScope/~ArenaScope.md) | Resets the arena to the mark. |
/// | [`operator=`](ArenaScope/operator_assign.md) | Deleted, so an `ArenaScope` cannot be assigned. |
///
/// ## Notes
///
/// Scopes on one arena must end in the reverse order of their construction, because a reset makes every mark taken after its own mark invalid. A pointer to memory allocated during the scope becomes invalid when the scope ends.
///
/// ## Example
///
/// ```cpp
/// u32* kept = frame.alloc_array<u32>(1);
/// kept[0] = 7;
/// {
///   ArenaScope scope(frame);
///   u8* temp = frame.alloc_array<u8>(4096);
///   temp[0] = 1;
/// }   // temp is given back here
/// OAT_ASSERT(kept[0] == 7);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Arena::mark`](Arena/mark.md) | Takes the mark. |
/// | [`Arena::reset_to`](Arena/reset_to.md) | Returns the arena to the mark. |
struct ArenaScope {
  Arena& arena;
  ArenaMark saved;

  /// @page ArenaScope/ArenaScope
  /// ```cpp nocheck
  /// explicit ArenaScope(Arena& a);              // (1)
  /// ArenaScope(const ArenaScope&) = delete;     // (2)
  /// ```
  ///
  /// Makes an [`ArenaScope`](../ArenaScope.md).
  ///
  /// 1. Stores a reference to `a` in `arena` and a mark of `a` in `saved`.
  /// 2. Deleted, so an `ArenaScope` cannot be copied.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The arena to reset when the scope ends. The arena must outlive the scope. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns `a`, through [`Arena::mark`](../Arena/mark.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// ArenaScope scope(frame);
  /// OAT_ASSERT(&scope.arena == &frame);
  /// OAT_ASSERT(scope.saved.used == frame.used);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`~ArenaScope`](~ArenaScope.md) | Resets the arena. |
  explicit ArenaScope(Arena& a) : arena(a), saved(a.mark()) {}
  /// @page ArenaScope/~ArenaScope
  /// Resets `arena` to `saved` by calling [`Arena::reset_to`](../Arena/reset_to.md). Every allocation made from the arena since the scope was constructed is given back.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the calling thread owns the arena, and the other conditions of [`Arena::reset_to`](../Arena/reset_to.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// ArenaMark before = frame.mark();
  /// {
  ///   ArenaScope scope(frame);
  ///   frame.alloc(256, 16);
  /// }
  /// OAT_ASSERT(frame.current == before.block && frame.used == before.used);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ArenaScope`](ArenaScope.md) | Takes the mark. |
  ~ArenaScope() { arena.reset_to(saved); }
  ArenaScope(const ArenaScope&) = delete;
  /// @page ArenaScope/operator_assign  ArenaScope::operator=
  /// Deleted, so an [`ArenaScope`](../ArenaScope.md) cannot be assigned. Each scope resets its own arena to its own mark once.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// ArenaScope outer(frame);
  /// // ArenaScope other(frame); other = outer;   does not compile
  /// OAT_ASSERT(&outer.arena == &frame);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ArenaScope`](ArenaScope.md) | The copy constructor, which is also deleted. |
  ArenaScope& operator=(const ArenaScope&) = delete;
};

} // namespace oat
