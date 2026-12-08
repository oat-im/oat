# Reference

Everything that oat declares has a page in the reference: each type, each member function, each function, each constant and each macro. A page gives the declaration, what it does, its parameters, what it returns, what it checks, and an example that compiles.

The pages are written in the headers under [`include/oat/`](../../include/oat), as `///` comments above what they document, and [`tools/gen_reference.py`](../../tools/gen_reference.py) turns the comments into pages. Read them at [library.oat.im/latest/reference](https://library.oat.im/latest/reference/), or in a header beside the declaration. Two pages are files in this directory: [CMake options and functions](cmake.md) and [Debugger visualizers](debuggers.md).

The [guides](../guide/README.md) teach the library in order. The reference is for looking up one name. The rules that every type and call must follow are in [PRECONDITIONS.md](../../PRECONDITIONS.md).
