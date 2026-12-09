# The oat guides

These guides take you from an empty folder to a game or a server built on oat, in the order a newcomer needs them.

- **New to oat?** Read [Start here](1-start/README.md) from the top, then [Thinking in oat](2-thinking/README.md). Read those two first. Each later guide covers one library and can be read in any order.
- **Every sample is tested.** The code in these pages is compiled, and the programs are run and their output compared, by `tools/guide_check.py`. A block marked *does not compile* is checked too: it must fail, with the message shown.
- **You only need a little C++.** Variables, functions, structs, pointers and references are assumed. Templates, move semantics, exceptions and the standard library are not: where oat touches one of them, the guide says what you need to know.

The pages are also published at [library.oat.im](https://library.oat.im), where they are easier to read.

<!-- chapters -->
### [Start here](1-start/README.md)

Go from nothing to a program that builds and runs on oat, with every command and every screen you should see along the way.

1. [What oat is](1-start/01-what-is-oat.md): Learn what the library is for, which libraries it comes in, the rules your code must follow, and where to read next.
2. [Install the tools](1-start/02-tools.md): Get a C++23 compiler, CMake 3.29 or newer and Git onto your machine, and check that each one is new enough.
3. [Your first project](1-start/03-first-project.md): Make a folder with two files, run three commands, and get a program that builds against oat and prints a line.
4. [What oat_use set up](1-start/04-how-the-build-works.md): See what the line `oat_use(hello LINT src)` does to a build, and add source files, headers and build types to it.
5. [When it does not build](1-start/05-when-it-does-not-build.md): Find the error you are looking at, read what caused it in one sentence, and fix it.

### [Thinking in oat](2-thinking/README.md)

Learn the rules oat code follows, and why code written with oat looks different from code written with `std`.

1. [Allocators](2-thinking/01-allocators.md): Learn where memory comes from in oat and why every call that can grow takes an allocator, and find a leak.
2. [Arenas and lifetimes](2-thinking/02-arenas.md): Allocate things that are finished with at the same time from an arena, then release all of them with one call.
3. [Plain-data containers](2-thinking/03-plain-data.md): See the fields of an oat container, what copying one copies, and which types are allowed inside one.
4. [Indices and handles](2-thinking/04-indices-and-handles.md): See why a pointer into a container goes stale when the container grows, and keep one of three things in its place.
5. [Errors and asserts](2-thinking/05-errors-and-asserts.md): See how an oat function says it failed, pass a failure up in one line, and know what an assert is for.
6. [The standard library, as oat spells it](2-thinking/06-oat-names.md): Learn the few standard types oat keeps, the names it gives them, and what to use in place of everything else.

### [The core library](3-core/README.md)

Take a tour of `<oat/oat.h>`: arrays, maps, strings, printing, pools, sorting, hashing, random numbers and ids, and when to use each.

1. [Choosing a container](3-core/01-choosing-a-container.md): Pick the container that fits the job: what each one is for, what its operations cost, and what moves when it changes.
2. [Arrays, rings and bit sets](3-core/02-arrays.md): Use `Array` for lists, `FixedArray` when the size has a known limit, `RingBuffer` for queues and histories, and `BitSet` for flags.
3. [Maps and sets](3-core/03-maps-and-sets.md): Find values by key with `Map`, remember keys with `Set`, and know which types can be keys and what a lookup hands back.
4. [Strings and text](3-core/04-strings.md): Read text through `Str` views, build it in a `StrBuf`, and turn lines of `key = value` into numbers with `split_once`, `trim` and `parse_int`.
5. [Printing and formatting](3-core/05-printing.md): Print values with `print`, build text in a `StrBuf` with `appendf`, and format into an array of your own with `format_into`.
6. [Interned strings](3-core/06-interning.md): Store each name once in a `StrTable` and pass a number, a `Sym`, in its place, so that comparing two names compares two integers.
7. [Pools and handles](3-core/07-pools-and-handles.md): Keep objects that come and go in a `Pool`, and refer to them with `Handle`s that stop working when their object is removed.
8. [Lists](3-core/08-lists.md): Put pool elements in an order of your own, or in a group, with an `IntrusiveList` that allocates nothing.
9. [Sorting and searching](3-core/09-sorting-and-searching.md): Sort an array of structs by any field, break ties by a second field, and find things in sorted data.
10. [Hashing and random numbers](3-core/10-hashing-and-random.md): Hash your own key types for a `Map`, and draw random numbers that repeat from a seed.
11. [128-bit integers and ids](3-core/11-wide-integers-and-ids.md): Do arithmetic that does not fit 64 bits with `u128` and `i128`, and keep, compare, print and parse ids with `Uuid`.
12. [Writing an allocator](3-core/12-custom-allocators.md): Write an allocator of your own: first one that puts a budget on the heap, then a buddy allocator that serves a fixed pool of memory.

### [The operating system](4-os/README.md)

Use files, paths, clocks, threads, jobs, hot reload, sockets and secure random numbers through `<oat/os.h>`, on a backend you choose once.

1. [Choosing a backend](4-os/01-backends.md): Pick the `sdl3` or the `posix` backend, turn it on in CMake, and run a program that starts the OS layer, reads the clock and opens a file.
2. [Files, paths and time](4-os/02-files-and-paths.md): Read and write whole files safely, walk folders, build paths that work on every system, and read the clock.
3. [Threads and jobs](4-os/03-threads-and-jobs.md): Start a thread, protect what two threads share, and spread a loop over every core with the job system.
4. [Hot reload](4-os/04-hot-reload.md): Put the code you are working on in a shared library, and see a change take effect while the program is still running.
5. [A TCP server with the posix backend](4-os/05-sockets.md): Write a server that talks to many clients on one thread, with non-blocking sockets and a poll loop.
6. [Networking with SDL3_net](4-os/06-net.md): Connect, listen and send datagrams from a program on the `sdl3` backend, without a call that stalls the frame.
7. [Secure random numbers and ids](4-os/07-random-and-ids.md): Get random numbers nobody can predict from `os::OsRng`, and make version 7 UUIDs with `os::UuidGen`.

### [Terminal UI](5-tui/README.md)

Build full-screen terminal programs with `oat::tui`: a model, an update function and a view, drawn with widgets, charts and images.

1. [Your first terminal app](5-tui/01-first-app.md): Take over the terminal, run a loop of messages and draw a counter that reacts to keys, in the structure every `oat::tui` program uses.
2. [Model, update and view](5-tui/02-model-update-view.md): Keep the program's state in one struct, change it only in `update`, and draw every frame from it in `view`.
3. [Cells, colours and text](5-tui/03-drawing.md): Draw into the frame yourself: put text at a cell, fill rectangles, and style both with colours and attributes.
4. [Layout](5-tui/04-layout.md): Divide the window into rectangles with constraints, share one layout function between drawing and mouse clicks, and survive a resize.
5. [Widgets](5-tui/05-widgets.md): Draw boxes, lists, tables, tabs, gauges, logs and sparklines from plain structs, and keep selection and scrolling in your model.
6. [Keys, mouse and messages](5-tui/06-input.md): Tell every kind of message apart, react to keys, clicks and pastes, and let `update` ask the loop for side effects with commands.
7. [Charts](5-tui/07-charts.md): Turn arrays of numbers into bar charts, line charts, histograms, heatmaps and more, and pick the right chart for the data you have.
8. [Images and what the terminal can draw](5-tui/08-images.md): Show pixel images in the terminal, move and swap them, and write a program that still works where the terminal has no graphics at all.
9. [Other terminals: tests, sockets and sinks](5-tui/09-beyond-the-console.md): Run the same model, update and view without `Application`: in a test that needs no terminal, or for a user at the far end of a connection.

### [Signal math](6-math/README.md)

Turn samples into a spectrum with `oat::math`: the Fourier transform, windows, decibels and bands, explained from zero.

1. [From samples to a spectrum](6-math/01-spectrum.md): Turn a buffer of samples into a spectrum with `Fft` and `spectrum`, and read off which frequencies are in it and how loud.
2. [IQ data, threads and vector widths](6-math/02-iq-and-simd.md): Analyse radio samples with `spectrum_iq`, run the transform forwards and back yourself, and know what makes an `Fft` fast.
3. [Project: a spectrum analyzer in the terminal](6-math/03-spectrum-analyzer.md): Build a live spectrum analyzer with a waterfall in the terminal from `spectrum`, `log_bands`, `peak_hold` and two chart calls.

### [Shipping it](7-shipping/README.md)

Get oat into a build in other ways, debug a program that uses it, and see what differs between Windows, macOS and Linux.

1. [Three ways to add oat to a build](7-shipping/01-integration.md): Get oat by download, as a folder in your repository or as an installed package, and know which one fits your project.
2. [Debugging: asserts, leaks, sanitizers and visualizers](7-shipping/02-debugging.md): Read an assert, find a leak, catch a stale pointer with AddressSanitizer, and see inside a container in a debugger.
3. [Windows, macOS and Linux](7-shipping/03-platforms.md): See what changes between the three systems: the compiler, the OS backend, where files go, and the traps each one has.
<!-- /chapters -->
