# Sorting, searching, hashing and random numbers

Sort a span three ways, find things in sorted data, hash your own key types and draw random numbers you can repeat.

[`oat/algo.h`](../../../include/oat/algo.h) holds the parts of the core library that are functions, not containers. The sorts and searches work on a `Span`, so they apply to an `Array`, a `FixedArray`, a plain C array or part of any of them.

## Sorting

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-algo/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_algo LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(algo src/main.cpp)
oat_use(algo LINT src)
target_precompile_headers(algo PRIVATE <stdio.h>)
```

</details>

```cpp file=core-algo/src/main.cpp
using namespace oat;

struct Score {
  const char* player;
  Str team;
  u32 points;
};

static void show(const char* what, Span<const Score> scores) {
  printf("%-22s", what);
  for (const Score& s : scores) printf(" %s:%u", s.player, s.points);
  printf("\n");
}

int main() {
  Allocator h = heap();

  Score board[] = {
      {"ada", "red", 70},  {"bo", "blue", 90}, {"cy", "red", 90},
      {"dee", "blue", 40}, {"eli", "red", 55},
  };
  Span<Score> scores(board);

  // Highest first. The lambda answers one question: does x go before y?
  sort(scores, [](const Score& x, const Score& y) { return x.points > y.points; });
  show("by points", scores);

  // Group by team, keeping the order inside each team.
  auto by_team = [](const Score& x, const Score& y) { return x.team < y.team; };
  sort_stable(scores, by_team, h);
  show("by team, then points", scores);

  // Sprites to draw, and how far each is from the camera.
  const char* sprite[] = {"tree", "player", "cloud", "coin", "rock"};
  u32 depth[] = {300, 120, 900, 120, 45};
  u32 order[5];
  radix_sort(Span<u32>(depth), Span<u32>(order), h);

  printf("nearest first:        ");
  for (u32 i = 0; i < 5; ++i) printf(" %s:%u", sprite[order[i]], depth[i]);
  printf("\n");
  return 0;
}
```

```console run=core-algo
$ ./build/algo
by points              bo:90 cy:90 ada:70 eli:55 dee:40
by team, then points   bo:90 dee:40 cy:90 ada:70 eli:55
nearest first:         rock:45 player:120 coin:120 tree:300 cloud:900
```

There are three sorts, and the program uses each for what it is good at:

| Call | Use it when | Notes |
| --- | --- | --- |
| `sort(span, less)` | Nearly always. | Elements that compare equal may come out in either order. Needs no extra memory. |
| `sort_stable(span, less, scratch)` | Equal elements must keep the order they had, as when sorting by a second column. | Borrows room for a copy of the span from `scratch` and returns it before the call ends. |
| `radix_sort(keys, order, scratch)` | The thing you sort by is a `u32` or `u64` and there are thousands of them. | No comparison function: ascending only. Stable. Borrows from `scratch` too. |

The second line of output is what stability buys. Blue comes before red, and inside each team the players are still highest first, because `sort_stable` did not disturb the order the first sort left them in. A plain `sort` by team makes no such promise.

The `scratch` allocator is where a sort gets its temporary memory. The program passes the heap; in a frame loop, pass an [arena's allocator](../2-thinking/02-arenas.md).

### The comparison

`less(x, y)` returns `true` when `x` must come before `y`. The programs here write it as a lambda, a function with no name written where it is used: `[](u32 a, u32 b) { return a < b; }`. Any callable works: sorting and searching are the one place in oat where a lambda, even a capturing one, is the normal thing to pass.

> [!WARNING]
> `less` must return `false` for two elements that are equal. Write `<` or `>`, never `<=` or `>=`. A comparison that says each of two equal elements goes before the other can send `sort` past the end of the array.

Sorting moves elements by copying them, so they must be plain data like any oat element. To sort large structs, sort an array of indices or handles instead and leave the structs where they are.

`sort` takes a `Span`, not an `Array`. Passing the array itself is the mistake everyone makes once:

```cpp fails
Array<u32> a;
sort(a, [](u32 x, u32 y) { return x < y; });
```

GCC answers `no matching function for call to 'sort(oat::Array<unsigned int>&, ...)'`. Write `sort(a.span(), ...)`.

### Sorting one array by another

`radix_sort` sorts numbers, and what you want sorted is rarely only numbers. That is what `order` is for:

![Five depths, 300 120 900 120 45, with the names tree, player, cloud, coin and rock in a second array beside them. After radix_sort the depths read 45 120 120 300 900 and the order array reads 4 1 3 0 2: the position each key came from. Reading the names through order gives rock, player, coin, tree, cloud.](../../images/guide/core-radix-order.svg "`radix_sort` sorts `keys` in place and fills `order` with where each key came from. Index the other array through `order`.")

After the call, `order[i]` is the original position of the key that is now at position `i`. The sprites themselves never move: the loop reads them as `sprite[order[i]]`. Player and coin have the same depth and stay in their original order, because the sort is stable. `order` must be as long as `keys`, which a debug build asserts. If you only want the numbers sorted, pass an empty span, `{}`, as `order`.

## Searching sorted data

A sorted array can be searched by halving: look at the middle, discard the half that cannot hold the answer, repeat. Twenty steps cover a million elements. Two functions do it, and both return a position:

![The sorted array 10 20 30 30 30 40. For the key 30, lower_bound returns position 2, the first 30, and upper_bound returns position 5, one past the last 30. For the key 25, which is not present, both return position 2, where it would be inserted.](../../images/guide/core-bounds.svg "`lower_bound` is the first position whose element is not before the key; `upper_bound` is the first whose element is after it.")

```cpp file=core-algo/src/main.cpp
using namespace oat;

static void show(const char* what, Span<const u32> items) {
  printf("%-16s", what);
  for (u32 v : items) printf(" %u", v);
  printf("\n");
}

int main() {
  Allocator h = heap();
  auto less = [](u32 a, u32 b) { return a < b; };

  // A sorted array stays sorted if every insert goes where lower_bound says.
  Array<u32> sorted;
  OAT_DEFER(sorted.free(h));
  u32 incoming[] = {40, 10, 30, 20, 30, 30};
  for (u32 v : incoming) sorted.insert(lower_bound(sorted.span(), v, less), v, h);
  show("sorted", sorted.span());

  u32 first = lower_bound(sorted.span(), 30u, less);
  u32 past = upper_bound(sorted.span(), 30u, less);
  printf("30 is at [%u, %u): %u of them\n", first, past, past - first);

  u32 at = lower_bound(sorted.span(), 25u, less);
  bool found = at < sorted.len && sorted[at] == 25;
  printf("25 would go at %u; present: %s\n", at, found ? "yes" : "no");

  // Same seed, same numbers, on every machine and every run.
  Rng a = Rng::seeded(4);
  Rng b = Rng::seeded(4);
  Rng c = Rng::seeded(5);
  u32 rolls[3][6];
  for (u32 i = 0; i < 6; ++i) {
    rolls[0][i] = a.range(1, 7);
    rolls[1][i] = b.range(1, 7);
    rolls[2][i] = c.range(1, 7);
  }
  show("seed 4", rolls[0]);
  show("seed 4 again", rolls[1]);
  show("seed 5", rolls[2]);

  // Shuffle: swap each position with a random one at or before it.
  u32 deck[] = {1, 2, 3, 4, 5, 6, 7, 8};
  for (u32 i = 8; i > 1; --i) swap(deck[i - 1], deck[a.range(0, i)]);
  show("shuffled", deck);
  return 0;
}
```

```console run=core-algo
$ ./build/algo
sorted           10 20 30 30 30 40
30 is at [2, 5): 3 of them
25 would go at 2; present: no
seed 4           2 6 3 6 2 4
seed 4 again     2 6 3 6 2 4
seed 5           2 4 4 5 4 5
shuffled         5 8 3 7 2 1 6 4
```

Three uses come out of those two calls:

- **Insert in order.** `a.insert(lower_bound(a.span(), v, less), v, h)` keeps an array sorted as it is filled.
- **Is it there?** `lower_bound` returns a position even when the key is absent, so test it: the position must be inside the array and the element there must equal the key.
- **How many?** `upper_bound - lower_bound` is the number of elements equal to the key.

The span must already be sorted by the same `less` you search with. On unsorted data the functions return a position, and it means nothing.

The key need not have the element's type. To search structs by one field, give `lower_bound` a comparison that takes an element and then a key:

```cpp decl
struct Entry {
  u32 points;
  const char* player;
};

// The first entry with at least `points`, in a span sorted by points.
u32 first_with(Span<const Entry> by_points, u32 points) {
  return lower_bound(by_points, points,
                     [](const Entry& e, u32 key) { return e.points < key; });
}
```

`upper_bound` calls its comparison the other way round, key first: `[](u32 key, const Entry& e) { return key < e.points; }`.

## Hashing

A hash function turns data into a 64-bit number that looks random but is the same every time for the same input. `Map` hashes its keys with the first and the last of these three, and you call them when you write [`KeyTraits`](03-maps-and-sets.md#what-can-be-a-key) for a key of your own:

| Call | What it hashes |
| --- | --- |
| `hash_u64(x)` | One integer. It is `constexpr`, so the compiler can work it out for a constant. |
| `hash_combine(seed, value)` | Folds another integer into a hash you already have. Chain it for each field. |
| `hash_bytes(pointer, size)` | A run of bytes, such as the characters of a string. |

```cpp
// A hash for a struct with two fields.
u64 hash_of_tile = hash_combine(hash_u64(12), 7);

// A hash of some text.
Str name = "potion";
u64 hash_of_name = hash_bytes(name.data(), name.size());
```

Two things to know before you use a hash for anything but a map. The functions are not seeded, so they give the same values in every run: good for tests, and no defence against someone who chooses keys in order to make them collide. And `hash_bytes` gives different values on big-endian machines, the few that store an integer's bytes in the opposite order, so do not store its results in a file that another kind of machine will read.

## Random numbers

`Rng` is a random number generator in 32 bytes of state, with no allocation. The second program above shows the property that matters most. Two generators made from seed 4 produce the same rolls, and a different seed produces different ones.

| Call | What it gives |
| --- | --- |
| `Rng::seeded(seed)` | A generator. The same seed always starts the same sequence. |
| `rng.range(lo, hi)` | A `u32` from `lo` up to but not including `hi`, every value equally likely. `lo` must be less than `hi`: a debug build asserts it. |
| `rng.next_f32()` | An `f32` from 0 up to but not including 1. |
| `rng.next_u64()` | 64 random bits. |

```cpp
Rng rng = Rng::seeded(2024);
u32 die = rng.range(1, 7);                 // 1 to 6
bool critical = rng.next_f32() < 0.25f;    // true one time in four
u32 index = rng.range(0, 10);              // a position in an array of 10
```

A fixed seed is a feature. A level made from seed 2024 is the same level tomorrow, a failing test fails the same way each time, and a replay needs only the seed and the inputs. When you want a different sequence every run, seed from the date and time: [`os::wall_clock()`](../4-os/02-files-and-paths.md) in the OS library.

An `Rng` is a plain struct, and that has one trap. Copying it copies the state, so the copy and the original both produce the same numbers next. Pass it to functions as `Rng&`. A function that takes `Rng` by value rolls the same dice on every call.

It is not shared between threads either: give each thread its own, seeded differently.

> [!CAUTION]
> `Rng` is for gameplay, simulation and tests. Its output can be predicted from a few samples, so never use it for passwords, session tokens, keys or anything else an attacker must not guess. Ask the operating system for those.

## When not to use these

| Situation | Use instead |
| --- | --- |
| A few dozen elements you search once | A loop. Sorting first costs more than it saves. |
| Lookups by key all the time, order never needed | A [`Map`](03-maps-and-sets.md). |
| Data that changes constantly and must stay sorted | Sort when you need the order, not on every insert, unless the array is small. |
| Sorting by a `f32` | `sort` with a lambda. `radix_sort` takes unsigned integers only. |
| Checksums that must match across machines, or protect against tampering | A defined checksum or a cryptographic hash from a library made for it. |

## In short

| Remember | Because |
| --- | --- |
| `sort(a.span(), [](const T& x, const T& y) { return x.key < y.key; })` | A span, and a strict comparison. |
| `sort_stable(span, less, scratch)` to sort by a second column | Ties keep their earlier order. |
| `radix_sort(keys, order, scratch)` for integer keys | `order[i]` is where the key now at `i` came from. |
| `lower_bound` gives the insert position | Test the element there to know whether the key is present. |
| `hash_combine(hash_u64(a), b)` | The body of a `KeyTraits::hash` for two fields. |
| `Rng::seeded(seed)`, `rng.range(lo, hi)` | `hi` is excluded; the same seed repeats the sequence. |
| Pass `Rng&`, never `Rng` | A copy replays the same numbers. |

---

Next: [The operating system](../4-os/README.md)
