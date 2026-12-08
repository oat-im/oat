// oat/os/dylib.h - loading shared libraries, and reloading them while running.
#pragma once

/// @header
/// `os::Library` loads a shared library and looks up its exported functions. `Library::load_copy` loads a private copy, so that the library can be rebuilt and loaded again while the program runs.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/dylib.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/dylib.h`](../../../include/oat/os/dylib.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Hot reload](../../guide/4-os/04-hot-reload.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Library`](dylib/Library.md) | A loaded shared library. |
/// | [`LibraryHandle`](dylib/LibraryHandle.md) | The backend's library, declared in the header and defined by the backend. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/fs.h`](fs.md) | `FileChange`, which tells when a new build is ready. |
/// | [`oat/os/init.h`](init.md) | `last_error_text`, the loader's message for a failure. |

#include "../base.h"

namespace oat::os {

/// @page LibraryHandle  os::LibraryHandle
/// `LibraryHandle` is the backend's loaded library. The header declares it and does not define it, so a program can only hold a pointer to one. Each backend defines it: on the `posix` backend the pointer is the handle from `dlopen`, and on the `sdl3` backend it is an `SDL_SharedObject`.
///
/// A [`Library`](Library.md) holds the pointer in its `handle` member.
///
/// ## Example
///
/// ```cpp
/// os::Library lib;
/// OAT_ASSERT(lib.handle == nullptr);   // nothing is loaded
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::Library`](Library.md) | Holds the pointer and loads and unloads the library. |
struct LibraryHandle; // defined by the backend

/// @page Library  os::Library
/// A `Library` holds a pointer to the backend's loaded library, a [`LibraryHandle`](LibraryHandle.md). When [`load_copy`](Library/load_copy.md) made the `Library`, it also holds the path of the copy, which [`unload`](Library/unload.md) deletes.
///
/// On the `posix` backend a library is loaded with `dlopen`, and every symbol is resolved at load time. The `sdl3` backend loads it through SDL.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `LibraryHandle* handle = nullptr` | The backend's library, or `nullptr` if none is loaded. |
/// | `char* copy_path = nullptr` | The path of the copy that `load_copy` made, as a NUL-terminated string, or `nullptr`. `unload` deletes the file and frees the string. |
/// | `u32 copy_path_size = 0` | The size of the memory that `copy_path` points to. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`load`](Library/load.md) | Loads the library at a path. |
/// | [`load_copy`](Library/load_copy.md) | Copies the library under a new name and loads the copy. |
/// | [`symbol`](Library/symbol.md) | Returns the address of an exported function. |
/// | [`symbol_as`](Library/symbol_as.md) | Returns the address of an exported function as a function pointer. |
/// | [`unload`](Library/unload.md) | Unloads the library and deletes its copy. |
///
/// ## Notes
///
/// `Library` has no destructor. Call [`unload`](Library/unload.md) when the library is no longer needed. The string in `copy_path` comes from `heap()`, and `unload` frees it there.
///
/// On Windows, loading a file that is not a valid library can open a system dialog. A program that reloads libraries should call `SetErrorMode(SEM_FAILCRITICALERRORS)` once at start-up.
///
/// When a load fails, [`last_error_text`](../init.md) gives the loader's message.
///
/// ### Hot reload
///
/// Reloading a library when its modified time changes fails in four ways. The recipe in the example handles the first three, and the fourth needs a change to your build.
///
/// | Problem | What handles it |
/// | --- | --- |
/// | Windows locks a loaded DLL, so the linker cannot write the next build. | `load_copy` loads a copy and leaves the original free. |
/// | The modified time changes when the linker starts writing, not when it finishes. | [`FileChange`](../fs/FileChange.md) waits until the file has stopped changing. |
/// | The file can be incomplete even after it has stopped changing. | A failed load calls `FileChange::retry`, which asks again after another wait. |
/// | On Windows with a debugger attached, the debugger locks the library's `.pdb` file too, and the next link fails on that. | Give every build its own PDB name, for example `/PDB:game_%RANDOM%.pdb` on the link line. oat cannot do this for you. |
///
/// ## Example
///
/// ```cpp
/// Str path = "build/game.so";
/// os::FileChange changed;
/// Result<os::Library> loaded = os::Library::load_copy(path);
/// if (!loaded) return;
/// os::Library game = *loaded;
/// auto update = game.symbol_as<void (*)(f32)>("game_update");
///
/// // Once a frame:
/// if (changed.poll(path)) {
///   if (Result<os::Library> fresh = os::Library::load_copy(path)) {
///     game.unload();
///     game = *fresh;
///     update = game.symbol_as<void (*)(f32)>("game_update");
///   } else {
///     changed.retry();   // not loadable yet; the old library keeps running
///   }
/// }
/// if (update) update(1.0f / 60.0f);
///
/// game.unload();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::FileChange`](../fs/FileChange.md) | Tells when a new build is ready to load. |
/// | [`os::last_error_text`](../init.md) | Gives the loader's message for a failure. |
struct Library {
  LibraryHandle* handle = nullptr;
  char* copy_path = nullptr; // set by load_copy; the file is deleted by unload
  u32 copy_path_size = 0;

  /// @page Library/load  os::Library::load
  /// Loads the shared library at `path` and returns a [`Library`](../Library.md) that holds it. The file is loaded where it is, so on Windows the file stays locked until [`unload`](unload.md). To reload a library that is being rebuilt, use [`load_copy`](load_copy.md).
  ///
  /// On the `posix` backend the function calls `dlopen` with `RTLD_NOW | RTLD_LOCAL`, so every symbol is resolved at load time. On the `sdl3` backend it calls `SDL_LoadObject`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `path` | The path of the library. A name with no `/`, such as `libfoo.so`, is searched for by the system's loader. |
  ///
  /// ## Return value
  ///
  /// The loaded library. Its `copy_path` is `nullptr`.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::NotFound` | `path` contains a `/` or a `\` and no file is there. |
  /// | `Error::InvalidArgument` | The library cannot be loaded for any other reason, including a bare name, with no `/` or `\` in it, that the loader does not find. |
  ///
  /// ## Notes
  ///
  /// On a failure, [`last_error_text`](../../init.md) gives the loader's message.
  ///
  /// On Windows, loading a file that is not a valid library can open a system dialog. A program that loads libraries should call `SetErrorMode(SEM_FAILCRITICALERRORS)` once at start-up.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::Library> lib = os::Library::load("plugins/audio.so");
  /// if (!lib) {
  ///   print("cannot load: %s\n", os::last_error_text());
  ///   return;
  /// }
  /// auto init = lib->symbol_as<bool (*)()>("plugin_init");
  /// if (init) init();
  /// lib->unload();
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`load_copy`](load_copy.md) | Loads a copy, so that the file can be rebuilt. |
  /// | [`unload`](unload.md) | Unloads the library. |
  [[nodiscard]] static Result<Library> load(Str path);

  /// @page Library/load_copy  os::Library::load_copy
  /// Copies the library at `path` next to itself under a new name and loads the copy. The original file stays free, so the linker can write the next build while the copy runs. [`unload`](unload.md) deletes the copy.
  ///
  /// The copy of `game.dll` is named `game.live-<id>-<n>.dll`. The `<id>` is 8 hexadecimal digits that are the same for every copy that one process makes, and `<n>` counts the copies that the process has made. The extension is kept, because Windows uses it.
  ///
  /// Before it copies, the function deletes copies that an earlier run left behind: every file in the same directory whose name starts with `game.live-` and ends with the library's extension, that this process did not make, and whose modified time is more than `stale_after_ns` in the past. A run that crashed leaves such copies behind.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `path` | The path of the library to copy. |
  /// | `stale_after_ns` | The age in nanoseconds after which a copy that this process did not make is deleted. The default is one minute. |
  ///
  /// ## Return value
  ///
  /// The loaded copy. Its `copy_path` holds the path of the copy.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::NotFound` | No file is at `path`. |
  /// | `Error::Io` | The file at `path` exists and cannot be copied. |
  /// | `Error::InvalidArgument` | The copy cannot be loaded. Most often the linker has not finished writing the library. |
  ///
  /// ## Notes
  ///
  /// When the copy or the load fails, the function deletes the copy, and [`last_error_text`](../../init.md) gives the system's message.
  ///
  /// Two processes may reload the same library file, such as a client and a server from one build directory, and the age limit makes that safe. A copy that the other process has already loaded survives the deletion: on Windows the file is locked and the delete fails, and on Linux and macOS the file is unlinked but stays mapped. A copy that the other process made a moment ago and has not loaded yet is never old enough to be deleted. Do not pass a small `stale_after_ns` when another process may be reloading the same file.
  ///
  /// The path in `copy_path` is allocated from `heap()`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::Library> game = os::Library::load_copy("build/game.so");
  /// if (game) {
  ///   print("running %s\n", game->copy_path);   // build/game.live-....so
  ///   game->unload();                           // deletes the copy
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`load`](load.md) | Loads the file itself, with no copy. |
  /// | [`os::FileChange`](../../fs/FileChange.md) | Tells when a new build is ready to load. |
  /// | [`unload`](unload.md) | Unloads the copy and deletes it. |
  [[nodiscard]] static Result<Library> load_copy(Str path,
                                                 u64 stale_after_ns = 60ull * 1000 * 1000 * 1000);

  /// @page Library/symbol  os::Library::symbol
  /// Returns the address of the exported function `name` in the loaded library.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `name` | The exported name, as a NUL-terminated string. |
  ///
  /// ## Return value
  ///
  /// The address, or `nullptr` if the library exports no such name. The address is valid until [`unload`](unload.md).
  ///
  /// ## Preconditions
  ///
  /// Asserts that a library is loaded: `handle` is not `nullptr`.
  ///
  /// ## Notes
  ///
  /// When the function returns `nullptr`, [`last_error_text`](../../init.md) gives the loader's message. On the `posix` backend an exported symbol whose value is null also gives `nullptr`, with the message `symbol is null`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::Library> lib = os::Library::load("plugins/audio.so");
  /// if (lib) {
  ///   void* address = lib->symbol("plugin_init");
  ///   if (!address) print("missing: %s\n", os::last_error_text());
  ///   lib->unload();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`symbol_as`](symbol_as.md) | Returns the address as a function pointer. |
  /// | [`unload`](unload.md) | Ends the life of every address from this function. |
  void* symbol(const char* name);

  /// @page Library/symbol_as  os::Library::symbol_as
  /// ```cpp nocheck
  /// template <class Fn>
  /// Fn symbol_as(const char* name) {
  ///   return reinterpret_cast<Fn>(symbol(name));
  /// }
  /// ```
  ///
  /// Returns [`symbol(name)`](symbol.md) cast to the function pointer type `Fn`.
  ///
  /// ## Template parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `Fn` | A function pointer type, such as `void (*)(f32)`. The function does not check that it matches the exported function. |
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `name` | The exported name, as a NUL-terminated string. |
  ///
  /// ## Return value
  ///
  /// The function pointer, or `nullptr` if the library exports no such name.
  ///
  /// ## Preconditions
  ///
  /// Asserts that a library is loaded, through `symbol`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::Library> lib = os::Library::load("build/game.so");
  /// if (lib) {
  ///   auto update = lib->symbol_as<void (*)(f32)>("game_update");
  ///   if (update) update(1.0f / 60.0f);
  ///   lib->unload();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`symbol`](symbol.md) | Returns the address as `void*`. |
  template <class Fn>
  Fn symbol_as(const char* name) {
    return reinterpret_cast<Fn>(symbol(name));
  }

  /// @page Library/unload  os::Library::unload
  /// Unloads the library and sets `handle` to `nullptr`. If [`load_copy`](load_copy.md) made the library, the function also deletes the copy and frees `copy_path`. The function does nothing if nothing is loaded, so a second call is harmless.
  ///
  /// ## Notes
  ///
  /// Pointers from [`symbol`](symbol.md) and [`symbol_as`](symbol_as.md) are invalid after `unload`.
  ///
  /// If the copy cannot be deleted, the function does not report it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::Library> lib = os::Library::load_copy("build/game.so");
  /// if (lib) {
  ///   os::Library game = *lib;
  ///   game.unload();
  ///   OAT_ASSERT(game.handle == nullptr && game.copy_path == nullptr);
  ///   game.unload();                      // does nothing
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`load`](load.md) | Loads a library. |
  /// | [`load_copy`](load_copy.md) | Loads a copy that `unload` deletes. |
  void unload();
};

} // namespace oat::os
