# Plain data that moves

What an oat container really is, what copying one copies, and which types are allowed inside one.

A `std::vector` is a class with a constructor and a destructor, code that runs by itself when a value is made and when it goes away, and with rules about copying and moving that fill a chapter of any C++ book. An oat `Array` is a struct with three fields. This chapter is about what follows from that: what you gain, the one surprise it brings, and the rule it places on the types you store. It builds on [Memory is an argument](01-memory-is-an-argument.md).

## A container is a struct you could have written

This is the whole of an `Array<T>`, apart from its functions:

```cpp nocheck
template <class T>
struct Array {
  T* data = nullptr;   // the elements
  u32 len = 0;         // how many there are
  u32 cap = 0;         // how many fit in the block
};
```

That is a sketch of what oat's header says, not something to type. There is no constructor, no destructor and no hidden field. The fields are public, and reading them is the normal way to use the type: `a.len` is a field, not a function call. An empty array is all zeros, so a zeroed struct with arrays in it is ready to use.

```cpp
// A static_assert is checked when the code is compiled.
static_assert(sizeof(Array<u32>) == 16);
static_assert(sizeof(StrBuf) == 16);

Array<u32> a;     // all zeros: nothing is allocated yet
printf("%u elements\n", a.len);
```

Being a plain struct is what lets a container be a field of another struct, an element of another container, or a resident of an arena that never calls a destructor. It also explains the two things the rest of this chapter is about.

## Elements move with memcpy

When an `Array` grows, its elements go to a bigger block. oat moves them the cheapest way there is: it copies the bytes, with `memcpy` or `realloc`, and forgets the old ones. It does not call a function of the element type for each element, the way `std::vector` must. That is one call instead of a loop, in a build with optimization and without, and it is a large part of why oat is quick in a debug build.

The price is a rule: **an element type must still be correct after its bytes are copied somewhere else and the original is forgotten.** Numbers, structs of numbers, handles, `Str`, and oat's own containers all qualify. The compiler checks two things for you.

A type that says copying it needs code, by declaring a *copy constructor*, is refused:

```cpp decl
struct Name {
  char* text;
  Name(const Name& other);   // copies the text
};
```

```cpp fails="oat container elements must be movable with memcpy"
Array<Name> names;
names.reserve(8, h);
```

The compiler stops with `static assertion failed: oat container elements must be movable with memcpy (see oat::is_relocatable)`.

A type with a destructor is refused as well, because a container never runs one:

```cpp decl
struct Texture {
  u32 id;
  ~Texture();   // releases the texture
};
```

```cpp fails="oat containers never run element destructors"
Array<Texture> textures;
textures.reserve(8, h);
```

This time the message is `static assertion failed: oat containers never run element destructors; give the type an explicit destroy()`. GCC prints the first message for this type too, since a type with a destructor is also one that cannot be copied as bytes. The wording of both messages is oat's and is the same in every compiler.

## Copying the struct does not copy the elements

Here is the surprise. `Array<u32> b = a;` copies the struct: the pointer, the length and the capacity. It does not copy the elements. Afterwards two arrays point at one block.

![Array a is three fields pointing at a block that holds 1, 2 and 3. Assigning it to b copies the three fields, so both point at the same block. Writing 99 through b changes what a sees. Pushing through b changes b's length and not a's. A real copy made with push_many has a block of its own.](../../images/guide/thinking-struct-copy.svg "`b = a` copies 16 bytes. Only `push_many` copies the elements.")

This program shows it. As before, it is the `src/main.cpp` of a project of its own:

```cpp file=thinking-copy/src/main.cpp
using namespace oat;

int main() {
  Allocator h = heap();

  Array<u32> a;
  OAT_DEFER(a.free(h));
  for (u32 i = 1; i <= 3; ++i) a.push(i, h);

  Array<u32> b = a;   // copies data, len and cap: 16 bytes
  b[0] = 99;
  b.push(4, h);
  printf("b = a:      same block: %s\n",
         a.data == b.data ? "yes" : "no");
  printf("  a: len %u, first %u\n", a.len, a[0]);
  printf("  b: len %u, first %u\n", b.len, b[0]);

  Array<u32> c;       // a real copy has a block of its own
  OAT_DEFER(c.free(h));
  c.push_many(a.span(), h);
  c[0] = 1;
  printf("push_many:  same block: %s\n",
         a.data == c.data ? "yes" : "no");
  printf("  a: len %u, first %u\n", a.len, a[0]);
  printf("  c: len %u, first %u\n", c.len, c[0]);
  return 0;
}
```

<details>
<summary>The build file</summary>

```cmake file=thinking-copy/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(copy LANGUAGES CXX)

include(FetchContent)
set(OAT_BUILD_OS OFF)
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

add_executable(copy src/main.cpp)
oat_use(copy LINT src)
target_precompile_headers(copy PRIVATE <stdio.h>)
```

</details>

```console run=thinking-copy
$ ./build/copy
b = a:      same block: yes
  a: len 3, first 99
  b: len 4, first 99
push_many:  same block: no
  a: len 3, first 99
  c: len 3, first 1
```

Writing through `b` changed `a`. Pushing through `b` gave `b` a fourth element that `a` does not know about. Had that push needed a bigger block, `a.data` would now point at freed memory. And the program frees `a` only: freeing `b` as well would free the same block twice.

So the rule is **one struct owns the block, and that one is freed.** Within the rule, copying the struct is useful and normal:

| You want | Write |
| --- | --- |
| A second, independent array | `c.push_many(a.span(), h);` |
| To hand the array to its new owner | `level.tiles = tiles;` and stop using `tiles` |
| To return an array from a function | `return tiles;` The local is gone, so there is still one owner. |
| To let a function read the elements | Pass `a.span()` to a `Span<const u32>` parameter |
| To let a function add elements | Pass `Array<u32>&` and the allocator |

## Types that own something

A struct that holds containers is still plain data, so it can go in a container. What it owns is freed by a function you write and call, by convention `free(Allocator&)`, or `destroy()` for a type that kept its allocator:

```cpp decl
struct Level {
  StrBuf name;
  Array<u32> tiles;

  void free(Allocator& a) {
    name.free(a);
    tiles.free(a);
  }
};
```

```cpp
Array<Level> levels;

Level harbour;
harbour.name.append("Harbour", h);
harbour.tiles.resize(64 * 64, h);
levels.push(harbour, h);   // the array's copy is the owner now

for (Level& level : levels) level.free(h);
levels.free(h);
```

Nesting works the same way at any depth: free the inner things, then the outer one. If everything came from an arena, none of this is needed.

## Opting in, and the trap the compiler cannot see

The first check asks whether the type is *trivially copyable*, the C++ term for "copying it is copying its bytes". Sometimes a type fails that test and is safe to move as bytes all the same: it has a copy constructor for other reasons. You can tell oat so, and oat takes your word for it:

```cpp decl
struct Mesh {
  u32* indices;
  u32 count;
  Mesh() = default;
  Mesh(const Mesh& other)
      : indices(other.indices), count(other.count) {}
};

// "Moving the bytes of a Mesh is fine."
template <>
constexpr bool oat::is_relocatable<Mesh> = true;
```

The opposite case is the dangerous one. A struct with a pointer **into itself** passes the check and breaks when it moves:

```cpp decl
struct Buffer {
  char text[32];
  char* cursor = text;     // points into this very struct
};
```

In an `Array<Buffer>`, growth copies the bytes to a new block, and every `cursor` still points into the old one. No library can detect that. Store an offset (`u32 cursor = 0;`) and the type is plain data again.

> [!WARNING]
> Never put a type in an oat container that holds a pointer to itself or to one of its own fields. Keep an index or an offset, or keep such objects in a [`Pool`](../3-core/06-pools-and-lists.md), whose elements never move.

## When this is the wrong tool

If a type must have a destructor, perhaps a class from another library that closes a file when it dies, it cannot be an element of an oat container. Keep such objects as ordinary variables or fields, and store plain handles or indices to them in containers.

## In short

| Fact | Consequence |
| --- | --- |
| A container is a plain struct: 16 bytes for `Array` and `StrBuf` | It can be a field, an element, or a zeroed value, and it has no destructor. |
| `Array<u32> b = a;` copies three fields | Two structs, one block. One of them owns it. |
| `c.push_many(a.span(), h)` | A real copy with its own block. |
| Growth moves elements with `memcpy` | Elements must be plain data: no copy constructor, no destructor. |
| `oat::is_relocatable<T>` | Specialize it to `true` to opt a type in, when you know its bytes can be moved. |
| A pointer into itself | Compiles, and is wrong. Use an offset. |
| Owning types get `free(Allocator&)` or `destroy()` | You call it before the element goes away. |

---

Next: [Indices, not pointers](04-indices-not-pointers.md)
