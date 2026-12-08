# Thinking in oat

The five ideas the whole library is built on, and why code written with oat looks different from code written with `std`.

oat is small, but it is not a drop-in replacement for the standard library, and its rules surprise people who arrive from `std::vector` and `std::string`. This guide is the mental model: where memory comes from, why containers are plain structs, why you keep an index instead of a pointer, and how a function says it failed. Read it once, in order, before the tours of the individual libraries.

Every chapter has a short program to build and run. Each one uses the build file from [Your first project](../1-start/03-first-project.md) with the name changed, so a copy of the `hello` folder is all you need to follow along.

## Chapters

<!-- chapters -->
1. [Memory is an argument](01-memory-is-an-argument.md): Where memory comes from in oat, why every call that can grow takes an allocator, and how to find a leak.
2. [Arenas and lifetimes](02-arenas.md): Give memory a lifetime instead of an owner: allocate from an arena, then release everything in it with one call.
3. [Plain data that moves](03-plain-data.md): What an oat container really is, what copying one copies, and which types are allowed inside one.
4. [Indices, not pointers](04-indices-not-pointers.md): Why a pointer into a container goes stale when the container grows, and the three things to keep in its place.
5. [Errors are values](05-errors-are-values.md): How an oat function says it failed, how you pass a failure up in one line, and what an assert is for.
6. [The standard library, as oat spells it](06-oat-names.md): The few standard types oat keeps, the names it gives them, and what to reach for in place of everything else.
<!-- /chapters -->
