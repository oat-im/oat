# Thinking in oat

Learn the rules oat code follows, and why code written with oat looks different from code written with `std`.

oat is not a drop-in replacement for the standard library, and its rules differ from those of `std::vector` and `std::string`. This guide covers where memory comes from, why containers are plain structs, why you keep an index instead of a pointer, and how a function says it failed. Read it once, in order, before the guides to the individual libraries.

Every chapter has a short program to build and run. Each one uses the build file from [Your first project](../1-start/03-first-project.md) with the name changed, so a copy of the `hello` folder is all you need to follow along.

## Chapters

<!-- chapters -->
1. [Allocators](01-allocators.md): Learn where memory comes from in oat and why every call that can grow takes an allocator, and find a leak.
2. [Arenas and lifetimes](02-arenas.md): Allocate things that are finished with at the same time from an arena, then release all of them with one call.
3. [Plain-data containers](03-plain-data.md): See the fields of an oat container, what copying one copies, and which types are allowed inside one.
4. [Indices and handles](04-indices-and-handles.md): See why a pointer into a container goes stale when the container grows, and keep one of three things in its place.
5. [Errors and asserts](05-errors-and-asserts.md): See how an oat function says it failed, pass a failure up in one line, and know what an assert is for.
6. [The standard library, as oat spells it](06-oat-names.md): Learn the few standard types oat keeps, the names it gives them, and what to use in place of everything else.
<!-- /chapters -->
