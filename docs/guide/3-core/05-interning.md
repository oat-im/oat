# Interned strings

Store each name once in a `StrTable` and pass a number, a `Sym`, in its place, so that comparing two names compares two integers.

The two types are in [`oat/str.h`](../../../include/oat/str.h). This chapter assumes [Strings and text](04-strings.md) and [Maps and sets](03-maps-and-sets.md).

## The problem

A game has items, and every item has a kind: `"potion"`, `"arrow"`, `"gem"`. The same few names appear in thousands of structs and are compared all the time. Keeping the name in each struct as text has three costs:

| With a `Str` in every struct | What it costs |
| --- | --- |
| The struct holds a pointer and a length. | 16 bytes for each name, and the characters must be kept alive somewhere else for as long as the struct is. |
| `a.kind == b.kind` | Compares the characters one by one. |
| `Map<Str, V>` | Reads every character of the key on every lookup, to hash it. |

## The idea

Keep one copy of each distinct name in a table and number them. Then pass the number around.

![A string table with two rows. Interning "potion" copies it into the table's arena and returns Sym 1. Interning "arrow" returns Sym 2. Interning "potion" a second time finds the existing row and returns Sym 1 again without copying anything. Comparing the two potion Syms compares the numbers 1 and 1.](../../images/guide/core-intern.svg "The first `intern` of a string copies it and gives it the next number. Every later one finds the same number.")

| Term | What it is |
| --- | --- |
| `StrTable` | The table. It owns one copy of every string it has been given, and numbers them 1, 2, 3 in the order they first arrived. |
| `Sym` | One of those numbers: a struct with a single `u32`, `id`. Short for symbol. |
| To intern a string | To ask the table for the string's `Sym`. If the table has not seen the string before, it copies it and gives it the next number. If it has, it returns the number the string already has. |

Two rules follow from this and are the reason to use it:

- The same text always gets the same `Sym` from one table. So two `Sym`s are equal exactly when their strings are, and `==` compares two integers however long the names are.
- The table can turn a `Sym` back into its text at any time.

## A program, in four parts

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
  GIT_TAG        v0.2.6)
FetchContent_MakeAvailable(oat)

add_executable(names src/main.cpp)
oat_use(names LINT src)
target_precompile_headers(names PRIVATE <stdio.h>)
```

</details>

### Make a table and intern into it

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
```

| Call | What it does |
| --- | --- |
| `StrTable::create(h)` | Makes an empty table that takes its memory from `h`. |
| `names.destroy()` | Gives all of the table's memory back. `OAT_DEFER` runs it when `main` ends. |
| `names.intern("potion")` | The first time: copies the six characters into the table and returns `Sym{1}`. The third line of interning finds them there and returns `Sym{1}` again. |
| `potion == again` | Compares the two `id`s. |

`intern` and `destroy` take no allocator. A table remembers the one it was created with, as an [arena](../2-thinking/02-arenas.md) does.

### Get the text back

```cpp file=core-names/src/main.cpp append

  Str text = names.str(arrow);
  printf("Sym %u is \"%.*s\", %u names in the table\n", arrow.id,
         static_cast<int>(text.size()), text.data(), names.len());
```

`names.str(sym)` returns the text for a `Sym` as a `Str`. The `Str` is a view of the table's copy. That copy never moves, so the view is good until `destroy()`, however many strings are interned after it.

### Use a `Sym` as a field and as a key

```cpp file=core-names/src/main.cpp append

  // How many of each kind of item the shop has.
  Map<Sym, u32> stock;
  OAT_DEFER(stock.free(h));
  stock.insert(potion, 3, h);
  stock.insert(arrow, 40, h);
  stock.get_or_insert(names.intern("potion"), h) += 2;

  for (auto& entry : stock) {
    Str name = names.str(entry.key);
    printf("  %-7.*s x%u\n", static_cast<int>(name.size()), name.data(),
           entry.value);
  }
```

A `Sym` is four bytes of plain data, so it can be a struct field or a map key like any integer. `Map<Sym, u32>` hashes and compares one number for each lookup. The third `insert` line interns `"potion"` again, gets the same `Sym` and so adds to the same entry.

To print a name, the loop asks the table for the text. The map holds only numbers.

### Ask without adding

```cpp file=core-names/src/main.cpp append

  Option<Sym> shield = names.find("shield");
  printf("shield is %s; ", shield ? "known" : "unknown");
  printf("the table still holds %u names\n", names.len());

  Sym nothing = names.intern("");
  printf("the empty string is Sym %u\n", nothing.id);
  return 0;
}
```

`names.find(text)` looks a string up and never adds it. It returns an `Option<Sym>`: test it like a pointer, and read the `Sym` with `*`. Use it for text that may be nonsense, such as a command a user typed, so that a typing mistake does not become a permanent entry.

The empty string is always `Sym{0}`, in every table, and takes no room. A `Sym` you never assigned is therefore a valid one that means "no name".

```console run=core-names
$ ./build/names
potion 1, arrow 2, potion again 1
same name, same Sym: yes
Sym 2 is "arrow", 2 names in the table
  potion  x5
  arrow   x40
shield is unknown; the table still holds 2 names
the empty string is Sym 0
```

## The calls

| Call | What it does |
| --- | --- |
| `StrTable::create(h)` | A new table that takes its memory from `h`. |
| `names.intern(s)` | The `Sym` for `s`, adding `s` to the table if it is new. |
| `names.find(s)` | An `Option<Sym>`: the `Sym` if `s` is already in the table, `none` if not. Never adds. |
| `names.str(sym)` | The text for a `Sym`, as a `Str`. |
| `names.len()` | How many distinct strings the table holds. |
| `names.destroy()` | Gives all of the table's memory back. |

## Where to intern

`intern` reads every character of its argument to find it in the table. The saving comes afterwards, each time the `Sym` is compared, copied or hashed in place of the text. So intern a name once, at the point where it enters the program, and keep the `Sym`:

```cpp decl
struct Item {
  Sym kind;
  u32 count;
};

// Called for each line of a save file: the name becomes a Sym here, once.
Item read_item(Str kind, u32 count, StrTable& names) {
  return Item{names.intern(kind), count};
}

// Called every frame: no text is touched.
u32 count_of(Span<const Item> items, Sym kind) {
  u32 n = 0;
  for (const Item& it : items)
    if (it.kind == kind) n += it.count;
  return n;
}
```

Most programs have one table for the whole program, created at start-up and passed as `StrTable&` to whatever reads names.

## Rules

**A `Sym` only means something to the table it came from.** Two tables number their strings independently, so the first string of each is `Sym{1}`:

```cpp
StrTable items = StrTable::create(h);
StrTable places = StrTable::create(h);
OAT_DEFER(items.destroy());
OAT_DEFER(places.destroy());

Sym potion = items.intern("potion");
Sym cave = places.intern("cave");
bool same = potion == cave;          // true, and meaningless
```

Nothing catches this. One table for the program avoids it.

**Do not save `sym.id`.** Which number a string gets depends on the order strings were interned in this run. Never write `sym.id` to a file or send it over a network. Write the text, and intern it again when you read it back.

**Sorting by `id` is not alphabetical.** It is the order of first appearance. To sort names, compare their text: `names.str(a) < names.str(b)`.

**A table only grows.** There is no call to remove one string. That is what keeps the views from `str()` good, and it means a table is for a vocabulary, not for arbitrary text.

> [!CAUTION]
> Do not intern text that users or the network can make up without limit: chat messages, search queries, the names in every request. Each new string stays in the table until `destroy()`. Intern the vocabulary your program defines, and keep free text in a `StrBuf` or an arena.

**One thread interns.** `intern` changes the table and nothing locks it. A mutex is not enough either: the table's strings are in an arena, which belongs to the thread that created it, so in a debug build interning a new string from any other thread stops with `Arena used from a thread that does not own it`. Intern on the thread that created the table. Reading with `str` and `find` from several threads is fine only while no thread is interning.

**Pass the table by reference.** Copying a `StrTable` gives two structs that own the same memory. Pass it as `StrTable&`.

**The text from `str()` ends with a zero byte.** The table stores a terminator after each string, so `names.str(sym).data()` can go to a C function or to `%s`. That is not true of a `Str` in general, so say so in a comment where you rely on it.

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
| `Sym s = names.intern("potion")` | Same text, same `Sym`, for the life of the table. |
| `names.str(s)` | The text back. The view is good until `destroy()`. |
| `names.find(text)` for input that may be wrong | It never adds to the table. |
| `Map<Sym, V>` for anything keyed by name | Hashes one integer; the key owns nothing. |
| Intern once, where the name enters the program | `intern` reads the characters; comparing `Sym`s does not. |
| One table, passed by reference | `Sym`s from different tables compare without meaning. |
| Save text, not ids | Ids depend on interning order. |

---

Next: [Pools and handles](06-pools-and-handles.md)
