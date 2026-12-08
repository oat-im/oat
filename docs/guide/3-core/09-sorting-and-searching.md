# Sorting and searching

Sort an array of structs by any field, break ties by a second field, and find things in sorted data.

`sort`, `sort_stable`, `radix_sort`, `lower_bound` and `upper_bound` are in [`oat/algo.h`](../../../include/oat/algo.h). This chapter assumes you have read [Arrays, rings and bit sets](02-arrays.md).

## What a sort needs

`sort` takes two things:

| Argument | What it is |
| --- | --- |
| A **span** | The elements to sort. A `Span<T>` is a pointer and a length that view elements stored somewhere else. `a.span()` makes one from an `Array`. |
| A **comparison** | A function that takes two elements and returns `true` when the first must come before the second. `sort` calls it to decide the order. |

```cpp
u32 points[] = {70, 90, 40};
sort(Span<u32>(points), [](u32 a, u32 b) { return a < b; });   // 40 70 90
```

The comparison here is a lambda: a function with no name, written where it is used. `[]` starts it, `(u32 a, u32 b)` are its parameters and `{ return a < b; }` is its body. "`a` comes first when it is smaller" sorts from smallest to largest. Write `a > b` and the largest comes first.

There is no `sort` without a comparison, and no member function `a.sort()`.

## Sorting an array of structs

This section sorts a library's books four ways. The program is one `main.cpp`, shown in four parts.

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-sort/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_sort LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(sort src/main.cpp)
oat_use(sort LINT src)
```

</details>

First come the struct and a function that prints a list of books:

```cpp file=core-sort/src/main.cpp
using namespace oat;

struct Book {
  Str title;
  Str author;
  u32 year;
};

static void show(const char* what, Span<const Book> books) {
  print("%s\n", what);
  for (const Book& b : books) {
    print("  %u  %-17s %s\n", b.year, b.title, b.author);
  }
}
```

`show` passes each `Str` to `%s` itself, and `print` writes exactly `size()` bytes of it. [Printing and formatting](05-printing.md) has the directives.

### By one field

```cpp file=core-sort/src/main.cpp append
int main() {
  Allocator h = heap();

  Array<Book> books;
  OAT_DEFER(books.free(h));
  books.push({"The Hobbit", "Tolkien", 1937}, h);
  books.push({"Emma", "Austen", 1815}, h);
  books.push({"The Silmarillion", "Tolkien", 1977}, h);
  books.push({"Persuasion", "Austen", 1817}, h);
  books.push({"Dracula", "Stoker", 1897}, h);

  // Oldest first.
  sort(books.span(), [](const Book& a, const Book& b) { return a.year < b.year; });
  show("by year", books.span());

  // A comparison can have a name.
  auto by_title = [](const Book& a, const Book& b) { return a.title < b.title; };
  sort(books.span(), by_title);
  show("by title", books.span());
```

| Piece | What it is |
| --- | --- |
| `books.span()` | The elements of the array. `sort` moves them around inside the array; it makes no copy. |
| `const Book& a, const Book& b` | Two elements. `sort` chooses which two, many times over. |
| `return a.year < b.year;` | The order: `a` goes first when its year is smaller. To sort by another field, compare that field. |
| `auto by_title = [](...) {...};` | The same kind of lambda, stored in a variable so that it has a name and can be used twice. |

`<` on two `Str` compares the text byte by byte, which is alphabetical order for plain English text, with every capital letter before every small one.

### By two fields

To sort by author, and by year among the books of one author, compare the second field only when the first is equal:

```cpp file=core-sort/src/main.cpp append

  sort(books.span(), [](const Book& a, const Book& b) {
    if (a.author != b.author) return a.author < b.author;
    return a.year < b.year;
  });
  show("by author, then year", books.span());
```

Comparing the first field and then the second is the way to sort by more than one thing. It works for any number of fields: test each for "not equal" in turn and compare the first that differs.

### Ties, and `sort_stable`

Two elements **tie** when the comparison puts neither before the other: two books by Austen, when sorting by author alone. `sort` leaves ties in whatever order they happen to end up in. `sort_stable` leaves them in the order they were in before the call.

Two sorts can therefore do the work of one two-field comparison. To get "by author, newest first", the first sort below puts the newest first, and the `sort_stable` by author after it does not disturb that order within one author:

```cpp file=core-sort/src/main.cpp append

  sort(books.span(), [](const Book& a, const Book& b) { return a.year > b.year; });
  auto by_author = [](const Book& a, const Book& b) { return a.author < b.author; };
  sort_stable(books.span(), by_author, h);
  show("by author, newest first", books.span());
  return 0;
}
```

```console run=core-sort
$ ./build/sort
by year
  1815  Emma              Austen
  1817  Persuasion        Austen
  1897  Dracula           Stoker
  1937  The Hobbit        Tolkien
  1977  The Silmarillion  Tolkien
by title
  1897  Dracula           Stoker
  1815  Emma              Austen
  1817  Persuasion        Austen
  1937  The Hobbit        Tolkien
  1977  The Silmarillion  Tolkien
by author, then year
  1815  Emma              Austen
  1817  Persuasion        Austen
  1897  Dracula           Stoker
  1937  The Hobbit        Tolkien
  1977  The Silmarillion  Tolkien
by author, newest first
  1817  Persuasion        Austen
  1815  Emma              Austen
  1897  Dracula           Stoker
  1977  The Silmarillion  Tolkien
  1937  The Hobbit        Tolkien
```

`sort_stable` takes one more argument, an allocator. It needs room for a copy of the span while it works, takes it from that allocator and gives it back before it returns. The program passes the heap. In a frame loop, pass an [arena's allocator](../2-thinking/02-arenas.md).

Use `sort_stable` when the earlier order is something you cannot recompute in the comparison: the order the user dragged rows into, or the order lines had in a file. When both orders are fields of the element, one `sort` with a two-field comparison is less work.

## Rules for the comparison

> [!WARNING]
> The comparison must return `false` for two elements that are equal. Write `<` or `>`, never `<=` or `>=`. A comparison that says each of two equal elements goes before the other can send `sort` past the end of the array.

It must also give the same answer every time for the same two elements. A comparison that reads something that changes during the sort, such as a random number, can also send `sort` past the end of the array.

Any callable works as a comparison, a capturing lambda included. Sorting and searching are the one place in oat where a lambda is the normal thing to pass.

## What can be sorted

`sort` takes a `Span`, so it sorts an `Array`, a `FixedArray`, a plain C array or part of any of them:

```cpp
Array<u32> a;
OAT_DEFER(a.free(h));
u32 values[] = {5, 3, 9, 1, 7, 2};
a.push_many(values, h);
auto less = [](u32 x, u32 y) { return x < y; };

sort(a.span(), less);                 // the whole array
sort(a.span().first(3), less);        // only the first three elements
sort(Span<u32>(values), less);        // a C array
```

Passing the array itself does not compile:

```cpp fails
Array<u32> a;
sort(a, [](u32 x, u32 y) { return x < y; });
```

GCC answers `no matching function for call to 'sort(oat::Array<unsigned int>&, ...)'`. Write `sort(a.span(), ...)`.

Sorting moves elements by copying them, so they must be plain data like any oat element. To sort large structs, sort an array of indices or handles instead and leave the structs where they are.

A `Map` cannot be sorted, because it keeps its pairs where their hashes put them. Copy its keys into an `Array` and sort that.

## Integer keys in bulk: `radix_sort`

`radix_sort` is a faster sort for one case: the thing you sort by is a `u32` or a `u64`, and there are thousands of them. It takes no comparison and sorts from smallest to largest only. Skip this section until a sort shows up in a profile.

`radix_sort` sorts an array of numbers, the keys. What you want sorted is rarely only numbers, so it also fills a second array, `order`, that says where each key came from:

![Five depths, 300 120 900 120 45, with the names tree, player, cloud, coin and rock in a second array beside them. After radix_sort the depths read 45 120 120 300 900 and the order array reads 4 1 3 0 2: the position each key came from. Reading the names through order gives rock, player, coin, tree, cloud.](../../images/guide/core-radix-order.svg "`radix_sort` sorts `keys` in place and fills `order` with where each key came from. Index the other array through `order`.")

```cpp
// Sprites to draw, and how far each is from the camera.
const char* sprite[] = {"tree", "player", "cloud", "coin", "rock"};
u32 depth[] = {300, 120, 900, 120, 45};
u32 order[5];
radix_sort(Span<u32>(depth), Span<u32>(order), h);

// Nearest first: rock, player, coin, tree, cloud.
for (u32 i = 0; i < 5; ++i) print("%s at %u\n", sprite[order[i]], depth[i]);
```

After the call, `depth` is sorted and `order[i]` is the original position of the key that is now at position `i`. The sprites never move: the loop reads them as `sprite[order[i]]`. Player and coin have the same depth and stay in their original order, because the sort is stable.

`order` must be as long as `keys`, which a debug build asserts. To sort only the numbers, pass an empty span, `{}`, as `order`. The last argument is an allocator for temporary memory, as with `sort_stable`.

## The three sorts

| Call | Use it when | Notes |
| --- | --- | --- |
| `sort(span, less)` | Nearly always. | Ties come out in any order. Needs no extra memory. |
| `sort_stable(span, less, scratch)` | Ties must keep the order they had. | Borrows room for a copy of the span from `scratch`. |
| `radix_sort(keys, order, scratch)` | Thousands of `u32` or `u64` keys. | No comparison: ascending only. Stable. Borrows from `scratch`. |

## Searching sorted data

A sorted array can be searched by halving: look at the middle, discard the half that cannot hold the answer, repeat. Twenty steps cover a million elements. Two functions do it. Each takes a sorted span, a key to look for and the comparison the span was sorted with, and returns a position:

![The sorted array 10 20 30 30 30 40. For the key 30, lower_bound returns position 2, the first 30, and upper_bound returns position 5, one past the last 30. For the key 25, which is not present, both return position 2, where it would be inserted.](../../images/guide/core-bounds.svg "`lower_bound` is the first position whose element is not before the key; `upper_bound` is the first whose element is after it.")

| Call | The position it returns |
| --- | --- |
| `lower_bound(span, key, less)` | The first element that is not before `key`. If `key` is present, this is the first one. |
| `upper_bound(span, key, less)` | The first element that is after `key`. If `key` is present, this is one past the last one. |

Both return a position even when the key is absent: the place where it would be inserted. If every element is before the key, that position is the length of the span.

<details>
<summary>The build file for this program</summary>

```cmake file=core-search/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_search LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(search src/main.cpp)
oat_use(search LINT src)
```

</details>

The next program does three things with `lower_bound` and `upper_bound`. First it keeps an array sorted while filling it, by inserting each value where `lower_bound` says:

```cpp file=core-search/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();
  auto less = [](u32 a, u32 b) { return a < b; };

  Array<u32> sorted;
  OAT_DEFER(sorted.free(h));
  u32 incoming[] = {40, 10, 30, 20, 30, 30};
  for (u32 v : incoming) sorted.insert(lower_bound(sorted.span(), v, less), v, h);

  print("sorted:");
  for (u32 v : sorted) print(" %u", v);
  print("\n");
```

Then it counts how many elements equal 30, which is the distance between the two positions:

```cpp file=core-search/src/main.cpp append

  u32 first = lower_bound(sorted.span(), 30u, less);
  u32 past = upper_bound(sorted.span(), 30u, less);
  print("30 is at [%u, %u): %u of them\n", first, past, past - first);
```

Last it asks whether 25 is there. `lower_bound` returns a position either way, so the program tests it: the position must be inside the array, and the element there must equal the key.

```cpp file=core-search/src/main.cpp append

  u32 at = lower_bound(sorted.span(), 25u, less);
  bool found = at < sorted.len && sorted[at] == 25;
  print("25 would go at %u; present: %s\n", at, found ? "yes" : "no");
  return 0;
}
```

```console run=core-search
$ ./build/search
sorted: 10 20 30 30 30 40
30 is at [2, 5): 3 of them
25 would go at 2; present: no
```

The span must already be sorted by the same comparison you search with. On unsorted data the functions return a position, and it means nothing.

### Searching structs by one field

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

## When not to sort or search

| Situation | Use instead |
| --- | --- |
| A few dozen elements you search once | A loop. Sorting first costs more than it saves. |
| Lookups by key all the time, order never needed | A [`Map`](03-maps-and-sets.md). |
| Data that changes constantly and must stay sorted | Sort when you need the order, not on every insert, unless the array is small. |
| Sorting by a `f32` | `sort` with a lambda. `radix_sort` takes unsigned integers only. |

## In short

| Remember | Because |
| --- | --- |
| `sort(a.span(), [](const T& x, const T& y) { return x.field < y.field; })` | A span, and a comparison that says when `x` goes first. |
| `<` or `>`, never `<=` or `>=` | Equal elements must compare `false` both ways. |
| `if (x.a != y.a) return x.a < y.a; return x.b < y.b;` | Sorts by `a`, then by `b`. |
| `sort_stable(span, less, scratch)` | Ties keep their earlier order. |
| `radix_sort(keys, order, scratch)` for integer keys in bulk | `order[i]` is where the key now at `i` came from. |
| `lower_bound(span, key, less)` gives the insert position | Test the element there to know whether the key is present. |
| `upper_bound - lower_bound` | How many elements equal the key. |

---

Next: [Hashing and random numbers](10-hashing-and-random.md)
