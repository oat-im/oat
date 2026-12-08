# The core library

A tour of `<oat/oat.h>`: arrays, maps, strings, pools, sorting, hashing and random numbers, and when to reach for each.

Every chapter covers one header: what is in it, the handful of calls you will use every day, the mistakes it catches for you and the ones it cannot. The chapters stand alone, so read the one you need. They assume you have read [Thinking in oat](../2-thinking/README.md).

## Chapters

<!-- chapters -->
1. [Choosing a container](01-choosing-a-container.md): Pick the container that fits the job: what each one is for, what its operations cost, and what moves when it changes.
2. [Arrays, rings and bit sets](02-arrays.md): Use `Array` for lists, `FixedArray` when the size has a known limit, `RingBuffer` for queues and histories, and `BitSet` for flags.
3. [Maps and sets](03-maps-and-sets.md): Find values by key with `Map`, remember keys with `Set`, and know which types can be keys and what a lookup hands back.
4. [Strings and text](04-strings.md): Read text through `Str` views, build it in a `StrBuf`, and turn lines of `key = value` into numbers with `split_once`, `trim` and `parse_int`.
5. [Interned strings](05-interning.md): Turn names into `Sym` numbers with a `StrTable`, so that comparing two names, or using one as a map key, costs one integer.
6. [Pools, handles and lists](06-pools-and-lists.md): Keep objects that come and go in a `Pool`, refer to them with `Handle`s that know when their object is gone, and order them with an `IntrusiveList`.
7. [Sorting, searching, hashing and random numbers](07-algorithms.md): Sort a span three ways, find things in sorted data, hash your own key types and draw random numbers you can repeat.
<!-- /chapters -->
