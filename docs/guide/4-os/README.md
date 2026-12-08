# The operating system

Use files, paths, clocks, threads, jobs, hot reload, sockets and secure random numbers through `<oat/os.h>`, on a backend you choose once.

oat talks to the operating system through one set of declarations with two implementations: `sdl3` for games and tools, `posix` for servers on Linux and macOS. This guide starts with choosing between them, then covers each part of the OS layer with a program you can run.

## Chapters

<!-- chapters -->
1. [Choosing a backend](01-backends.md): Pick the `sdl3` or the `posix` backend, turn it on in CMake, and run a program that starts the OS layer, reads the clock and opens a file.
2. [Files, paths and time](02-files-and-paths.md): Read and write whole files safely, walk folders, build paths that work on every system, and read the clock.
3. [Threads and jobs](03-threads-and-jobs.md): Start a thread, protect what two threads share, and spread a loop over every core with the job system.
4. [Hot reload](04-hot-reload.md): Put the code you are working on in a shared library, and see a change take effect while the program is still running.
5. [A TCP server with the posix backend](05-sockets.md): Write a server that talks to many clients on one thread, with non-blocking sockets and a poll loop.
6. [Networking with SDL3_net](06-net.md): Connect, listen and send datagrams from a program on the `sdl3` backend, without a call that stalls the frame.
7. [Secure random numbers and ids](07-random-and-ids.md): Get random numbers nobody can predict from `os::OsRng`, and make version 7 UUIDs with `os::UuidGen`.
<!-- /chapters -->
