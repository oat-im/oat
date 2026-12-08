# The core library

A tour of `<oat/oat.h>`: arrays, maps, strings, pools, sorting, hashing and random numbers, and when to reach for each.

Each chapter starts from the problem a type solves and the terms it uses, then shows the handful of calls you will use every day, the mistakes it catches for you and the ones it cannot. Read the one you need: each says at its top which others it assumes. They assume you have read [Thinking in oat](../2-thinking/README.md).

## Chapters

<!-- chapters -->
1. [Choosing a container](01-choosing-a-container.md): Pick the container that fits the job: what each one is for, what its operations cost, and what moves when it changes.
2. [Arrays, rings and bit sets](02-arrays.md): Use `Array` for lists, `FixedArray` when the size has a known limit, `RingBuffer` for queues and histories, and `BitSet` for flags.
3. [Maps and sets](03-maps-and-sets.md): Find values by key with `Map`, remember keys with `Set`, and know which types can be keys and what a lookup hands back.
4. [Strings and text](04-strings.md): Read text through `Str` views, build it in a `StrBuf`, and turn lines of `key = value` into numbers with `split_once`, `trim` and `parse_int`.
5. [Interned strings](05-interning.md): Store each name once in a `StrTable` and pass a number, a `Sym`, in its place, so that comparing two names compares two integers.
6. [Pools and handles](06-pools-and-handles.md): Keep objects that come and go in a `Pool`, and refer to them with `Handle`s that stop working when their object is removed.
7. [Lists](07-lists.md): Put pool elements in an order of your own, or in a group, with an `IntrusiveList` that allocates nothing.
8. [Sorting and searching](08-sorting-and-searching.md): Sort an array of structs by any field, break ties by a second field, and find things in sorted data.
9. [Hashing and random numbers](09-hashing-and-random.md): Hash your own key types for a `Map`, and draw random numbers that repeat from a seed.
<!-- /chapters -->
