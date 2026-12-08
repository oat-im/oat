# Interned strings

Turn names into `Sym` numbers with a `StrTable`, so that comparing two names, or using one as a map key, costs one integer.

Interning means storing each distinct string once and handing out a small number that stands for it. Programs are full of names that are compared far more often than they are printed: item types, asset names, column names, commands. This chapter is about the two types that do it, both in [`oat/str.h`](../../../include/oat/str.h).

## Names as numbers

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-names/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_names LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(names src/main.cpp)
oat_use(names LINT src)
target_precompile_headers(names PRIVATE <stdio.h>)
```

</details>

```cpp file=core-names/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();

  StrTable names = StrTable::create(h);
  OAT_DEFER(names.destroy());

  Sym potion = names.intern("potion");
  Sym arrow = names.intern("arrow");
  Sym again = names.intern("potion");
  printf("potion %u, arrow %u, potion again %u\n", potion.id, arrow.id, again.id);
  printf("same name, same Sym: %s\n", potion == again ? "yes" : "no");

  // A Sym is a number, so it is a cheap map key.
  Map<Sym, u32> stock;
  OAT_DEFER(stock.free(h));
  stock.insert(potion, 3, h);
  stock.insert(arrow, 40, h);
  stock.get_or_insert(names.intern("potion"), h) += 2;

  for (auto& entry : stock) {
    Str name = names.str(entry.key);
    printf("  %-7s x%u\n", name.data(), entry.value);
  }

  // Asking must not add: find() answers without interning.
  Option<Sym> shield = names.find("shield");
  printf("shield is %s; ", shield ? "known" : "unknown");
  printf("the table holds %u names\n", names.len());

  Sym nothing = names.intern("");
  printf("the empty string is Sym %u\n", nothing.id);
  return 0;
}
```

```console run=core-names
$ ./build/names
potion 1, arrow 2, potion again 1
same name, same Sym: yes
  potion  x5
  arrow   x40
shield is unknown; the table holds 2 names
the empty string is Sym 0
```

![A string table with two rows. Interning "potion" copies it into the table's arena and returns Sym 1. Interning "arrow" returns Sym 2. Interning "potion" a second time finds the existing row and returns Sym 1 again without copying anything. Comparing the two potion Syms compares the numbers 1 and 1.](../../images/guide/core-intern.svg "The first `intern` of a string copies it and gives it the next number. Every later one finds the same number.")

A `Sym` is a struct with one `u32` in it. The first time a table sees a string it copies the characters into its own memory and gives them the next number, starting at 1. Every later `intern` of the same characters returns the same number. So within one table, two `Sym`s are equal exactly when their strings are, and `==` on them compares two integers however long the names are.

## The calls

| Call | What it does |
| --- | --- |
| `StrTable::create(h)` | A new table that takes its memory from `h`. |
| `names.intern(s)` | The `Sym` for `s`, adding `s` to the table if it is new. |
| `names.find(s)` | An `Option<Sym>`: the `Sym` if `s` is already in the table, `none` if not. Never adds. |
| `names.str(sym)` | The string for a `Sym`, as a `Str`. |
| `names.len()` | How many distinct strings the table holds. |
| `names.destroy()` | Gives all of the table's memory back. |

`intern` and `destroy` take no allocator. Like an `Arena`, a `StrTable` keeps the allocator it was created with, because a table lives for a long time and is passed around widely.

## What you get

**A four-byte name.** A struct that holds a `Sym` is plain data, 4 bytes for the name, and copying it copies no characters. Compare the `Item` in [Choosing a container](01-choosing-a-container.md#two-together): it is 8 bytes, name and count together.

**A good map key.** `Map<Sym, V>` hashes and compares one integer. `Map<Str, V>` hashes every character of the key on every lookup, and stores a view that something else must keep alive. With a `Sym` key that worry is gone: the key is a number, and the table owns the characters. `intern` itself hashes the characters, so call it once, where a name enters the program, and keep the `Sym`.

**Strings that stay put.** The `Str` that `str(sym)` returns points into the table's arena. It never moves and stays valid until `destroy()`, however many strings are interned after it. Views into a `StrBuf` or an `Array` do not survive growth; these do.

**A zero byte at the end.** The table stores a terminator after each string, so the view from `str()` can go to a C function. The program above passes `name.data()` straight to `%s`. That is not safe for a `Str` in general, so say so in a comment when you rely on it.

## The rules

**`Sym{0}` is the empty string**, in every table. A default `Sym` is therefore a valid one that means "no name", and `intern("")` returns it without storing anything.

**A `Sym` only means something to the table it came from.** Two tables number their strings independently:

```cpp
StrTable items = StrTable::create(h);
StrTable places = StrTable::create(h);
OAT_DEFER(items.destroy());
OAT_DEFER(places.destroy());

Sym potion = items.intern("potion");
Sym cave = places.intern("cave");
bool same = potion == cave;          // true: each is the first string of its table
```

Nothing catches this. Most programs avoid it by having one table for the whole program and passing it by reference to whatever needs names.

**The number is not the name.** Which `Sym` a string gets depends on the order strings were interned in this run. Never write `sym.id` to a file or send it over a network: write the string, and intern it again when you read it back. For the same reason, sorting by `id` gives the order of first appearance, not the alphabet. To sort names, compare `names.str(a) < names.str(b)`.

**A table only grows.** There is no call to remove one string. That is what makes the views permanent, and it means a table is for a vocabulary, not for arbitrary text.

> [!CAUTION]
> Do not intern text that users or the network can make up without limit: chat messages, search queries, the names in every request. Each new string stays in the table until `destroy()`. Intern the vocabulary your program defines, and keep free text in a `StrBuf` or an arena.

**One thread interns.** `intern` changes the table and nothing locks it. A mutex is not enough either: the table's strings live in an [arena](../2-thinking/02-arenas.md), which belongs to the thread that created it, so in a debug build interning a new string from any other thread stops with `Arena used from a thread that does not own it`. Intern on the thread that created the table. Reading with `str` and `find` from several threads is fine only while no thread is interning.

**It is a struct like the others.** Copying a `StrTable` gives two structs that own the same memory. Pass it as `StrTable&`.

## Looking up without adding

`find` exists for input that may be nonsense. A command typed by a user either names something the program knows or it does not, and a wrong one should not become a permanent entry:

```cpp
Map<Sym, u32> stock;
OAT_DEFER(stock.free(h));
stock.insert(names.intern("potion"), 3, h);

Str typed = "potoin";
Option<Sym> item = names.find(typed);
u32* count = item ? stock.find(*item) : nullptr;
if (!count) {
  printf("you have no %.*s\n", static_cast<int>(typed.size()), typed.data());
}
```

`Option<Sym>` is tested like a pointer and read with `*`, as a `Result` is. `typed` is printed with `%.*s` because it did not come from the table.

## When not to intern

| Situation | Use instead |
| --- | --- |
| A string that is used once: a log line, a message to show | `Str` or `StrBuf`. |
| Text without limit from outside the program | A `StrBuf`, or an arena that is reset. |
| A closed set of names known when you write the code | An `enum`. It is checked by the compiler and needs no table. |
| Names that must be freed while the program runs, such as per level | A second table for that lifetime, destroyed as a whole, and care never to mix its `Sym`s with the first table's. |

## In short

| Remember | Because |
| --- | --- |
| `Sym s = names.intern("potion")` | Same string, same `Sym`, for the life of the table. |
| `names.str(s)` | The view is permanent until `destroy()` and ends with a zero byte. |
| `names.find(text)` for untrusted input | It never adds to the table. |
| `Map<Sym, V>` for anything keyed by name | Hashes one integer; the key owns nothing. |
| `Sym{0}` is the empty string | A default `Sym` is "no name". |
| One table, passed by reference | `Sym`s from different tables compare without meaning. |
| Save strings, not ids | Ids depend on interning order. |

---

Next: [Pools, handles and lists](06-pools-and-lists.md)
