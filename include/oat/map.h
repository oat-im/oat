// oat/map.h - Map and Set: flat open-addressing hash tables.
#pragma once

/// @header
/// `Map` is a hash table from keys to values, and `Set` is a hash table of keys alone. `KeyTraits` decides how a key is hashed and compared.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/map.h>`, or `<oat/oat.h>` for all of core |
/// | Source | [`include/oat/map.h`](../../include/oat/map.h) |
/// | Library | `oat::core` |
/// | Namespace | `oat` |
/// | Guide | [Maps and sets](../guide/3-core/03-maps-and-sets.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`KeyTraits`](map/KeyTraits.md) | Hashes and compares the keys of one type. |
/// | [`MapEntry`](map/MapEntry.md) | One key and its value, as a `Map` stores them. |
/// | [`Map`](map/Map.md) | A hash table from keys to values. |
/// | [`Set`](map/Set.md) | A hash table of keys with no values. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/algo.h`](algo.md) | `hash_u64`, `hash_bytes` and `hash_combine`, for writing a `KeyTraits` specialization. |
/// | [`Allocator`](memory/Allocator.md) | The allocator that every growing call takes. |
/// | [`Array`](array/Array.md) | A growable array, for keys kept in order. |
/// | [`oat/str.h`](str.md) | `StrTable` and `Sym`, for interned keys that outlive the map. |
/// | [`oat/pool.h`](pool.md) | `Pool` and `Handle`. A `Map` from a key to a `Handle` finds pool elements by name. |

#include "algo.h"
#include "array.h"
#include "base.h"
#include "memory.h"

namespace oat {

/// @page KeyTraits
/// ```cpp nocheck
/// template <class K>
/// struct KeyTraits;
///
/// template <>
/// struct KeyTraits<Str>;
/// ```
///
/// `KeyTraits<K>` gives a [`Map`](Map.md) or [`Set`](Set.md) whose key type is `K` its hash function and its equality test. Both are static member functions, and the containers call nothing else on a key. To use a key type that the default does not accept, write a specialization of `KeyTraits` for that type in namespace `oat`, with the same two functions.
///
/// The default treats a key as raw bytes. A key of 8 bytes or fewer is copied into a `u64` and mixed with `hash_u64`, and a larger key is hashed with `hash_bytes`. Two keys are equal when their bytes are equal.
///
/// The specialization for [`Str`](../base/Str.md) hashes and compares the characters that the view refers to, not its pointer.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `K` | The key type. The default accepts only a type with no padding bytes and no floating-point members. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`hash`](KeyTraits/hash.md) | Returns the hash of a key. |
/// | [`eq`](KeyTraits/eq.md) | Tests whether two keys are the same key. |
///
/// ## Notes
///
/// The default `hash` fails to compile if `K` has padding bytes or floating-point members, with a message that says to specialize `oat::KeyTraits`. The bytes of such a type do not decide its value: two equal values can differ byte for byte, or two different values can compare equal. Every lookup and every insert calls `hash`, so the message appears at the first use of the map.
///
/// A specialization must give equal hashes to any two keys that its `eq` finds equal.
///
/// A `const char*` key uses the default, so the map compares the pointers and not the text. Use `Str` for text keys.
///
/// A `Map<Str, V>` stores each `Str`, which is a pointer and a length, and not the characters. The characters must stay alive and unchanged for as long as the key is in the map. Interned strings and strings in an arena that outlives the map meet this rule.
///
/// ## Example
///
/// ```cpp decl
/// struct Tile {
///   u8 layer;   // 3 bytes of padding follow
///   u32 id;
/// };
///
/// namespace oat {
/// template <>
/// struct KeyTraits<Tile> {
///   static u64 hash(const Tile& t) { return hash_combine(hash_u64(t.layer), t.id); }
///   static bool eq(const Tile& a, const Tile& b) { return a.layer == b.layer && a.id == b.id; }
/// };
/// } // namespace oat
/// ```
///
/// ```cpp
/// Map<Tile, Str> names;
/// OAT_DEFER(names.free(h));
///
/// names.insert(Tile{1, 40}, "grass", h);
/// OAT_ASSERT(names.contains(Tile{1, 40}));
/// OAT_ASSERT(!names.contains(Tile{2, 40}));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Map`](Map.md) | The hash table that uses `KeyTraits`. |
/// | [`oat/algo.h`](../algo.md) | `hash_u64`, `hash_bytes` and `hash_combine`, for writing a specialization. |
template <class K>
struct KeyTraits {
  /// @page KeyTraits/hash
  /// ```cpp nocheck
  /// static u64 hash(const K& key);   // (1)
  /// static u64 hash(Str key);        // (2) in KeyTraits<Str>
  /// ```
  ///
  /// Returns the hash of a key.
  ///
  /// 1. The default copies a key of 8 bytes or fewer into a `u64`, with the unused bytes zero, and mixes it with `hash_u64`. A larger key is hashed with `hash_bytes`.
  /// 2. The specialization for [`Str`](../../base/Str.md) hashes the characters with `hash_bytes`, so two views of the same text at different addresses have the same hash.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to hash. |
  ///
  /// ## Return value
  ///
  /// A 64-bit hash. Equal keys give equal hashes.
  ///
  /// ## Notes
  ///
  /// Overload (1) fails to compile if `K` has padding bytes or floating-point members. The message says to specialize `oat::KeyTraits`.
  ///
  /// A `Map` keeps 32 bits of each hash. It combines the high and low halves with exclusive or, and turns a result of 0 into 1, because a stored 0 marks an empty slot.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// char buf[] = "arrow";
  /// Str copy(buf, 5);
  ///
  /// OAT_ASSERT(KeyTraits<Str>::hash(copy) == KeyTraits<Str>::hash("arrow"));
  /// OAT_ASSERT(KeyTraits<u64>::hash(7) == hash_u64(7));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`eq`](eq.md) | Compares two keys with the same hash. |
  /// | [`oat/algo.h`](../../algo.md) | `hash_u64` and `hash_bytes`, which the default calls. |
  static u64 hash(const K& key) {
    static_assert(__has_unique_object_representations(K),
                  "raw-byte hash keys must have no padding and no floats; specialize "
                  "oat::KeyTraits for this key type");
    if (sizeof(K) <= sizeof(u64)) {
      u64 bits = 0;
      std::memcpy(&bits, &key, sizeof(K));
      return hash_u64(bits);
    }
    return hash_bytes(&key, sizeof(K));
  }
  /// @page KeyTraits/eq
  /// ```cpp nocheck
  /// static bool eq(const K& a, const K& b);   // (1)
  /// static bool eq(Str a, Str b);             // (2) in KeyTraits<Str>
  /// ```
  ///
  /// Tests whether two keys are the same key.
  ///
  /// 1. The default compares the bytes of `a` and `b` with `memcmp`.
  /// 2. The specialization for [`Str`](../../base/Str.md) compares the lengths and then the characters. Two empty strings are equal, whatever their pointers are.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a`, `b` | The keys to compare. |
  ///
  /// ## Return value
  ///
  /// `true` if `a` and `b` are the same key.
  ///
  /// ## Notes
  ///
  /// A `Map` calls `eq` only on keys whose stored 32-bit hashes are equal.
  ///
  /// A `const char*` key uses overload (1), which compares the pointers and not the text.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// char buf[] = "arrow";
  /// Str copy(buf, 5);
  /// OAT_ASSERT(KeyTraits<Str>::eq(copy, "arrow"));
  /// OAT_ASSERT(KeyTraits<Str>::eq(Str{}, Str("", 0)));
  ///
  /// const char* p = buf;
  /// const char* q = "arrow";
  /// OAT_ASSERT(!KeyTraits<const char*>::eq(p, q));   // different pointers
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`hash`](hash.md) | Gives equal hashes to keys that `eq` finds equal. |
  static bool eq(const K& a, const K& b) { return std::memcmp(&a, &b, sizeof(K)) == 0; }
};

// string_view keys hash and compare their characters. The map stores the view,
// not the characters: use interned or arena strings that outlive the map.
template <>
struct KeyTraits<Str> {
  static u64 hash(Str key) { return hash_bytes(key.data(), key.size()); }
  static bool eq(Str a, Str b) {
    return a.size() == b.size() && (a.empty() || std::memcmp(a.data(), b.data(), a.size()) == 0);
  }
};

namespace detail {

// One allocation holds `cap` entries followed by `cap` 32-bit hashes.
// A stored hash of 0 marks an empty slot.
struct MapRaw {
  void* entries = nullptr;
  u32* hashes = nullptr;
  u32 len = 0;
  u32 cap = 0; // zero or a power of two
};

void map_grow(MapRaw* m, usize entry_size, usize entry_align, Allocator& a);
void map_reserve(MapRaw* m, u32 count, usize entry_size, usize entry_align, Allocator& a);
void map_remove_slot(MapRaw* m, u32 slot, usize entry_size);
void map_clear(MapRaw* m);
void map_free(MapRaw* m, usize entry_size, Allocator& a);

struct Unit {};

} // namespace detail

/// @page MapEntry
/// A `MapEntry` holds one key and its value. A [`Map`](Map.md) stores its entries in an array of slots, and iterating the map yields a reference to each entry.
///
/// The `value` member is declared `OAT_NO_UNIQUE_ADDRESS`, so it takes no space when `V` is an empty type. A [`Set`](Set.md) stores its keys without values in this way.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `K` | The key type. |
/// | `V` | The value type. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `K key` | The key. Changing it in place breaks lookups, because the entry stays in the slot that the old key's hash picked. |
/// | `V value` | The value stored for `key`. Changing it in place is allowed. |
///
/// ## Example
///
/// ```cpp
/// Map<u32, u32> hp;
/// OAT_DEFER(hp.free(h));
/// hp.insert(3, 100, h);
///
/// for (MapEntry<u32, u32>& e : hp) e.value -= 10;
/// OAT_ASSERT(*hp.find(3) == 90);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Map::Entry`](Map/Entry.md) | The name of this type inside a `Map`. |
/// | [`Map`](Map.md) | The hash table that stores entries. |
template <class K, class V>
struct MapEntry {
  K key;
  OAT_NO_UNIQUE_ADDRESS V value;
};

/// @page Map
/// A `Map<K, V>` holds at most one value for each key and finds the value for a key by its hash. A `Map` with every member zero is an empty map that owns no memory, so `Map<K, V> m;` is ready to use.
///
/// Every call that can allocate takes the [`Allocator`](../memory/Allocator.md) to allocate from. Pass the same allocator to every call on one map, because growing gives the old block back to the allocator that the call takes.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `K` | The key type. It must be accepted by [`KeyTraits<K>`](KeyTraits.md), movable with `memcpy` (see `is_relocatable` in [`oat/base.h`](../base.md)) and trivially destructible. |
/// | `V` | The value type. It must be movable with `memcpy` and trivially destructible. |
///
/// A `K` or `V` that breaks the rules for `memcpy` or destructors fails to compile, because the map moves entries with `memcpy` and never runs a destructor.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `detail::MapRaw raw` | The storage: a pointer to the slots, a pointer to their hashes, the number of entries and the number of slots. Use the member functions rather than this member. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Entry`](Map/Entry.md) | The type of one stored key and value, `MapEntry<K, V>`. |
/// | [`IterT`, `Iter`, `ConstIter`](Map/IterT.md) | The iterators that `begin` and `end` return. |
///
/// ## Member functions
///
/// ### Lookup
///
/// | Name | Description |
/// | --- | --- |
/// | [`find`](Map/find.md) | Returns a pointer to the value for a key, or `nullptr`. |
/// | [`contains`](Map/contains.md) | Tests whether a key is in the map. |
///
/// ### Adding and removing
///
/// | Name | Description |
/// | --- | --- |
/// | [`get_or_insert`](Map/get_or_insert.md) | Returns the value for a key, and adds the key with a zero value if it is missing. |
/// | [`insert`](Map/insert.md) | Stores a value for a key and replaces any value already there. |
/// | [`remove`](Map/remove.md) | Removes a key and its value. |
/// | [`clear`](Map/clear.md) | Removes every entry and keeps the memory. |
///
/// ### Size and memory
///
/// | Name | Description |
/// | --- | --- |
/// | [`len`](Map/len.md) | Returns the number of entries. |
/// | [`is_empty`](Map/is_empty.md) | Tests whether the map has no entries. |
/// | [`reserve`](Map/reserve.md) | Makes room for a number of entries without further growth. |
/// | [`free`](Map/free.md) | Gives the memory back and leaves an empty map. |
///
/// ### Iteration
///
/// | Name | Description |
/// | --- | --- |
/// | [`begin`, `end`](Map/begin.md) | Return iterators to the first entry and past the last one. |
///
/// ## Notes
///
/// The map is one block of memory that holds the entries followed by a 32-bit hash for each slot. It uses open addressing with linear probing: a key goes in the first free slot at or after the slot that its hash picks. The number of slots is zero or a power of two, and at least 8 once the map has allocated. An insert that would make the map more than three quarters full first doubles the number of slots and moves every entry. Every build checks that the map never needs more than 2^31 slots.
///
/// `remove` moves later entries back into the emptied slot, so a removed key leaves no marker behind.
///
/// Entries do not keep their addresses. A pointer or reference into the map, from `find`, `get_or_insert` or an iterator, is invalid after any insert or remove. Do not insert or remove while iterating: collect the keys first, then change the map.
///
/// Iteration visits the entries in slot order. That order depends on the hashes, is not the order of insertion, and changes when the map grows. Changing `value` through an iterator is allowed.
///
/// The map never frees its own memory. Call `free` with the allocator that the map allocated from, or allocate from an arena and let the arena's reset take the memory back.
///
/// ## Example
///
/// ```cpp
/// Map<Str, u32> stock;
/// OAT_DEFER(stock.free(h));
///
/// stock.insert("arrow", 20, h);
/// stock.get_or_insert("potion", h) += 3;     // a new key starts at 0
/// stock.get_or_insert("arrow", h) -= 5;
///
/// if (u32* n = stock.find("arrow")) print("%u arrows\n", *n);   // 15 arrows
/// OAT_ASSERT(!stock.contains("shield"));
/// OAT_ASSERT(stock.len() == 2);
///
/// for (auto& e : stock) print("%s: %u\n", e.key, e.value);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Set`](Set.md) | A hash table of keys with no values. |
/// | [`KeyTraits`](KeyTraits.md) | Decides how keys are hashed and compared. |
/// | [`Array`](../array/Array.md) | A growable array, for keys kept in order. |
template <class K, class V>
struct Map {
  /// @page Map/Entry
  /// The type of one key and its value as the map stores them, [`MapEntry<K, V>`](../MapEntry.md). Iterating a `Map<K, V>` yields an `Entry&` for each entry, or a `const Entry&` on a `const` map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> squares;
  /// OAT_DEFER(squares.free(h));
  /// squares.insert(4, 16, h);
  /// squares.insert(5, 25, h);
  ///
  /// for (const Map<u32, u32>::Entry& e : squares) OAT_ASSERT(e.value == e.key * e.key);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`MapEntry`](../MapEntry.md) | The type and its members. |
  /// | [`begin`, `end`](begin.md) | The iterators that yield entries. |
  using Entry = MapEntry<K, V>;

  detail::MapRaw raw;

  /// @page Map/find
  /// ```cpp nocheck
  /// V* find(const K& key);               // (1)
  /// const V* find(const K& key) const;   // (2)
  /// ```
  ///
  /// Looks up `key` and returns a pointer to its value, so that the caller can read or change the value in place. Overload (2) is the same on a `const` map.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to look up. |
  ///
  /// ## Return value
  ///
  /// A pointer to the value for `key`, or `nullptr` if `key` is not in the map.
  ///
  /// ## Notes
  ///
  /// The pointer is invalid after any insert into the map or removal from the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<Str, u32> stock;
  /// OAT_DEFER(stock.free(h));
  /// stock.insert("arrow", 20, h);
  ///
  /// if (u32* n = stock.find("arrow")) *n -= 5;
  /// OAT_ASSERT(*stock.find("arrow") == 15);
  /// OAT_ASSERT(stock.find("shield") == nullptr);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`contains`](contains.md) | Tests for a key without returning its value. |
  /// | [`get_or_insert`](get_or_insert.md) | Returns the value, and adds the key if it is missing. |
  V* find(const K& key) {
    u32 slot = find_slot(key);
    return slot == U32_MAX ? nullptr : &entries()[slot].value;
  }
  const V* find(const K& key) const {
    u32 slot = find_slot(key);
    return slot == U32_MAX ? nullptr : &entries()[slot].value;
  }

  /// @page Map/contains
  /// Tests whether `key` is in the map.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to look for. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` is in the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, Str> owners;
  /// OAT_DEFER(owners.free(h));
  /// owners.insert(7, "ada", h);
  ///
  /// OAT_ASSERT(owners.contains(7));
  /// OAT_ASSERT(!owners.contains(8));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`find`](find.md) | Returns a pointer to the value as well. |
  /// | [`Set::contains`](../Set/contains.md) | The same test on a `Set`. |
  bool contains(const K& key) const { return find_slot(key) != U32_MAX; }

  /// @page Map/get_or_insert
  /// Returns the value for `key`. If `key` is not in the map, the call first adds it with a value whose bytes are all zero. The map grows first if the new entry would make it more than three quarters full.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to look up or add. |
  /// | `a` | The allocator to grow from. It must be the one that the map already allocated from. |
  ///
  /// ## Return value
  ///
  /// A reference to the value for `key`.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `key` is not stored in the map's own memory.
  ///
  /// Checks that growing does not take the map past 2^31 slots.
  ///
  /// ## Notes
  ///
  /// A new value is filled with zero bytes with `memset`. No constructor runs, so default member initializers of `V` are not applied.
  ///
  /// The reference is invalid after any insert into the map or removal from the map, including the next call to `get_or_insert`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<Str, u32> count;
  /// OAT_DEFER(count.free(h));
  ///
  /// Str words[] = {"red", "blue", "red"};
  /// for (Str w : words) count.get_or_insert(w, h) += 1;
  ///
  /// OAT_ASSERT(*count.find("red") == 2);
  /// OAT_ASSERT(*count.find("blue") == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`insert`](insert.md) | Stores a given value instead of a zero one. |
  /// | [`find`](find.md) | Looks up a key without adding it. |
  V& get_or_insert(const K& key, Allocator& a) {
    bool added;
    Entry& e = add(key, a, &added);
    if constexpr (!__is_empty(V)) {
      if (added) std::memset(static_cast<void*>(&e.value), 0, sizeof(V));
    }
    return e.value;
  }

  /// @page Map/insert
  /// Stores a copy of `value` for `key`. If `key` is already in the map, the new value replaces the old one. If `key` is not in the map, the call adds it, and the map grows first if the new entry would make it more than three quarters full.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to store the value under. |
  /// | `value` | The value to copy into the map. |
  /// | `a` | The allocator to grow from. It must be the one that the map already allocated from. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` was not in the map before the call, `false` if an old value was replaced.
  ///
  /// ## Preconditions
  ///
  /// Asserts that neither `key` nor `value` is stored in the map's own memory.
  ///
  /// Checks that growing does not take the map past 2^31 slots.
  ///
  /// ## Notes
  ///
  /// A pointer or reference into the map is invalid after the call.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<Str, u32> price;
  /// OAT_DEFER(price.free(h));
  ///
  /// bool added = price.insert("bread", 3, h);
  /// OAT_ASSERT(added);
  ///
  /// added = price.insert("bread", 4, h);   // replaces 3
  /// OAT_ASSERT(!added && *price.find("bread") == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`get_or_insert`](get_or_insert.md) | Adds a key with a zero value and returns a reference to it. |
  /// | [`remove`](remove.md) | Removes a key. |
  /// | [`Set::insert`](../Set/insert.md) | Adds a key to a `Set`. |
  bool insert(const K& key, const V& value, Allocator& a) {
    OAT_ASSERT_MSG(!aliases(&value), "inserting a value of a Map into itself");
    bool added;
    Entry& e = add(key, a, &added);
    if constexpr (!__is_empty(V)) {
      ::new (static_cast<void*>(&e.value)) V(value);
    }
    return added;
  }

  /// @page Map/remove
  /// Removes `key` and its value from the map. Later entries in the same run of filled slots move back into the emptied slot, so the removed key leaves no marker behind. The map keeps its memory.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to remove. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` was in the map, `false` if it was not.
  ///
  /// ## Notes
  ///
  /// Entries move, so a pointer or reference into the map is invalid after the call. Do not call `remove` while iterating the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_DEFER(m.free(h));
  /// m.insert(1, 10, h);
  /// m.insert(2, 20, h);
  ///
  /// OAT_ASSERT(m.remove(1));
  /// OAT_ASSERT(!m.remove(1));      // already gone
  /// OAT_ASSERT(m.len() == 1 && *m.find(2) == 20);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`insert`](insert.md) | Adds a key. |
  /// | [`clear`](clear.md) | Removes every key. |
  bool remove(const K& key) {
    u32 slot = find_slot(key);
    if (slot == U32_MAX) return false;
    detail::map_remove_slot(&raw, slot, sizeof(Entry));
    return true;
  }

  /// @page Map/reserve
  /// Makes room for `count` entries in total, so that adding entries up to that number causes no growth. The new number of slots is the smallest power of two, and at least 8, that keeps `count` entries at or under three quarters full. If the map already has that many slots, the call does nothing. The call never shrinks the map.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `count` | The number of entries to make room for, counting the entries already in the map. |
  /// | `a` | The allocator to allocate from. It must be the one that the map already allocated from. |
  ///
  /// ## Preconditions
  ///
  /// Checks that `count` entries need no more than 2^31 slots.
  ///
  /// ## Notes
  ///
  /// On a map that owns no memory, even a `count` of 0 allocates 8 slots.
  ///
  /// When the call allocates, it moves every entry into the new block, so a pointer or reference into the map is invalid after the call.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_DEFER(m.free(h));
  /// m.reserve(100, h);
  ///
  /// u32 slots = m.raw.cap;
  /// for (u32 i = 0; i < 100; ++i) m.insert(i, i * i, h);
  /// OAT_ASSERT(m.raw.cap == slots);   // no growth
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the memory back. |
  /// | [`Set::reserve`](../Set/reserve.md) | The same for a `Set`. |
  void reserve(u32 count, Allocator& a) {
    element_checks();
    detail::map_reserve(&raw, count, sizeof(Entry), alignof(Entry), a);
  }

  /// @page Map/clear
  /// Removes every entry and keeps the memory, so that the map can fill up again without allocating. The call marks every slot empty and sets the number of entries to zero.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of slots.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_DEFER(m.free(h));
  /// m.insert(1, 10, h);
  /// m.insert(2, 20, h);
  ///
  /// m.clear();
  /// OAT_ASSERT(m.is_empty() && !m.contains(1));
  /// m.insert(3, 30, h);               // reuses the same memory
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the memory back as well. |
  /// | [`remove`](remove.md) | Removes one key. |
  void clear() { detail::map_clear(&raw); }
  /// @page Map/free
  /// Gives the map's memory back to `a` and leaves an empty map that owns no memory. The map can be used again afterwards.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that the map allocated from. |
  ///
  /// ## Notes
  ///
  /// The map never frees its own memory. Call `free` when the map is no longer needed, or allocate from an arena and let the arena's reset take the memory back.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// m.insert(1, 10, h);
  ///
  /// m.free(h);
  /// OAT_ASSERT(m.is_empty() && m.raw.cap == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Removes every entry and keeps the memory. |
  /// | [`Allocator`](../../memory/Allocator.md) | The allocator that takes the memory back. |
  void free(Allocator& a) { detail::map_free(&raw, sizeof(Entry), a); }

  /// @page Map/len
  /// Returns the number of entries in the map.
  ///
  /// ## Return value
  ///
  /// The number of keys in the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_DEFER(m.free(h));
  /// m.insert(1, 10, h);
  /// m.insert(1, 11, h);   // the same key
  /// m.insert(2, 20, h);
  ///
  /// OAT_ASSERT(m.len() == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_empty`](is_empty.md) | Tests whether the number is zero. |
  u32 len() const { return raw.len; }
  /// @page Map/is_empty
  /// Tests whether the map has no entries.
  ///
  /// ## Return value
  ///
  /// `true` if the map has no entries.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_ASSERT(m.is_empty());
  ///
  /// m.insert(1, 10, h);
  /// OAT_ASSERT(!m.is_empty());
  /// m.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`len`](len.md) | Returns the number of entries. |
  bool is_empty() const { return raw.len == 0; }

  /// @page Map/IterT  Map::IterT, Map::Iter, Map::ConstIter
  /// ```cpp nocheck
  /// template <class E>
  /// struct IterT;
  ///
  /// using Iter = IterT<Entry>;
  /// using ConstIter = IterT<const Entry>;
  /// ```
  ///
  /// `IterT` is the iterator of a [`Map`](../Map.md). It walks the slots in order and stops only at filled ones. `Iter` yields an [`Entry&`](Entry.md) and is what [`begin`](begin.md) and `end` return on a map. `ConstIter` yields a `const Entry&` and is what they return on a `const` map.
  ///
  /// The iterator has only the three operators that a range-based `for` loop needs: `*`, prefix `++` and `!=`.
  ///
  /// ## Template parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `E` | `Entry` or `const Entry`. |
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `E* entries` | The map's slots. |
  /// | `const u32* hashes` | The stored hash of each slot. A hash of 0 marks an empty slot. |
  /// | `u32 i` | The index of the current slot. It equals `cap` at the end. |
  /// | `u32 cap` | The number of slots. |
  ///
  /// The map sets these members. Code that uses the iterator does not need to touch them.
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`operator*`, `++`, `!=`](IterT/operators.md) | Return the current entry, move to the next one, and compare positions. |
  /// | [`skip`](IterT/skip.md) | Moves forward past empty slots. |
  ///
  /// ## Notes
  ///
  /// An iterator is invalid after any insert into the map or removal from the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<u32, u32> m;
  /// OAT_DEFER(m.free(h));
  /// m.insert(1, 10, h);
  /// m.insert(2, 20, h);
  ///
  /// u32 sum = 0;
  /// for (Map<u32, u32>::Iter it = m.begin(); it != m.end(); ++it) sum += (*it).value;
  /// OAT_ASSERT(sum == 30);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`, `end`](begin.md) | Return iterators. |
  /// | [`Set::Iter`](../Set/Iter.md) | The iterator of a `Set`, which wraps a `ConstIter`. |
  template <class E>
  struct IterT {
    E* entries;
    const u32* hashes;
    u32 i;
    u32 cap;
    /// @page Map/IterT/operators  Map::IterT::operator*, ++, !=
    /// ```cpp nocheck
    /// E& operator*() const;                    // (1)
    /// IterT& operator++();                     // (2)
    /// bool operator!=(const IterT& o) const;   // (3)
    /// ```
    ///
    /// 1. Returns the entry in slot `i`.
    /// 2. Moves `i` to the next filled slot, or to `cap` if there is none.
    /// 3. Compares the slot indexes of two iterators.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with, usually the one that `end` returns. |
    ///
    /// ## Return value
    ///
    /// 1. A reference to the current entry.
    /// 2. A reference to this iterator, after the move.
    /// 3. `true` if the two iterators are at different slots.
    ///
    /// ## Notes
    ///
    /// Nothing checks that the iterator is before the end when it is dereferenced or moved. `operator!=` compares only `i`, so it gives a useful answer only for two iterators of the same map. There is no postfix `++`, no `==` and no `->`.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// Map<u32, u32> m;
    /// OAT_DEFER(m.free(h));
    /// m.insert(5, 50, h);
    ///
    /// const Map<u32, u32>& view = m;
    /// Map<u32, u32>::ConstIter it = view.begin();
    /// OAT_ASSERT((*it).key == 5 && (*it).value == 50);
    ///
    /// ++it;
    /// OAT_ASSERT(!(it != view.end()));
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`skip`](skip.md) | Moves past empty slots. `operator++` calls it. |
    /// | [`Map::begin`, `Map::end`](../begin.md) | Return the first and the end iterator. |
    E& operator*() const { return entries[i]; }
    IterT& operator++() {
      ++i;
      skip();
      return *this;
    }
    bool operator!=(const IterT& o) const { return i != o.i; }
    /// @page Map/IterT/skip
    /// Moves `i` forward while it is less than `cap` and the slot at `i` is empty. Afterwards `i` names a filled slot or equals `cap`. If slot `i` is already filled, `i` does not change.
    ///
    /// `begin` calls `skip` on an iterator at slot 0, and `operator++` calls it after it adds one to `i`.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// Map<u32, u32> m;
    /// OAT_DEFER(m.free(h));
    /// m.insert(9, 1, h);
    ///
    /// Map<u32, u32>::Iter it = m.begin();
    /// u32 first = it.i;
    /// it.i = 0;
    /// it.skip();
    /// OAT_ASSERT(it.i == first && (*it).key == 9);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`operator*`, `++`, `!=`](operators.md) | The iterator's operators. |
    void skip() {
      while (i < cap && hashes[i] == 0) ++i;
    }
  };
  using Iter = IterT<Entry>;
  using ConstIter = IterT<const Entry>;

  /// @page Map/begin  Map::begin, Map::end
  /// ```cpp nocheck
  /// Iter begin();               // (1)
  /// Iter end();                 // (2)
  /// ConstIter begin() const;    // (3)
  /// ConstIter end() const;      // (4)
  /// ```
  ///
  /// Return [iterators](IterT.md) over the entries, for a range-based `for` loop.
  ///
  /// 1. Returns an iterator to the entry in the first filled slot.
  /// 2. Returns the iterator past the last slot.
  /// 3. The same as (1), on a `const` map.
  /// 4. The same as (2), on a `const` map.
  ///
  /// ## Return value
  ///
  /// The iterator. On an empty map, `begin` equals `end`.
  ///
  /// ## Notes
  ///
  /// Iteration visits the entries in slot order. That order depends on the hashes, is not the order of insertion, and changes when the map grows.
  ///
  /// Changing `value` through an iterator is allowed. Changing `key` breaks lookups. Do not insert or remove while iterating: collect the keys first, then change the map.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Map<Str, u32> score;
  /// OAT_DEFER(score.free(h));
  /// score.insert("ann", 3, h);
  /// score.insert("bo", 5, h);
  ///
  /// u32 total = 0;
  /// for (auto& e : score) {
  ///   e.value *= 2;
  ///   total += e.value;
  /// }
  /// OAT_ASSERT(total == 16);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`IterT`](IterT.md) | The iterator type. |
  /// | [`Set::begin`, `Set::end`](../Set/begin.md) | Iterate the keys of a `Set`. |
  Iter begin() {
    Iter it{entries(), raw.hashes, 0, raw.cap};
    it.skip();
    return it;
  }
  Iter end() { return Iter{entries(), raw.hashes, raw.cap, raw.cap}; }
  ConstIter begin() const {
    ConstIter it{entries(), raw.hashes, 0, raw.cap};
    it.skip();
    return it;
  }
  ConstIter end() const { return ConstIter{entries(), raw.hashes, raw.cap, raw.cap}; }

 private:
  static void element_checks() {
    OAT_ELEMENT_CHECKS(K);
    OAT_ELEMENT_CHECKS(V);
  }

  Entry* entries() { return static_cast<Entry*>(raw.entries); }
  const Entry* entries() const { return static_cast<const Entry*>(raw.entries); }

  bool aliases(const void* p) const {
    return detail::points_into(p, raw.entries, sizeof(Entry) * static_cast<usize>(raw.cap));
  }

  static u32 hash_of(const K& key) {
    u64 h = KeyTraits<K>::hash(key);
    u32 folded = static_cast<u32>(h ^ (h >> 32));
    return folded ? folded : 1;
  }

  u32 find_slot(const K& key) const {
    element_checks();
    if (raw.len == 0) return U32_MAX;
    u32 h = hash_of(key);
    u32 mask = raw.cap - 1;
    const Entry* e = entries();
    for (u32 i = h & mask;; i = (i + 1) & mask) {
      u32 stored = raw.hashes[i];
      if (stored == 0) return U32_MAX;
      if (stored == h && KeyTraits<K>::eq(e[i].key, key)) return i;
    }
  }

  Entry& add(const K& key, Allocator& a, bool* added) {
    element_checks();
    OAT_ASSERT_MSG(!aliases(&key), "inserting a key of a Map into itself");
    u32 h = hash_of(key);
    u32 slot = 0;
    if (raw.cap) {
      u32 mask = raw.cap - 1;
      Entry* e = entries();
      for (slot = h & mask;; slot = (slot + 1) & mask) {
        u32 stored = raw.hashes[slot];
        if (stored == 0) break;
        if (stored == h && KeyTraits<K>::eq(e[slot].key, key)) {
          *added = false;
          return e[slot];
        }
      }
    }
    if (static_cast<u64>(raw.len + 1) * 4 > static_cast<u64>(raw.cap) * 3) {
      detail::map_grow(&raw, sizeof(Entry), alignof(Entry), a);
      u32 mask = raw.cap - 1;
      for (slot = h & mask; raw.hashes[slot] != 0; slot = (slot + 1) & mask) {
      }
    }
    Entry* e = entries() + slot;
    raw.hashes[slot] = h;
    ::new (static_cast<void*>(&e->key)) K(key);
    ++raw.len;
    *added = true;
    return *e;
  }
};

/// @page Set
/// A `Set<K>` holds each key at most once. It is a [`Map`](Map.md) whose value type is an empty type, so it stores the keys and nothing else. A `Set` with every member zero is an empty set that owns no memory, so `Set<K> s;` is ready to use.
///
/// The rules for `K` are the rules for a `Map` key, and the [notes on `Map`](Map.md#notes) apply to a `Set` as well: a pointer or reference into the set is invalid after any insert or remove, iteration is in slot order, and the set never frees its own memory.
///
/// ## Template parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `K` | The key type. It must be accepted by [`KeyTraits<K>`](KeyTraits.md), movable with `memcpy` and trivially destructible. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Map<K, detail::Unit> map` | The map that holds the keys. Its value type is an empty struct. |
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Iter`](Set/Iter.md) | The iterator that `begin` and `end` return. It yields `const K&`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`insert`](Set/insert.md) | Adds a key. |
/// | [`remove`](Set/remove.md) | Removes a key. |
/// | [`contains`](Set/contains.md) | Tests whether a key is in the set. |
/// | [`reserve`](Set/reserve.md) | Makes room for a number of keys without further growth. |
/// | [`clear`](Set/clear.md) | Removes every key and keeps the memory. |
/// | [`free`](Set/free.md) | Gives the memory back and leaves an empty set. |
/// | [`len`](Set/len.md) | Returns the number of keys. |
/// | [`is_empty`](Set/is_empty.md) | Tests whether the set has no keys. |
/// | [`begin`, `end`](Set/begin.md) | Return iterators to the first key and past the last one. |
///
/// ## Example
///
/// ```cpp decl
/// struct Cell {
///   i32 x;
///   i32 y;
/// };
/// ```
///
/// ```cpp
/// Set<Cell> seen;
/// OAT_DEFER(seen.free(h));
///
/// bool is_new = seen.insert(Cell{2, 3}, h);  // true
/// is_new = seen.insert(Cell{2, 3}, h);       // false: already there
/// OAT_ASSERT(!is_new && seen.len() == 1);
/// OAT_ASSERT(seen.contains(Cell{2, 3}));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Map`](Map.md) | A hash table from keys to values. |
/// | [`KeyTraits`](KeyTraits.md) | Decides how keys are hashed and compared. |
template <class K>
struct Set {
  Map<K, detail::Unit> map;

  /// @page Set/insert
  /// Adds `key` to the set. If `key` is already there, the set does not change. The set grows first if the new key would make it more than three quarters full.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to add. |
  /// | `a` | The allocator to grow from. It must be the one that the set already allocated from. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` was not in the set before the call.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `key` is not stored in the set's own memory.
  ///
  /// Checks that growing does not take the set past 2^31 slots.
  ///
  /// ## Notes
  ///
  /// A pointer or reference into the set is invalid after the call.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<Str> tags;
  /// OAT_DEFER(tags.free(h));
  ///
  /// OAT_ASSERT(tags.insert("red", h));
  /// OAT_ASSERT(!tags.insert("red", h));   // already there
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove`](remove.md) | Removes a key. |
  /// | [`Map::insert`](../Map/insert.md) | Stores a key with a value. |
  bool insert(const K& key, Allocator& a) { return map.insert(key, detail::Unit{}, a); }
  /// @page Set/remove
  /// Removes `key` from the set. Later keys in the same run of filled slots move back into the emptied slot. The set keeps its memory.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to remove. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` was in the set, `false` if it was not.
  ///
  /// ## Notes
  ///
  /// Keys move, so a pointer or reference into the set is invalid after the call. Do not call `remove` while iterating the set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> open_doors;
  /// OAT_DEFER(open_doors.free(h));
  /// open_doors.insert(12, h);
  ///
  /// OAT_ASSERT(open_doors.remove(12));
  /// OAT_ASSERT(!open_doors.remove(12));
  /// OAT_ASSERT(open_doors.is_empty());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`insert`](insert.md) | Adds a key. |
  /// | [`clear`](clear.md) | Removes every key. |
  bool remove(const K& key) { return map.remove(key); }
  /// @page Set/contains
  /// Tests whether `key` is in the set.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `key` | The key to look for. |
  ///
  /// ## Return value
  ///
  /// `true` if `key` is in the set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<Str> banned;
  /// OAT_DEFER(banned.free(h));
  /// banned.insert("spam", h);
  ///
  /// OAT_ASSERT(banned.contains("spam"));
  /// OAT_ASSERT(!banned.contains("ham"));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`insert`](insert.md) | Adds a key. |
  /// | [`Map::contains`](../Map/contains.md) | The same test on a `Map`. |
  bool contains(const K& key) const { return map.contains(key); }
  /// @page Set/reserve
  /// Makes room for `count` keys in total, so that adding keys up to that number causes no growth. The call does what [`Map::reserve`](../Map/reserve.md) does on the set's map: it picks the smallest power of two of slots, and at least 8, that keeps `count` keys at or under three quarters full, and it never shrinks the set.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `count` | The number of keys to make room for, counting the keys already in the set. |
  /// | `a` | The allocator to allocate from. It must be the one that the set already allocated from. |
  ///
  /// ## Preconditions
  ///
  /// Checks that `count` keys need no more than 2^31 slots.
  ///
  /// ## Notes
  ///
  /// When the call allocates, it moves every key into the new block, so a pointer or reference into the set is invalid after the call.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> ids;
  /// OAT_DEFER(ids.free(h));
  /// ids.reserve(1000, h);
  ///
  /// for (u32 i = 0; i < 1000; ++i) ids.insert(i, h);   // no growth
  /// OAT_ASSERT(ids.len() == 1000);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the memory back. |
  /// | [`Map::reserve`](../Map/reserve.md) | The same for a `Map`. |
  void reserve(u32 count, Allocator& a) { map.reserve(count, a); }
  /// @page Set/clear
  /// Removes every key and keeps the memory, so that the set can fill up again without allocating.
  ///
  /// ## Complexity
  ///
  /// Linear in the number of slots.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> visited;
  /// OAT_DEFER(visited.free(h));
  ///
  /// for (u32 round = 0; round < 3; ++round) {
  ///   visited.clear();
  ///   visited.insert(round, h);
  ///   OAT_ASSERT(visited.len() == 1);
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`free`](free.md) | Gives the memory back as well. |
  /// | [`Map::clear`](../Map/clear.md) | The same for a `Map`. |
  void clear() { map.clear(); }
  /// @page Set/free
  /// Gives the set's memory back to `a` and leaves an empty set that owns no memory. The set can be used again afterwards.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator that the set allocated from. |
  ///
  /// ## Notes
  ///
  /// The set never frees its own memory. Call `free` when the set is no longer needed, or allocate from an arena and let the arena's reset take the memory back.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> s;
  /// s.insert(1, h);
  ///
  /// s.free(h);
  /// OAT_ASSERT(s.is_empty());
  /// s.insert(2, h);   // the set can be used again
  /// s.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`clear`](clear.md) | Removes every key and keeps the memory. |
  /// | [`Map::free`](../Map/free.md) | The same for a `Map`. |
  void free(Allocator& a) { map.free(a); }
  /// @page Set/len
  /// Returns the number of keys in the set.
  ///
  /// ## Return value
  ///
  /// The number of keys.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<Str> names;
  /// OAT_DEFER(names.free(h));
  ///
  /// Str words[] = {"ann", "bo", "ann"};
  /// for (Str w : words) names.insert(w, h);
  /// OAT_ASSERT(names.len() == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`is_empty`](is_empty.md) | Tests whether the number is zero. |
  u32 len() const { return map.len(); }
  /// @page Set/is_empty
  /// Tests whether the set has no keys.
  ///
  /// ## Return value
  ///
  /// `true` if the set has no keys.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> s;
  /// OAT_ASSERT(s.is_empty());
  ///
  /// s.insert(5, h);
  /// s.remove(5);
  /// OAT_ASSERT(s.is_empty());
  /// s.free(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`len`](len.md) | Returns the number of keys. |
  bool is_empty() const { return map.is_empty(); }

  /// @page Set/Iter
  /// `Iter` is the iterator of a [`Set`](../Set.md). It wraps the [`ConstIter`](../Map/IterT.md) of the set's map and yields each key as a `const K&`, so the keys of a set cannot be changed through it. The iterator has only the three operators that a range-based `for` loop needs: `*`, prefix `++` and `!=`.
  ///
  /// ## Data members
  ///
  /// | Member | Description |
  /// | --- | --- |
  /// | `typename Map<K, detail::Unit>::ConstIter it` | The iterator of the set's map. |
  ///
  /// ## Member functions
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | [`operator*`, `++`, `!=`](Iter/operators.md) | Return the current key, move to the next one, and compare positions. |
  ///
  /// ## Notes
  ///
  /// An iterator is invalid after any insert into the set or removal from the set.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> s;
  /// OAT_DEFER(s.free(h));
  /// s.insert(4, h);
  ///
  /// Set<u32>::Iter it = s.begin();
  /// OAT_ASSERT(*it == 4);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin`, `end`](begin.md) | Return iterators. |
  /// | [`Map::IterT`](../Map/IterT.md) | The map iterator that `Iter` wraps. |
  struct Iter {
    typename Map<K, detail::Unit>::ConstIter it;
    /// @page Set/Iter/operators  Set::Iter::operator*, ++, !=
    /// ```cpp nocheck
    /// const K& operator*() const;              // (1)
    /// Iter& operator++();                      // (2)
    /// bool operator!=(const Iter& o) const;    // (3)
    /// ```
    ///
    /// 1. Returns the key at the current position.
    /// 2. Moves to the next key, or to the end if there is none.
    /// 3. Compares the positions of two iterators.
    ///
    /// ## Parameters
    ///
    /// | Name | Description |
    /// | --- | --- |
    /// | `o` | The iterator to compare with, usually the one that `end` returns. |
    ///
    /// ## Return value
    ///
    /// 1. A reference to the current key.
    /// 2. A reference to this iterator, after the move.
    /// 3. `true` if the two iterators are at different positions.
    ///
    /// ## Notes
    ///
    /// Nothing checks that the iterator is before the end when it is dereferenced or moved. There is no postfix `++`, no `==` and no `->`.
    ///
    /// ## Example
    ///
    /// ```cpp
    /// Set<u32> s;
    /// OAT_DEFER(s.free(h));
    /// s.insert(1, h);
    /// s.insert(2, h);
    ///
    /// u32 count = 0;
    /// for (Set<u32>::Iter it = s.begin(); it != s.end(); ++it) {
    ///   OAT_ASSERT(*it == 1 || *it == 2);
    ///   ++count;
    /// }
    /// OAT_ASSERT(count == 2);
    /// ```
    ///
    /// ## See also
    ///
    /// | | |
    /// | --- | --- |
    /// | [`Set::begin`, `Set::end`](../begin.md) | Return the first and the end iterator. |
    /// | [`Map::IterT::operator*`, `++`, `!=`](../../Map/IterT/operators.md) | The operators of the map iterator that `Iter` wraps. |
    const K& operator*() const { return (*it).key; }
    Iter& operator++() {
      ++it;
      return *this;
    }
    bool operator!=(const Iter& o) const { return it != o.it; }
  };
  /// @page Set/begin  Set::begin, Set::end
  /// ```cpp nocheck
  /// Iter begin() const;   // (1)
  /// Iter end() const;     // (2)
  /// ```
  ///
  /// Return [iterators](Iter.md) over the keys, for a range-based `for` loop.
  ///
  /// 1. Returns an iterator to the first key.
  /// 2. Returns the iterator past the last key.
  ///
  /// ## Return value
  ///
  /// The iterator. On an empty set, `begin` equals `end`.
  ///
  /// ## Notes
  ///
  /// Iteration visits the keys in slot order. That order depends on the hashes, is not the order of insertion, and changes when the set grows. Do not insert or remove while iterating.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Set<u32> s;
  /// OAT_DEFER(s.free(h));
  /// s.insert(3, h);
  /// s.insert(4, h);
  ///
  /// u32 sum = 0;
  /// for (const u32& k : s) sum += k;
  /// OAT_ASSERT(sum == 7);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Iter`](Iter.md) | The iterator type. |
  /// | [`Map::begin`, `Map::end`](../Map/begin.md) | Iterate the entries of a `Map`. |
  Iter begin() const { return Iter{map.begin()}; }
  Iter end() const { return Iter{map.end()}; }
};

} // namespace oat
