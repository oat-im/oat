# Lists

Put pool elements in an order of your own, or in a group, with an `IntrusiveList` that allocates nothing.

`IntrusiveList` is in [`oat/pool.h`](../../../include/oat/pool.h). It is oat's only linked list. This chapter assumes you have read [Pools and handles](07-pools-and-handles.md).

## What a linked list is

In a linked list every element knows its two neighbours: it holds a pointer to the one before it and a pointer to the one after. The list itself holds a pointer to the first element and one to the last.

| Compared with an `Array` | A linked list |
| --- | --- |
| Insert or remove in the middle | Changes the pointers of the neighbours. No other element is touched, however long the list is. |
| Walk from start to end | Follows a pointer for each step, which is slower than stepping through one block of memory. |
| The element at position 5 | Not available. You walk there. |
| Length | Not stored. |

Use a list when elements join and leave the middle of a sequence all the time, and the order is one you maintain by hand: a turn order, a draw order, a queue that things jump.

## What intrusive means

Most linked lists allocate a small node for each element. The node holds the two pointers and the element, or a pointer to it.

An intrusive list has no nodes of its own. The two pointers are fields of the element. They get there by inheritance: the element's struct derives from `ListNode<>`, which is exactly those two pointers and nothing else.

![Three units in a pool: knight, archer and mage. Each has a prev and a next pointer inside it, next to its name and hp. The list is a head pointer to the knight and a tail pointer to the mage; the next pointers lead knight to archer to mage, and the prev pointers lead back. No memory is used outside the units and the two pointers of the list.](../../images/guide/core-list.svg "The links are fields of the elements. The list itself is two pointers.")

Four things follow from keeping the links in the element:

| Because the links are in the element | It means |
| --- | --- |
| Adding to a list allocates nothing. | No `push_back` takes an allocator. |
| The list does not own or store the elements. | They live somewhere else, and you create and remove them there. |
| The neighbours point at the element's address. | The element must not move while it is in a list. A `Pool` element qualifies. An `Array` element does not. |
| An element has one pair of links. | It can be in one list at a time. A second list needs a second pair: see [Two lists at once](#two-lists-at-once). |

## One list

Units in a turn-based game take turns in an order the game keeps changing. The units are in a `Pool`; the order is a list.

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-list/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_list LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(list src/main.cpp)
oat_use(list LINT src)
```

</details>

### The element derives from `ListNode<>`

```cpp file=core-list/src/main.cpp
using namespace oat;

struct Unit : ListNode<> {
  const char* name;
  i32 hp;
};

static void show(const char* what, IntrusiveList<Unit>& list) {
  print("%s:", what);
  for (Unit& u : list) print(" %s", u.name);
  print("\n");
}
```

`: ListNode<>` gives every `Unit` a `prev` and a `next` pointer. You never read or write them: the list does. `IntrusiveList<Unit>` is the list type for units, and a range-`for` over it yields the units in list order.

### Create the elements, then link them

```cpp file=core-list/src/main.cpp append

int main() {
  Allocator h = heap();

  Pool<Unit> units;
  OAT_DEFER(units.free(h));
  IntrusiveList<Unit> turn_order;

  const char* names[] = {"knight", "archer", "mage", "thief"};
  i32 hp[] = {30, 20, 12, 15};
  Handle<Unit> handles[4];
  for (u32 i = 0; i < 4; ++i) {
    Unit u;
    u.name = names[i];
    u.hp = hp[i];
    handles[i] = units.add(u, h);
    turn_order.push_back(*units.get(handles[i]));
  }
  show("turn order", turn_order);
```

Each unit is made in two steps: it goes into the pool first, and then the pool's copy is linked into the list.

| Step | What it does |
| --- | --- |
| `handles[i] = units.add(u, h);` | Copies `u` into the pool. The pool's copy is the unit from now on. |
| `turn_order.push_back(*units.get(handles[i]));` | Links the pool's copy at the end of the list. `units.get(...)` returns a pointer to it and `*` turns that into the reference `push_back` takes. |

Linking the local `u` would be wrong. It is a different object from the pool's copy, and it is gone at the end of the loop body.

`IntrusiveList<Unit> turn_order;` needs no `create` and no `free`. It is two pointers, both null while the list is empty.

### Move and remove

```cpp file=core-list/src/main.cpp append

  // The thief jumps the queue.
  Unit& thief = *units.get(handles[3]);
  turn_order.remove(thief);
  turn_order.push_front(thief);
  show("thief first", turn_order);

  // The archer leaves the game: out of the list first, then out of the pool.
  turn_order.remove(*units.get(handles[1]));
  units.remove(handles[1]);
  show("archer gone", turn_order);

  print("first to act: %s\n", turn_order.front()->name);
  return 0;
}
```

```console run=core-list
$ ./build/list
turn order: knight archer mage thief
thief first: thief knight archer mage
archer gone: thief knight mage
first to act: thief
```

To move an element, remove it and push it again. Both steps change a few pointers and touch no other unit.

An element that leaves the pool must leave the list first. `units.remove` empties the slot, but the list does not know about the pool: its neighbours would still point at the slot.

## The `IntrusiveList` calls

| Call | What it does |
| --- | --- |
| `list.push_back(item)`, `list.push_front(item)` | Links `item` at the end or at the start. `item` is the element itself, by reference, not a handle. |
| `list.remove(item)` | Unlinks `item`. It must be in this list. |
| `list.front()`, `list.back()` | A pointer to the first or last element, or `nullptr` when the list is empty. |
| `list.is_empty()` | Whether the list has no elements. |
| `for (T& item : list)` | Walks in list order. Removing the element the walk is at is safe. |

There is no insert in the middle, no length and no access by position.

## Two lists at once

Some units are also on fire, and the game wants to walk only those. That is a second list, and a unit can be in both at the same moment, so it needs two pairs of links.

Deriving from `ListNode<>` twice is not allowed in C++: a struct cannot have the same base twice. `ListNode` therefore takes a **tag**: a type that exists only to make two `ListNode`s different types. You declare an empty struct for each list and never define it.

```cpp file=core-list/src/main.cpp
using namespace oat;

// One tag for each list a Unit can be in at the same time.
struct InTurnOrder;
struct OnFire;

struct Unit : ListNode<InTurnOrder>, ListNode<OnFire> {
  const char* name;
  i32 hp;
};
```

| Piece | What it is |
| --- | --- |
| `struct InTurnOrder;` | A name and nothing else. It is never given a body. |
| `ListNode<InTurnOrder>` | One pair of links, for the turn order. |
| `ListNode<OnFire>` | A second pair, for the units on fire. |
| `IntrusiveList<Unit, InTurnOrder>` | A list that uses the first pair. |
| `IntrusiveList<Unit, OnFire>` | A list that uses the second pair. |

The `main` of this second program uses the two lists independently:

```cpp file=core-list/src/main.cpp append

int main() {
  Allocator h = heap();

  Pool<Unit> units;
  OAT_DEFER(units.free(h));
  IntrusiveList<Unit, InTurnOrder> turn_order;
  IntrusiveList<Unit, OnFire> burning;

  const char* names[] = {"knight", "archer", "mage", "thief"};
  i32 hp[] = {30, 20, 12, 15};
  Handle<Unit> handles[4];
  for (u32 i = 0; i < 4; ++i) {
    Unit u;
    u.name = names[i];
    u.hp = hp[i];
    handles[i] = units.add(u, h);
    turn_order.push_back(*units.get(handles[i]));
  }

  // The archer and the mage catch fire. Both stay in the turn order.
  burning.push_back(*units.get(handles[1]));
  burning.push_back(*units.get(handles[2]));

  // Fire costs 5 hp. A unit below 10 falls over, which puts the fire out.
  for (Unit& u : burning) {
    u.hp -= 5;
    if (u.hp < 10) burning.remove(u);
  }
  print("still burning:");
  for (Unit& u : burning) print(" %s (hp %d)", u.name, u.hp);
  print("\n");

  // Leaving the game: out of every list first, then out of the pool.
  Unit& archer = *units.get(handles[1]);
  turn_order.remove(archer);
  burning.remove(archer);
  units.remove(handles[1]);

  print("turn order:");
  for (Unit& u : turn_order) print(" %s", u.name);
  print("\nanything burning: %s\n", burning.is_empty() ? "no" : "yes");
  return 0;
}
```

```console run=core-list
$ ./build/list
still burning: archer (hp 15)
turn order: knight mage thief
anything burning: no
```

The fire loop removes the mage from `burning` while walking it, which is safe. The mage stays in `turn_order`: the two lists share the units and nothing else.

With a single list the tag is left out, as in the first program: `ListNode<>` and `IntrusiveList<Unit>`.

## Rules

The list is made of pointers into your elements, and it checks little. These are the ways to break it:

| Rule | What happens otherwise |
| --- | --- |
| Elements must not move while linked. Link `*pool.get(handle)`, never an `Array` element or a local copy. | The neighbours point at where the element used to be. |
| Unlink an element from every list before removing it from the pool. | The list still leads to the empty slot, and later to whatever is put there. |
| `remove(item)` only an element that is in that list. | The list's ends are corrupted. Nothing checks this. |
| An element is in at most one list for each `ListNode` it derives from. | A debug build asserts `node is already in a list`, except when the element is alone in another list: that it cannot see. |
| The list has no length. | Count as you walk, or keep a counter beside it. |

## When not to use a list

| Situation | Use instead |
| --- | --- |
| The order is a sort order that changes each frame | An `Array` of handles, [sorted](09-sorting-and-searching.md) when needed. |
| The order never changes after it is built | An `Array` of handles. |
| A queue with a known largest size | A [`RingBuffer`](02-arrays.md#ringbuffer). |
| You only need "is this one in the group?" | A `bool` field, or a [`BitSet`](02-arrays.md#bitset-and-fixedbitset) indexed by slot. |
| The elements are in an `Array` | Nothing: they move, so they cannot be linked. Move them to a `Pool` first. |

## In short

| Remember | Because |
| --- | --- |
| `struct Unit : ListNode<> { ... };` | The links are fields of the element, so a list allocates nothing. |
| `IntrusiveList<Unit> list;` | Two pointers. No `create`, no `free`. |
| `list.push_back(*pool.get(handle))` | The list links the pool's copy, by reference. |
| `list.remove(item)`, then `push_front` or `push_back` | Moving is removing and adding. |
| Unlink before `pool.remove` | A list does not know its element went away. |
| One tag type for each list an element can be in at once | Each `ListNode<Tag>` is one pair of links. |

---

Next: [Sorting and searching](09-sorting-and-searching.md)
