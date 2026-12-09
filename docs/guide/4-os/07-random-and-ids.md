# Secure random numbers and ids

Get random numbers nobody can predict from `os::OsRng`, and make version 7 UUIDs with `os::UuidGen`.

`os::OsRng` and `os::UuidGen` are both in [`oat/os/random.h`](../../../include/oat/os/random.h), and both backends have them. This chapter assumes you have read [Choosing a backend](01-backends.md) and, for the ids, [128-bit integers and ids](../3-core/11-wide-integers-and-ids.md).

## Two generators for two jobs

`Rng`, from [Hashing and random numbers](../3-core/10-hashing-and-random.md), works its numbers out from a seed. That is what a game wants: the same seed replays the same level. Working from a seed also means that someone who sees a few of its numbers can work out the ones that follow.

`os::OsRng` takes its numbers from the operating system, which gathers them from sources nobody outside the machine can observe. They cannot be replayed and they cannot be predicted.

![Two generators. Rng::seeded(4) gives 2 6 3 6 2 4 on every run: the seed decides every number, so a level or a test can be replayed, and the numbers can be predicted. OsRng is fed by the operating system's secure generator, a buffer at a time, and serves next_u64, range and UuidGen: its numbers differ on every run and cannot be predicted.](../../images/guide/os-random.svg "`Rng` repeats from its seed. `OsRng` asks the system, and never repeats.")

| The numbers are for | Use |
| --- | --- |
| Gameplay, shuffling, simulation, tests that must repeat | `Rng` |
| Session tokens, keys, password salts, reset codes | `os::OsRng` |
| Ids that other people will see | `os::UuidGen`, which has an `OsRng` inside |
| The seed of an `Rng` that should differ on every run | `Rng::seeded(os_rng.next_u64())` |

## The smallest use

```cpp
os::OsRng rng;
u64 token = rng.next_u64();     // 64 bits nobody can guess
u32 die = rng.range(1, 7);      // 1 to 6, each as likely as the others
```

An `OsRng` needs no seed and nothing to free. It cannot fail: a system that cannot supply random bytes stops the program with an assert, because a program that carries on with predictable "random" numbers is worse off than one that stops.

| Call | What it gives |
| --- | --- |
| `rng.next_u64()`, `next_u32()`, `next_u128()` | That many random bits. |
| `rng.range(lo, hi)` | A number from `lo` up to but not including `hi`. |
| `rng.fill(span)` | Random bytes into a `Span<u8>`: a key, a salt. |
| `rng.clear()` | Erases the bytes it has buffered. |
| `os::random_bytes(span)` | Bytes straight from the system, with no `OsRng`. |

Asking the system costs a system call, so an `OsRng` fetches a buffer of random bytes at a time and hands them out. A byte it has handed out is erased from its buffer.

## Ids

`os::UuidGen` makes version 7 ids: the time in milliseconds, then random bits.

```cpp
os::UuidGen ids;
Uuid a = ids.next();
Uuid b = ids.next();   // b > a, also when both were made in the same millisecond
```

Ids from one generator always increase. When two are made in the same millisecond, or the system clock is set back, the generator does not take the time from the clock: it counts the random part of the last id up by a random step. A list of ids from one generator is therefore already sorted, and none is repeated.

Ids from two generators, on one machine or on two, are ordered by their millisecond only. Within the same millisecond they come in either order, and they still do not collide: there are 74 random bits in each.

## A program with tokens and ids

<details>
<summary>The build file for this program</summary>

```cmake file=os-ids/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_ids LANGUAGES CXX)

include(FetchContent)
if(WIN32)
  set(OAT_BUILD_OS ON)
else()
  set(OAT_BUILD_OS OFF)
  set(OAT_BUILD_POSIX ON)
endif()
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(os-ids src/main.cpp)
oat_use(os-ids os LINT src)
```

</details>

```cpp file=os-ids/src/main.cpp
using namespace oat;

int main() {
  if (!os::init()) return 1;
  os::OsRng rng;

  // A session token: 128 random bits, sent as 32 hex digits.
  char text[40];
  Str token = format_into(text, "%032x", rng.next_u128());
  print("token: %u hex digits\n", token.size());

  // A die. Every face turns up.
  u32 seen[6] = {};
  for (u32 i = 0; i < 600; ++i) seen[rng.range(1, 7) - 1] += 1;
  u32 faces = 0;
  for (u32 count : seen) faces += count > 0;
  print("600 rolls, %u faces seen\n", faces);

  // A thousand ids, made much faster than one a millisecond.
  os::UuidGen ids;
  Uuid first = ids.next();
  Uuid last = first;
  bool increasing = true;
  for (u32 i = 0; i < 1000; ++i) {
    Uuid id = ids.next();
    increasing = increasing && id > last;
    last = id;
  }
  print("1000 ids, each greater than the one before: %s\n", increasing);
  print("version %u\n", first.version());

  // These lines differ on every run.
  print("%s\n%s\n%s\n", token, first, last);
  return 0;
}
```

```console run=os-ids
$ ./build/os-ids
token: 32 hex digits
600 rolls, 6 faces seen
1000 ids, each greater than the one before: true
version 7
...
```

The last three lines are the token and two of the ids. One run printed these lines:

```console
4e093e67b93d9d925a03ff56f8b405e6
01a253cf-c61e-77e6-a8a4-85d1aea65009
01a253cf-c61e-77e6-a8a4-87c1ec6af1cc
```

The two ids start with the same digits. They were made in the same millisecond, so the generator counted the random part up from one to the next.

## Getting it wrong

- **Sharing one generator between threads.** Neither `OsRng` nor `UuidGen` has a lock. Give each thread its own `OsRng` or `UuidGen`, or guard a shared one with a `Mutex` as in [Threads and jobs](03-threads-and-jobs.md).
- **`next_u64() % n`.** Unless `n` is a power of two, some results come up more often than others. `range(0, n)` does not have that fault.
- **A token that is too short.** Use at least 128 bits for anything that grants access. A 32-bit token can be found by trying them all.
- **Treating an id as a secret.** A version 7 id tells its reader when it was made, and ids are written into logs and links. Use an id to name a thing and a token to prove a right to it.
- **Forking.** A child process made with `fork` starts with a copy of the parent's buffer and would hand out the same bytes. Call `rng.clear()` in the child.

## When not to use `OsRng` and `UuidGen`

| Situation | Use instead |
| --- | --- |
| Numbers that must repeat from a seed | `Rng`. |
| Millions of random numbers in a simulation | `Rng`, which is several times faster. |
| An id for something inside one program | A `Handle` or an index. |
| Encrypting or signing | A cryptography library. `OsRng` supplies its keys; it is not a cipher. |

## In short

| You write | It means |
| --- | --- |
| `os::OsRng rng;` | A generator fed by the operating system. No seed, nothing to free. |
| `rng.next_u64()`, `rng.next_u128()` | Bits that cannot be predicted. |
| `rng.range(1, 7)` | 1 to 6, without bias. |
| `rng.fill(bytes)` | A key or a salt. |
| `os::UuidGen ids;` then `ids.next()` | A version 7 id, greater than the last one from `ids`. |
| `Rng::seeded(rng.next_u64())` | A fast generator that differs on every run. |
| One generator for each thread | Neither type locks. |

---

Next: [Terminal UI](../5-tui/README.md)
