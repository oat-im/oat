# Pools and handles

Keep objects that come and go in a `Pool`, and refer to them with `Handle`s that stop working when their object is removed.

`Pool` and `Handle` are in [`oat/pool.h`](../../../include/oat/pool.h). They cover a case an `Array` does not: objects that are created and removed all the time while other objects refer to them. This chapter assumes you have read [Indices and handles](../2-thinking/04-indices-and-handles.md).

## The problem

A missile is locked on an enemy. The enemies are in an `Array`. What does the missile store?

| The missile stores | What goes wrong |
| --- | --- |
| A pointer to the enemy | It breaks the first time the array grows, because growing moves the elements. |
| The enemy's index | It survives growth. Once any enemy is removed with `remove_swap`, a different enemy is at that index. The missile chases the wrong target and nothing tells it so. |

## The idea

| Term | What it is |
| --- | --- |
| `Pool<T>` | A container whose elements never move. Each element is in a numbered **slot**. Removing an element empties its slot, and a later `add` may use the slot again. |
| Generation | A count kept for each slot: how many times the slot has been filled. It starts at 1 and goes up by one each time the slot is emptied. |
| `Handle<T>` | What `add` returns: the slot's number and the slot's generation at that moment. Two `u32`. |
| A stale handle | A handle whose element was removed. Its generation no longer matches the slot's. |

`pool.get(handle)` looks at the handle's slot and compares generations. If they match, the element the handle was made for is still there, and `get` returns a pointer to it. If they do not, `get` returns `nullptr`. In this way a handle is an index that can tell when the thing at its index has been replaced.

![A pool with three slots. Slot 1 holds the slime at generation 1, and a missile's handle says slot 1, generation 1, so get() finds it. Removing the slime raises the slot's generation to 2, and the handle no longer matches. A ghost added later takes slot 1 at generation 2: its own handle matches, the missile's old handle still does not.](../../images/guide/core-pool-generation.svg "Every slot counts how many times it has been emptied. A handle resolves only while its count matches the slot's.")

## A pool of enemies, in four parts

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
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(pool src/main.cpp)
oat_use(pool LINT src)
```

</details>

### A struct that refers to a pool element

```cpp file=core-pool/src/main.cpp
using namespace oat;

struct Enemy {
  const char* name;
  i32 hp;
};

struct Missile {
  Handle<Enemy> target; // the enemy may be gone before the missile arrives
  i32 damage;
};
```

The missile keeps a `Handle<Enemy>`, not an `Enemy*`. A handle is 8 bytes of plain data: it can be copied, stored in an `Array`, used as a `Map` key or written into another pool's elements.

### Turn the handle into a pointer when you need the element

```cpp file=core-pool/src/main.cpp append

static void fly(const Missile& m, Pool<Enemy>& enemies) {
  Handle<Enemy> t = m.target;
  print("  missile -> slot %u, generation %u: ", t.index, t.generation);
  Enemy* e = enemies.get(t);
  if (!e) {
    print("target is gone\n");
    return;
  }
  e->hp -= m.damage;
  print("hits %s, hp %d\n", e->name, e->hp);
}
```

`enemies.get(t)` checks whether the target still exists. The function tests the pointer, uses it for the work at hand and does not keep it. The next call to `fly` asks again.

### Add, and remove while walking

```cpp file=core-pool/src/main.cpp append

int main() {
  Allocator h = heap();

  Pool<Enemy> enemies;
  OAT_DEFER(enemies.free(h));

  Handle<Enemy> bat = enemies.add(Enemy{"bat", 10}, h);
  Handle<Enemy> slime = enemies.add(Enemy{"slime", 30}, h);
  Missile m{slime, 20};

  print("two enemies, missile locked on the slime\n");
  fly(m, enemies);
  fly(m, enemies);

  // Dead enemies leave the pool.
  for (auto it = enemies.begin(); it != enemies.end(); ++it) {
    if ((*it).hp <= 0) {
      print("  %s removed\n", (*it).name);
      enemies.remove(it.handle());
    }
  }
  fly(m, enemies);
```

| Call | What it does |
| --- | --- |
| `enemies.add(Enemy{"bat", 10}, h)` | Copies the enemy into a free slot and returns its handle. It takes the allocator because the pool may need another block of slots. |
| `enemies.begin()`, `enemies.end()`, `++it` | Walks the live elements. `*it` is the element. |
| `it.handle()` | The handle of the element the walk is at. |
| `enemies.remove(handle)` | Empties the slot and raises its generation. Removing the element the walk is at is safe. |

After the loop the slime is gone, and the third `fly` finds that out from `get`.

### The slot is used again

```cpp file=core-pool/src/main.cpp append

  Handle<Enemy> ghost = enemies.add(Enemy{"ghost", 50}, h);
  print("ghost takes slot %u, generation %u\n", ghost.index, ghost.generation);
  fly(m, enemies);

  print("%u live:", enemies.len());
  for (Enemy& e : enemies) print(" %s", e.name);
  print("\nbat is still at slot %u, hp %d\n", bat.index, enemies.get(bat)->hp);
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

Look at the last `missile` line of the output. The ghost is in slot 1, exactly where the slime was, and the missile's handle still says slot 1. With a plain index the missile would have hit the ghost. The handle says generation 1 and the slot is at generation 2, so `get` returns `nullptr`.

## The `Pool` calls

| Call | What it does |
| --- | --- |
| `pool.add(v, h)` | Copies `v` into a free slot and returns its `Handle<T>`. |
| `pool.get(handle)` | A pointer to the element, or `nullptr` if the handle is null or its element was removed. |
| `pool.remove(handle)` | Empties the slot. Returns `false` if the handle was already stale. |
| `pool.len()`, `pool.is_empty()` | How many live elements. `len()` is a function here. |
| `for (T& e : pool)` | Walks the live elements in slot order. |
| `it.handle()` | Inside a loop written with `begin()` and `end()`: the handle of the current element. |
| `pool.free(h)` | Gives all of the pool's memory back. |
| `Handle<T>{}`, `handle.is_null()` | A default handle refers to nothing, and `get` returns `nullptr` for it. |

## Elements never move

The pool keeps its slots in chunks, each chunk a separate block of memory. When every chunk is full, adding an element allocates another chunk and leaves the others where they were. An element's address therefore does not change while it is live. A pointer from `get` stays good until that element is removed, and a pool can hold things that an [`IntrusiveList`](08-lists.md) links together.

A generation is a `u32`, so a slot would have to be emptied about four billion times before one of its generation numbers came round again and an old handle matched by mistake.

## Using handles well

**Store handles, fetch pointers.** A struct that refers to a pool element keeps the `Handle`, as `Missile` does. When you need the element, call `get` and test the result.

**`get` every time.** The check in `get` is a comparison of two numbers. Do not keep the pointer across frames to save the check: once the element is removed, a kept pointer leads to an empty slot or to whatever is added there next.

**A handle that is not null can still be stale.** `is_null()` is `true` only for a handle that never referred to anything. The missile's handle is not null after the slime dies; it is stale. The question "is my target still there" is `pool.get(handle) != nullptr`.

**Removing in a loop is safe; adding is not.** Collect new elements in an `Array` and add them when the walk is over.

**Clean up before `remove`.** The pool does not run a destructor. If an element owns something, such as an `Array` field, free it before removing the element.

**One pool per handle.** A `Handle<Enemy>` from one pool can be passed to another `Pool<Enemy>`, and may resolve there to an unrelated enemy. Nothing detects the mix-up. If you have two pools of one type, wrap their handles in two different structs.

## When not to use a pool

| Situation | Use instead |
| --- | --- |
| Nothing refers to the elements from outside | An `Array`. It is denser, and `remove_swap` is as cheap as a pool's remove. |
| Elements are only ever added, never removed | An `Array`, and keep indices. They stay right. |
| You need to find elements by a name or an id from a file | A `Map` from that key to a `Handle`, beside the pool. |
| Thousands of tiny elements walked every frame | An `Array`. A pool's walk skips empty slots and steps across chunks. |

## In short

| Remember | Because |
| --- | --- |
| `Handle<T> id = pool.add(v, h)` | The handle is the reference to keep. |
| `if (T* p = pool.get(id))` | `nullptr` once the element was removed, even if the slot is in use again. |
| `pool.remove(id)` | Raises the slot's generation, which is what makes old handles stale. |
| Pool elements never move | A pointer to a live element stays good. |
| Test with `get`, not `is_null()` | A stale handle is not a null one. |
| `it.handle()` in a `begin()`/`end()` loop | Removing the current element while walking is safe. |

---

Next: [Lists](08-lists.md)
