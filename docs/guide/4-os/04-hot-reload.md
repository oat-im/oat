# Hot reload

Put the code you are working on in a shared library, and see a change take effect while the program is still running.

Restarting a program to see one number change gets slow once starting it means loading a level and walking to the right room. With hot reload the program keeps running and keeps its state; only the code is swapped. This chapter builds the smallest program that does it. It assumes you have read [Files, paths and time](02-files-and-paths.md).

## A host and a library

A hot-reloading program is split in two. The *host* is an ordinary executable: it owns the state and the main loop, and it never changes while it runs. The *library* holds the code you want to iterate on. It is a shared library (`.so` on Linux, `.dylib` on macOS, `.dll` on Windows): a file of compiled code that a running program can load, call and let go of.

```text
os-reload/
├── CMakeLists.txt
└── src/
    ├── game.h      what the two parts agree on
    ├── game.cpp    the library: rebuilt while the program runs
    └── main.cpp    the host: keeps running
```

```cmake file=os-reload/CMakeLists.txt
cmake_minimum_required(VERSION 3.29)
project(os_reload LANGUAGES CXX)

include(FetchContent)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)   # oat goes into a shared library too
if(WIN32)
  set(OAT_BUILD_OS ON)
else()
  set(OAT_BUILD_OS OFF)
  set(OAT_BUILD_POSIX ON)
endif()
FetchContent_Declare(oat
  GIT_REPOSITORY https://github.com/oat-im/oat.git
  GIT_TAG        v0.2.4)
FetchContent_MakeAvailable(oat)

# The part that is rebuilt while the program runs.
add_library(game SHARED src/game.cpp)
oat_use(game)

# The part that keeps running.
add_executable(os-reload src/main.cpp)
oat_use(os-reload os LINT src)
add_dependencies(os-reload game)
target_compile_definitions(os-reload PRIVATE
  GAME_LIBRARY="$<TARGET_FILE_NAME:game>")
```

Four things are new compared with the build files of the earlier chapters. `add_library(game SHARED ...)` builds the library, and `oat_use(game)` lets it use the core. `add_dependencies` makes building the host build the library as well. The last line hands the host the library's file name, which CMake chooses by system (`libgame.so` on Linux), as the text `GAME_LIBRARY`. The host does *not* link the library: it loads it at run time. The `CMAKE_POSITION_INDEPENDENT_CODE` line is explained [further down](#the-link-error-without--fpic).

The header, `src/game.h`, is the contract between the host and the library:

```cpp file=os-reload/src/game.h
#pragma once
// What the host and the library agree on. Change this and both must be rebuilt.

// Everything the game remembers between frames. The host owns it.
struct GameState {
  oat::u32 frame = 0;
  oat::u32 score = 0;
};

// The library exports one function of this type, named "game_update".
using GameUpdate = void (*)(GameState& state, oat::StrBuf& out, oat::Allocator& a);

#if defined(_WIN32)
#  define GAME_EXPORT extern "C" __declspec(dllexport)
#else
#  define GAME_EXPORT extern "C" __attribute__((visibility("default")))
#endif
```

`GAME_EXPORT` marks a function as visible from outside the library. Its `extern "C"` stops the compiler from decorating the function's name, so the host can look it up as plain `game_update`.

```cpp file=os-reload/src/game.cpp
#include "game.h"

using namespace oat;

GAME_EXPORT void game_update(GameState& state, StrBuf& out, Allocator& a) {
  state.frame += 1;
  state.score += 10;
  out.appendf(a, "frame %u: score %u", state.frame, state.score);
}
```

```cpp file=os-reload/src/main.cpp
#include "game.h"

using namespace oat;

int main(int argc, char** argv) {
  Allocator h = heap();
  Arena arena = Arena::create(h);
  OAT_DEFER(arena.destroy());
  Allocator a = arena.allocator();

  i64 frames = -1;   // until Ctrl+C, unless a number is given
  if (argc > 1) {
    if (Result<i64> n = parse_int(argv[1])) frames = *n;
  }

  Str path = os::join(os::exe_dir(), GAME_LIBRARY, a);
  Result<os::Library> loaded = os::Library::load_copy(path);
  if (!loaded) {
    print("cannot load %s: %s\n", GAME_LIBRARY, error_name(loaded.error()));
    return 1;
  }
  os::Library game = *loaded;
  GameUpdate update = game.symbol_as<GameUpdate>("game_update");
  print("loaded the game\n");

  os::FileChange changed;
  GameState state;   // lives here, in the host
  StrBuf line;
  while (frames != 0) {
    if (changed.poll(path)) {   // a new build that has stopped changing
      if (Result<os::Library> fresh = os::Library::load_copy(path)) {
        game.unload();          // `update` is dead from here
        game = *fresh;
        update = game.symbol_as<GameUpdate>("game_update");
        print("reloaded the game\n");
      } else {
        changed.retry();        // not loadable yet: ask again shortly
      }
    }
    line.clear();
    if (update) update(state, line, a);
    print("%s\n", line);
    os::sleep_ns(500ull * 1000 * 1000);   // two frames a second
    if (frames > 0) frames -= 1;
  }
  game.unload();
  return 0;
}
```

Build it, and run three frames:

```console run=os-reload
$ ./build/os-reload 3
loaded the game
frame 1: score 10
frame 2: score 20
frame 3: score 30
```

## Change it while it runs

Start the program with no argument, so that it runs until you press Ctrl+C. While it prints, open `src/game.cpp`, change `state.score += 10` to `state.score += 1000`, save, and run `cmake --build build` in a second terminal. The first terminal carries on:

```console
$ ./build/os-reload
loaded the game
frame 1: score 10
frame 2: score 20
...
frame 6: score 60
reloaded the game
frame 7: score 1060
frame 8: score 2060
```

The frame count and the score carried over, because they are in `GameState`, and `GameState` is a variable in the host. Only the function that updates them was replaced.

## What the loop does

![The host process holds GameState and a pointer called update. In the build folder, the linker writes libgame.so, and the host has loaded a private copy of it. When a new build has stopped changing, the host loads a second copy, unloads and deletes the first, and looks update up again. GameState is untouched throughout.](../../images/guide/os-hot-reload.svg "The host never loads `libgame.so` itself. It loads copies, so the linker is always free to write the next build.")

| Call | What it does |
| --- | --- |
| `os::Library::load_copy(path)` | Copies the library next to itself as `libgame.live-<id>-<n>.so` and loads the copy. |
| `game.symbol_as<Fn>("name")` | The address of an exported function as a function pointer, or `nullptr`. |
| `changed.poll(path)` | `true` once for each new version of the file, after its size and time have stayed the same for 250 ms. |
| `changed.retry()` | Makes `poll` report the same version again after another 250 ms. |
| `game.unload()` | Lets the library go and deletes the copy. Every pointer into it is dead. |

The order in the loop matters: load the new copy *first*, and unload the old one only when that worked. If the new build cannot be loaded, the old code keeps running.

The loop looks longer than "load the file, load it again when it changes" because that version fails in four ways:

| Problem | What handles it |
| --- | --- |
| Windows locks a loaded DLL, so the linker cannot write the next build. | `load_copy` loads a copy and leaves the original alone. |
| The file's time changes when the linker starts writing, not when it finishes. | `FileChange` waits for the file to stop changing. |
| Even then the file can be incomplete: some linkers create it at full size and fill it in. | A failed `load_copy` calls `retry()` and tries again later. |
| On Windows, an attached debugger locks the library's `.pdb` file too. | Yours to fix: give each build its own PDB name on the link line. |

The two Windows rows are taken from the comments in [`<oat/os/dylib.h>`](../../../include/oat/os/dylib.h), which also advise calling `SetErrorMode(SEM_FAILCRITICALERRORS)` once at start-up on Windows, because loading a file that is not yet a valid library can open a system dialog. This chapter's program was run on Linux only.

If the program is stopped with Ctrl+C it never reaches `unload`, and its copy stays in the build folder. The next `load_copy` cleans up: it deletes copies that are more than a minute old and were not made by this process.

## What may cross the boundary

Unloading a library throws away its code and everything stored inside it, so what the host may keep depends on where it lives:

| Kind of thing | Across a reload |
| --- | --- |
| Plain data in memory the host owns (`GameState`) | Survives. This is where state goes. |
| Memory from an allocator the host passed in | Survives: the `a` in `game_update` is the host's arena. |
| A pointer to a function in the library | Dead. Look it up again, as the loop does with `update`. |
| A string literal in the library's code, or a `Str` that views one | Dead. Copy the text into host memory if it must last. |
| A `static` or global variable in the library | Starts again from its initial value. |

> [!WARNING]
> The layout of `GameState` is part of the contract. If you add a field, the running host still holds the old layout, and the new code reads the wrong bytes. After a change to `game.h`, restart.

## The link error without -fPIC

Leave out the `CMAKE_POSITION_INDEPENDENT_CODE` line and the library does not link on Linux. GNU ld says:

```console
/usr/bin/ld: _deps/oat-build/liboat.a(oat.cpp.o): relocation R_X86_64_TPOFF32
against `_ZZN3oatL18arena_thread_tokenEvE5token' can not be used when making a
shared object; recompile with -fPIC
```

Code that goes into a shared library must be compiled so that it can be loaded at any address. CMake does that for the library's own sources, but oat is compiled separately, as a static library, and needs to be told. The `CMAKE_POSITION_INDEPENDENT_CODE` line has to come before `FetchContent_MakeAvailable`.

## When not to use hot reload

Hot reload is a development tool. In the build you ship, link the game code straight into the executable: there is then one copy of oat in the program, where the host and the library each carried their own, and no library to load at run time. Keeping `game_update` behind one header, as here, makes that a change to `CMakeLists.txt` and not to the code.

Hot reload also only swaps code. A change to data layout, to the host, or to anything the library's `static` variables were holding needs a restart.

## In short

| You want | Write |
| --- | --- |
| A library to reload | `add_library(game SHARED ...)`, with `CMAKE_POSITION_INDEPENDENT_CODE` on |
| To load it without locking the file | `os::Library::load_copy(path)` |
| A function from it | `game.symbol_as<Fn>("name")`, exported with `extern "C"` |
| To notice a finished build | `os::FileChange changed;` and `changed.poll(path)` once a frame |
| To survive a build that is not ready | `changed.retry()` and keep the old library |
| State that survives | a struct the host owns, passed to the library by reference |
| To let go | `game.unload()`, after which every pointer into it is dead |

---

Next: [A TCP server with the posix backend](05-sockets.md)
