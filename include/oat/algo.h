// oat/algo.h - hashing, sorting, binary search, random numbers.
#pragma once

/// @header
/// The hash functions, the sorts, the binary searches and the random number generator `Rng`.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/algo.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/algo.h`](../../include/oat/algo.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Sorting and searching](../guide/3-core/09-sorting-and-searching.md), [Hashing and random numbers](../guide/3-core/10-hashing-and-random.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Rng`](algo/Rng.md) | A random number generator that repeats its sequence from a seed. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`hash_bytes`](algo/hash_bytes.md) | Hashes a run of bytes with wyhash. |
/// | [`hash_u64`](algo/hash_u64.md) | Mixes the bits of one 64-bit value. |
/// | [`hash_combine`](algo/hash_combine.md) | Folds one more value into a hash. |
/// | [`sort`](algo/sort.md) | Sorts a span without keeping the order of equal elements. |
/// | [`sort_stable`](algo/sort_stable.md) | Sorts a span and keeps the order of equal elements. |
/// | [`radix_sort`](algo/radix_sort.md) | Sorts `u32` or `u64` keys and can report where each key came from. |
/// | [`lower_bound`](algo/lower_bound.md) | Finds the first element of a sorted span that does not order before a key. |
/// | [`upper_bound`](algo/upper_bound.md) | Finds the first element of a sorted span that orders after a key. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/memory.h`](memory.md) | `Allocator`, which `sort_stable` and `radix_sort` borrow memory from. |
/// | [`oat/map.h`](map.md) | `Map`, which hashes its keys with these functions. |
/// | [`oat/os/random.h`](os/random.md) | `os::OsRng`, for random numbers that nobody can predict. |

#include "array.h"
#include "base.h"
#include "memory.h"

namespace oat {

// ---------------------------------------------------------------------------
// Hashing
// ---------------------------------------------------------------------------

/// @page hash_bytes
/// Hashes the `size` bytes at `data` with wyhash, using its default secret and a seed of 0. The algorithm is the reference wyhash without changes.
///
/// oat supports little-endian machines only, so `hash_bytes` gives the same value for the same bytes on every machine that oat runs on.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `data` | The first byte to hash. It may be `nullptr` when `size` is 0. |
/// | `size` | The number of bytes to hash. |
///
/// ## Return value
///
/// The 64-bit hash of the bytes.
///
/// ## Complexity
///
/// Linear in `size`.
///
/// ## Example
///
/// ```cpp
/// Str word = "apple";
/// u64 a = hash_bytes(word.data(), word.size());
/// u64 b = hash_bytes("apple", 5);
/// OAT_ASSERT(a == b);
/// OAT_ASSERT(a != hash_bytes("apples", 6));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`hash_u64`](hash_u64.md) | Hashes one 64-bit value without reading memory. |
/// | [`hash_combine`](hash_combine.md) | Folds the hash of one more field into a hash. |
u64 hash_bytes(const void* data, usize size);

/// @page hash_u64
/// Mixes the bits of `x` so that every bit of the input affects every bit of the result. The mix is the final step of splitmix64, with David Stafford's "Mix13" constants.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `x` | The value to mix. |
///
/// ## Return value
///
/// The mixed value. Two different inputs always give two different results, because every step of the mix can be undone.
///
/// ## Complexity
///
/// Constant.
///
/// ## Notes
///
/// `hash_u64` is `constexpr`, so it can compute a hash at compile time. It maps 0 to 0.
///
/// ## Example
///
/// ```cpp
/// static_assert(hash_u64(0) == 0);
///
/// u64 a = hash_u64(1);
/// u64 b = hash_u64(2);
/// OAT_ASSERT(a != b);
/// print("%x\n", a);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`hash_combine`](hash_combine.md) | Folds one more value into a hash with `hash_u64`. |
/// | [`hash_bytes`](hash_bytes.md) | Hashes a run of bytes. |
/// | [`Rng::seeded`](Rng/seeded.md) | Builds the state of a generator with `hash_u64`. |
constexpr u64 hash_u64(u64 x) {
  x ^= x >> 30;
  x *= 0xbf58476d1ce4e5b9ull;
  x ^= x >> 27;
  x *= 0x94d049bb133111ebull;
  x ^= x >> 31;
  return x;
}

/// @page hash_combine
/// Mixes `value` into the hash `seed` and returns the new hash. To hash a key of several fields, start from the hash of the first field and call `hash_combine` once for each further field.
///
/// The result is `hash_u64(seed ^ (value + 0x9e3779b97f4a7c15 + (seed << 6) + (seed >> 2)))`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `seed` | The hash so far. |
/// | `value` | The next value to fold in, often the hash of the next field. |
///
/// ## Return value
///
/// The new hash.
///
/// ## Complexity
///
/// Constant.
///
/// ## Example
///
/// ```cpp decl
/// struct Cell { i32 x; i32 y; u32 layer; };
///
/// u64 hash_cell(const Cell& c) {
///   u64 h = hash_u64(static_cast<u32>(c.x));
///   h = hash_combine(h, static_cast<u32>(c.y));
///   h = hash_combine(h, c.layer);
///   return h;
/// }
/// ```
///
/// ```cpp
/// Cell a{3, 4, 0};
/// Cell b{4, 3, 0};
/// OAT_ASSERT(hash_cell(a) == hash_cell(Cell{3, 4, 0}));
/// print("%x %x\n", hash_cell(a), hash_cell(b));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`hash_u64`](hash_u64.md) | The mix that `hash_combine` ends with. |
/// | [`hash_bytes`](hash_bytes.md) | Hashes a field that is a run of bytes, such as a string. |
constexpr u64 hash_combine(u64 seed, u64 value) {
  return hash_u64(seed ^ (value + 0x9e3779b97f4a7c15ull + (seed << 6) + (seed >> 2)));
}

// ---------------------------------------------------------------------------
// Sorting
// ---------------------------------------------------------------------------

namespace detail {

template <class T, class Less>
void insertion_sort(T* a, usize n, Less& less) {
  for (usize i = 1; i < n; ++i) {
    T v = a[i];
    usize j = i;
    while (j > 0 && less(v, a[j - 1])) {
      a[j] = a[j - 1];
      --j;
    }
    a[j] = v;
  }
}

template <class T, class Less>
void sift_down(T* a, usize root, usize n, Less& less) {
  T v = a[root];
  for (;;) {
    usize child = 2 * root + 1;
    if (child >= n) break;
    if (child + 1 < n && less(a[child], a[child + 1])) ++child;
    if (!less(v, a[child])) break;
    a[root] = a[child];
    root = child;
  }
  a[root] = v;
}

template <class T, class Less>
void heap_sort(T* a, usize n, Less& less) {
  for (usize i = n / 2; i-- > 0;) sift_down(a, i, n, less);
  for (usize end = n; end-- > 1;) {
    oat::swap(a[0], a[end]);
    sift_down(a, 0, end, less);
  }
}

// Quicksort with a median-of-three pivot, insertion sort for small ranges,
// and a heapsort fallback when the recursion gets too deep.
template <class T, class Less>
void intro_sort(T* a, usize n, u32 depth, Less& less) {
  while (n > 24) {
    if (depth == 0) {
      heap_sort(a, n, less);
      return;
    }
    --depth;

    usize mid = n / 2;
    if (less(a[mid], a[0])) oat::swap(a[mid], a[0]);
    if (less(a[n - 1], a[0])) oat::swap(a[n - 1], a[0]);
    if (less(a[n - 1], a[mid])) oat::swap(a[n - 1], a[mid]);
    T pivot = a[mid];

    isize i = 0;
    isize j = static_cast<isize>(n) - 1;
    while (i <= j) {
      while (less(a[i], pivot)) ++i;
      while (less(pivot, a[j])) --j;
      if (i <= j) {
        oat::swap(a[i], a[j]);
        ++i;
        --j;
      }
    }

    // Recurse into the smaller side, loop on the larger.
    usize left_n = static_cast<usize>(j + 1);
    usize right_n = n - static_cast<usize>(i);
    if (left_n < right_n) {
      intro_sort(a, left_n, depth, less);
      a += i;
      n = right_n;
    } else {
      intro_sort(a + i, right_n, depth, less);
      n = left_n;
    }
  }
  insertion_sort(a, n, less);
}

} // namespace detail

/// @page sort
/// Sorts `items` in place so that no element orders before the element ahead of it. The sort is not stable: two elements for which `less` returns `false` both ways may end up in either order.
///
/// `sort` is an introsort. It runs a quicksort with a median-of-three pivot, switches to insertion sort for ranges of 24 elements or fewer, and switches to heapsort when the recursion gets deeper than twice the bit width of the length. It allocates nothing.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It must be copyable and swappable. |
/// | `Less` | The type of the comparison. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `items` | The elements to sort. |
/// | `less` | A callable that takes two elements `a` and `b` and returns `true` when `a` must come before `b`. It is taken by value. |
///
/// ## Return value
///
/// None.
///
/// ## Notes
///
/// A span of fewer than two elements is left as it is, and `less` is not called.
///
/// ## Example
///
/// ```cpp
/// i32 values[] = {5, -2, 9, 0, 3};
/// sort(Span<i32>(values), [](i32 a, i32 b) { return a < b; });
/// OAT_ASSERT(values[0] == -2 && values[4] == 9);
///
/// sort(Span<i32>(values), [](i32 a, i32 b) { return a > b; });
/// print("%d %d %d %d %d\n", values[0], values[1], values[2], values[3], values[4]);   // 9 5 3 0 -2
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`sort_stable`](sort_stable.md) | Keeps the order of equal elements, and borrows memory to do it. |
/// | [`radix_sort`](radix_sort.md) | Sorts `u32` and `u64` keys without a comparison. |
/// | [`lower_bound`](lower_bound.md) | Searches a span that `sort` has sorted. |
template <class T, class Less>
void sort(Span<T> items, Less less) {
  usize n = items.size();
  if (n < 2) return;
  u32 depth = 2 * static_cast<u32>(std::bit_width(n));
  detail::intro_sort(items.data(), n, depth, less);
}

/// @page sort_stable
/// Sorts `items` in place and keeps elements that compare equal in the order in which they were given.
///
/// `sort_stable` is a merge sort. It first sorts runs of 16 elements with insertion sort, then merges pairs of runs back and forth between `items` and a buffer from `scratch` until one run is left. The buffer is freed before the call returns.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It must meet the rules for a container element that [`OAT_ELEMENT_CHECKS`](../array/OAT_ELEMENT_CHECKS.md) tests: movable with `memcpy` and trivially destructible. The call does not compile for any other `T`. |
/// | `Less` | The type of the comparison. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `items` | The elements to sort. |
/// | `less` | A callable that takes two elements `a` and `b` and returns `true` when `a` must come before `b`. It is taken by value. |
/// | `scratch` | Lends room for `items.size()` elements during the call. A span of 16 elements or fewer takes nothing from it. |
///
/// ## Return value
///
/// None.
///
/// ## Notes
///
/// `sort_stable` moves elements as bytes, which is why `T` must be movable with `memcpy`.
///
/// When two elements of different runs compare equal, the merge takes the one from the earlier run. That rule is what keeps equal elements in order.
///
/// ## Example
///
/// ```cpp
/// struct Score { u32 player; u32 points; };
/// Score scores[] = {{1, 40}, {2, 90}, {3, 40}, {4, 70}};
///
/// // Highest first. Players 1 and 3 have the same points and stay in their order.
/// sort_stable(Span<Score>(scores), [](const Score& a, const Score& b) { return a.points > b.points; }, temp);
///
/// OAT_ASSERT(scores[0].player == 2 && scores[1].player == 4);
/// OAT_ASSERT(scores[2].player == 1 && scores[3].player == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`sort`](sort.md) | Sorts without borrowing memory, and without keeping the order of equal elements. |
/// | [`radix_sort`](radix_sort.md) | A stable sort of `u32` and `u64` keys. |
/// | [`Allocator`](../memory/Allocator.md) | The type of `scratch`. |
template <class T, class Less>
void sort_stable(Span<T> items, Less less, Allocator& scratch) {
  OAT_ELEMENT_CHECKS(T);
  constexpr usize RUN = 16;
  usize n = items.size();
  T* a = items.data();
  for (usize lo = 0; lo < n; lo += RUN)
    detail::insertion_sort(a + lo, n - lo < RUN ? n - lo : RUN, less);
  if (n <= RUN) return;

  T* buf = static_cast<T*>(scratch.alloc(sizeof(T) * n, alignof(T)));
  T* src = a;
  T* dst = buf;
  for (usize width = RUN; width < n; width *= 2) {
    for (usize lo = 0; lo < n; lo += 2 * width) {
      usize mid = lo + width < n ? lo + width : n;
      usize hi = lo + 2 * width < n ? lo + 2 * width : n;
      usize i = lo, j = mid, k = lo;
      while (i < mid && j < hi) {
        // Take from the right run only when it is strictly smaller.
        if (less(src[j], src[i])) ::new (static_cast<void*>(dst + k++)) T(src[j++]);
        else ::new (static_cast<void*>(dst + k++)) T(src[i++]);
      }
      while (i < mid) ::new (static_cast<void*>(dst + k++)) T(src[i++]);
      while (j < hi) ::new (static_cast<void*>(dst + k++)) T(src[j++]);
    }
    T* t = src;
    src = dst;
    dst = t;
  }
  if (src != a) std::memcpy(static_cast<void*>(a), static_cast<const void*>(src), sizeof(T) * n);
  scratch.free(buf, sizeof(T) * n);
}

/// @page radix_sort
/// ```cpp nocheck
/// void radix_sort(Span<u32> keys, Span<u32> order, Allocator& scratch);   // (1)
/// void radix_sort(Span<u64> keys, Span<u32> order, Allocator& scratch);   // (2)
/// ```
///
/// Sorts `keys` from smallest to largest in place, comparing them as unsigned numbers. The sort is stable and takes no comparison.
///
/// 1. Sorts 32-bit keys.
/// 2. Sorts 64-bit keys.
///
/// `radix_sort` sorts one byte at a time, from the lowest byte to the highest. It skips a byte on which every key agrees.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `keys` | The keys to sort. |
/// | `order` | Empty, or a span as long as `keys`. On return `order[i]` is the index that the key now at `keys[i]` had before the sort, so `order` can reorder a parallel array. |
/// | `scratch` | Lends a copy of `keys`, and of `order` if `order` is not empty. Both copies are freed before the call returns, in the reverse order of allocation, so an arena gets the space back. Fewer than two keys take nothing from it. |
///
/// ## Return value
///
/// None.
///
/// ## Preconditions
///
/// Checks that `keys` has no more than `U32_MAX` elements.
///
/// Asserts that `order` is empty or has the length of `keys`.
///
/// ## Complexity
///
/// Linear in `keys.size()`: one counting pass and one moving pass over the keys for each byte of the key type.
///
/// ## Example
///
/// ```cpp
/// u32 keys[] = {7, 3, 9, 3};
/// u32 order[4];
/// radix_sort(Span<u32>(keys), Span<u32>(order), temp);
/// // keys:  3 3 7 9
/// // order: 1 3 0 2
/// OAT_ASSERT(keys[0] == 3 && keys[3] == 9);
/// OAT_ASSERT(order[0] == 1 && order[1] == 3 && order[2] == 0 && order[3] == 2);
///
/// u64 big[] = {1ull << 40, 5, 1ull << 33};
/// radix_sort(Span<u64>(big), Span<u32>(), temp);
/// OAT_ASSERT(big[0] == 5 && big[2] == 1ull << 40);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`sort_stable`](sort_stable.md) | A stable sort of any element type with a comparison. |
/// | [`sort`](sort.md) | Sorts any element type without borrowing memory. |
/// | [`Allocator`](../memory/Allocator.md) | The type of `scratch`. |
void radix_sort(Span<u32> keys, Span<u32> order, Allocator& scratch);
void radix_sort(Span<u64> keys, Span<u32> order, Allocator& scratch);

// ---------------------------------------------------------------------------
// Binary search over a sorted span. T may be const.
// ---------------------------------------------------------------------------

/// @page lower_bound
/// Finds the first element of `items` that does not order before `key`, which is the first element for which `less(element, key)` is `false`. The search is a binary search, so `items` must already be sorted by the same `less`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It may be `const`. |
/// | `K` | The type of the key. It may differ from `T`. |
/// | `Less` | The type of the comparison. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `items` | The span to search, sorted by `less`. The function does not check the order. |
/// | `key` | The value to look for. |
/// | `less` | A callable that takes an element first and the key second, and returns `true` when the element orders before the key. It is taken by value. |
///
/// ## Return value
///
/// An index from 0 to `items.size()`. The value `items.size()` means that every element orders before `key`.
///
/// ## Preconditions
///
/// Checks that `items` has no more than `U32_MAX` elements.
///
/// ## Complexity
///
/// Logarithmic in `items.size()`.
///
/// ## Notes
///
/// `lower_bound` passes the element first and the key second, and [`upper_bound`](upper_bound.md) passes them the other way round. A comparison whose two parameters have different types therefore works with only one of the two functions.
///
/// The elements from `lower_bound` up to `upper_bound` order neither before nor after `key`.
///
/// The result is a `u32`, which is why the function checks the length of `items`.
///
/// ## Example
///
/// ```cpp
/// u32 sorted[] = {3, 3, 7, 9};
/// auto less = [](u32 a, u32 b) { return a < b; };
///
/// u32 at = lower_bound(Span<const u32>(sorted), 7u, less);
/// OAT_ASSERT(at == 2);
///
/// u32 first3 = lower_bound(Span<const u32>(sorted), 3u, less);
/// OAT_ASSERT(first3 == 0);
///
/// u32 past = lower_bound(Span<const u32>(sorted), 10u, less);
/// OAT_ASSERT(past == 4);   // no element is 10 or greater
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`upper_bound`](upper_bound.md) | Finds the first element that orders after the key. |
/// | [`sort`](sort.md) | Sorts the span before the search. |
template <class T, class K, class Less>
u32 lower_bound(Span<T> items, const K& key, Less less) {
  OAT_CHECK(items.size() <= U32_MAX);
  usize lo = 0;
  usize n = items.size();
  while (n > 0) {
    usize half = n / 2;
    if (less(items[lo + half], key)) {
      lo += half + 1;
      n -= half + 1;
    } else {
      n = half;
    }
  }
  return static_cast<u32>(lo);
}

/// @page upper_bound
/// Finds the first element of `items` that orders after `key`, which is the first element for which `less(key, element)` is `true`. The search is a binary search, so `items` must already be sorted by the same `less`.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `T` | The element type. It may be `const`. |
/// | `K` | The type of the key. It may differ from `T`. |
/// | `Less` | The type of the comparison. |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `items` | The span to search, sorted by `less`. The function does not check the order. |
/// | `key` | The value to look for. |
/// | `less` | A callable that takes the key first and an element second, and returns `true` when the key orders before the element. It is taken by value. |
///
/// ## Return value
///
/// An index from 0 to `items.size()`. The value `items.size()` means that no element orders after `key`.
///
/// ## Preconditions
///
/// Checks that `items` has no more than `U32_MAX` elements.
///
/// ## Complexity
///
/// Logarithmic in `items.size()`.
///
/// ## Notes
///
/// `upper_bound` passes the key first and the element second, and [`lower_bound`](lower_bound.md) passes them the other way round. A comparison whose two parameters have different types therefore works with only one of the two functions.
///
/// The number of elements that order neither before nor after `key` is the result of `upper_bound` minus the result of `lower_bound`.
///
/// The result is a `u32`, which is why the function checks the length of `items`.
///
/// ## Example
///
/// ```cpp
/// u32 sorted[] = {3, 3, 7, 9};
/// auto less = [](u32 a, u32 b) { return a < b; };
///
/// u32 end3 = upper_bound(Span<const u32>(sorted), 3u, less);
/// OAT_ASSERT(end3 == 2);
///
/// u32 count3 = end3 - lower_bound(Span<const u32>(sorted), 3u, less);
/// OAT_ASSERT(count3 == 2);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`lower_bound`](lower_bound.md) | Finds the first element that does not order before the key. |
/// | [`sort`](sort.md) | Sorts the span before the search. |
template <class T, class K, class Less>
u32 upper_bound(Span<T> items, const K& key, Less less) {
  OAT_CHECK(items.size() <= U32_MAX);
  usize lo = 0;
  usize n = items.size();
  while (n > 0) {
    usize half = n / 2;
    if (!less(key, items[lo + half])) {
      lo += half + 1;
      n -= half + 1;
    } else {
      n = half;
    }
  }
  return static_cast<u32>(lo);
}

// ---------------------------------------------------------------------------
// Rng: xoshiro256**. Fast and good enough for gameplay; not for cryptography.
// ---------------------------------------------------------------------------

/// @page Rng
/// An `Rng` is a xoshiro256** random number generator. The same seed gives the same sequence of numbers on every run.
///
/// The numbers can be predicted from a few of them, so an `Rng` must not be used for cryptography. An `Rng` allocates nothing, and copying one copies its state, so the copy produces the same numbers as the original from that point on.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 s[4]` | The state of the generator. It has no default value; make an `Rng` with [`seeded`](Rng/seeded.md). |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`seeded`](Rng/seeded.md) | Makes a generator whose state comes from a seed. |
/// | [`next_u64`](Rng/next_u64.md) | Returns the next 64 random bits. |
/// | [`range`](Rng/range.md) | Returns a number in a half-open range, with every value equally likely. |
/// | [`next_f32`](Rng/next_f32.md) | Returns a number from 0 up to but not including 1. |
///
/// ## Example
///
/// ```cpp
/// Rng a = Rng::seeded(42);
/// Rng b = Rng::seeded(42);
/// OAT_ASSERT(a.next_u64() == b.next_u64());
///
/// u32 die = a.range(1, 7);
/// f32 chance = a.next_f32();
/// OAT_ASSERT(die >= 1 && die <= 6);
/// OAT_ASSERT(chance >= 0.0f && chance < 1.0f);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::OsRng`](../os/random.md) | Random numbers from the operating system, which nobody can predict. |
/// | [`hash_u64`](hash_u64.md) | The mix that `seeded` uses to build the state. |
struct Rng {
  u64 s[4];

  /// @page Rng/seeded
  /// Makes an [`Rng`](../Rng.md) whose state is built from `seed` with splitmix64, as the authors of xoshiro recommend. The four state words are [`hash_u64`](../hash_u64.md)`(seed + k * 0x9e3779b97f4a7c15)` for `k` from 1 to 4, with the sums wrapping at 64 bits.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `seed` | Any 64-bit value, 0 included. |
  ///
  /// ## Return value
  ///
  /// The generator. Two generators made from the same seed produce the same sequence.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Rng first = Rng::seeded(7);
  /// Rng again = Rng::seeded(7);
  /// Rng other = Rng::seeded(8);
  ///
  /// u64 x = first.next_u64();
  /// OAT_ASSERT(x == again.next_u64());
  /// print("%x %x\n", x, other.next_u64());   // two different numbers
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_u64`](next_u64.md) | Draws the first numbers from the generator. |
  /// | [`os::OsRng`](../../os/random.md) | Gives a seed that differs on every run. |
  static Rng seeded(u64 seed);

  /// @page Rng/next_u64
  /// Returns the next 64 random bits of the xoshiro256** sequence and advances the state of the [`Rng`](../Rng.md).
  ///
  /// ## Return value
  ///
  /// The next 64 bits of the sequence.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Rng rng = Rng::seeded(1);
  /// u64 a = rng.next_u64();
  /// u64 b = rng.next_u64();
  /// print("%x\n%x\n", a, b);
  ///
  /// Rng copy = rng;
  /// OAT_ASSERT(copy.next_u64() == rng.next_u64());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`range`](range.md) | Turns random bits into a number in a range. |
  /// | [`next_f32`](next_f32.md) | Turns random bits into a number from 0 to 1. |
  u64 next_u64() {
    u64 result = rotl(s[1] * 5, 7) * 9;
    u64 t = s[1] << 17;
    s[2] ^= s[0];
    s[3] ^= s[1];
    s[1] ^= s[2];
    s[0] ^= s[3];
    s[2] ^= t;
    s[3] = rotl(s[3], 45);
    return result;
  }

  /// @page Rng/range
  /// Returns a number from `lo` up to but not including `hi`, with every value equally likely.
  ///
  /// `range` uses Lemire's multiply-and-shift method with rejection. It takes the high 32 bits of [`next_u64`](next_u64.md), and draws again in the rare case that the result would favour some values, so the numbers have no modulo bias.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `lo` | The smallest value that can be returned. |
  /// | `hi` | One more than the largest value that can be returned. |
  ///
  /// ## Return value
  ///
  /// A number `x` with `lo <= x < hi`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `lo < hi`.
  ///
  /// ## Notes
  ///
  /// `range` may call `next_u64` more than once, so the number of draws it takes from the sequence is not fixed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Rng rng = Rng::seeded(2024);
  ///
  /// u32 counts[6] = {};
  /// for (u32 i = 0; i < 600; ++i) ++counts[rng.range(1, 7) - 1];   // a six-sided die
  /// print("%u %u %u %u %u %u\n", counts[0], counts[1], counts[2], counts[3], counts[4], counts[5]);
  ///
  /// u32 coin = rng.range(0, 2);
  /// OAT_ASSERT(coin == 0 || coin == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next_f32`](next_f32.md) | Returns a number from 0 to 1 instead of a whole number. |
  /// | [`next_u64`](next_u64.md) | Returns the raw bits. |
  u32 range(u32 lo, u32 hi);

  /// @page Rng/next_f32
  /// Returns a number from 0 up to but not including 1, with every value equally likely. The number is made from the top 24 bits of [`next_u64`](next_u64.md) divided by 2<sup>24</sup>, so it is a multiple of 2<sup>-24</sup>.
  ///
  /// ## Return value
  ///
  /// An `f32` `x` with `0 <= x < 1`.
  ///
  /// ## Complexity
  ///
  /// Constant.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Rng rng = Rng::seeded(5);
  ///
  /// f32 t = rng.next_f32();
  /// OAT_ASSERT(t >= 0.0f && t < 1.0f);
  ///
  /// f32 angle = rng.next_f32() * 360.0f;   // from 0 up to 360 degrees
  /// print("%f %f\n", t, angle);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`range`](range.md) | Returns a whole number in a range. |
  /// | [`next_u64`](next_u64.md) | Returns the raw bits. |
  f32 next_f32() { return static_cast<f32>(next_u64() >> 40) * (1.0f / 16777216.0f); }

 private:
  static constexpr u64 rotl(u64 x, int k) { return (x << k) | (x >> (64 - k)); }
};

} // namespace oat
