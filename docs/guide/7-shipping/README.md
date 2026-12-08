# Shipping it

The other ways to get oat into a build, how to debug a program that uses it, and what differs between Windows, macOS and Linux.

Read this when your project has outgrown the set-up from [Start here](../1-start/README.md): you want oat installed once for several projects, or pulled in through vcpkg, or you are chasing a leak or a crash and want the debugger to show you what is in an `Array`.

## Chapters

<!-- chapters -->
1. [Three ways to add oat to a build](01-integration.md): Get oat by download, as a folder in your repository or as an installed package, and know which one fits your project.
2. [Debugging: asserts, leaks, sanitizers and visualizers](02-debugging.md): Read an assert, find a leak, catch a stale pointer with AddressSanitizer, and see inside a container in a debugger.
3. [Windows, macOS and Linux](03-platforms.md): What changes between the three systems: the compiler, the OS backend, where files go, and the traps each one has.
<!-- /chapters -->
