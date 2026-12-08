# Maps and sets

Find values by key with `Map`, remember keys with `Set`, and know which types can be keys and what a lookup hands back.

`Map` and `Set` are declared in [`oat/map.h`](../../../include/oat/map.h). A `Map<K, V>` stores pairs of a key and a value and finds the value for a key without walking the pairs. A `Set<K>` is a map with no values.

## The terms

| Term | What it is |
| --- | --- |
| Key | What you look things up by: a name, an id, a grid position. Each key is in the map at most once. |
| Value | What is stored for a key. |
| Pair | A key and its value together. A map is a collection of pairs. |
| Hash | A number worked out from a key. The map uses it to decide where the pair is stored, so a lookup goes straight there. |

Here is the smallest use, a line at a time:

```cpp
Map<Str, u32> price;                      // keys are text, values are numbers
OAT_DEFER(price.free(h));

price.insert("potion", 50, h);            // add a pair; may need memory, so it takes h
price.insert("arrow", 2, h);

if (u32* p = price.find("potion")) {      // a pointer to the value, or nullptr
  print("a potion costs %u\n", *p);
}
bool sells_shields = price.contains("shield");   // false
u32 kinds = price.len();                  // 2: a function here, with brackets
```

`find` returns a pointer because the key may not be there. The `if` tests the pointer and names it in one line.

## Counting with a map

The next program counts how many of each item a party picked up, then changes and removes entries. Each `print` shows the result of the call before it.

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-maps/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_maps LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(maps src/main.cpp)
oat_use(maps LINT src)
```

</details>

```cpp file=core-maps/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();

  // What the party picked up, in the order it happened.
  Str loot[] = {"potion", "arrow", "potion", "gem",
                "arrow",  "arrow", "potion", "key"};

  Map<Str, u32> counts;
  OAT_DEFER(counts.free(h));
  for (Str item : loot) counts.get_or_insert(item, h) += 1;

  print("%u different items\n", counts.len());
  for (auto& entry : counts) {
    Str name = entry.key;
    print("  %-7s x%u\n", name, entry.value);
  }

  if (u32* arrows = counts.find("arrow")) *arrows -= 2;
  print("arrows left: %u\n", *counts.find("arrow"));
  print("shields: %s\n", counts.find("shield") ? "some" : "none");

  bool was_new = counts.insert("gem", 10, h);
  print("insert(gem, 10): %s key, now %u\n", was_new ? "new" : "old",
        *counts.find("gem"));

  bool removed = counts.remove("key");
  bool again = counts.remove("key");
  print("remove(key): %d, and again: %d\n", removed, again);
  return 0;
}
```

```console run=core-maps
$ ./build/maps
4 different items
  key     x1
  arrow   x3
  potion  x3
  gem     x1
arrows left: 1
shields: none
insert(gem, 10): old key, now 10
remove(key): 1, and again: 0
```

The line that counts is `counts.get_or_insert(item, h) += 1`. `get_or_insert(key, h)` returns a reference to the value for `key`; if the key was not in the map it adds it first, with a value of all zero bytes. For a `u32` that is 0, so `+= 1` counts from nothing without an `if`.

## The calls you will use

| Call | What it does |
| --- | --- |
| `m.find(key)` | A pointer to the value, or `nullptr` if the key is not there. Never adds. |
| `m.contains(key)` | `true` if the key is there. |
| `m.get_or_insert(key, h)` | A reference to the value, adding a zero-filled one if the key is new. |
| `m.insert(key, value, h)` | Stores the value, replacing any old one. Returns `true` if the key was new. |
| `m.remove(key)` | Removes the pair. Returns `false` if the key was not there. |
| `m.len()`, `m.is_empty()` | How many pairs. `len()` is a function here. |
| `for (auto& e : m)` | Walks the pairs: `e.key` and `e.value`. |
| `m.reserve(n, h)` | Makes room for `n` pairs in total, so adding them does not grow the map. |
| `m.clear()`, `m.free(h)` | Forget the pairs but keep the memory; give the memory back. |

Keys and values obey the rule for all oat elements: plain data, no constructors that must run, no destructors. [Plain-data containers](../2-thinking/03-plain-data.md) has the details.

## Inserts and removes invalidate a lookup

`find` returns a pointer because there may be nothing to return. Write the lookup as one line that both tests the pointer and names the value:

```cpp
Map<u32, i32> hp_by_id;
OAT_DEFER(hp_by_id.free(h));
hp_by_id.insert(7, 30, h);

if (i32* hp = hp_by_id.find(7)) {
  *hp -= 10;          // found: hp points at the value inside the map
}
```

That pointer, and the reference from `get_or_insert`, point into the map's own storage. Any `insert`, `get_or_insert` or `remove` afterwards, of any key, may move the pairs. Use the pointer on the spot and look the key up again later. Writing `*m.find(key)` without the `if`, as the counting program does for `"arrow"`, is only right when you know the key is there.

## Walking a map

The counting program printed `key`, `arrow`, `potion`, `gem`, which is neither the order they went in nor alphabetical. A map keeps pairs wherever their keys' hashes put them, and that order changes when the map grows. If you need an order, copy the keys into an [`Array` and sort it](09-sorting-and-searching.md), or keep an `Array` beside the map as [`Inventory` does](01-choosing-a-container.md#an-array-and-a-map-together).

Changing `e.value` during the walk is fine. Adding or removing pairs during it is not: collect the keys first, then remove them.

```cpp
Map<u32, i32> hp_by_id;
OAT_DEFER(hp_by_id.free(h));

Array<u32> dead;                       // `temp` is an arena: nothing to free
for (auto& e : hp_by_id) {
  if (e.value <= 0) dead.push(e.key, temp);
}
for (u32 id : dead) hp_by_id.remove(id);
```

## How it finds things

![A map of eight slots. The key "key" hashes to slot 2 and is stored there. "axe" also hashes to slot 2, finds it taken and goes into slot 3. "arrow" hashes to slot 3, finds it taken and goes into slot 4. Finding "arrow" starts at slot 3 and steps to slot 4. Removing "axe" empties slot 3 and "arrow" moves back into it.](../../images/guide/core-map-probe.svg "Linear probing with backward-shift deletion. These are the slots the three keys really get in an eight-slot `Map<Str, u32>`.")

A map is one block of slots. A hash function turns the key into a number, and the number picks the key's home slot. If the home slot is taken, the pair goes into the next free slot after it; a lookup starts at the home slot and walks forward until it finds the key or an empty slot. That is linear probing. When a pair is removed, the pairs after it that were pushed along move back, so there is never a gap for a lookup to stop at by mistake. That is backward-shift deletion.

- A lookup touches one small stretch of memory. With a million `u64` keys in an optimized build, a lookup takes about 60% of the time of one in `std::unordered_map`: see [the benchmarks](../../benchmarks.md).
- The map keeps itself at most three quarters full. The insert that would take it past that doubles the number of slots and moves every pair. `reserve` avoids those moves.
- `remove` moves other pairs. That is why a pointer from `find` does not survive a remove of a different key.

## What can be a key

By default a map hashes and compares a key as raw bytes. That is right for integers, `Sym`, `Handle`, pointers and structs made only of those, provided the struct has no padding:

```cpp decl
struct Tile {
  i32 x;
  i32 y;
};

// Where an item sits: which bag, and which slot of it.
struct Slot {
  u8 bag;
  u32 index;
};
```

`Tile` is 8 bytes of data. `Slot` is also 8 bytes, but only 5 of them are data: the compiler puts 3 unused bytes after `bag` so that `index` is aligned. Those bytes hold whatever was in memory, so two equal `Slot`s can differ byte for byte. The map refuses the type:

```cpp fails="raw-byte hash keys must have no padding and no floats"
Map<Slot, u32> item_at;
item_at.insert(Slot{0, 3}, 501, h);
```

```console
error: static assertion failed: raw-byte hash keys must have no padding and
  no floats; specialize oat::KeyTraits for this key type
```

The same message appears for a `f32` or `f64` key, because `0.0` and `-0.0` are equal but have different bytes. There are two fixes. The first is to remove the padding: make `bag` a `u32`. The second is to tell the map how to hash and compare the type, by specializing `KeyTraits`: writing a version of that template for this one type.

```cpp file=core-maps/src/main.cpp
using namespace oat;

// Where an item sits: which bag, and which slot of it.
struct Slot {
  u8 bag;
  u32 index;
};

template <>
struct oat::KeyTraits<Slot> {
  static u64 hash(const Slot& s) { return hash_combine(hash_u64(s.bag), s.index); }
  static bool eq(const Slot& a, const Slot& b) {
    return a.bag == b.bag && a.index == b.index;
  }
};

struct Tile {
  i32 x;
  i32 y;
};

int main() {
  Allocator h = heap();

  Map<Slot, u32> item_at;
  OAT_DEFER(item_at.free(h));
  item_at.insert(Slot{0, 3}, 501, h);
  item_at.insert(Slot{1, 3}, 502, h);
  print("bag 1, slot 3 holds item %u\n", *item_at.find(Slot{1, 3}));

  // Every tile visited so far.
  Set<Tile> visited;
  OAT_DEFER(visited.free(h));
  Tile path[] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}, {0, 0}, {1, 0}};
  u32 steps = 0;
  for (Tile t : path) {
    ++steps;
    if (!visited.insert(t, h)) {
      print("step %u returns to (%d, %d)\n", steps, t.x, t.y);
      break;
    }
  }
  print("%u tiles visited\n", visited.len());
  return 0;
}
```

```console run=core-maps
$ ./build/maps
bag 1, slot 3 holds item 502
step 5 returns to (0, 0)
4 tiles visited
```

`hash` must give equal keys the same number, and `eq` says when two keys are the same. [`hash_u64` and `hash_combine`](10-hashing-and-random.md) are the building blocks for both.

### Text keys

`Map<Str, V>` works out of the box: oat hashes and compares the characters. There are two traps.

> [!WARNING]
> A `Map<Str, V>` stores the `Str`, which is a pointer and a length, not the characters. The characters must stay alive and unchanged for as long as the key is in the map. String literals stay alive and unchanged, which is why the counting program is correct. A line read from a file into a buffer that is reused for the next line does not.

For keys that come from outside the program, copy the characters into an arena that lives as long as the map, or better, [intern them](06-interning.md) and use `Map<Sym, V>`.

The second trap is `Map<const char*, V>`. It compiles, and it compares the pointers, not the text: two equal strings at different addresses are two keys. Use `Str`.

## Set

A `Set<K>` has `insert(key, h)`, which returns `true` if the key was new, and `contains`, `remove`, `len()`, `reserve`, `clear` and `free` as a map does. Walking it yields the keys: `for (const Tile& t : visited)`. The rules for keys are the same. The program under [What can be a key](#what-can-be-a-key) uses the return value of `insert` to notice the first tile visited twice.

## When not to use a map

| Situation | Use instead |
| --- | --- |
| A handful of pairs, say fewer than twenty | An `Array` of pairs and a loop. It is less code, needs no hash and keeps its order. |
| Keys are small numbers that are mostly all present: 0 to N | An `Array` indexed by the key, or a `BitSet` for a `Set`. |
| You need the pairs in key order | A sorted `Array` and [`lower_bound`](09-sorting-and-searching.md). |
| The values are objects that other things point at | A [`Pool`](07-pools-and-handles.md), and a `Map` from key to `Handle` if you need the lookup. |

## In short

| Remember | Because |
| --- | --- |
| `if (V* v = m.find(key))` | The lookup can fail; the pointer is `nullptr` when it does. |
| `m.get_or_insert(key, h) += 1` | New values start as zero bytes. |
| `insert` replaces and tells you if the key was new | One call for "add or update". |
| Use what `find` returns at once | Any insert or remove can move every pair. |
| No insert or remove inside `for (auto& e : m)` | Collect keys, then change the map. |
| Walk order means nothing | Sort the keys if you need an order. |
| Keys are raw bytes: no padding, no floats | Or specialize `KeyTraits` with `hash` and `eq`. |
| A `Str` key does not own its characters | Intern, or keep the text alive as long as the map. |

---

Next: [Strings and text](04-strings.md)
