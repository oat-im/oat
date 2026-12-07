# The oat guides

Seven guides that take you from an empty folder to a game or a server built on oat, in the order a newcomer needs them.

- **New to oat?** Read [Start here](1-start/README.md) from the top, then [Thinking in oat](2-thinking/README.md). Those two are the whole mental model; everything after them is a tour of one library at a time, and can be read in any order.
- **Every sample is real.** The code in these pages is compiled, and the programs are run and their output compared, by `tools/guide_check.py` on every change. A block marked *does not compile* is checked too: it must fail, with the message shown.
- **You only need a little C++.** Variables, functions, structs, pointers and references are assumed. Templates, move semantics, exceptions and the standard library are not: where oat touches one of them, the guide says what you need to know.

The pages are also published at [library.oat.im](https://library.oat.im), where they are easier to read.

<!-- chapters -->
### [Start here](1-start/README.md)

From nothing to a program that builds and runs on oat, with every command and every screen you should see along the way.

1. [Your first project](1-start/03-first-project.md): A folder, two files and three commands: a program that builds against oat and prints a line.

### [Thinking in oat](2-thinking/README.md)

The five ideas the whole library is built on, and why code written with oat looks different from code written with `std`.



### [The core library](3-core/README.md)

A tour of `<oat/oat.h>`: arrays, maps, strings, pools, sorting, hashing and random numbers, and when to reach for each.



### [The operating system](4-os/README.md)

Files, paths, clocks, threads, jobs, hot reload and sockets through `<oat/os.h>`, on a backend you choose once.



### [Terminal UI](5-tui/README.md)

Build full-screen terminal programs with `oat::tui`: a model, an update function and a view, drawn with widgets, charts and images.



### [Signal math](6-math/README.md)

Turn samples into a spectrum with `oat::math`: the Fourier transform, windows, decibels and bands, explained from zero.



### [Shipping it](7-shipping/README.md)

The other ways to get oat into a build, how to debug a program that uses it, and what differs between Windows, macOS and Linux.


<!-- /chapters -->
