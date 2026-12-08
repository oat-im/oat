# Pools, handles and lists

Keep objects that come and go in a `Pool`, refer to them with `Handle`s that know when their object is gone, and order them with an `IntrusiveList`.

All three types are in [`oat/pool.h`](../../../include/oat/pool.h). They cover a case an `Array` does not: objects that are created and removed all the time while other objects hold on to them. This chapter assumes [Indices and handles](../2-thinking/04-indices-and-handles.md).

## The problem

A missile is locked on an enemy. The enemies are in an `Array`. What does the missile store?

- A pointer to the enemy breaks the first time the array grows.
- An index survives growth, but the moment any enemy is removed with `remove_swap`, a different enemy sits at that index. The missile now chases the wrong target, and nothing tells it so.

A `Pool` fixes both. Its elements never move, and it hands out a `Handle` that stops working when its element is removed, instead of quietly meaning something else.

## A pool of enemies

<details>
<summary>The build file for this chapter</summary>

It is the one from [Your first project](../1-start/03-first-project.md) with the names changed.

```cmake file=core-pool/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(core_pool LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.5)
FetchContent_MakeAvailable(oat)

add_executable(pool src/main.cpp)
oat_use(pool LINT src)
target_precompile_headers(pool PRIVATE <stdio.h>)
```

</details>

```cpp file=core-pool/src/main.cpp
using namespace oat;

struct Enemy {
  const char* name;
  i32 hp;
};

struct Missile {
  Handle<Enemy> target; // a weak reference: the enemy may be gone first
  i32 damage;
};

static void fly(const Missile& m, Pool<Enemy>& enemies) {
  Handle<Enemy> t = m.target;
  printf("  missile -> slot %u, generation %u: ", t.index, t.generation);
  Enemy* e = enemies.get(t);
  if (!e) {
    printf("target is gone\n");
    return;
  }
  e->hp -= m.damage;
  printf("hits %s, hp %d\n", e->name, e->hp);
}

int main() {
  Allocator h = heap();

  Pool<Enemy> enemies;
  OAT_DEFER(enemies.free(h));

  Handle<Enemy> bat = enemies.add(Enemy{"bat", 10}, h);
  Handle<Enemy> slime = enemies.add(Enemy{"slime", 30}, h);
  Missile m{slime, 20};

  printf("two enemies, missile locked on the slime\n");
  fly(m, enemies);
  fly(m, enemies);

  // Dead enemies leave the pool. Removing the current one in a loop is safe.
  for (auto it = enemies.begin(); it != enemies.end(); ++it) {
    if ((*it).hp <= 0) {
      printf("  %s removed\n", (*it).name);
      enemies.remove(it.handle());
    }
  }
  fly(m, enemies);

  // The free slot is used again, with a new generation.
  Handle<Enemy> ghost = enemies.add(Enemy{"ghost", 50}, h);
  printf("ghost takes slot %u, generation %u\n", ghost.index, ghost.generation);
  fly(m, enemies);

  printf("%u live:", enemies.len());
  for (Enemy& e : enemies) printf(" %s", e.name);
  printf("\nbat is still at slot %u, hp %d\n", bat.index, enemies.get(bat)->hp);
  return 0;
}
```

```console run=core-pool
$ ./build/pool
two enemies, missile locked on the slime
  missile -> slot 1, generation 1: hits slime, hp 10
  missile -> slot 1, generation 1: hits slime, hp -10
  slime removed
  missile -> slot 1, generation 1: target is gone
ghost takes slot 1, generation 2
  missile -> slot 1, generation 1: target is gone
2 live: bat ghost
bat is still at slot 0, hp 10
```

At the last `fly`, the ghost is in slot 1, exactly where the slime was, and the missile's handle still says slot 1. With a plain index the missile would have hit the ghost. With a handle, `get` returns `nullptr`.

## Generations

![A pool with three slots. Slot 1 holds the slime at generation 1, and a missile's handle says slot 1, generation 1, so get() finds it. Removing the slime raises the slot's generation to 2, and the handle no longer matches. A ghost added later takes slot 1 at generation 2: its own handle matches, the missile's old handle still does not.](../../images/guide/core-pool-generation.svg "Every slot counts how many times it has been emptied. A handle resolves only while its count matches the slot's.")

A `Handle<T>` is two `u32`: the slot's `index` and a `generation`. Every slot of the pool has a generation of its own, which starts at 1 and goes up by one each time the slot is emptied. `get(handle)` compares the two, and returns the element only if they match. A slot would have to be emptied four billion times before one of its numbers came round again.

The pool keeps its slots in chunks, each chunk a separate block of memory. When every chunk is full, adding an element allocates another chunk and leaves the others where they were. That is why an element's address never changes while it is live, and why a `Pool` can hold things that an `IntrusiveList` or any other pointer refers to.

## The calls

| Call | What it does |
| --- | --- |
| `pool.add(v, h)` | Copies `v` into a free slot and returns its `Handle<T>`. |
| `pool.get(handle)` | A pointer to the element, or `nullptr` if the handle is null or its element was removed. |
| `pool.remove(handle)` | Empties the slot. Returns `false` if the handle was already stale. |
| `pool.len()`, `pool.is_empty()` | How many live elements. `len()` is a function here. |
| `for (T& e : pool)` | Walks the live elements in slot order. |
| `it.handle()` | Inside a loop written with `begin()` and `end()`: the handle of the current element. |
| `pool.free(h)` | Gives every chunk back. |
| `Handle<T>{}`, `handle.is_null()` | A default handle refers to nothing, and `get` returns `nullptr` for it. |

## Using handles well

**Store handles, fetch pointers.** A struct that refers to a pool element keeps the `Handle`, as `Missile` does. A handle is 8 bytes of plain data: it can be copied, put in an `Array`, used as a `Map` key or written into another pool's elements. When you need the element, call `get` and test the result. Use the pointer for the work at hand and do not keep it in a struct.

**`get` every time.** The check is a comparison of two numbers. Do not cache the pointer across frames to save it: once the element is removed, a cached pointer leads to an empty slot or to whatever is added there next.

**A handle that is not null can still be stale.** `is_null()` is `true` only for a handle that never referred to anything. The missile's handle is not null after the slime dies; it is stale. The question "is my target still there" is `pool.get(handle) != nullptr`.

**Removing in a loop is safe; adding is not.** The first program removes dead enemies while walking the pool. Adding during a walk is not allowed: collect the new elements in an `Array` and add them when the walk is over.

**Clean up before `remove`.** The pool does not run a destructor. If an element owns something, such as an `Array` field, free it before removing the element.

**One pool per handle.** A `Handle<Enemy>` from one pool can be passed to another `Pool<Enemy>`, and may resolve there to an unrelated enemy. Nothing detects it. If you have two pools of one type, wrap their handles in two different structs.

## IntrusiveList: ordering pool elements without allocating

A pool walks its elements in slot order, which is no order you chose. An `IntrusiveList` puts pool elements in a sequence, or marks some of them as members of a group, and allocates nothing: the links are two pointers stored inside each element.

The element type gets the links by deriving from `ListNode<>`. To be in two lists at once it derives from two `ListNode`s, told apart by tag types that exist only as names:

```cpp file=core-pool/src/main.cpp
using namespace oat;

// One tag for each list a Unit can be in at the same time.
struct InTurnOrder;
struct OnFire;

struct Unit : ListNode<InTurnOrder>, ListNode<OnFire> {
  const char* name;
  i32 hp;
};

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

  // The thief jumps the queue; the archer and the mage catch fire.
  Unit& thief = *units.get(handles[3]);
  turn_order.remove(thief);
  turn_order.push_front(thief);
  burning.push_back(*units.get(handles[1]));
  burning.push_back(*units.get(handles[2]));

  printf("turn order:");
  for (Unit& u : turn_order) printf(" %s", u.name);
  printf("\n");

  // Fire costs 5 hp. A unit below 10 falls over, which puts the fire out.
  for (Unit& u : burning) {
    u.hp -= 5;
    if (u.hp < 10) burning.remove(u); // unlinking the current element is safe
  }
  printf("still burning:");
  for (Unit& u : burning) printf(" %s (hp %d)", u.name, u.hp);
  printf("\n");

  // Leaving the game: unlink from every list first, then remove from the pool.
  Unit& archer = *units.get(handles[1]);
  turn_order.remove(archer);
  burning.remove(archer);
  units.remove(handles[1]);

  printf("turn order:");
  for (Unit& u : turn_order) printf(" %s", u.name);
  printf("\nanything burning: %s\n", burning.is_empty() ? "no" : "yes");
  return 0;
}
```

```console run=core-pool
$ ./build/pool
turn order: thief knight archer mage
still burning: archer (hp 15)
turn order: thief knight mage
anything burning: no
```

The list's calls are `push_back(item)`, `push_front(item)`, `remove(item)`, `front()`, `back()`, `is_empty()` and a range-`for`. The first three take the element itself, by reference, not a handle. `front()` and `back()` return a pointer, which is `nullptr` when the list is empty. Moving the thief to the front or taking the archer out of the middle changes a few pointers and touches no other element, however long the list is.

The rules are stricter than for the other containers, because the list is made of pointers into your elements:

| Rule | What happens otherwise |
| --- | --- |
| Elements must not move while linked. A `Pool` element qualifies. An `Array` element does not, and nor does the local copy you passed to `add`: link `*pool.get(handle)`. | The neighbours point at where the element used to be. |
| Unlink an element from every list before removing it from the pool. | The list still leads to the empty slot, and later to whatever is put there. |
| `remove(item)` only an element that is in that list. | The list's ends are corrupted. Nothing checks this. |
| An element is in at most one list for each `ListNode` it derives from. | A debug build asserts `node is already in a list`, except when the element is alone in another list: that it cannot see. |
| The list has no length. | Count as you walk, or keep a counter beside it. |

With a single list, the tag is left out: `struct Unit : ListNode<> { ... };` and `IntrusiveList<Unit>`.

## When not to use them

| Situation | Use instead |
| --- | --- |
| Nothing refers to the elements from outside | An `Array`. It is denser, and `remove_swap` is as cheap as a pool's remove. |
| Elements are only ever added, never removed | An `Array`, and keep indices. They stay right. |
| You need to find elements by a name or an id from a file | A `Map` from that key to a `Handle`, beside the pool. |
| The order is a sort order that changes each frame | An `Array` of handles, [sorted](07-algorithms.md) when needed. |
| Thousands of tiny elements walked every frame | An `Array`. A pool's walk skips holes and steps across chunks. |

## In short

| Remember | Because |
| --- | --- |
| `Handle<T> id = pool.add(v, h)` | The handle is the reference to keep. |
| `if (T* p = pool.get(id))` | `nullptr` once the element was removed, even if the slot is in use again. |
| `pool.remove(id)` | Raises the slot's generation, which is what makes old handles stale. |
| Pool elements never move | Pointers and list links to live elements stay good. |
| Test with `get`, not `is_null()` | A stale handle is not a null one. |
| Derive from `ListNode<Tag>`, one per list | The links live inside the element, so a list allocates nothing. |
| Unlink before `pool.remove` | A list does not know its element went away. |

---

Next: [Sorting, searching, hashing and random numbers](07-algorithms.md)
