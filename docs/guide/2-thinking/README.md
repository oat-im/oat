# Thinking in oat

The five ideas the whole library is built on, and why code written with oat looks different from code written with `std`.

oat is small, but it is not a drop-in replacement for the standard library, and its rules surprise people who arrive from `std::vector` and `std::string`. This guide is the mental model: where memory comes from, why containers are plain structs, why you keep an index instead of a pointer, and how a function says it failed. Read it once, in order, before the tours of the individual libraries.

Every chapter has a short program to build and run. Each one uses the build file from [Your first project](../1-start/03-first-project.md) with the name changed, so a copy of the `hello` folder is all you need to follow along.

## Chapters

<!-- chapters -->

<!-- /chapters -->
