# Hashing and random numbers

Hash your own key types for a `Map`, and draw random numbers that repeat from a seed.

The hash functions and `Rng` are in [`oat/algo.h`](../../../include/oat/algo.h). The two halves of this chapter are independent: read the one you need.

## What a hash is

A hash function turns data into a 64-bit number. Two properties make it useful:

- The same input always gives the same number.
- Inputs that differ, even slightly, give numbers that look unrelated.

A `Map` uses the number to pick where a key is stored, which is how it finds a key without searching: [Maps and sets](03-maps-and-sets.md#how-it-finds-things) shows the mechanism. You call the hash functions yourself in one situation: when a `Map` cannot hash your key type and asks you to say how.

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

## A hash for a key of your own

A map key that is a struct with padding or a float needs a `KeyTraits`: two functions that tell the map how to hash the key and how to compare two of them. The hash is `hash_u64` of the first field, with `hash_combine` for each field after it:

```cpp decl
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
```

There is one rule: two keys that `eq` calls equal must get the same hash. Hashing exactly the fields that `eq` compares keeps that rule. [What can be a key](03-maps-and-sets.md#what-can-be-a-key) has the whole program.

## What these hashes are not for

`hash_u64`, `hash_combine` and `hash_bytes` are not seeded, so they give the same values in every run. That is good for tests, but it is no defence against someone who chooses keys in order to make them collide.

`hash_bytes` gives different values on big-endian machines, the few that store an integer's bytes in the opposite order. Do not store its results in a file that another kind of machine will read.

None of these functions is a checksum or a cryptographic hash. For data that must be checked against tampering, use a library made for it.

## Random numbers

`Rng` is a random number generator. It is a struct of 32 bytes with no allocation. You make one from a **seed**, a number that selects the sequence, and then ask it for numbers:

```cpp
Rng rng = Rng::seeded(2024);
u32 die = rng.range(1, 7);                 // 1 to 6
bool critical = rng.next_f32() < 0.25f;    // true one time in four
u32 index = rng.range(0, 10);              // a position in an array of 10
```

| Call | What it gives |
| --- | --- |
| `Rng::seeded(seed)` | A generator. The same seed always starts the same sequence. |
| `rng.range(lo, hi)` | A `u32` from `lo` up to but not including `hi`, every value equally likely. `lo` must be less than `hi`: a debug build asserts it. |
| `rng.next_f32()` | An `f32` from 0 up to but not including 1. |
| `rng.next_u64()` | 64 random bits. |

## The same seed gives the same numbers

![Three rows of six dice rolls. The two rows from generators seeded with 4 are identical: 2 6 3 6 2 4. The row from a generator seeded with 5 differs: 2 4 4 5 4 5.](../../images/guide/core-seed.svg "The sequence depends on the seed and on nothing else.")

<details>
<summary>The build file for this program</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-random/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_random LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(random src/main.cpp)
oat_use(random LINT src)
```

</details>

The program rolls six dice from each of three generators. Two have the same seed:

```cpp file=core-random/src/main.cpp
using namespace oat;

static void show(const char* what, Span<const u32> items) {
  print("%-13s", what);
  for (u32 v : items) print(" %u", v);
  print("\n");
}

int main() {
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
```

Then it shuffles a deck of eight cards. A shuffle walks from the last position to the second and swaps each with a random position at or before it:

```cpp file=core-random/src/main.cpp append

  u32 deck[] = {1, 2, 3, 4, 5, 6, 7, 8};
  for (u32 i = 8; i > 1; --i) swap(deck[i - 1], deck[a.range(0, i)]);
  show("shuffled", deck);
  return 0;
}
```

```console run=core-random
$ ./build/random
seed 4        2 6 3 6 2 4
seed 4 again  2 6 3 6 2 4
seed 5        2 4 4 5 4 5
shuffled      5 8 3 7 2 1 6 4
```

The output is the same on every machine and in every run. That is what a seed is for: a level made from seed 2024 is the same level tomorrow, a failing test fails the same way each time, and a replay needs only the seed and the inputs.

When you want a different sequence every run, seed from the date and time: [`os::wall_clock()`](../4-os/02-files-and-paths.md) in the OS library.

## Pass it by reference

An `Rng` is a plain struct, and that has one trap. Copying it copies its state, so the copy and the original both produce the same numbers next. A function that takes `Rng` by value rolls the same dice on every call:

```cpp decl
u32 roll_wrong(Rng rng) { return rng.range(1, 7); }   // a copy: the caller's Rng does not advance
u32 roll(Rng& rng) { return rng.range(1, 7); }        // the caller's Rng: each call gives the next number
```

Do not share one `Rng` between threads either. Give each thread its own, seeded differently.

> [!CAUTION]
> `Rng` is for gameplay, simulation and tests. Its output can be predicted from a few samples, so never use it for passwords, session tokens, keys or anything else an attacker must not guess. Those come from `os::OsRng`, in [Secure random numbers and ids](../4-os/07-random-and-ids.md).

## When not to use these hashes or `Rng`

| Situation | Use instead |
| --- | --- |
| A map key that is an integer, a `Sym`, a `Handle` or a struct of those without padding | Nothing: the map hashes it already. |
| Checksums that must match across machines, or protect against tampering | A defined checksum or a cryptographic hash from a library made for it. |
| Secrets | `os::OsRng`. |

## In short

| Remember | Because |
| --- | --- |
| `hash_combine(hash_u64(a), b)` | The body of a `KeyTraits::hash` for two fields. |
| Hash the fields that `eq` compares | Equal keys must hash the same. |
| `hash_bytes(s.data(), s.size())` | The hash of a string's characters. |
| `Rng::seeded(seed)` | The same seed repeats the sequence, on every machine. |
| `rng.range(lo, hi)` | `hi` is excluded: `range(1, 7)` is a die. |
| Pass `Rng&`, never `Rng` | A copy replays the same numbers. |
| Not for secrets | The output can be predicted. |

---

Next: [128-bit integers and ids](11-wide-integers-and-ids.md)
