// oat/array.h - Array, FixedArray, RingBuffer, BitSet, FixedBitSet.
#pragma once

/// @header
/// `oat/array.h` declares the array containers `Array` and `FixedArray`, the queue `RingBuffer`, and the bit sets `BitSet` and `FixedBitSet`. It also declares `OAT_ELEMENT_CHECKS`, which states what a container element must be.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/array.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/array.h`](../../include/oat/array.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Arrays, rings and bit sets](../guide/3-core/02-arrays.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Array`](array/Array.md) | A growable array that takes its allocator in each call that can grow. |
/// | [`FixedArray`](array/FixedArray.md) | An array of up to `N` elements stored inside the struct. |
/// | [`RingBuffer`](array/RingBuffer.md) | A first-in, first-out queue with a capacity fixed when it is created. |
/// | [`BitSet`](array/BitSet.md) | A run of bits whose length is set at run time. |
/// | [`FixedBitSet`](array/FixedBitSet.md) | A run of `N` bits stored inside the struct. |
///
/// ## Macros
///
/// | Name | Description |
/// | --- | --- |
/// | [`OAT_ELEMENT_CHECKS`](array/OAT_ELEMENT_CHECKS.md) | Fails the build if a type cannot be a container element. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/memory.h`](memory.md) | `Allocator`, which every growing call takes, and `alloc_array`. |
/// | [`oat/base.h`](base.md) | `Span`, `is_relocatable`, `OAT_ASSERT`, `OAT_CHECK` and `OAT_DEFER`. |
/// | [`oat/map.h`](map.md) | `Map` and `Set`, for lookup by key. |
/// | [`oat/pool.h`](pool.md) | `Pool`, for elements that keep their handle while others are removed. |
/// | [`oat/algo.h`](algo.md) | Sorting and searching over a `Span`. |

#include "base.h"
#include "memory.h"

namespace oat {

namespace detail {

// Non-template growth. Returns the new storage and updates *cap.
void* array_grow(void* data, u32* cap, u64 min_cap, usize elem_size, usize align, Allocator& a);
void* array_set_capacity(void* data, u32* cap, u32 new_cap, usize elem_size, usize align,
                         Allocator& a);

inline bool points_into(const void* p, const void* data, usize bytes) {
  usize a = reinterpret_cast<usize>(p);
  usize b = reinterpret_cast<usize>(data);
  return a >= b && a < b + bytes;
}

} // namespace detail

/// @page OAT_ELEMENT_CHECKS
/// Expands to two `static_assert`s that fail the build unless `T` can be an element of an oat container. The first requires [`is_relocatable<T>`](../base.md), which means that the bytes of a `T` can be copied to a new address with `memcpy` and the old bytes forgotten. The second requires that `T` is trivially destructible, because oat containers never run an element's destructor.
///
/// The containers in `array.h`, `map.h` and `pool.h` use the macro, and so does `sort_stable` in `algo.h`. A container of your own can use it as a statement inside a function body.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type to check. |
///
/// ## Notes
///
/// `is_relocatable<T>` is true by default for a trivially copyable type. A type that holds a pointer but is still safe to copy with `memcpy` can opt in by specializing `is_relocatable`, as [`oat/base.h`](../base.md) describes.
///
/// The checks run when the function that holds them is instantiated. In [`Array`](Array.md), `push`, `push_uninitialized`, `push_many`, `insert`, `remove_ordered`, `remove_swap`, `reserve`, `resize` and `resize_uninitialized` hold them, so an `Array` of a type that fails the checks compiles until one of those calls is made.
///
/// ## Example
///
/// ```cpp decl
/// template <class T>
/// struct Stack8 {
///   T items[8];
///   u32 len = 0;
///
///   void push(const T& v) {
///     OAT_ELEMENT_CHECKS(T);
///     OAT_CHECK(len < 8);
///     items[len++] = v;
///   }
/// };
/// ```
///
/// ```cpp
/// Stack8<u32> s;
/// s.push(5);
/// OAT_ASSERT(s.len == 1 && s.items[0] == 5);
/// ```
///
/// A type with its own copy constructor is not trivially copyable, so the first check fails:
///
/// ```cpp decl fails="oat container elements must be movable with memcpy"
/// struct Named {
///   char* text = nullptr;
///   Named() = default;
///   Named(const Named& o);
/// };
///
/// void push_named() {
///   Stack8<Named> s;
///   s.push(Named{});
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Array`](Array.md) | A container whose calls use the checks. |
/// | [`oat/base.h`](../base.md) | `is_relocatable`, the first of the two requirements. |
#define OAT_ELEMENT_CHECKS(T)                                                                      \
  static_assert(::oat::is_relocatable<T>,                                                          \
                "oat container elements must be movable with memcpy (see oat::is_relocatable)");   \
  static_assert(OAT_IS_TRIVIALLY_DESTRUCTIBLE(T),                                                  \
                "oat containers never run element destructors; give the type an explicit destroy()")

// ---------------------------------------------------------------------------
// Array: a growable array. 16 bytes; the allocator is passed to every call
// that can grow. Growth moves the elements, so never hold a pointer or
// reference across a call that takes an Allocator.
// ---------------------------------------------------------------------------

/// @page Array
/// An `Array<T>` holds its elements in one block of memory from an [`Allocator`](../memory/Allocator.md). The struct is 16 bytes and holds no allocator: every call that can grow the block takes an `Allocator&`, and `free` takes the allocator that gets the block back. A new `Array` is empty and owns no block.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It must satisfy [`is_relocatable<T>`](../base.md) and be trivially destructible. The calls that check this with [`OAT_ELEMENT_CHECKS`](OAT_ELEMENT_CHECKS.md) fail to compile for any other `T`. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `T* data` | The first element, or `nullptr` before the first block is allocated. It starts as `nullptr`. |
/// | `u32 len` | The number of elements. It starts at 0. |
/// | `u32 cap` | The number of elements that fit in the block. It starts at 0. |
///
/// ## Member functions
///
/// ### Adding
///
/// | Name | Description |
/// | --- | --- |
/// | [`push`](Array/push.md) | Copies a value to the end. |
/// | [`push_uninitialized`](Array/push_uninitialized.md) | Adds elements to the end without writing them. |
/// | [`push_many`](Array/push_many.md) | Copies every element of a span to the end. |
/// | [`insert`](Array/insert.md) | Copies a value into a position and moves the later elements up. |
///
/// ### Removing
///
/// | Name | Description |
/// | --- | --- |
/// | [`pop`](Array/pop.md) | Removes the last element and returns a copy of it. |
/// | [`remove_ordered`](Array/remove_ordered.md) | Removes an element and keeps the order of the rest. |
/// | [`remove_swap`](Array/remove_swap.md) | Removes an element by moving the last element into its place. |
/// | [`clear`](Array/clear.md) | Removes every element and keeps the block. |
/// | [`free`](Array/free.md) | Gives the block back to its allocator. |
///
/// ### Size and capacity
///
/// | Name | Description |
/// | --- | --- |
/// | [`is_empty`](Array/is_empty.md) | Tests whether the array has no elements. |
/// | [`reserve`](Array/reserve.md) | Grows the block to an exact capacity. |
/// | [`resize`](Array/resize.md) | Sets the length and fills new elements with zero bytes. |
/// | [`resize_uninitialized`](Array/resize_uninitialized.md) | Sets the length and leaves new elements unwritten. |
///
/// ### Element access
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator[]`](Array/operator_at.md) | Returns an element by its index. |
/// | [`last`](Array/last.md) | Returns the last element. |
/// | [`begin`](Array/begin.md) | Returns a pointer to the first element. |
/// | [`end`](Array/end.md) | Returns a pointer one past the last element. |
/// | [`span`](Array/span.md) | Returns a view of the elements. |
///
/// ## Notes
///
/// When the block is full, a call that grows it asks the allocator for a block of twice the capacity, at least 8 elements and at least the number needed, and the elements move into the new block. [`reserve`](Array/reserve.md) asks for exactly the capacity it is given. Running out of memory stops the program. A call that would make the array longer than `U32_MAX` elements stops the program in every build.
///
/// Growth moves the elements, so a pointer, reference or span into the array is no longer valid after any call that takes an `Allocator&`. The reference that `push` returns has the same limit. For the same reason, `push` and `insert` must not be given an element of the same array, and `push_many` must not be given a span of it: copy the value out first.
///
/// Nothing frees the block except `free`. Copying an `Array` copies `data`, `len` and `cap`, so both copies then point to the same block, and only one of them may be freed. No element constructor or destructor is ever run.
///
/// ## Example
///
/// ```cpp
/// Array<u32> scores = {};
/// OAT_DEFER(scores.free(h));
///
/// for (u32 i = 0; i < 5; ++i) scores.push(i * 10, h);
/// scores.remove_swap(1);            // 0 40 20 30
///
/// for (u32 s : scores) print("%u ", s);
/// print("\n%u scores, room for %u\n", scores.len, scores.cap);   // 4 scores, room for 8
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FixedArray`](FixedArray.md) | An array whose elements are stored inside the struct, with no allocator. |
/// | [`Span`](../base/Span.md) | The view that `span` returns and `push_many` takes. |
/// | [`Allocator`](../memory/Allocator.md) | The interface every growing call takes. |
template <class T>
struct Array {
  T* data = nullptr;
  u32 len = 0;
  u32 cap = 0;

  /// @page Array/push
  /// Copies `v` to the end of the array and returns a reference to the new element. If the block is full, `push` first grows it from `a`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Return value
  ///
  /// A reference to the new element. The reference is valid until the next call that takes an `Allocator&`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `v` is not an element of this array.
  ///
  /// ## Notes
  ///
  /// A full block grows to twice its capacity, and to at least 8 elements. Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `push`. To push an element of the same array, copy it into a local variable first.
  ///
  /// A `push` that would make the array longer than `U32_MAX` elements stops the program in every build.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> ids = {};
  /// OAT_DEFER(ids.free(h));
  ///
  /// u32& first = ids.push(7, h);
  /// first += 1;
  /// ids.push(9, h);
  /// OAT_ASSERT(ids.len == 2 && ids[0] == 8 && ids[1] == 9);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pop`](pop.md) | Removes the last element. |
  /// | [`push_many`](push_many.md) | Copies many elements at once. |
  /// | [`insert`](insert.md) | Copies a value into any position. |
  T& push(const T& v, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT_MSG(!aliases(&v), "pushing an element of an Array into itself");
    if (len == cap) grow(static_cast<u64>(len) + 1, a);
    T* p = ::new (static_cast<void*>(data + len)) T(v);
    ++len;
    return *p;
  }

  /// @page Array/push_uninitialized
  /// Adds `n` elements to the end of the array without writing them, and returns a pointer to the first of them. If the block has no room for them, `push_uninitialized` first grows it from `a`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The number of elements to add. It may be 0. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Return value
  ///
  /// A pointer to the first new element. The `n` elements after it hold whatever bytes the block held, and the caller must write them before reading them.
  ///
  /// ## Notes
  ///
  /// Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `push_uninitialized`. A call that would make the array longer than `U32_MAX` elements stops the program in every build.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u8> bytes = {};
  /// OAT_DEFER(bytes.free(h));
  ///
  /// u8* p = bytes.push_uninitialized(3, h);
  /// p[0] = 'o';
  /// p[1] = 'a';
  /// p[2] = 't';
  /// OAT_ASSERT(bytes.len == 3 && bytes[2] == 't');
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_many`](push_many.md) | Adds elements copied from a span. |
  /// | [`resize_uninitialized`](resize_uninitialized.md) | Sets the length without writing new elements. |
  T* push_uninitialized(u32 n, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    u64 need = static_cast<u64>(len) + n;
    if (need > cap) grow(need, a);
    T* p = data + len;
    len = static_cast<u32>(need);
    return p;
  }

  /// @page Array/push_many
  /// Copies every element of `items` to the end of the array, in order. If the block has no room for them, `push_many` first grows it from `a`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `items` | The elements to copy. It may be empty. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `items` does not point into this array, unless `items` is empty.
  ///
  /// Checks that `items` has no more than `U32_MAX` elements.
  ///
  /// ## Notes
  ///
  /// The elements are copied with `memcpy`. Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `push_many`. A call that would make the array longer than `U32_MAX` elements stops the program in every build.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> all = {};
  /// OAT_DEFER(all.free(h));
  ///
  /// u32 more[] = {4, 5, 6};
  /// all.push(3, h);
  /// all.push_many(Span<const u32>(more), h);
  /// OAT_ASSERT(all.len == 4 && all.last() == 6);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push`](push.md) | Copies one value to the end. |
  /// | [`push_uninitialized`](push_uninitialized.md) | Adds elements without writing them. |
  /// | [`Span`](../../base/Span.md) | The type of `items`. |
  void push_many(Span<const T> items, Allocator& a) {
    OAT_ASSERT_MSG(items.empty() || !aliases(items.data()), "pushing an Array into itself");
    OAT_CHECK(items.size() <= U32_MAX);
    T* dst = push_uninitialized(static_cast<u32>(items.size()), a);
    if (!items.empty()) std::memcpy(static_cast<void*>(dst), items.data(), items.size_bytes());
  }

  /// @page Array/pop
  /// Removes the last element of the array and returns a copy of it. The block is kept, so `cap` does not change.
  ///
  /// ## Return value
  ///
  /// A copy of the element that was last.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the array is not empty.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> stack = {};
  /// OAT_DEFER(stack.free(h));
  ///
  /// stack.push(1, h);
  /// stack.push(2, h);
  /// u32 top = stack.pop();
  /// OAT_ASSERT(top == 2 && stack.len == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push`](push.md) | Adds an element to the end. |
  /// | [`last`](last.md) | Reads the last element without removing it. |
  T pop() {
    OAT_ASSERT(len > 0);
    --len;
    return data[len];
  }

  /// @page Array/insert
  /// Moves the elements from position `i` onwards up by one and copies `v` into position `i`. If the block is full, `insert` first grows it from `a`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the new element. `len` adds it at the end. |
  /// | `v` | The value to copy. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i <= len`.
  ///
  /// Asserts that `v` is not an element of this array.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of elements after `i`, which are moved with `memmove`.
  ///
  /// ## Notes
  ///
  /// Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `insert`. To insert an element of the same array, copy it into a local variable first. A call that would make the array longer than `U32_MAX` elements stops the program in every build.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// v.push(1, h);
  /// v.push(3, h);
  /// v.insert(1, 2, h);
  /// OAT_ASSERT(v.len == 3 && v[0] == 1 && v[1] == 2 && v[2] == 3);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_ordered`](remove_ordered.md) | Removes an element and moves the later elements down. |
  /// | [`push`](push.md) | Copies a value to the end. |
  void insert(u32 i, const T& v, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i <= len);
    OAT_ASSERT_MSG(!aliases(&v), "inserting an element of an Array into itself");
    if (len == cap) grow(static_cast<u64>(len) + 1, a);
    std::memmove(static_cast<void*>(data + i + 1), static_cast<const void*>(data + i),
                 sizeof(T) * (len - i));
    ::new (static_cast<void*>(data + i)) T(v);
    ++len;
  }

  /// @page Array/remove_ordered
  /// Removes element `i` and moves every later element down by one, so the remaining elements keep their order. The block is kept, so `cap` does not change.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element to remove. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of elements after `i`, which are moved with `memmove`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> queue = {};
  /// OAT_DEFER(queue.free(h));
  ///
  /// for (u32 i = 1; i <= 4; ++i) queue.push(i, h);
  /// queue.remove_ordered(1);          // 1 3 4
  /// OAT_ASSERT(queue.len == 3 && queue[1] == 3 && queue[2] == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_swap`](remove_swap.md) | Removes an element in constant time without keeping the order. |
  /// | [`insert`](insert.md) | Adds an element and moves the later elements up. |
  void remove_ordered(u32 i) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i < len);
    std::memmove(static_cast<void*>(data + i), static_cast<const void*>(data + i + 1),
                 sizeof(T) * (len - i - 1));
    --len;
  }

  /// @page Array/remove_swap
  /// Removes element `i` by copying the last element into its place. The order of the remaining elements is not kept. The block is kept, so `cap` does not change.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element to remove. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> live = {};
  /// OAT_DEFER(live.free(h));
  ///
  /// for (u32 i = 1; i <= 4; ++i) live.push(i, h);
  /// live.remove_swap(0);              // 4 2 3
  /// OAT_ASSERT(live.len == 3 && live[0] == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_ordered`](remove_ordered.md) | Removes an element and keeps the order of the rest. |
  /// | [`pop`](pop.md) | Removes the last element. |
  void remove_swap(u32 i) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i < len);
    --len;
    if (i != len)
      std::memcpy(static_cast<void*>(data + i), static_cast<const void*>(data + len), sizeof(T));
  }

  /// @page Array/reserve
  /// Makes `cap` exactly `new_cap` if `new_cap` is larger than `cap`, by resizing the block with `a`. If `new_cap` is not larger, `reserve` does nothing. `len` does not change.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `new_cap` | The capacity wanted, in elements. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Notes
  ///
  /// Unlike the growth in [`push`](push.md), `reserve` does not double the capacity or round it up to 8. After `reserve(n, a)`, the next `n - len` elements are added without growing the block, so pointers into the array stay valid while they are added.
  ///
  /// The resize can move the elements, so every pointer, reference and span into the array is no longer valid after a `reserve` that grows the block.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// v.reserve(100, h);
  /// OAT_ASSERT(v.cap == 100 && v.len == 0);
  ///
  /// v.reserve(10, h);                 // smaller, so nothing changes
  /// OAT_ASSERT(v.cap == 100);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize`](resize.md) | Sets the length, growing the block if needed. |
  /// | [`push_uninitialized`](push_uninitialized.md) | Adds elements without writing them. |
  void reserve(u32 new_cap, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    if (new_cap > cap)
      data = static_cast<T*>(
          detail::array_set_capacity(data, &cap, new_cap, sizeof(T), alignof(T), a));
  }

  /// @page Array/resize
  /// Sets `len` to `new_len`. If the array grows, the new elements are filled with zero bytes, and the block is grown from `a` if it has no room for them. If the array shrinks, the block is kept and `cap` does not change.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `new_len` | The new number of elements. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Notes
  ///
  /// The new elements are written with `memset`, so each one holds zero bytes, not the value from a constructor. Growth follows the rule in [`push`](push.md): twice the capacity, at least 8 elements and at least `new_len`. Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `resize`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> counts = {};
  /// OAT_DEFER(counts.free(h));
  ///
  /// counts.resize(4, h);
  /// counts[2] = 7;
  /// OAT_ASSERT(counts.len == 4 && counts[0] == 0 && counts[2] == 7);
  ///
  /// counts.resize(1, h);
  /// OAT_ASSERT(counts.len == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize_uninitialized`](resize_uninitialized.md) | Sets the length without writing new elements. |
  /// | [`reserve`](reserve.md) | Grows the block without changing the length. |
  void resize(u32 new_len, Allocator& a) {
    u32 old_len = len;
    resize_uninitialized(new_len, a);
    if (new_len > old_len)
      std::memset(static_cast<void*>(data + old_len), 0, sizeof(T) * (new_len - old_len));
  }

  /// @page Array/resize_uninitialized
  /// Sets `len` to `new_len`, growing the block from `a` if it has no room. New elements are not written: they hold whatever bytes the block held, and the caller must write them before reading them. If the array shrinks, the block is kept and `cap` does not change.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `new_len` | The new number of elements. |
  /// | `a` | The allocator that grows the block. It must be the allocator that made the block, if there is one. |
  ///
  /// ## Notes
  ///
  /// Growth follows the rule in [`push`](push.md): twice the capacity, at least 8 elements and at least `new_len`. Growth moves the elements, so every pointer, reference and span into the array is no longer valid after `resize_uninitialized`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> squares = {};
  /// OAT_DEFER(squares.free(h));
  ///
  /// squares.resize_uninitialized(5, h);
  /// for (u32 i = 0; i < squares.len; ++i) squares[i] = i * i;
  /// OAT_ASSERT(squares.last() == 16);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize`](resize.md) | Sets the length and fills new elements with zero bytes. |
  /// | [`push_uninitialized`](push_uninitialized.md) | Adds unwritten elements and returns a pointer to them. |
  void resize_uninitialized(u32 new_len, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    if (new_len > cap) grow(new_len, a);
    len = new_len;
  }

  /// @page Array/clear
  /// Sets `len` to 0. The block is kept, so `cap` does not change and the next elements added need no new memory until they fill it.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> frame_ids = {};
  /// OAT_DEFER(frame_ids.free(h));
  ///
  /// frame_ids.push(1, h);
  /// frame_ids.push(2, h);
  /// frame_ids.clear();
  /// OAT_ASSERT(frame_ids.is_empty() && frame_ids.cap >= 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the block back as well. |
  /// | [`resize`](resize.md) | Sets the length to any value. |
  void clear() { len = 0; }

  /// @page Array/free
  /// Gives the block back to `a` and sets `data` to `nullptr` and `len` and `cap` to 0. The array can be used again afterwards, and it then allocates a new block.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that made the block. |
  ///
  /// ## Notes
  ///
  /// Nothing else frees the block. Calling `free` on an array that owns no block does nothing to `a`.
  ///
  /// A copy of an `Array` points to the same block. After one copy is freed, the other must not be used or freed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> tmp = {};
  /// tmp.push(1, h);
  /// tmp.free(h);
  /// OAT_ASSERT(tmp.data == nullptr && tmp.len == 0 && tmp.cap == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Removes the elements and keeps the block. |
  /// | [`Allocator`](../../memory/Allocator.md) | The interface that gets the block back. |
  void free(Allocator& a) {
    a.free(data, sizeof(T) * static_cast<usize>(cap));
    data = nullptr;
    len = 0;
    cap = 0;
  }

  /// @page Array/operator_at  Array::operator[]
  /// ```cpp nocheck
  /// T& operator[](u32 i);               // (1)
  /// const T& operator[](u32 i) const;   // (2)
  /// ```
  ///
  /// Returns element `i` of the array.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` array.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element, counted from 0. |
  ///
  /// ## Return value
  ///
  /// A reference to element `i`. The reference is valid until the next call that takes an `Allocator&`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> hp = {};
  /// OAT_DEFER(hp.free(h));
  ///
  /// hp.push(10, h);
  /// hp.push(20, h);
  /// hp[1] -= 5;
  /// OAT_ASSERT(hp[1] == 15);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`last`](last.md) | Returns the last element. |
  /// | [`span`](span.md) | Returns a view of all the elements. |
  T& operator[](u32 i) {
    OAT_ASSERT(i < len);
    return data[i];
  }
  const T& operator[](u32 i) const {
    OAT_ASSERT(i < len);
    return data[i];
  }

  /// @page Array/last
  /// ```cpp nocheck
  /// T& last();               // (1)
  /// const T& last() const;   // (2)
  /// ```
  ///
  /// Returns the last element of the array, the one at position `len - 1`.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A reference to the last element. The reference is valid until the next call that takes an `Allocator&`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the array is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> path = {};
  /// OAT_DEFER(path.free(h));
  ///
  /// path.push(3, h);
  /// path.push(8, h);
  /// path.last() = 9;
  /// OAT_ASSERT(path[1] == 9);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pop`](pop.md) | Removes the last element and returns a copy of it. |
  /// | [`operator[]`](operator_at.md) | Returns an element by its index. |
  T& last() {
    OAT_ASSERT(len > 0);
    return data[len - 1];
  }
  const T& last() const {
    OAT_ASSERT(len > 0);
    return data[len - 1];
  }

  /// @page Array/is_empty
  /// Tests whether the array has no elements.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// OAT_ASSERT(v.is_empty());
  /// v.push(1, h);
  /// OAT_ASSERT(!v.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Makes the array empty. |
  bool is_empty() const { return len == 0; }

  /// @page Array/begin
  /// ```cpp nocheck
  /// T* begin();               // (1)
  /// const T* begin() const;   // (2)
  /// ```
  ///
  /// Returns a pointer to the first element, so that a range-`for` can visit the elements in order.
  ///
  /// 1. Returns a pointer through which the elements can be changed.
  /// 2. Returns a read-only pointer, for a `const` array.
  ///
  /// ## Return value
  ///
  /// `data`. For an array that owns no block, this is `nullptr`, and it is equal to [`end`](end.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// v.push(5, h);
  /// v.push(6, h);
  /// u32 sum = 0;
  /// for (u32 x : v) sum += x;
  /// OAT_ASSERT(sum == 11 && *v.begin() == 5);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end`](end.md) | Returns a pointer one past the last element. |
  /// | [`span`](span.md) | Returns the elements as a `Span`. |
  T* begin() { return data; }
  /// @page Array/end
  /// ```cpp nocheck
  /// T* end();               // (1)
  /// const T* end() const;   // (2)
  /// ```
  ///
  /// Returns a pointer one past the last element, the end of the range that a range-`for` visits.
  ///
  /// 1. Returns a pointer of type `T*`.
  /// 2. Returns a pointer of type `const T*`, for a `const` array.
  ///
  /// ## Return value
  ///
  /// `data + len`. The pointer must not be read through.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// v.push(1, h);
  /// v.push(2, h);
  /// v.push(3, h);
  /// OAT_ASSERT(v.end() - v.begin() == 3);
  /// OAT_ASSERT(*(v.end() - 1) == 3);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns a pointer to the first element. |
  /// | [`last`](last.md) | Returns the last element. |
  T* end() { return data + len; }
  const T* begin() const { return data; }
  const T* end() const { return data + len; }

  /// @page Array/span
  /// ```cpp nocheck
  /// Span<T> span();                 // (1)
  /// Span<const T> span() const;     // (2)
  /// ```
  ///
  /// Returns a view of the `len` elements of the array.
  ///
  /// 1. Returns a view through which the elements can be changed.
  /// 2. Returns a read-only view, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A [`Span`](../../base/Span.md) of `data` and `len`. The view does not own the elements and is valid until the next call on the array that takes an `Allocator&`.
  ///
  /// ## Notes
  ///
  /// A `Span` is what the functions in [`oat/algo.h`](../../algo.md) take, and what [`push_many`](push_many.md) of another array takes.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Array<u32> v = {};
  /// OAT_DEFER(v.free(h));
  ///
  /// v.push(3, h);
  /// v.push(1, h);
  /// Span<u32> all = v.span();
  /// all[0] = 2;
  /// OAT_ASSERT(all.size() == 2 && v[0] == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_many`](push_many.md) | Copies a span of elements to the end. |
  /// | [`Span`](../../base/Span.md) | The type of the view. |
  Span<T> span() { return Span<T>(data, len); }
  Span<const T> span() const { return Span<const T>(data, len); }

 private:
  bool aliases(const void* p) const {
    return detail::points_into(p, data, sizeof(T) * static_cast<usize>(cap));
  }
  void grow(u64 min_cap, Allocator& a) {
    data = static_cast<T*>(detail::array_grow(data, &cap, min_cap, sizeof(T), alignof(T), a));
  }
};

// ---------------------------------------------------------------------------
// FixedArray: inline storage for up to N elements, no allocator.
// ---------------------------------------------------------------------------

/// @page FixedArray
/// A `FixedArray<T, N>` holds up to `N` elements of type `T` in storage inside the struct. It needs no allocator and has no `free`. A new `FixedArray` is empty, and its storage is not initialized.
///
/// `T` must be movable with `memcpy` (`is_relocatable<T>`) and trivially destructible, as for [`Array`](Array.md). The member functions that add, insert, remove or resize check this with [`OAT_ELEMENT_CHECKS`](OAT_ELEMENT_CHECKS.md), so they fail to compile for any other `T`.
///
/// The member functions are those of `Array` without the `Allocator&` argument. A `FixedArray` has no `reserve`, no `push_many` and no `free`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the elements. |
/// | `N` | The number of elements that fit, a `u32`. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `unsigned char storage` | An array of `sizeof(T) * N` bytes, aligned as `T` is, that holds the elements. It is not initialized. |
/// | `u32 len` | The number of elements. It starts at 0. |
///
/// ## Member functions
///
/// ### Element access
///
/// | Name | Description |
/// | --- | --- |
/// | [`data`](FixedArray/data.md) | Returns a pointer to the first element. |
/// | [`operator[]`](FixedArray/operator_at.md) | Returns element `i`. |
/// | [`last`](FixedArray/last.md) | Returns the last element. |
/// | [`begin`](FixedArray/begin.md) | Returns a pointer to the first element, for a range-`for`. |
/// | [`end`](FixedArray/end.md) | Returns a pointer one past the last element. |
/// | [`span`](FixedArray/span.md) | Returns a view of the `len` elements. |
///
/// ### Size and capacity
///
/// | Name | Description |
/// | --- | --- |
/// | [`capacity`](FixedArray/capacity.md) | Returns `N`. |
/// | [`is_empty`](FixedArray/is_empty.md) | Tests whether `len` is 0. |
/// | [`is_full`](FixedArray/is_full.md) | Tests whether `len` is `N`. |
/// | [`resize`](FixedArray/resize.md) | Sets `len` and fills new elements with zero bytes. |
/// | [`resize_uninitialized`](FixedArray/resize_uninitialized.md) | Sets `len` and leaves new elements unwritten. |
///
/// ### Adding
///
/// | Name | Description |
/// | --- | --- |
/// | [`push`](FixedArray/push.md) | Copies a value to the end. |
/// | [`push_uninitialized`](FixedArray/push_uninitialized.md) | Adds elements to the end without writing them. |
/// | [`insert`](FixedArray/insert.md) | Copies a value into a position and moves later elements up. |
///
/// ### Removing
///
/// | Name | Description |
/// | --- | --- |
/// | [`pop`](FixedArray/pop.md) | Removes the last element and returns a copy of it. |
/// | [`remove_ordered`](FixedArray/remove_ordered.md) | Removes an element and keeps the order of the rest. |
/// | [`remove_swap`](FixedArray/remove_swap.md) | Removes an element by moving the last element into its place. |
/// | [`clear`](FixedArray/clear.md) | Sets `len` to 0. |
///
/// ## Notes
///
/// Adding past `N` elements stops the program in every build, because those checks use `OAT_CHECK`. Test [`is_full`](FixedArray/is_full.md) first when the limit can be reached.
///
/// Copying a `FixedArray` copies its storage and `len`, so the copy has elements of its own. A pointer, reference or span into a `FixedArray` points into the struct, so it is valid only while the struct stays where it is. No element destructor is ever run.
///
/// ## Example
///
/// ```cpp
/// FixedArray<u32, 4> hand;
/// hand.push(7);
/// hand.push(9);
/// hand.insert(0, 3);                // 3 7 9
///
/// OAT_ASSERT(hand.len == 3 && hand[0] == 3);
/// OAT_ASSERT(!hand.is_full());
/// for (u32 card : hand) print("%u ", card);
/// print("\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Array`](Array.md) | An array that grows from an allocator. |
/// | [`FixedBitSet`](FixedBitSet.md) | `N` bits stored inside the struct. |
/// | [`Span`](../base/Span.md) | The view that `span` returns. |
template <class T, u32 N>
struct FixedArray {
  alignas(T) unsigned char storage[sizeof(T) * N];
  u32 len = 0;

  /// @page FixedArray/data
  /// ```cpp nocheck
  /// T* data();                // (1)
  /// const T* data() const;    // (2)
  /// ```
  ///
  /// Returns a pointer to the first element of a [`FixedArray`](../FixedArray.md), which is the start of `storage`.
  ///
  /// 1. Returns a pointer through which the elements can be changed.
  /// 2. Returns a read-only pointer, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A pointer to the start of `storage`. The pointer is not `nullptr`, even when the array is empty.
  ///
  /// ## Notes
  ///
  /// The pointer points into the struct, so it is valid only while the struct stays where it is.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 8> a;
  /// a.push(5);
  /// a.push(6);
  ///
  /// u32* p = a.data();
  /// p[1] = 60;
  /// OAT_ASSERT(a[1] == 60);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`span`](span.md) | Returns the pointer and `len` together. |
  /// | [`begin`](begin.md) | Returns the same pointer, for a range-`for`. |
  T* data() { return reinterpret_cast<T*>(storage); }
  const T* data() const { return reinterpret_cast<const T*>(storage); }

  /// @page FixedArray/capacity
  /// Returns the number of elements that fit in a [`FixedArray<T, N>`](../FixedArray.md), which is `N`.
  ///
  /// ## Return value
  ///
  /// `N`.
  ///
  /// ## Notes
  ///
  /// `capacity` is `static` and `constexpr`, so it can be called on the type and used where a constant is needed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using Hand = FixedArray<u32, 5>;
  /// static_assert(Hand::capacity() == 5);
  ///
  /// Hand hand;
  /// for (u32 i = 0; i < Hand::capacity(); ++i) hand.push(i);
  /// OAT_ASSERT(hand.is_full());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_full`](is_full.md) | Tests whether `len` has reached the capacity. |
  static constexpr u32 capacity() { return N; }
  /// @page FixedArray/is_empty
  /// Tests whether a [`FixedArray`](../FixedArray.md) has no elements.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// OAT_ASSERT(a.is_empty());
  ///
  /// a.push(1);
  /// OAT_ASSERT(!a.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_full`](is_full.md) | Tests whether no more elements fit. |
  /// | [`clear`](clear.md) | Removes every element. |
  bool is_empty() const { return len == 0; }
  /// @page FixedArray/is_full
  /// Tests whether a [`FixedArray<T, N>`](../FixedArray.md) holds `N` elements, so that no more fit.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is `N`.
  ///
  /// ## Notes
  ///
  /// [`push`](push.md) and [`insert`](insert.md) on a full array stop the program in every build. Test `is_full` first when the limit can be reached.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 2> a;
  /// a.push(1);
  /// a.push(2);
  /// OAT_ASSERT(a.is_full());
  ///
  /// if (!a.is_full()) a.push(3);      // skipped
  /// OAT_ASSERT(a.len == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`capacity`](capacity.md) | Returns `N`. |
  /// | [`is_empty`](is_empty.md) | Tests whether there are no elements. |
  bool is_full() const { return len == N; }

  /// @page FixedArray/push
  /// Copies `v` to the end of a [`FixedArray`](../FixedArray.md) and adds 1 to `len`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. It may be an element of the same array. |
  ///
  /// ## Return value
  ///
  /// A reference to the new element.
  ///
  /// ## Preconditions
  ///
  /// Checks that the array is not full.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// u32& added = a.push(10);
  /// added += 1;
  /// OAT_ASSERT(a.len == 1 && a[0] == 11);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pop`](pop.md) | Removes the last element. |
  /// | [`is_full`](is_full.md) | Tests whether another `push` fits. |
  /// | [`Array::push`](../Array/push.md) | The same for an array that grows. |
  T& push(const T& v) {
    OAT_ELEMENT_CHECKS(T);
    OAT_CHECK(len < N);
    T* p = ::new (static_cast<void*>(data() + len)) T(v);
    ++len;
    return *p;
  }

  /// @page FixedArray/push_uninitialized
  /// Adds `n` elements to the end of a [`FixedArray`](../FixedArray.md) without writing them, and adds `n` to `len`. The caller writes the new elements through the returned pointer.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `n` | The number of elements to add. |
  ///
  /// ## Return value
  ///
  /// A pointer to the first of the new elements.
  ///
  /// ## Preconditions
  ///
  /// Checks that `len + n <= N`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 8> a;
  /// a.push(1);
  ///
  /// u32* p = a.push_uninitialized(3);
  /// for (u32 i = 0; i < 3; ++i) p[i] = 100 + i;
  /// OAT_ASSERT(a.len == 4 && a[3] == 102);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push`](push.md) | Adds one element and writes it. |
  /// | [`resize`](resize.md) | Adds elements filled with zero bytes. |
  T* push_uninitialized(u32 n) {
    OAT_ELEMENT_CHECKS(T);
    OAT_CHECK(static_cast<u64>(len) + n <= N);
    T* p = data() + len;
    len += n;
    return p;
  }

  /// @page FixedArray/pop
  /// Removes the last element of a [`FixedArray`](../FixedArray.md) and returns a copy of it.
  ///
  /// ## Return value
  ///
  /// A copy of the element that was last.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the array is not empty.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(1);
  /// a.push(2);
  ///
  /// u32 top = a.pop();
  /// OAT_ASSERT(top == 2 && a.len == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push`](push.md) | Adds an element to the end. |
  /// | [`last`](last.md) | Reads the last element without removing it. |
  T pop() {
    OAT_ASSERT(len > 0);
    --len;
    return data()[len];
  }

  /// @page FixedArray/insert
  /// Moves the elements of a [`FixedArray`](../FixedArray.md) from position `i` onwards up by one, copies `v` into position `i` and adds 1 to `len`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the new element. `len` puts it at the end. |
  /// | `v` | The value to copy. It may be an element of the same array, because `insert` copies `v` before it moves anything. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i <= len`. Checks that the array is not full.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of elements after `i`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(10);
  /// a.push(30);
  /// a.insert(1, 20);                  // 10 20 30
  /// a.insert(0, a[2]);                // 30 10 20 30
  ///
  /// OAT_ASSERT(a[0] == 30 && a[2] == 20);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_ordered`](remove_ordered.md) | Removes an element and moves later elements down. |
  /// | [`push`](push.md) | Adds an element at the end. |
  void insert(u32 i, const T& v) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i <= len);
    OAT_CHECK(len < N);
    T copy = v; // v may be one of the elements about to move
    std::memmove(static_cast<void*>(data() + i + 1), static_cast<const void*>(data() + i),
                 sizeof(T) * (len - i));
    ::new (static_cast<void*>(data() + i)) T(copy);
    ++len;
  }

  /// @page FixedArray/remove_ordered
  /// Removes element `i` of a [`FixedArray`](../FixedArray.md) and moves every later element down by one, so the order of the rest is kept.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element to remove. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of elements after `i`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(10);
  /// a.push(20);
  /// a.push(30);
  /// a.remove_ordered(0);              // 20 30
  ///
  /// OAT_ASSERT(a.len == 2 && a[0] == 20 && a[1] == 30);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_swap`](remove_swap.md) | Removes an element in constant time without keeping the order. |
  /// | [`insert`](insert.md) | Adds an element at a position. |
  void remove_ordered(u32 i) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i < len);
    std::memmove(static_cast<void*>(data() + i), static_cast<const void*>(data() + i + 1),
                 sizeof(T) * (len - i - 1));
    --len;
  }

  /// @page FixedArray/remove_swap
  /// Removes element `i` of a [`FixedArray`](../FixedArray.md) by moving the last element into its place. The order of the rest is not kept.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element to remove. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(10);
  /// a.push(20);
  /// a.push(30);
  /// a.remove_swap(0);                 // 30 20
  ///
  /// OAT_ASSERT(a.len == 2 && a[0] == 30);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_ordered`](remove_ordered.md) | Removes an element and keeps the order. |
  /// | [`pop`](pop.md) | Removes the last element. |
  void remove_swap(u32 i) {
    OAT_ELEMENT_CHECKS(T);
    OAT_ASSERT(i < len);
    --len;
    if (i != len)
      std::memcpy(static_cast<void*>(data() + i), static_cast<const void*>(data() + len),
                  sizeof(T));
  }

  /// @page FixedArray/resize
  /// Sets the `len` of a [`FixedArray`](../FixedArray.md) to `new_len`. Elements added by a longer `len` are filled with zero bytes. A shorter `len` drops the elements past it.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `new_len` | The new number of elements. |
  ///
  /// ## Preconditions
  ///
  /// Checks that `new_len <= N`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 8> a;
  /// a.push(7);
  /// a.resize(4);                      // 7 0 0 0
  /// OAT_ASSERT(a.len == 4 && a[3] == 0);
  ///
  /// a.resize(1);                      // 7
  /// OAT_ASSERT(a.len == 1 && a[0] == 7);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize_uninitialized`](resize_uninitialized.md) | Sets `len` without writing new elements. |
  /// | [`clear`](clear.md) | Sets `len` to 0. |
  void resize(u32 new_len) {
    u32 old_len = len;
    resize_uninitialized(new_len);
    if (new_len > old_len)
      std::memset(static_cast<void*>(data() + old_len), 0, sizeof(T) * (new_len - old_len));
  }

  /// @page FixedArray/resize_uninitialized
  /// Sets the `len` of a [`FixedArray`](../FixedArray.md) to `new_len`. Elements added by a longer `len` are not written, so they hold whatever bytes were in `storage`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `new_len` | The new number of elements. |
  ///
  /// ## Preconditions
  ///
  /// Checks that `new_len <= N`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 8> a;
  /// a.resize_uninitialized(3);
  /// for (u32 i = 0; i < a.len; ++i) a[i] = i * i;
  /// OAT_ASSERT(a[2] == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize`](resize.md) | Fills new elements with zero bytes. |
  /// | [`push_uninitialized`](push_uninitialized.md) | Adds unwritten elements and returns a pointer to them. |
  void resize_uninitialized(u32 new_len) {
    OAT_ELEMENT_CHECKS(T);
    OAT_CHECK(new_len <= N);
    len = new_len;
  }

  /// @page FixedArray/clear
  /// Removes every element of a [`FixedArray`](../FixedArray.md) by setting `len` to 0. The bytes in `storage` are not changed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(1);
  /// a.push(2);
  /// a.clear();
  /// OAT_ASSERT(a.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_empty`](is_empty.md) | Tests whether `len` is 0. |
  /// | [`resize`](resize.md) | Sets `len` to any value up to `N`. |
  void clear() { len = 0; }

  /// @page FixedArray/operator_at  FixedArray::operator[]
  /// ```cpp nocheck
  /// T& operator[](u32 i);                // (1)
  /// const T& operator[](u32 i) const;    // (2)
  /// ```
  ///
  /// Returns element `i` of a [`FixedArray`](../FixedArray.md), counted from 0.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` array.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position of the element. |
  ///
  /// ## Return value
  ///
  /// A reference to element `i`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(10);
  /// a.push(20);
  /// a[0] += 5;
  ///
  /// const FixedArray<u32, 4>& view = a;
  /// OAT_ASSERT(view[0] == 15 && view[1] == 20);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`last`](last.md) | Returns the last element. |
  /// | [`data`](data.md) | Returns a pointer to the first element. |
  T& operator[](u32 i) {
    OAT_ASSERT(i < len);
    return data()[i];
  }
  const T& operator[](u32 i) const {
    OAT_ASSERT(i < len);
    return data()[i];
  }

  /// @page FixedArray/last
  /// ```cpp nocheck
  /// T& last();                // (1)
  /// const T& last() const;    // (2)
  /// ```
  ///
  /// Returns the last element of a [`FixedArray`](../FixedArray.md), the one at position `len - 1`.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A reference to the last element.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the array is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(1);
  /// a.push(2);
  /// a.last() = 20;
  /// OAT_ASSERT(a[1] == 20);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pop`](pop.md) | Removes the last element and returns a copy. |
  /// | [`operator[]`](operator_at.md) | Returns any element. |
  T& last() {
    OAT_ASSERT(len > 0);
    return data()[len - 1];
  }
  const T& last() const {
    OAT_ASSERT(len > 0);
    return data()[len - 1];
  }

  /// @page FixedArray/begin
  /// ```cpp nocheck
  /// T* begin();                // (1)
  /// const T* begin() const;    // (2)
  /// ```
  ///
  /// Returns a pointer to the first element of a [`FixedArray`](../FixedArray.md). With [`end`](end.md), `begin` lets a range-`for` visit the elements in order.
  ///
  /// 1. Returns a pointer through which the elements can be changed.
  /// 2. Returns a read-only pointer, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A pointer to the start of `storage`. When the array is empty, the pointer equals `end()`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(1);
  /// a.push(2);
  ///
  /// for (u32& v : a) v *= 10;
  /// OAT_ASSERT(*a.begin() == 10);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end`](end.md) | Returns a pointer one past the last element. |
  /// | [`data`](data.md) | Returns the same pointer. |
  T* begin() { return data(); }
  /// @page FixedArray/end
  /// ```cpp nocheck
  /// T* end();                // (1)
  /// const T* end() const;    // (2)
  /// ```
  ///
  /// Returns a pointer one past the last element of a [`FixedArray`](../FixedArray.md), which is `data() + len`. With [`begin`](begin.md), `end` lets a range-`for` visit the elements in order.
  ///
  /// 1. Returns a pointer for an array that can be changed.
  /// 2. Returns a read-only pointer, for a `const` array.
  ///
  /// ## Return value
  ///
  /// `data() + len`. The pointer must not be read through.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 4> a;
  /// a.push(3);
  /// a.push(4);
  ///
  /// OAT_ASSERT(a.end() - a.begin() == 2);
  /// OAT_ASSERT(*(a.end() - 1) == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns a pointer to the first element. |
  /// | [`last`](last.md) | Returns the last element. |
  T* end() { return data() + len; }
  const T* begin() const { return data(); }
  const T* end() const { return data() + len; }

  /// @page FixedArray/span
  /// ```cpp nocheck
  /// Span<T> span();                    // (1)
  /// Span<const T> span() const;        // (2)
  /// ```
  ///
  /// Returns a [`Span`](../../base/Span.md) of the `len` elements of a [`FixedArray`](../FixedArray.md), for passing them to a function that takes a `Span`.
  ///
  /// 1. Returns a view through which the elements can be changed.
  /// 2. Returns a read-only view, for a `const` array.
  ///
  /// ## Return value
  ///
  /// A view of `data()` and `len` elements.
  ///
  /// ## Notes
  ///
  /// The view points into the struct, so it is valid only while the struct stays where it is. A later `push` or `pop` does not change the length of a view made before it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedArray<u32, 8> a;
  /// a.push(30);
  /// a.push(10);
  /// a.push(20);
  ///
  /// Span<u32> s = a.span();
  /// sort(s, [](const u32& x, const u32& y) { return x < y; });
  /// OAT_ASSERT(s.size() == 3 && a[0] == 10);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`data`](data.md) | Returns a pointer to the first element. |
  /// | [`Span`](../../base/Span.md) | The type of the view. |
  Span<T> span() { return Span<T>(data(), len); }
  Span<const T> span() const { return Span<const T>(data(), len); }
};

// ---------------------------------------------------------------------------
// RingBuffer: a FIFO with a capacity fixed at creation.
// ---------------------------------------------------------------------------

/// @page RingBuffer
/// A `RingBuffer<T>` is a first-in, first-out queue of elements of type `T` in one block from an allocator. Elements go in at the back and come out at the front, and no call moves the other elements. The capacity is set by [`create`](RingBuffer/create.md) and never changes.
///
/// `T` must be movable with `memcpy` (`is_relocatable<T>`) and trivially destructible, as for [`Array`](Array.md). `create` and `push_back` check this with [`OAT_ELEMENT_CHECKS`](OAT_ELEMENT_CHECKS.md), so they fail to compile for any other `T`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The type of the elements. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `T* data` | The block of `cap` elements. It starts as `nullptr`. |
/// | `u32 cap` | The number of elements that fit. It starts at 0. |
/// | `u32 head` | The position in `data` of the oldest element. It starts at 0. |
/// | `u32 len` | The number of elements. It starts at 0. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Iter`](RingBuffer/Iter.md) | The iterator that `begin` and `end` return. |
/// | [`ConstIter`](RingBuffer/ConstIter.md) | The iterator that `begin` and `end` return for a `const` buffer. |
///
/// ## Member functions
///
/// ### Making and freeing
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](RingBuffer/create.md) | Makes an empty buffer with room for a given number of elements. |
/// | [`free`](RingBuffer/free.md) | Gives the block back to the allocator. |
///
/// ### Size
///
/// | Name | Description |
/// | --- | --- |
/// | [`is_empty`](RingBuffer/is_empty.md) | Tests whether `len` is 0. |
/// | [`is_full`](RingBuffer/is_full.md) | Tests whether `len` is `cap`. |
///
/// ### Adding and removing
///
/// | Name | Description |
/// | --- | --- |
/// | [`push_back`](RingBuffer/push_back.md) | Copies a value to the back, unless the buffer is full. |
/// | [`push_back_overwrite`](RingBuffer/push_back_overwrite.md) | Copies a value to the back, removing the oldest element if the buffer is full. |
/// | [`pop_front`](RingBuffer/pop_front.md) | Removes the oldest element and returns a copy of it. |
/// | [`pop_back`](RingBuffer/pop_back.md) | Removes the newest element and returns a copy of it. |
/// | [`clear`](RingBuffer/clear.md) | Removes every element. |
///
/// ### Element access
///
/// | Name | Description |
/// | --- | --- |
/// | [`front`](RingBuffer/front.md) | Returns the oldest element. |
/// | [`back`](RingBuffer/back.md) | Returns the newest element. |
/// | [`operator[]`](RingBuffer/operator_at.md) | Returns element `i`, counted from the oldest. |
/// | [`begin`](RingBuffer/begin.md) | Returns an iterator at the oldest element. |
/// | [`end`](RingBuffer/end.md) | Returns an iterator one past the newest element. |
///
/// ## Notes
///
/// Nothing frees the block except [`free`](RingBuffer/free.md), which must be given the allocator that `create` used. Copying a `RingBuffer` copies its four members, so both copies then point to the same block, and only one of them may be freed. No element destructor is ever run.
///
/// A range-`for` visits the elements from oldest to newest. On a `const RingBuffer` the loop uses [`ConstIter`](RingBuffer/ConstIter.md).
///
/// ## Example
///
/// ```cpp
/// RingBuffer<f32> recent = RingBuffer<f32>::create(3, h);
/// OAT_DEFER(recent.free(h));
///
/// for (u32 i = 1; i <= 5; ++i) recent.push_back_overwrite(f32(i));   // 3 4 5
///
/// OAT_ASSERT(recent.is_full() && recent.front() == 3.0f);
/// for (f32 v : recent) print("%.1f ", v);                              // 3.0 4.0 5.0
/// print("\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Array`](Array.md) | An array that grows from an allocator. |
/// | [`Allocator`](../memory/Allocator.md) | Where the block comes from. |
template <class T>
struct RingBuffer {
  T* data = nullptr;
  u32 cap = 0;
  u32 head = 0; // index of the oldest element
  u32 len = 0;

  /// @page RingBuffer/create
  /// Makes an empty [`RingBuffer`](../RingBuffer.md) with room for `capacity` elements, in one block allocated from `a`. The block is not initialized.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `capacity` | The number of elements that fit. It never changes. |
  /// | `a` | The allocator that gives the block. |
  ///
  /// ## Return value
  ///
  /// A buffer with `cap` equal to `capacity` and `len` and `head` equal to 0.
  ///
  /// ## Notes
  ///
  /// The block comes from [`alloc_array`](../../memory.md). Running out of memory stops the program. With a `capacity` of 0 nothing is allocated, `data` is `nullptr`, and every [`push_back`](push_back.md) returns `false`.
  ///
  /// Give the buffer back with [`free`](free.md) and the same allocator.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(16, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// OAT_ASSERT(q.cap == 16 && q.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the block back. |
  /// | [`Allocator`](../../memory/Allocator.md) | The type of `a`. |
  static RingBuffer create(u32 capacity, Allocator& a) {
    OAT_ELEMENT_CHECKS(T);
    RingBuffer r;
    r.data = alloc_array<T>(a, capacity);
    r.cap = capacity;
    return r;
  }

  /// @page RingBuffer/free
  /// Gives the block of a [`RingBuffer`](../RingBuffer.md) back to `a` and sets every member to zero, so the buffer is empty and has a capacity of 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that [`create`](create.md) used. |
  ///
  /// ## Notes
  ///
  /// Calling `free` on a buffer that owns no block does nothing to the allocator, so a buffer can be freed twice. After `free`, the buffer can be made again with `create`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// q.push_back(1);
  ///
  /// q.free(h);
  /// OAT_ASSERT(q.data == nullptr && q.cap == 0 && q.len == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Allocates the block. |
  /// | [`clear`](clear.md) | Removes every element and keeps the block. |
  void free(Allocator& a) {
    a.free(data, sizeof(T) * static_cast<usize>(cap));
    *this = RingBuffer{};
  }

  /// @page RingBuffer/is_empty
  /// Tests whether a [`RingBuffer`](../RingBuffer.md) has no elements.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(9);
  /// while (!q.is_empty()) print("%u\n", q.pop_front());   // 9
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_full`](is_full.md) | Tests whether no more elements fit. |
  /// | [`pop_front`](pop_front.md) | Removes the oldest element. |
  bool is_empty() const { return len == 0; }
  /// @page RingBuffer/is_full
  /// Tests whether a [`RingBuffer`](../RingBuffer.md) holds `cap` elements, so that no more fit.
  ///
  /// ## Return value
  ///
  /// `true` if `len` is `cap`. A buffer with a capacity of 0 is always full.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(2, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(1);
  /// q.push_back(2);
  /// OAT_ASSERT(q.is_full());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back`](push_back.md) | Returns `false` when the buffer is full. |
  /// | [`push_back_overwrite`](push_back_overwrite.md) | Removes the oldest element when the buffer is full. |
  bool is_full() const { return len == cap; }

  /// @page RingBuffer/push_back
  /// Copies `v` to the back of a [`RingBuffer`](../RingBuffer.md) and adds 1 to `len`. If the buffer is full, `push_back` stores nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. |
  ///
  /// ## Return value
  ///
  /// `true` if `v` was stored, and `false` if the buffer was full.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(2, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// OAT_ASSERT(q.push_back(1));
  /// OAT_ASSERT(q.push_back(2));
  /// OAT_ASSERT(!q.push_back(3));      // full: 3 is not stored
  /// OAT_ASSERT(q.back() == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back_overwrite`](push_back_overwrite.md) | Makes room by removing the oldest element. |
  /// | [`pop_front`](pop_front.md) | Removes the oldest element. |
  bool push_back(const T& v) {
    OAT_ELEMENT_CHECKS(T);
    if (len == cap) return false;
    ::new (static_cast<void*>(data + wrap(head + len))) T(v);
    ++len;
    return true;
  }

  /// @page RingBuffer/push_back_overwrite
  /// Copies `v` to the back of a [`RingBuffer`](../RingBuffer.md). If the buffer is full, `push_back_overwrite` first removes the oldest element, so the buffer keeps the `cap` newest values.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `v` | The value to copy. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `cap > 0`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> last3 = RingBuffer<u32>::create(3, h);
  /// OAT_DEFER(last3.free(h));
  ///
  /// for (u32 i = 1; i <= 5; ++i) last3.push_back_overwrite(i);   // 3 4 5
  /// OAT_ASSERT(last3.front() == 3 && last3.back() == 5);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back`](push_back.md) | Stores nothing when the buffer is full. |
  /// | [`front`](front.md) | Returns the oldest element that is left. |
  void push_back_overwrite(const T& v) {
    OAT_ASSERT(cap > 0);
    if (len == cap) pop_front();
    push_back(v);
  }

  /// @page RingBuffer/pop_front
  /// Removes the oldest element of a [`RingBuffer`](../RingBuffer.md) and returns a copy of it. `head` moves to the next element.
  ///
  /// ## Return value
  ///
  /// A copy of the element that was oldest.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the buffer is not empty.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(1);
  /// q.push_back(2);
  /// OAT_ASSERT(q.pop_front() == 1);
  /// OAT_ASSERT(q.len == 1 && q.front() == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`push_back`](push_back.md) | Adds an element at the back. |
  /// | [`pop_back`](pop_back.md) | Removes the newest element. |
  /// | [`front`](front.md) | Reads the oldest element without removing it. |
  T pop_front() {
    OAT_ASSERT(len > 0);
    T* p = data + head;
    head = wrap(head + 1);
    --len;
    return *p;
  }

  /// @page RingBuffer/pop_back
  /// Removes the newest element of a [`RingBuffer`](../RingBuffer.md) and returns a copy of it. Used with [`push_back`](push_back.md), `pop_back` makes the buffer a stack.
  ///
  /// ## Return value
  ///
  /// A copy of the element that was newest.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the buffer is not empty.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> undo = RingBuffer<u32>::create(8, h);
  /// OAT_DEFER(undo.free(h));
  ///
  /// undo.push_back(1);
  /// undo.push_back(2);
  /// OAT_ASSERT(undo.pop_back() == 2);
  /// OAT_ASSERT(undo.back() == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`pop_front`](pop_front.md) | Removes the oldest element. |
  /// | [`back`](back.md) | Reads the newest element without removing it. |
  T pop_back() {
    OAT_ASSERT(len > 0);
    --len;
    return data[wrap(head + len)];
  }

  /// @page RingBuffer/front
  /// ```cpp nocheck
  /// T& front();                // (1)
  /// const T& front() const;    // (2)
  /// ```
  ///
  /// Returns the oldest element of a [`RingBuffer`](../RingBuffer.md), the one that [`pop_front`](pop_front.md) would remove next.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` buffer.
  ///
  /// ## Return value
  ///
  /// A reference to the element at `data[head]`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the buffer is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(5);
  /// q.push_back(6);
  /// q.front() = 50;
  /// OAT_ASSERT(q[0] == 50);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`back`](back.md) | Returns the newest element. |
  /// | [`pop_front`](pop_front.md) | Removes the oldest element. |
  T& front() {
    OAT_ASSERT(len > 0);
    return data[head];
  }
  /// @page RingBuffer/back
  /// ```cpp nocheck
  /// T& back();                // (1)
  /// const T& back() const;    // (2)
  /// ```
  ///
  /// Returns the newest element of a [`RingBuffer`](../RingBuffer.md), the one that [`push_back`](push_back.md) stored last.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` buffer.
  ///
  /// ## Return value
  ///
  /// A reference to the newest element.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the buffer is not empty.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(5);
  /// q.push_back(6);
  /// OAT_ASSERT(q.back() == 6);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`front`](front.md) | Returns the oldest element. |
  /// | [`pop_back`](pop_back.md) | Removes the newest element. |
  T& back() {
    OAT_ASSERT(len > 0);
    return data[wrap(head + len - 1)];
  }
  const T& front() const {
    OAT_ASSERT(len > 0);
    return data[head];
  }
  const T& back() const {
    OAT_ASSERT(len > 0);
    return data[wrap(head + len - 1)];
  }

  /// @page RingBuffer/operator_at  RingBuffer::operator[]
  /// ```cpp nocheck
  /// T& operator[](u32 i);                // (1)
  /// const T& operator[](u32 i) const;    // (2)
  /// ```
  ///
  /// Returns element `i` of a [`RingBuffer`](../RingBuffer.md), counted from the oldest element, which is element 0. Element `len - 1` is the newest.
  ///
  /// 1. Returns a reference through which the element can be changed.
  /// 2. Returns a read-only reference, for a `const` buffer.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The position, counted from the oldest element. |
  ///
  /// ## Return value
  ///
  /// A reference to element `i`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < len`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(3, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// for (u32 i = 1; i <= 4; ++i) q.push_back_overwrite(i * 10);   // 20 30 40
  /// OAT_ASSERT(q[0] == 20 && q[2] == 40);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`front`](front.md) | Returns element 0. |
  /// | [`back`](back.md) | Returns element `len - 1`. |
  T& operator[](u32 i) {
    OAT_ASSERT(i < len);
    return data[wrap(head + i)];
  }
  const T& operator[](u32 i) const {
    OAT_ASSERT(i < len);
    return data[wrap(head + i)];
  }

  /// @page RingBuffer/clear
  /// Removes every element of a [`RingBuffer`](../RingBuffer.md) by setting `head` and `len` to 0. The block and `cap` are kept.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(1);
  /// q.push_back(2);
  /// q.clear();
  /// OAT_ASSERT(q.is_empty() && q.cap == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the block back as well. |
  /// | [`is_empty`](is_empty.md) | Tests whether `len` is 0. |
  void clear() {
    head = 0;
    len = 0;
  }

  /// @page RingBuffer/Iter
  /// `RingBuffer<T>::Iter` is the iterator that [`begin`](begin.md) and [`end`](end.md) return for a [`RingBuffer`](../RingBuffer.md) that is not `const`. An `Iter` holds a pointer to its buffer and an index counted from the oldest element, so a range-`for` over a buffer visits the elements from oldest to newest.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `RingBuffer* ring` | The buffer. |
  /// | `u32 i` | The index, where 0 is the oldest element. |
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`operator*`](Iter/operator_deref.md) | Returns element `i` of the buffer. |
  /// | [`operator++`](Iter/operator_inc.md) | Moves to the next newer element. |
  /// | [`operator!=`](Iter/operators.md) | Tests whether two iterators have different indices. |
  ///
  /// ## Notes
  ///
  /// An `Iter` stores an index, not a position in `data`, so an iterator stays at the same place in the order after [`push_back`](push_back.md). After [`pop_front`](pop_front.md), the same index names the next newer element.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(1);
  /// q.push_back(2);
  ///
  /// RingBuffer<u32>::Iter it = q.begin();
  /// ++it;
  /// OAT_ASSERT(it.i == 1 && *it == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ConstIter`](ConstIter.md) | The iterator for a `const` buffer. |
  /// | [`operator[]`](operator_at.md) | Returns element `i`, as `operator*` does. |
  struct Iter {
    RingBuffer* ring;
    u32 i;
    /// @page RingBuffer/Iter/operator_deref  RingBuffer::Iter::operator*
    /// Returns element `i` of the buffer that an [`Iter`](../Iter.md) points to, counted from the oldest element. `*it` is `(*it.ring)[it.i]`.
    ///
    /// ## Return value
    ///
    /// A reference to the element, through which the element can be changed.
    ///
    /// ## Preconditions
    ///
    /// Asserts that `i < ring->len`, through [`RingBuffer::operator[]`](../operator_at.md).
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(2, h);
    /// OAT_DEFER(q.free(h));
    /// q.push_back(5);
    ///
    /// RingBuffer<u32>::Iter it = q.begin();
    /// *it = 50;
    /// OAT_ASSERT(q.front() == 50);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`ConstIter::operator*`](../ConstIter/operator_deref.md) | Returns a read-only reference. |
    /// | [`RingBuffer::operator[]`](../operator_at.md) | Returns element `i` by index. |
    T& operator*() const { return (*ring)[i]; }
    /// @page RingBuffer/Iter/operator_inc  RingBuffer::Iter::operator++
    /// Moves an [`Iter`](../Iter.md) to the next newer element by adding 1 to `i`.
    ///
    /// ## Return value
    ///
    /// A reference to the iterator.
    ///
    /// ## Notes
    ///
    /// `operator++` does not check `i` against `len`. Only the prefix form, `++it`, is declared.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
    /// OAT_DEFER(q.free(h));
    /// q.push_back(1);
    /// q.push_back(2);
    ///
    /// RingBuffer<u32>::Iter it = q.begin();
    /// OAT_ASSERT(*++it == 2);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`Iter::operator!=`](operators.md) | Tests whether the end has been reached. |
    Iter& operator++() {
      ++i;
      return *this;
    }
    /// @page RingBuffer/Iter/operators  RingBuffer::Iter::operator!=
    /// Tests whether two [`Iter`](../Iter.md) values have different indices. The buffers that they point to are not compared.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with. |
    ///
    /// ## Return value
    ///
    /// `true` if `i != o.i`.
    ///
    /// ## Notes
    ///
    /// `Iter` declares no `operator==`. Comparing iterators of two different buffers gives a result about the indices only.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
    /// OAT_DEFER(q.free(h));
    /// OAT_ASSERT(!(q.begin() != q.end()));   // empty
    ///
    /// q.push_back(1);
    /// OAT_ASSERT(q.begin() != q.end());
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`end`](../end.md) | Returns the iterator to compare with. |
    bool operator!=(const Iter& o) const { return i != o.i; }
  };
  /// @page RingBuffer/ConstIter
  /// `RingBuffer<T>::ConstIter` is the iterator that [`begin`](begin.md) and [`end`](end.md) return for a `const` [`RingBuffer`](../RingBuffer.md). It has the members of [`Iter`](Iter.md), with a `const` buffer and a `const T&` element.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `const RingBuffer* ring` | The buffer. |
  /// | `u32 i` | The index, where 0 is the oldest element. |
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`operator*`](ConstIter/operator_deref.md) | Returns element `i` of the buffer, read-only. |
  /// | [`operator++`](ConstIter/operator_inc.md) | Moves to the next newer element. |
  /// | [`operator!=`](ConstIter/operators.md) | Tests whether two iterators have different indices. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  /// q.push_back(3);
  /// q.push_back(4);
  ///
  /// const RingBuffer<u32>& view = q;
  /// u32 sum = 0;
  /// for (RingBuffer<u32>::ConstIter it = view.begin(); it != view.end(); ++it) sum += *it;
  /// OAT_ASSERT(sum == 7);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Iter`](Iter.md) | The iterator for a buffer that can be changed. |
  struct ConstIter {
    const RingBuffer* ring;
    u32 i;
    /// @page RingBuffer/ConstIter/operator_deref  RingBuffer::ConstIter::operator*
    /// Returns element `i` of the `const` buffer that a [`ConstIter`](../ConstIter.md) points to, counted from the oldest element. `*it` is `(*it.ring)[it.i]`.
    ///
    /// ## Return value
    ///
    /// A read-only reference to the element.
    ///
    /// ## Preconditions
    ///
    /// Asserts that `i < ring->len`, through [`RingBuffer::operator[]`](../operator_at.md).
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(2, h);
    /// OAT_DEFER(q.free(h));
    /// q.push_back(5);
    ///
    /// const RingBuffer<u32>& view = q;
    /// OAT_ASSERT(*view.begin() == 5);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`Iter::operator*`](../Iter/operator_deref.md) | Returns a reference that can change the element. |
    const T& operator*() const { return (*ring)[i]; }
    /// @page RingBuffer/ConstIter/operator_inc  RingBuffer::ConstIter::operator++
    /// Moves a [`ConstIter`](../ConstIter.md) to the next newer element by adding 1 to `i`.
    ///
    /// ## Return value
    ///
    /// A reference to the iterator.
    ///
    /// ## Notes
    ///
    /// `operator++` does not check `i` against `len`. Only the prefix form, `++it`, is declared.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
    /// OAT_DEFER(q.free(h));
    /// q.push_back(1);
    /// q.push_back(2);
    ///
    /// const RingBuffer<u32>& view = q;
    /// RingBuffer<u32>::ConstIter it = view.begin();
    /// ++it;
    /// OAT_ASSERT(it.i == 1 && *it == 2);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`ConstIter::operator!=`](operators.md) | Tests whether the end has been reached. |
    ConstIter& operator++() {
      ++i;
      return *this;
    }
    /// @page RingBuffer/ConstIter/operators  RingBuffer::ConstIter::operator!=
    /// Tests whether two [`ConstIter`](../ConstIter.md) values have different indices. The buffers that they point to are not compared.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with. |
    ///
    /// ## Return value
    ///
    /// `true` if `i != o.i`.
    ///
    /// ## Notes
    ///
    /// `ConstIter` declares no `operator==`.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
    /// OAT_DEFER(q.free(h));
    /// q.push_back(1);
    ///
    /// const RingBuffer<u32>& view = q;
    /// OAT_ASSERT(view.begin() != view.end());
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`end`](../end.md) | Returns the iterator to compare with. |
    bool operator!=(const ConstIter& o) const { return i != o.i; }
  };
  /// @page RingBuffer/begin
  /// ```cpp nocheck
  /// Iter begin();                 // (1)
  /// ConstIter begin() const;      // (2)
  /// ```
  ///
  /// Returns an iterator at the oldest element of a [`RingBuffer`](../RingBuffer.md). With [`end`](end.md), `begin` lets a range-`for` visit the elements from oldest to newest.
  ///
  /// 1. Returns an [`Iter`](Iter.md), through which the elements can be changed.
  /// 2. Returns a [`ConstIter`](ConstIter.md), for a `const` buffer.
  ///
  /// ## Return value
  ///
  /// An iterator whose `ring` is this buffer and whose `i` is 0.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(1);
  /// q.push_back(2);
  /// for (u32& v : q) v += 100;
  /// OAT_ASSERT(*q.begin() == 101);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end`](end.md) | Returns an iterator one past the newest element. |
  /// | [`Iter`](Iter.md) | The type that `begin` returns. |
  Iter begin() { return Iter{this, 0}; }
  /// @page RingBuffer/end
  /// ```cpp nocheck
  /// Iter end();                   // (1)
  /// ConstIter end() const;        // (2)
  /// ```
  ///
  /// Returns an iterator one past the newest element of a [`RingBuffer`](../RingBuffer.md). With [`begin`](begin.md), `end` lets a range-`for` visit the elements from oldest to newest.
  ///
  /// 1. Returns an [`Iter`](Iter.md).
  /// 2. Returns a [`ConstIter`](ConstIter.md), for a `const` buffer.
  ///
  /// ## Return value
  ///
  /// An iterator whose `ring` is this buffer and whose `i` is `len`. The iterator must not be dereferenced.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// RingBuffer<u32> q = RingBuffer<u32>::create(4, h);
  /// OAT_DEFER(q.free(h));
  ///
  /// q.push_back(7);
  /// q.push_back(8);
  ///
  /// u32 n = 0;
  /// for (auto it = q.begin(); it != q.end(); ++it) ++n;
  /// OAT_ASSERT(n == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`](begin.md) | Returns an iterator at the oldest element. |
  /// | [`Iter::operator!=`](Iter/operators.md) | Compares two iterators. |
  Iter end() { return Iter{this, len}; }
  ConstIter begin() const { return ConstIter{this, 0}; }
  ConstIter end() const { return ConstIter{this, len}; }

 private:
  // head < cap and the offset is at most cap, so one subtraction is enough;
  // the sum is done in 64 bits so it cannot wrap.
  u32 wrap(u64 i) const { return static_cast<u32>(i >= cap ? i - cap : i); }
};

// ---------------------------------------------------------------------------
// Bit sets
// ---------------------------------------------------------------------------

namespace detail {
u32 bits_count(const u64* words, u32 bit_count);
// Index of the first set bit at or after `from`, or U32_MAX.
u32 bits_find_set(const u64* words, u32 bit_count, u32 from);
} // namespace detail

/// @page BitSet
/// A `BitSet` holds a run of bits, numbered from 0, in 64-bit words from an allocator. [`resize`](BitSet/resize.md) sets the number of bits and grows the block, and [`free`](BitSet/free.md) gives the block back. A new `BitSet` has no bits and owns no block.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64* words` | The words. Bit `i` is bit `i % 64` of word `i / 64`. It starts as `nullptr`. |
/// | `u32 bit_count` | The number of bits. It starts at 0. |
/// | `u32 word_cap` | The number of words in the block. It starts at 0. |
///
/// ## Member functions
///
/// ### Size
///
/// | Name | Description |
/// | --- | --- |
/// | [`resize`](BitSet/resize.md) | Sets the number of bits, growing the block if needed. |
/// | [`free`](BitSet/free.md) | Gives the block back to the allocator. |
/// | [`len`](BitSet/len.md) | Returns the number of bits. |
///
/// ### Bits
///
/// | Name | Description |
/// | --- | --- |
/// | [`test`](BitSet/test.md) | Tests whether a bit is 1. |
/// | [`set`](BitSet/set.md) | Sets a bit to 1. |
/// | [`unset`](BitSet/unset.md) | Sets a bit to 0. |
/// | [`assign`](BitSet/assign.md) | Sets a bit to 1 or 0. |
/// | [`toggle`](BitSet/toggle.md) | Flips a bit. |
/// | [`set_all`](BitSet/set_all.md) | Sets every bit to 1. |
/// | [`clear_all`](BitSet/clear_all.md) | Sets every bit to 0. |
/// | [`count`](BitSet/count.md) | Returns the number of bits that are 1. |
/// | [`find_set`](BitSet/find_set.md) | Returns the first bit at or after a position that is 1. |
///
/// ## Notes
///
/// Growth moves the words, so a pointer into `words` is no longer valid after `resize`. Making a `BitSet` shorter keeps the block. Nothing frees the block except `free`. Copying a `BitSet` copies its three members, so both copies then point to the same block, and only one of them may be freed.
///
/// `count` and `find_set` look only at the first `bit_count` bits.
///
/// ## Example
///
/// ```cpp
/// BitSet alive;
/// OAT_DEFER(alive.free(h));
/// alive.resize(200, h);
///
/// alive.set(3);
/// alive.set(150);
/// OAT_ASSERT(alive.count() == 2);
/// for (u32 i = alive.find_set(); i != U32_MAX; i = alive.find_set(i + 1)) {
///   print("%u ", i);                // 3 150
/// }
/// print("\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`FixedBitSet`](FixedBitSet.md) | `N` bits stored inside the struct. |
/// | [`Allocator`](../memory/Allocator.md) | Where the block comes from. |
struct BitSet {
  u64* words = nullptr;
  u32 bit_count = 0;
  u32 word_cap = 0;

  /// @page BitSet/resize
  /// Sets the number of bits of a [`BitSet`](../BitSet.md) to `bits`. Bits below both the old and the new count keep their values, and new bits are 0.
  ///
  /// When the block has fewer words than `bits` needs, `resize` grows the block through `a` to twice its words, at least 8 words and at least the number needed. The words may move, and the new words are set to 0. Making the set shorter keeps the block and sets the bits past the new end to 0, so that growing again shows zeros.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bits` | The new number of bits. |
  /// | `a` | The allocator that gives the block. A `BitSet` must use the same allocator every time. |
  ///
  /// ## Notes
  ///
  /// Running out of memory stops the program. A pointer into `words` is no longer valid after `resize`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  ///
  /// flags.resize(10, h);
  /// flags.set(9);
  /// flags.resize(5, h);               // bit 9 is gone
  /// flags.resize(10, h);
  /// OAT_ASSERT(flags.len() == 10 && !flags.test(9));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the block back. |
  /// | [`len`](len.md) | Returns the number of bits. |
  void resize(u32 bits, Allocator& a);
  /// @page BitSet/free
  /// Gives the block of a [`BitSet`](../BitSet.md) back to `a` and sets every member to zero, so the set has no bits.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that [`resize`](resize.md) used. |
  ///
  /// ## Notes
  ///
  /// Calling `free` on a set that owns no block does nothing to the allocator, so a set can be freed twice.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// flags.resize(64, h);
  /// flags.set(1);
  ///
  /// flags.free(h);
  /// OAT_ASSERT(flags.words == nullptr && flags.len() == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize`](resize.md) | Allocates the block. |
  /// | [`clear_all`](clear_all.md) | Sets every bit to 0 and keeps the block. |
  void free(Allocator& a);

  /// @page BitSet/len
  /// Returns the number of bits in a [`BitSet`](../BitSet.md), which is `bit_count`.
  ///
  /// ## Return value
  ///
  /// `bit_count`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// OAT_ASSERT(flags.len() == 0);
  ///
  /// flags.resize(70, h);
  /// OAT_ASSERT(flags.len() == 70);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`resize`](resize.md) | Sets the number of bits. |
  /// | [`count`](count.md) | Returns the number of bits that are 1. |
  u32 len() const { return bit_count; }

  /// @page BitSet/test
  /// Tests whether bit `i` of a [`BitSet`](../BitSet.md) is 1.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Return value
  ///
  /// `true` if bit `i` is 1.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < bit_count`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(16, h);
  ///
  /// flags.set(4);
  /// OAT_ASSERT(flags.test(4));
  /// OAT_ASSERT(!flags.test(5));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`find_set`](find_set.md) | Finds the next bit that is 1. |
  bool test(u32 i) const {
    OAT_ASSERT(i < bit_count);
    return (words[i >> 6] >> (i & 63)) & 1;
  }
  /// @page BitSet/set
  /// Sets bit `i` of a [`BitSet`](../BitSet.md) to 1.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < bit_count`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(16, h);
  ///
  /// flags.set(0);
  /// flags.set(0);                       // no change
  /// OAT_ASSERT(flags.count() == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`unset`](unset.md) | Sets a bit to 0. |
  /// | [`set_all`](set_all.md) | Sets every bit to 1. |
  void set(u32 i) {
    OAT_ASSERT(i < bit_count);
    words[i >> 6] |= u64{1} << (i & 63);
  }
  /// @page BitSet/unset
  /// Sets bit `i` of a [`BitSet`](../BitSet.md) to 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < bit_count`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(16, h);
  ///
  /// flags.set(2);
  /// flags.unset(2);
  /// OAT_ASSERT(!flags.test(2));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`clear_all`](clear_all.md) | Sets every bit to 0. |
  void unset(u32 i) {
    OAT_ASSERT(i < bit_count);
    words[i >> 6] &= ~(u64{1} << (i & 63));
  }
  /// @page BitSet/assign
  /// Sets bit `i` of a [`BitSet`](../BitSet.md) to 1 if `on` is `true`, and to 0 otherwise.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  /// | `on` | The value to give the bit. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < bit_count`. The check is made by `set` or `unset`, which `assign` calls.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(16, h);
  ///
  /// u32 values[] = {3, 8, 6, 1};
  /// for (u32 k = 0; k < 4; ++k) flags.assign(k, values[k] > 4);
  /// OAT_ASSERT(!flags.test(0) && flags.test(1) && flags.test(2) && !flags.test(3));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`unset`](unset.md) | Sets a bit to 0. |
  void assign(u32 i, bool on) { on ? set(i) : unset(i); }
  /// @page BitSet/toggle
  /// Flips bit `i` of a [`BitSet`](../BitSet.md): a 0 becomes 1 and a 1 becomes 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < bit_count`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(16, h);
  ///
  /// flags.toggle(7);
  /// OAT_ASSERT(flags.test(7));
  /// flags.toggle(7);
  /// OAT_ASSERT(!flags.test(7));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`assign`](assign.md) | Sets a bit to a given value. |
  /// | [`test`](test.md) | Tests a bit. |
  void toggle(u32 i) {
    OAT_ASSERT(i < bit_count);
    words[i >> 6] ^= u64{1} << (i & 63);
  }

  /// @page BitSet/set_all
  /// Sets every bit of a [`BitSet`](../BitSet.md) to 1. The bits of the last word past `bit_count` stay 0. On a set with no bits, `set_all` does nothing.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of words.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(70, h);
  ///
  /// flags.set_all();
  /// OAT_ASSERT(flags.count() == 70);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear_all`](clear_all.md) | Sets every bit to 0. |
  /// | [`set`](set.md) | Sets one bit to 1. |
  void set_all();
  /// @page BitSet/clear_all
  /// Sets every bit of a [`BitSet`](../BitSet.md) to 0. The number of bits and the block are kept.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of words.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(100, h);
  /// flags.set(10);
  /// flags.set(90);
  ///
  /// flags.clear_all();
  /// OAT_ASSERT(flags.count() == 0 && flags.len() == 100);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set_all`](set_all.md) | Sets every bit to 1. |
  /// | [`free`](free.md) | Gives the block back. |
  void clear_all();
  /// @page BitSet/count
  /// Returns the number of bits of a [`BitSet`](../BitSet.md) that are 1. Only the first `bit_count` bits are counted.
  ///
  /// ## Return value
  ///
  /// The number of bits that are 1.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of words.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(130, h);
  /// flags.set(0);
  /// flags.set(64);
  /// flags.set(129);
  ///
  /// OAT_ASSERT(flags.count() == 3);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`find_set`](find_set.md) | Finds each bit that is 1. |
  /// | [`len`](len.md) | Returns the number of bits. |
  u32 count() const { return detail::bits_count(words, bit_count); }
  /// @page BitSet/find_set
  /// Returns the number of the first bit of a [`BitSet`](../BitSet.md) at or after `from` that is 1. Calling `find_set` again with one more than the last result visits every bit that is 1, in order.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `from` | The number of the first bit to look at. It may be `len()` or more, which returns `U32_MAX`. |
  ///
  /// ## Return value
  ///
  /// The number of the bit, or `U32_MAX` if no bit at or after `from` is 1.
  ///
  /// ## Complexity
  ///
  /// At worst linear in the number of words from the one that holds bit `from` to the end.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// BitSet flags;
  /// OAT_DEFER(flags.free(h));
  /// flags.resize(300, h);
  /// flags.set(5);
  /// flags.set(260);
  ///
  /// OAT_ASSERT(flags.find_set() == 5);
  /// OAT_ASSERT(flags.find_set(6) == 260);
  /// OAT_ASSERT(flags.find_set(261) == U32_MAX);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`test`](test.md) | Tests one bit. |
  /// | [`count`](count.md) | Returns the number of bits that are 1. |
  u32 find_set(u32 from = 0) const { return detail::bits_find_set(words, bit_count, from); }
};

/// @page FixedBitSet
/// A `FixedBitSet<N>` holds `N` bits, numbered from 0, in 64-bit words inside the struct. It needs no allocator and has no `resize` or `free`. Every bit starts at 0.
///
/// The bit member functions are those of [`BitSet`](BitSet.md), with `N` in place of `bit_count`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `N` | The number of bits, a `u32`. It must be at least 1, which a `static_assert` checks. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 words[(N + 63) / 64]` | The words, all 0 at the start. Bit `i` is bit `i % 64` of word `i / 64`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`len`](FixedBitSet/len.md) | Returns `N`. |
/// | [`test`](FixedBitSet/test.md) | Tests whether a bit is 1. |
/// | [`set`](FixedBitSet/set.md) | Sets a bit to 1. |
/// | [`unset`](FixedBitSet/unset.md) | Sets a bit to 0. |
/// | [`assign`](FixedBitSet/assign.md) | Sets a bit to 1 or 0. |
/// | [`toggle`](FixedBitSet/toggle.md) | Flips a bit. |
/// | [`set_all`](FixedBitSet/set_all.md) | Sets every bit to 1. |
/// | [`clear_all`](FixedBitSet/clear_all.md) | Sets every bit to 0. |
/// | [`count`](FixedBitSet/count.md) | Returns the number of bits that are 1. |
/// | [`find_set`](FixedBitSet/find_set.md) | Returns the first bit at or after a position that is 1. |
///
/// ## Notes
///
/// Copying a `FixedBitSet` copies its words, so the copy has bits of its own.
///
/// ## Example
///
/// ```cpp
/// FixedBitSet<100> seen;
/// seen.set(4);
/// seen.set(70);
///
/// OAT_ASSERT(seen.count() == 2);
/// for (u32 i = seen.find_set(); i != U32_MAX; i = seen.find_set(i + 1)) {
///   print("%u ", i);                // 4 70
/// }
/// print("\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`BitSet`](BitSet.md) | A run of bits whose length is set at run time. |
/// | [`FixedArray`](FixedArray.md) | Up to `N` elements stored inside the struct. |
template <u32 N>
struct FixedBitSet {
  static_assert(N > 0, "a FixedBitSet has at least one bit");
  u64 words[(N + 63) / 64] = {};

  /// @page FixedBitSet/len
  /// Returns the number of bits in a [`FixedBitSet<N>`](../FixedBitSet.md), which is `N`.
  ///
  /// ## Return value
  ///
  /// `N`.
  ///
  /// ## Notes
  ///
  /// `len` is `static` and `constexpr`, so it can be called on the type and used where a constant is needed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using Seats = FixedBitSet<40>;
  /// static_assert(Seats::len() == 40);
  ///
  /// Seats taken;
  /// for (u32 i = 0; i < Seats::len(); i += 2) taken.set(i);
  /// OAT_ASSERT(taken.count() == 20);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`count`](count.md) | Returns the number of bits that are 1. |
  static constexpr u32 len() { return N; }

  /// @page FixedBitSet/test
  /// Tests whether bit `i` of a [`FixedBitSet`](../FixedBitSet.md) is 1.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Return value
  ///
  /// `true` if bit `i` is 1.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < N`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<16> flags;
  ///
  /// flags.set(4);
  /// OAT_ASSERT(flags.test(4));
  /// OAT_ASSERT(!flags.test(5));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`find_set`](find_set.md) | Finds the next bit that is 1. |
  bool test(u32 i) const {
    OAT_ASSERT(i < N);
    return (words[i >> 6] >> (i & 63)) & 1;
  }
  /// @page FixedBitSet/set
  /// Sets bit `i` of a [`FixedBitSet`](../FixedBitSet.md) to 1.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < N`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<16> flags;
  ///
  /// flags.set(0);
  /// flags.set(0);                       // no change
  /// OAT_ASSERT(flags.count() == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`unset`](unset.md) | Sets a bit to 0. |
  /// | [`set_all`](set_all.md) | Sets every bit to 1. |
  void set(u32 i) {
    OAT_ASSERT(i < N);
    words[i >> 6] |= u64{1} << (i & 63);
  }
  /// @page FixedBitSet/unset
  /// Sets bit `i` of a [`FixedBitSet`](../FixedBitSet.md) to 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < N`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<16> flags;
  ///
  /// flags.set(2);
  /// flags.unset(2);
  /// OAT_ASSERT(!flags.test(2));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`clear_all`](clear_all.md) | Sets every bit to 0. |
  void unset(u32 i) {
    OAT_ASSERT(i < N);
    words[i >> 6] &= ~(u64{1} << (i & 63));
  }
  /// @page FixedBitSet/assign
  /// Sets bit `i` of a [`FixedBitSet`](../FixedBitSet.md) to 1 if `on` is `true`, and to 0 otherwise.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  /// | `on` | The value to give the bit. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < N`. The check is made by `set` or `unset`, which `assign` calls.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<16> flags;
  ///
  /// u32 values[] = {3, 8, 6, 1};
  /// for (u32 k = 0; k < 4; ++k) flags.assign(k, values[k] > 4);
  /// OAT_ASSERT(!flags.test(0) && flags.test(1) && flags.test(2) && !flags.test(3));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set`](set.md) | Sets a bit to 1. |
  /// | [`unset`](unset.md) | Sets a bit to 0. |
  void assign(u32 i, bool on) { on ? set(i) : unset(i); }
  /// @page FixedBitSet/toggle
  /// Flips bit `i` of a [`FixedBitSet`](../FixedBitSet.md): a 0 becomes 1 and a 1 becomes 0.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `i` | The number of the bit, counted from 0. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `i < N`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<16> flags;
  ///
  /// flags.toggle(7);
  /// OAT_ASSERT(flags.test(7));
  /// flags.toggle(7);
  /// OAT_ASSERT(!flags.test(7));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`assign`](assign.md) | Sets a bit to a given value. |
  /// | [`test`](test.md) | Tests a bit. |
  void toggle(u32 i) {
    OAT_ASSERT(i < N);
    words[i >> 6] ^= u64{1} << (i & 63);
  }

  /// @page FixedBitSet/set_all
  /// Sets every bit of a [`FixedBitSet<N>`](../FixedBitSet.md) to 1. `set_all` sets the bits one at a time, so the bits of the last word past `N` stay as they were.
  ///
  /// ## Complexity
  ///
  /// Linear in `N`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<70> flags;
  /// flags.set_all();
  /// OAT_ASSERT(flags.count() == 70 && flags.test(69));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear_all`](clear_all.md) | Sets every bit to 0. |
  /// | [`set`](set.md) | Sets one bit to 1. |
  void set_all() {
    for (u32 i = 0; i < N; ++i) set(i);
  }
  /// @page FixedBitSet/clear_all
  /// Sets every bit of a [`FixedBitSet`](../FixedBitSet.md) to 0, including the unused bits of the last word.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of words.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<70> flags;
  /// flags.set(1);
  /// flags.set(69);
  ///
  /// flags.clear_all();
  /// OAT_ASSERT(flags.count() == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`set_all`](set_all.md) | Sets every bit to 1. |
  /// | [`unset`](unset.md) | Sets one bit to 0. |
  void clear_all() { std::memset(words, 0, sizeof(words)); }
  /// @page FixedBitSet/count
  /// Returns the number of bits of a [`FixedBitSet<N>`](../FixedBitSet.md) that are 1. Only the first `N` bits are counted.
  ///
  /// ## Return value
  ///
  /// The number of bits that are 1.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of words.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<128> flags;
  /// for (u32 i = 0; i < 128; i += 3) flags.set(i);
  /// OAT_ASSERT(flags.count() == 43);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`find_set`](find_set.md) | Finds each bit that is 1. |
  /// | [`len`](len.md) | Returns `N`. |
  u32 count() const { return detail::bits_count(words, N); }
  /// @page FixedBitSet/find_set
  /// Returns the number of the first bit of a [`FixedBitSet<N>`](../FixedBitSet.md) at or after `from` that is 1. Calling `find_set` again with one more than the last result visits every bit that is 1, in order.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `from` | The number of the first bit to look at. It may be `N` or more, which returns `U32_MAX`. |
  ///
  /// ## Return value
  ///
  /// The number of the bit, or `U32_MAX` if no bit at or after `from` is 1.
  ///
  /// ## Complexity
  ///
  /// At worst linear in the number of words from the one that holds bit `from` to the end.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// FixedBitSet<200> flags;
  /// flags.set(12);
  /// flags.set(199);
  ///
  /// OAT_ASSERT(flags.find_set() == 12);
  /// OAT_ASSERT(flags.find_set(13) == 199);
  /// OAT_ASSERT(flags.find_set(200) == U32_MAX);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`test`](test.md) | Tests one bit. |
  /// | [`count`](count.md) | Returns the number of bits that are 1. |
  u32 find_set(u32 from = 0) const { return detail::bits_find_set(words, N, from); }
};

} // namespace oat
