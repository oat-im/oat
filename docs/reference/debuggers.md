# Debugger visualizers

Files that make a debugger show oat's containers as their elements instead of as raw pointers and counts.

The files are in the [`debug/`](../../debug) folder of the repository. The guide chapter [Debugging](../guide/7-shipping/02-debugging.md) shows them in use.

## Files

| Debugger | File | Load it with |
| --- | --- | --- |
| LLDB | `oat_lldb.py` | `command script import path/to/oat_lldb.py` |
| GDB | `oat_gdb.py` | `source path/to/oat_gdb.py` |
| Visual Studio | `oat.natvis` | Add the file to the project. |

## Types covered

| Type | Header |
| --- | --- |
| `Array`, `FixedArray`, `RingBuffer` | [`oat/array.h`](array.md) |
| `Map`, `Set` | [`oat/map.h`](map.md) |
| `StrBuf` | [`oat/str.h`](str.md) |
| `Pool`, `Handle` | [`oat/pool.h`](pool.md) |

## Trying them

The target `oat_visualizer_demo`, built from `debug/visualizer_demo.cpp`, has one variable of each type. Stop the program in a debugger and look at its local variables.
