// oat/pool.h - Pool with generational handles, and IntrusiveList.
#pragma once

/// @header
/// `Pool` stores elements at addresses that do not change and hands out a `Handle` for each one. `IntrusiveList` is a doubly linked list whose links are stored in the elements through a `ListNode` base.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/pool.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/pool.h`](../../include/oat/pool.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Pools and handles](../guide/3-core/07-pools-and-handles.md), [Lists](../guide/3-core/08-lists.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Handle`](pool/Handle.md) | A reference to a `Pool` element that can tell when the element is gone. |
/// | [`Pool`](pool/Pool.md) | A container whose elements never move, reached through handles. |
/// | [`ListNode`](pool/ListNode.md) | The base class that holds an element's links in one `IntrusiveList`. |
/// | [`IntrusiveList`](pool/IntrusiveList.md) | A doubly linked list of elements that derive from `ListNode`. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/array.h`](array.md) | `Array`, for elements that nothing refers to from outside. |
/// | [`oat/map.h`](map.md) | `Map`, for finding a `Handle` by a key. |
/// | [`oat/memory.h`](memory.md) | `Allocator`, which `Pool::add` and `Pool::free` take. |
/// | [`oat/base.h`](base.md) | `is_relocatable`, the rule every element type of a `Pool` must meet. |

#include "array.h"
#include "base.h"
#include "memory.h"

namespace oat {

/// @page Handle
/// A `Handle<T>` names one slot of a [`Pool<T>`](Pool.md) and the generation of that slot when the element was added. [`Pool::get`](Pool/get.md) returns the element only while the generation still matches, so a handle to a removed element stops resolving. A default `Handle` is null and refers to nothing.
///
/// A handle does not record which pool made it. A handle from one `Pool<T>` passed to another `Pool<T>` may resolve to an unrelated element, and nothing detects it.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type of the pool that the handle belongs to. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 index` | The slot in the pool. It is 0 by default. |
/// | `u32 generation` | The generation of the slot when the handle was made. It is 0 by default, and a live element never has generation 0. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`is_null`](Handle/is_null.md) | Tests whether the handle refers to nothing. |
/// | [`operator==`, `!=`](Handle/operators.md) | Compare two handles member by member. |
///
/// ## Example
///
/// ```cpp
/// Pool<u32> scores;
/// OAT_DEFER(scores.free(h));
///
/// Handle<u32> none;
/// OAT_ASSERT(none.is_null() && scores.get(none) == nullptr);
///
/// Handle<u32> first = scores.add(40, h);
/// OAT_ASSERT(!first.is_null() && *scores.get(first) == 40);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Pool`](Pool.md) | The container that hands out handles. |
/// | [`Pool::get`](Pool/get.md) | Turns a handle into a pointer, or `nullptr` if the handle is stale. |
template <class T>
struct Handle {
  u32 index = 0;
  u32 generation = 0; // 0 is never a live generation

  /// @page Handle/is_null
  /// Tests whether the [`Handle`](../Handle.md) refers to nothing, which is when `generation` is 0. A default `Handle` is null.
  ///
  /// ## Return value
  ///
  /// `true` if `generation` is 0.
  ///
  /// ## Notes
  ///
  /// A handle to a removed element is not null. That handle is stale, and only [`Pool::get`](../Pool/get.md) can tell, by returning `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(1, h);
  /// p.remove(a);
  /// OAT_ASSERT(!a.is_null());          // stale, not null
  /// OAT_ASSERT(Handle<u32>{}.is_null());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Pool::get`](../Pool/get.md) | Tells a live handle from a stale one. |
  bool is_null() const { return generation == 0; }
  /// @page Handle/operators  Handle::operator==, !=
  /// Compare two handles member by member: two handles are equal when their `index` and their `generation` are both equal. The compiler writes `operator!=` from `operator==`.
  ///
  /// ## Return value
  ///
  /// `true` if the comparison holds.
  ///
  /// ## Notes
  ///
  /// Two handles that name the same slot at different generations are not equal. A handle to a removed element is therefore not equal to the handle of the element that later takes its slot.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(1, h);
  /// Handle<u32> copy = a;
  /// OAT_ASSERT(copy == a);
  ///
  /// p.remove(a);
  /// Handle<u32> b = p.add(2, h);       // reuses the slot of a
  /// OAT_ASSERT(b.index == a.index && b != a);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_null`](is_null.md) | Compares the handle with the null handle. |
  bool operator==(const Handle&) const = default;
};

namespace detail {

inline constexpr u32 POOL_CHUNK_SLOTS = 64;

// The header of a chunk; the 64 items follow at the item type's alignment.
struct PoolChunk {
  u64 live; // one bit per slot
  u32 generation[POOL_CHUNK_SLOTS];
  u32 next_free[POOL_CHUNK_SLOTS]; // free-list link: slot index + 1, or 0
};

struct PoolRaw {
  PoolChunk** chunks = nullptr;
  u32 chunk_count = 0;
  u32 chunk_cap = 0;
  u32 len = 0;        // live elements
  u32 slot_count = 0; // slots ever handed out
  u32 free_head = 0;  // slot index + 1, or 0
  u32 items_offset = 0; // where the items start in a chunk; here for debugger visualizers
  u32 generation_base = 0; // a new chunk's slots start one above this; free() raises it
};

// Claims a slot (adding a chunk if needed), marks it live, and returns its index.
u32 pool_add(PoolRaw* p, usize chunk_bytes, usize chunk_align, usize items_offset, Allocator& a);
void pool_remove(PoolRaw* p, u32 index);
void pool_free(PoolRaw* p, usize chunk_bytes, Allocator& a);
// The first live slot at or after `from`, or slot_count.
u32 pool_next_live(const PoolRaw* p, u32 from);

} // namespace detail

/// @page Pool
/// A `Pool<T>` stores elements of type `T` in chunks of 64 slots. Adding an element allocates a new chunk when every slot is taken and leaves the other chunks where they are, so an element's address does not change while it is live. A removed element's slot is reused by a later [`add`](Pool/add.md), and every [`Handle`](Handle.md) to the removed element stops resolving.
///
/// A `Pool` with every member zero is an empty pool that owns no memory, so `Pool<T> p;` is ready to use.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It must be movable with `memcpy` (see `is_relocatable` in [`oat/base.h`](../base.md)) and trivially destructible. A type that breaks either rule fails to compile at the first call to `add`. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `detail::PoolRaw raw` | The storage: the chunks, the number of live elements and the list of free slots. Use the member functions rather than this member. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Iter`](Pool/Iter.md) | The iterator over the live elements. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`add`](Pool/add.md) | Copies a value into a free slot and returns its handle. |
/// | [`get`](Pool/get.md) | Returns a pointer to the element of a handle, or `nullptr` if the handle is stale. |
/// | [`remove`](Pool/remove.md) | Removes the element of a handle and frees its slot for reuse. |
/// | [`len`](Pool/len.md) | Returns the number of live elements. |
/// | [`is_empty`](Pool/is_empty.md) | Tests whether the pool has no live elements. |
/// | [`free`](Pool/free.md) | Gives every chunk back to the allocator. |
/// | [`begin`](Pool/begin.md) | Returns an iterator to the first live element. |
/// | [`end`](Pool/end.md) | Returns the iterator past the last live element. |
///
/// ## Notes
///
/// A pointer from `get` stays valid until that element is removed or the pool is freed. Adding to the pool never moves an element, so elements of a pool can be linked into an [`IntrusiveList`](IntrusiveList.md).
///
/// A slot's generation is a `u32`, so a slot must be emptied 2^32 - 1 times before an old handle could match it again.
///
/// A handle does not record which pool made it. A handle from one `Pool<T>` passed to another `Pool<T>` may resolve to an unrelated element, and nothing detects it.
///
/// The pool never runs a destructor. If an element owns memory, free that memory before you remove the element. The pool owns its chunks, and [`free`](Pool/free.md) gives them back to the [`Allocator`](../memory/Allocator.md) that `add` took them from.
///
/// ## Example
///
/// ```cpp
/// Pool<u32> hp;
/// OAT_DEFER(hp.free(h));
///
/// Handle<u32> knight = hp.add(30, h);
/// Handle<u32> mage = hp.add(12, h);
///
/// *hp.get(knight) -= 5;
/// hp.remove(mage);
///
/// OAT_ASSERT(hp.len() == 1);
/// OAT_ASSERT(hp.get(mage) == nullptr);
/// for (u32& x : hp) print("%u\n", x);   // 25
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Handle`](Handle.md) | The reference that `add` returns. |
/// | [`IntrusiveList`](IntrusiveList.md) | Links pool elements in an order of your choosing. |
/// | [`Array`](../array/Array.md) | A growable array, for elements that nothing refers to from outside. |
template <class T>
struct Pool {
  detail::PoolRaw raw;

  /// @page Pool/add
  /// Copies `v` into a free slot of the [`Pool`](../Pool.md) and returns the [`Handle`](../Handle.md) of the copy. The slot freed most recently is taken first. When no slot is free, `add` takes the next unused slot and allocates a new chunk of 64 slots from `a` if the last chunk is full.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy into the pool. |
  /// | `a` | The allocator for a new chunk. Pass the same allocator to every call and to [`free`](free.md). |
  ///
  /// ## Return value
  ///
  /// The handle of the new element. The handle is never null.
  ///
  /// ## Preconditions
  ///
  /// Checks that the pool never needs more than 2^32 - 1 slots.
  ///
  /// ## Notes
  ///
  /// `add` never moves an element that is already in the pool, so pointers from [`get`](get.md) stay valid.
  ///
  /// A slot that is reused gets a new generation, so the handle that `add` returns differs from every handle to the element that the slot held before.
  ///
  /// `T` must be movable with `memcpy` and trivially destructible. A type that breaks either rule fails to compile at the first call to `add`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(1, h);
  /// p.remove(a);
  /// Handle<u32> b = p.add(2, h);       // takes the slot that a had
  ///
  /// OAT_ASSERT(b.index == a.index && b != a);
  /// OAT_ASSERT(p.get(a) == nullptr && *p.get(b) == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove`](remove.md) | Removes an element and frees its slot. |
  /// | [`free`](free.md) | Gives the chunks that `add` allocated back to the allocator. |
  Handle<T> add(const T& v, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    u32 index = detail::pool_add(&raw, chunk_bytes(), chunk_align(), items_offset(), a);
    detail::PoolChunk* chunk = raw.chunks[index / detail::POOL_CHUNK_SLOTS];
    u32 slot = index % detail::POOL_CHUNK_SLOTS;
    ::new (static_cast<void*>(items(chunk) + slot)) T(v);
    return Handle<T>{index, chunk->generation[slot]};
  }

  /// @page Pool/get
  /// ```cpp nocheck
  /// T* get(Handle<T> h);                 // (1)
  /// const T* get(Handle<T> h) const;     // (2)
  /// ```
  ///
  /// Returns a pointer to the element that `h` refers to.
  ///
  /// 1. Returns a pointer through which the element can be changed.
  /// 2. Returns a pointer to a `const` element, for a `const` pool.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `h` | The handle of the element. |
  ///
  /// ## Return value
  ///
  /// A pointer to the element, or `nullptr` if `h` is null, the element of `h` was removed, or the slot of `h` holds no element.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// The pointer stays valid until that element is removed or the pool is freed. Adding to the pool does not move the element.
  ///
  /// A handle from another `Pool<T>` is not detected, and `get` may return an unrelated element for it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(7, h);
  /// u32* x = p.get(a);
  /// OAT_ASSERT(x && *x == 7);
  ///
  /// *x = 9;
  /// OAT_ASSERT(*p.get(a) == 9);
  ///
  /// p.remove(a);
  /// OAT_ASSERT(p.get(a) == nullptr);
  /// OAT_ASSERT(p.get(Handle<u32>{}) == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Handle::is_null`](../Handle/is_null.md) | Tests for the null handle without a pool. |
  /// | [`remove`](remove.md) | Makes every handle to an element stale. |
  T* get(Handle<T> h) {
    u32 c = h.index / detail::POOL_CHUNK_SLOTS;
    u32 slot = h.index % detail::POOL_CHUNK_SLOTS;
    if (c >= raw.chunk_count) return nullptr;
    detail::PoolChunk* chunk = raw.chunks[c];
    if (chunk->generation[slot] != h.generation || !(chunk->live >> slot & 1)) return nullptr;
    return items(chunk) + slot;
  }
  const T* get(Handle<T> h) const { return const_cast<Pool*>(this)->get(h); }

  /// @page Pool/remove
  /// Removes the element that `h` refers to and frees its slot for reuse. The slot's generation goes up by 1, skipping 0, which makes every handle to the removed element stale. If `h` is null or stale, `remove` does nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `h` | The handle of the element to remove. |
  ///
  /// ## Return value
  ///
  /// `true` if an element was removed, or `false` if `h` was null or stale.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// `remove` runs no destructor. If the element owns memory, free that memory first. If the element is linked into an [`IntrusiveList`](../IntrusiveList.md), unlink it first.
  ///
  /// The next [`add`](add.md) takes the slot that was freed most recently.
  ///
  /// Removing the current element while iterating over the pool is allowed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(3, h);
  /// OAT_ASSERT(p.remove(a));
  /// OAT_ASSERT(!p.remove(a));          // already stale
  /// OAT_ASSERT(p.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`add`](add.md) | Adds an element, reusing a freed slot. |
  /// | [`free`](free.md) | Removes every element at once and gives the memory back. |
  bool remove(Handle<T> h) {
    if (!get(h)) return false;
    detail::pool_remove(&raw, h.index);
    return true;
  }

  /// @page Pool/len
  /// Returns the number of live elements in the [`Pool`](../Pool.md). Removed elements are not counted.
  ///
  /// ## Return value
  ///
  /// The number of live elements.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(1, h);
  /// p.add(2, h);
  /// OAT_ASSERT(p.len() == 2);
  ///
  /// p.remove(a);
  /// OAT_ASSERT(p.len() == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_empty`](is_empty.md) | Tests whether `len` is 0. |
  u32 len() const { return raw.len; }
  /// @page Pool/is_empty
  /// Tests whether the [`Pool`](../Pool.md) has no live elements. A pool can be empty and still own chunks, after every element has been removed.
  ///
  /// ## Return value
  ///
  /// `true` if [`len`](len.md) is 0.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_ASSERT(p.is_empty());
  ///
  /// Handle<u32> a = p.add(1, h);
  /// OAT_ASSERT(!p.is_empty());
  ///
  /// p.remove(a);
  /// OAT_ASSERT(p.is_empty());          // still owns its chunk
  /// p.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`len`](len.md) | Returns the number of live elements. |
  /// | [`free`](free.md) | Gives the chunks of an empty pool back. |
  bool is_empty() const { return raw.len == 0; }

  /// @page Pool/free
  /// Gives every chunk of the [`Pool`](../Pool.md) back to `a` and leaves an empty pool that can be used again. Every element is gone, and every pointer from [`get`](get.md) is invalid.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that [`add`](add.md) took the chunks from. |
  ///
  /// ## Notes
  ///
  /// `free` keeps the highest generation that the pool has used, and the slots of the chunks allocated afterwards start above it. A handle kept from before `free` therefore stays stale in whatever the pool holds next.
  ///
  /// `free` runs no destructor. If an element owns memory, free that memory first.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// Handle<u32> a = p.add(5, h);
  /// p.free(h);
  /// OAT_ASSERT(p.is_empty());
  ///
  /// Handle<u32> b = p.add(6, h);       // the same slot as a
  /// OAT_ASSERT(b.index == a.index && p.get(a) == nullptr);
  /// p.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove`](remove.md) | Removes one element. |
  /// | [`Allocator`](../../memory/Allocator.md) | The interface that `free` gives the memory back to. |
  void free(Allocator& a) { detail::pool_free(&raw, chunk_bytes(), a); }

  /// @page Pool/Iter
  /// A `Pool<T>::Iter` visits the live elements of a [`Pool`](../Pool.md) in slot order. [`begin`](begin.md) and [`end`](end.md) return one, so a range-based `for` loop over a pool uses it.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `Pool* pool` | The pool that the iterator walks. |
  /// | `u32 index` | The slot of the current element. |
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`handle`](Iter/handle.md) | Returns the handle of the current element. |
  /// | [`operator*`, `++`, `!=`](Iter/operators.md) | Read the current element, step to the next live element, and compare positions. |
  ///
  /// ## Notes
  ///
  /// Removing the current element during iteration is allowed. Adding an element during iteration is not.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  /// p.add(10, h);
  /// p.add(20, h);
  ///
  /// for (Pool<u32>::Iter it = p.begin(); it != p.end(); ++it)
  ///   print("slot %u holds %u\n", it.index, *it);   // slot 0 holds 10, slot 1 holds 20
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns an iterator at the first live element. |
  /// | [`end`](end.md) | Returns the end iterator. |
  struct Iter {
    Pool* pool;
    u32 index;
    /// @page Pool/Iter/operators  Pool::Iter::operator*, ++, !=
    /// ```cpp nocheck
    /// T& operator*() const;                  // (1)
    /// Iter& operator++();                    // (2)
    /// bool operator!=(const Iter& o) const;  // (3)
    /// ```
    ///
    /// 1. Returns the element at the [`Iter`](../Iter.md).
    /// 2. Moves the iterator to the next live element in slot order, or to `end()` if there is none.
    /// 3. Tests whether two iterators are at different slots.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with. |
    ///
    /// ## Return value
    ///
    /// 1. A reference to the current element.
    /// 2. A reference to the iterator.
    /// 3. `true` if `index` differs between the two iterators.
    ///
    /// ## Notes
    ///
    /// The iterator must be at a live element for `*` and `++`. Only `operator!=` is declared, and there is no `operator==`.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// Pool<u32> p;
    /// OAT_DEFER(p.free(h));
    /// Handle<u32> a = p.add(1, h);
    /// p.add(2, h);
    /// p.add(3, h);
    /// p.remove(a);
    ///
    /// Pool<u32>::Iter it = p.begin();
    /// OAT_ASSERT(*it == 2);
    /// ++it;
    /// OAT_ASSERT(*it == 3);
    /// ++it;
    /// OAT_ASSERT(!(it != p.end()));
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`handle`](handle.md) | Returns the handle of the current element. |
    T& operator*() const {
      return items(pool->raw.chunks[index / detail::POOL_CHUNK_SLOTS])
          [index % detail::POOL_CHUNK_SLOTS];
    }
    /// @page Pool/Iter/handle
    /// Returns the [`Handle`](../../Handle.md) of the element at the [`Iter`](../Iter.md), with the slot's current generation. The handle is the same one that [`add`](../add.md) returned for that element.
    ///
    /// ## Return value
    ///
    /// The handle of the current element.
    ///
    /// ## Notes
    ///
    /// The iterator must be at a live element. At `end()` it refers to no element.
    ///
    /// Passing the handle to [`Pool::remove`](../remove.md) removes the current element, which is allowed during iteration.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// Pool<u32> p;
    /// OAT_DEFER(p.free(h));
    /// p.add(1, h);
    /// Handle<u32> two = p.add(2, h);
    /// p.add(3, h);
    ///
    /// for (Pool<u32>::Iter it = p.begin(); it != p.end(); ++it)
    ///   if (*it == 2) p.remove(it.handle());
    ///
    /// OAT_ASSERT(p.len() == 2 && p.get(two) == nullptr);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`Pool::remove`](../remove.md) | Removes the element of a handle. |
    /// | [`Pool::get`](../get.md) | Turns a handle back into a pointer. |
    Handle<T> handle() const {
      return Handle<T>{index, pool->raw.chunks[index / detail::POOL_CHUNK_SLOTS]
                                  ->generation[index % detail::POOL_CHUNK_SLOTS]};
    }
    Iter& operator++() {
      index = detail::pool_next_live(&pool->raw, index + 1);
      return *this;
    }
    bool operator!=(const Iter& o) const { return index != o.index; }
  };
  /// @page Pool/begin
  /// Returns an [`Iter`](Iter.md) at the first live element of the [`Pool`](../Pool.md), in slot order. With [`end`](end.md), `begin` lets a range-based `for` loop visit every live element.
  ///
  /// ## Return value
  ///
  /// An iterator at the live element in the lowest slot, or an iterator equal to `end()` if the pool has no live elements.
  ///
  /// ## Notes
  ///
  /// Removing the current element during iteration is allowed. Adding an element during iteration is not.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  ///
  /// Handle<u32> a = p.add(1, h);
  /// p.add(2, h);
  /// p.remove(a);
  ///
  /// Pool<u32>::Iter it = p.begin();
  /// OAT_ASSERT(*it == 2);              // slot 0 is free, so slot 1 is first
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end`](end.md) | Returns the iterator past the last live element. |
  /// | [`Iter`](Iter.md) | The iterator type. |
  Iter begin() { return Iter{this, detail::pool_next_live(&raw, 0)}; }
  /// @page Pool/end
  /// Returns the [`Iter`](Iter.md) past the last slot that the [`Pool`](../Pool.md) has ever handed out. An iterator reaches `end()` after it passes the last live element.
  ///
  /// ## Return value
  ///
  /// The end iterator. It does not refer to an element, so it must not be dereferenced.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Pool<u32> p;
  /// OAT_DEFER(p.free(h));
  /// OAT_ASSERT(!(p.begin() != p.end()));   // empty
  ///
  /// p.add(4, h);
  /// p.add(5, h);
  ///
  /// u32 sum = 0;
  /// for (Pool<u32>::Iter it = p.begin(); it != p.end(); ++it) sum += *it;
  /// OAT_ASSERT(sum == 9);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns an iterator at the first live element. |
  Iter end() { return Iter{this, raw.slot_count}; }

 private:
  static constexpr usize chunk_align() {
    return alignof(T) > alignof(detail::PoolChunk) ? alignof(T) : alignof(detail::PoolChunk);
  }
  static constexpr usize items_offset() {
    return (sizeof(detail::PoolChunk) + alignof(T) - 1) & ~(alignof(T) - 1);
  }
  static constexpr usize chunk_bytes() {
    return items_offset() + sizeof(T) * detail::POOL_CHUNK_SLOTS;
  }
  static T* items(detail::PoolChunk* chunk) {
    return reinterpret_cast<T*>(reinterpret_cast<unsigned char*>(chunk) + items_offset());
  }
};

// ---------------------------------------------------------------------------
// IntrusiveList: a doubly linked list threaded through its elements, which
// derive from ListNode<>.
//
//   struct Enemy : ListNode<> { u32 hp; };
//   IntrusiveList<Enemy> active;
//
// An element can be in one list per ListNode base. To put it in two lists at
// once, give each list a tag type:
//
//   struct InActive; struct InVisible;
//   struct Enemy : ListNode<InActive>, ListNode<InVisible> { ... };
//   IntrusiveList<Enemy, InActive> active;
//   IntrusiveList<Enemy, InVisible> visible;
//
// push_back and push_front assert that the element is not linked already.
// The one case they cannot see is an element that is alone in another list.
//
// The list stores pointers to its elements, so they must not move while
// linked. Pool elements qualify; Array elements do not, because growth moves
// them.
// ---------------------------------------------------------------------------

/// @page ListNode
/// A `ListNode<Tag>` holds the two links that put an element into an [`IntrusiveList<T, Tag>`](IntrusiveList.md). An element type derives from `ListNode<>` to be in one list. To be in several lists at once, the element type derives from one `ListNode<Tag>` for each list, each with its own tag type.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `Tag` | A type that tells one list's links from another's. A tag type needs only a declaration. The default is `void`. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ListNode* prev` | The previous node in the list, or `nullptr` for the first. It is `nullptr` by default. |
/// | `ListNode* next` | The next node in the list, or `nullptr` for the last. It is `nullptr` by default. |
///
/// ## Notes
///
/// Only the list reads and writes the links. Both links are `nullptr` while the element is in no list.
///
/// An element can be in one list per `ListNode` base. Remove an element from one list before pushing it onto another list of the same tag.
///
/// ## Example
///
/// ```cpp decl
/// struct InTurn;
/// struct InSight;
///
/// struct Unit : ListNode<InTurn>, ListNode<InSight> {
///   u32 hp;
/// };
/// ```
///
/// ```cpp
/// Unit u{};
/// IntrusiveList<Unit, InTurn> turn;
/// IntrusiveList<Unit, InSight> sight;
///
/// turn.push_back(u);
/// sight.push_back(u);                // in both lists at once
/// OAT_ASSERT(turn.front() == &u && sight.front() == &u);
///
/// turn.remove(u);
/// sight.remove(u);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`IntrusiveList`](IntrusiveList.md) | The list that uses the links. |
template <class Tag = void>
struct ListNode {
  ListNode* prev = nullptr;
  ListNode* next = nullptr;
};

/// @page IntrusiveList
/// An `IntrusiveList<T, Tag>` links elements of type `T` in order, through the links in their [`ListNode<Tag>`](ListNode.md) base. The list stores only a pointer to the first and to the last node, allocates nothing and owns nothing, so it needs no allocator and nothing to free. A default `IntrusiveList` is empty.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It must derive from `ListNode<Tag>`. |
/// | `Tag` | The tag of the `ListNode` base that this list uses. The default is `void`. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Node* head` | The first node, or `nullptr` if the list is empty. It is `nullptr` by default. |
/// | `Node* tail` | The last node, or `nullptr` if the list is empty. It is `nullptr` by default. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Node`](IntrusiveList/Node.md) | The base class that holds the links for this list. |
/// | [`Iter`](IntrusiveList/Iter.md) | The iterator over the elements. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`is_empty`](IntrusiveList/is_empty.md) | Tests whether the list has no elements. |
/// | [`push_back`](IntrusiveList/push_back.md) | Links an element at the end. |
/// | [`push_front`](IntrusiveList/push_front.md) | Links an element at the start. |
/// | [`remove`](IntrusiveList/remove.md) | Unlinks an element. |
/// | [`front`](IntrusiveList/front.md) | Returns the first element. |
/// | [`back`](IntrusiveList/back.md) | Returns the last element. |
/// | [`begin`](IntrusiveList/begin.md) | Returns an iterator to the first element. |
/// | [`end`](IntrusiveList/end.md) | Returns the iterator past the last element. |
///
/// ## Notes
///
/// The list stores pointers to its elements, so an element must not move while it is linked. Elements of a [`Pool`](Pool.md) never move and can be linked. Elements of an [`Array`](../array/Array.md) move when the array grows and must not be linked.
///
/// Removing an element from the list does not destroy it or free its memory. The element stays where its owner, such as a `Pool`, keeps it.
///
/// ## Example
///
/// ```cpp decl
/// struct Job : ListNode<> {
///   u32 id;
/// };
/// ```
///
/// ```cpp
/// Pool<Job> jobs;
/// OAT_DEFER(jobs.free(h));
/// IntrusiveList<Job> queue;
///
/// Job j{};
/// j.id = 1;
/// Handle<Job> first = jobs.add(j, h);
/// j.id = 2;
/// Handle<Job> second = jobs.add(j, h);
///
/// queue.push_back(*jobs.get(first));
/// queue.push_front(*jobs.get(second));
/// for (Job& x : queue) print("%u\n", x.id);   // 2, then 1
///
/// queue.remove(*jobs.get(second));            // unlink before removing from the pool
/// jobs.remove(second);
/// OAT_ASSERT(queue.front() == jobs.get(first));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ListNode`](ListNode.md) | The base class that each element derives from. |
/// | [`Pool`](Pool.md) | Stores elements at addresses that do not change. |
template <class T, class Tag = void>
struct IntrusiveList {
  /// @page IntrusiveList/Node
  /// `Node` names the [`ListNode`](../ListNode.md) base that holds the links for this [`IntrusiveList`](../IntrusiveList.md). The `head` and `tail` members of the list point at nodes of this type.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Task : ListNode<> {
  ///   u32 id;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Task t{};
  /// IntrusiveList<Task> list;
  /// list.push_back(t);
  ///
  /// IntrusiveList<Task>::Node* n = list.head;
  /// OAT_ASSERT(n == static_cast<ListNode<>*>(&t));
  /// list.remove(t);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ListNode`](../ListNode.md) | The type that `Node` names. |
  using Node = ListNode<Tag>;

  Node* head = nullptr;
  Node* tail = nullptr;

  /// @page IntrusiveList/is_empty
  /// Tests whether the [`IntrusiveList`](../IntrusiveList.md) has no elements, which is when `head` is `nullptr`.
  ///
  /// ## Return value
  ///
  /// `true` if the list has no elements.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Slot : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Slot s{};
  /// IntrusiveList<Slot> list;
  /// OAT_ASSERT(list.is_empty());
  ///
  /// list.push_back(s);
  /// OAT_ASSERT(!list.is_empty());
  ///
  /// list.remove(s);
  /// OAT_ASSERT(list.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`front`](front.md) | Returns the first element, or `nullptr` if the list is empty. |
  bool is_empty() const { return head == nullptr; }

  /// @page IntrusiveList/push_back
  /// Links `item` at the end of the [`IntrusiveList`](../IntrusiveList.md). The list stores a pointer to `item` and copies nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `item` | The element to link. It must not move while it is linked. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that both links of `item` are `nullptr` and that `item` is not the first element of this list.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// The assertion cannot detect an element that is the only element of another list, because both of its links are `nullptr`. Remove an element from one list before pushing it onto another, or give each list its own tag.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Car : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Car a{}, b{};
  /// a.n = 1;
  /// b.n = 2;
  /// IntrusiveList<Car> road;
  ///
  /// road.push_back(a);
  /// road.push_back(b);
  /// OAT_ASSERT(road.front() == &a && road.back() == &b);
  ///
  /// road.remove(a);
  /// road.remove(b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_front`](push_front.md) | Links an element at the start. |
  /// | [`remove`](remove.md) | Unlinks an element. |
  void push_back(T& item) {
    Node* n = &item; // T derives from ListNode<Tag>
    OAT_ASSERT_MSG(!n->prev && !n->next && head != n, "node is already in a list");
    n->prev = tail;
    n->next = nullptr;
    if (tail) tail->next = n;
    else head = n;
    tail = n;
  }

  /// @page IntrusiveList/push_front
  /// Links `item` at the start of the [`IntrusiveList`](../IntrusiveList.md). The list stores a pointer to `item` and copies nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `item` | The element to link. It must not move while it is linked. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that both links of `item` are `nullptr` and that `item` is not the first element of this list.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// The assertion cannot detect an element that is the only element of another list, because both of its links are `nullptr`. Remove an element from one list before pushing it onto another, or give each list its own tag.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Card : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Card a{}, b{};
  /// a.n = 1;
  /// b.n = 2;
  /// IntrusiveList<Card> stack;
  ///
  /// stack.push_front(a);
  /// stack.push_front(b);
  /// OAT_ASSERT(stack.front() == &b && stack.back() == &a);
  ///
  /// stack.remove(a);
  /// stack.remove(b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back`](push_back.md) | Links an element at the end. |
  /// | [`remove`](remove.md) | Unlinks an element. |
  void push_front(T& item) {
    Node* n = &item;
    OAT_ASSERT_MSG(!n->prev && !n->next && head != n, "node is already in a list");
    n->prev = nullptr;
    n->next = head;
    if (head) head->prev = n;
    else tail = n;
    head = n;
  }

  /// @page IntrusiveList/remove
  /// Unlinks `item` from the [`IntrusiveList`](../IntrusiveList.md) and sets both of its links to `nullptr`, so the element can be pushed again. The element itself is not destroyed or freed.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `item` | The element to unlink. It must be in this list. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `item` is linked in this list: its previous node points forward to it, or it is `head`, and its next node points back to it, or it is `tail`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Notes
  ///
  /// Removing the current element while iterating over the list is allowed.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Guest : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Guest a{}, b{};
  /// IntrusiveList<Guest> line;
  /// line.push_back(a);
  /// line.push_back(b);
  ///
  /// line.remove(a);
  /// OAT_ASSERT(line.front() == &b && line.back() == &b);
  ///
  /// line.push_back(a);                 // the links of a were reset
  /// OAT_ASSERT(line.back() == &a);
  /// line.remove(a);
  /// line.remove(b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back`](push_back.md) | Links an element at the end. |
  /// | [`Pool::remove`](../Pool/remove.md) | Removes an element from its pool after it is unlinked. |
  void remove(T& item) {
    Node* n = &item;
    OAT_ASSERT_MSG((n->prev ? n->prev->next == n : head == n) && (n->next ? n->next->prev == n : tail == n),
                   "node is not in this list");
    if (n->prev) n->prev->next = n->next;
    else head = n->next;
    if (n->next) n->next->prev = n->prev;
    else tail = n->prev;
    n->prev = nullptr;
    n->next = nullptr;
  }

  /// @page IntrusiveList/front
  /// Returns the first element of the [`IntrusiveList`](../IntrusiveList.md), or `nullptr` if the list is empty.
  ///
  /// ## Return value
  ///
  /// A pointer to the first element, or `nullptr`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Order : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Order a{};
  /// a.n = 7;
  /// IntrusiveList<Order> orders;
  /// OAT_ASSERT(orders.front() == nullptr);
  ///
  /// orders.push_back(a);
  /// OAT_ASSERT(orders.front()->n == 7);
  /// orders.remove(a);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`back`](back.md) | Returns the last element. |
  /// | [`is_empty`](is_empty.md) | Tests whether the list has no elements. |
  T* front() { return static_cast<T*>(head); }
  /// @page IntrusiveList/back
  /// Returns the last element of the [`IntrusiveList`](../IntrusiveList.md), or `nullptr` if the list is empty.
  ///
  /// ## Return value
  ///
  /// A pointer to the last element, or `nullptr`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Note : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Note a{}, b{};
  /// a.n = 1;
  /// b.n = 2;
  /// IntrusiveList<Note> notes;
  /// OAT_ASSERT(notes.back() == nullptr);
  ///
  /// notes.push_back(a);
  /// notes.push_back(b);
  /// OAT_ASSERT(notes.back()->n == 2);
  /// notes.remove(a);
  /// notes.remove(b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`front`](front.md) | Returns the first element. |
  /// | [`push_back`](push_back.md) | Links an element at the end. |
  T* back() { return static_cast<T*>(tail); }

  /// @page IntrusiveList/Iter
  /// An `IntrusiveList<T, Tag>::Iter` visits the elements of an [`IntrusiveList`](../IntrusiveList.md) from first to last. [`begin`](begin.md) and [`end`](end.md) return one, so a range-based `for` loop over a list uses it.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `Node* node` | The current node, or `nullptr` at the end. |
  /// | `Node* next` | The node after the current one, read before the loop body runs. |
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`operator*`, `++`, `!=`](Iter/operators.md) | Read the current element, step to the next one, and compare positions. |
  ///
  /// ## Notes
  ///
  /// The iterator reads the next node before the loop body runs, so removing the current element during iteration is allowed.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Item : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Item a{}, b{}, c{};
  /// a.n = 1;
  /// b.n = 2;
  /// c.n = 3;
  /// IntrusiveList<Item> list;
  /// list.push_back(a);
  /// list.push_back(b);
  /// list.push_back(c);
  ///
  /// for (Item& x : list)
  ///   if (x.n == 2) list.remove(x);    // safe: the next node was read already
  ///
  /// OAT_ASSERT(list.front() == &a && list.back() == &c);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns an iterator at the first element. |
  /// | [`end`](end.md) | Returns the end iterator. |
  struct Iter {
    Node* node;
    Node* next;
    /// @page IntrusiveList/Iter/operators  IntrusiveList::Iter::operator*, ++, !=
    /// ```cpp nocheck
    /// T& operator*() const;                  // (1)
    /// Iter& operator++();                    // (2)
    /// bool operator!=(const Iter& o) const;  // (3)
    /// ```
    ///
    /// 1. Returns the element at the [`Iter`](../Iter.md).
    /// 2. Moves the iterator to the node that it read as `next`, and reads the node after that one.
    /// 3. Tests whether two iterators are at different nodes.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with. |
    ///
    /// ## Return value
    ///
    /// 1. A reference to the current element.
    /// 2. A reference to the iterator.
    /// 3. `true` if `node` differs between the two iterators.
    ///
    /// ## Notes
    ///
    /// The iterator must be at an element for `*` and `++`. Only `operator!=` is declared, and there is no `operator==`.
    ///
    /// ## Example
    ///
    /// ```cpp decl
    /// struct Step : ListNode<> {
    ///   u32 n;
    /// };
    /// ```
    ///
    /// ```cpp
    /// Step a{}, b{};
    /// a.n = 1;
    /// b.n = 2;
    /// IntrusiveList<Step> list;
    /// list.push_back(a);
    /// list.push_back(b);
    ///
    /// IntrusiveList<Step>::Iter it = list.begin();
    /// OAT_ASSERT((*it).n == 1);
    /// ++it;
    /// OAT_ASSERT((*it).n == 2);
    /// ++it;
    /// OAT_ASSERT(!(it != list.end()));
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`IntrusiveList::begin`](../begin.md) | Returns an iterator at the first element. |
    T& operator*() const { return *static_cast<T*>(node); }
    Iter& operator++() {
      node = next;
      next = node ? node->next : nullptr;
      return *this;
    }
    bool operator!=(const Iter& o) const { return node != o.node; }
  };
  /// @page IntrusiveList/begin
  /// Returns an [`Iter`](Iter.md) at the first element of the [`IntrusiveList`](../IntrusiveList.md). With [`end`](end.md), `begin` lets a range-based `for` loop visit every element from first to last.
  ///
  /// ## Return value
  ///
  /// An iterator at the first element, or an iterator equal to `end()` if the list is empty.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Word : ListNode<> {
  ///   u32 len;
  /// };
  /// ```
  ///
  /// ```cpp
  /// Word a{}, b{};
  /// a.len = 3;
  /// b.len = 5;
  /// IntrusiveList<Word> words;
  /// words.push_back(a);
  /// words.push_back(b);
  ///
  /// u32 total = 0;
  /// for (Word& w : words) total += w.len;
  /// OAT_ASSERT(total == 8);
  /// OAT_ASSERT((*words.begin()).len == 3);
  ///
  /// words.remove(a);
  /// words.remove(b);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end`](end.md) | Returns the iterator past the last element. |
  /// | [`Iter`](Iter.md) | The iterator type. |
  Iter begin() { return Iter{head, head ? head->next : nullptr}; }
  /// @page IntrusiveList/end
  /// Returns the [`Iter`](Iter.md) past the last element of the [`IntrusiveList`](../IntrusiveList.md). The end iterator's `node` and `next` are both `nullptr`.
  ///
  /// ## Return value
  ///
  /// The end iterator. It does not refer to an element, so it must not be dereferenced.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp decl
  /// struct Bead : ListNode<> {
  ///   u32 n;
  /// };
  /// ```
  ///
  /// ```cpp
  /// IntrusiveList<Bead> beads;
  /// OAT_ASSERT(!(beads.begin() != beads.end()));   // empty
  ///
  /// Bead a{};
  /// beads.push_back(a);
  ///
  /// u32 count = 0;
  /// for (IntrusiveList<Bead>::Iter it = beads.begin(); it != beads.end(); ++it) ++count;
  /// OAT_ASSERT(count == 1);
  /// beads.remove(a);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns an iterator at the first element. |
  Iter end() { return Iter{nullptr, nullptr}; }
};

} // namespace oat
