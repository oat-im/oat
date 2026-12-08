// oat/os/fs.h - directories and file metadata.
//
// Error codes. The posix backend maps the real errno. The sdl3 backend can
// only guess: SDL reports failures as text, so oat picks the code by looking
// at the path afterwards. There path_info returns NotFound for any failure to
// read the metadata, and a failed open of a file that exists returns
// PermissionDenied even when the real cause is a sharing violation or running
// out of file handles. Branch on the code for the common cases;
// os::last_error_text() has the system's own message.
//
// On Windows, paths longer than 260 characters fail unless long paths are
// enabled for the machine and in the application's manifest.
#pragma once

/// @header
/// Functions that read file metadata, list, create, remove and rename files and directories, and find the program's own directories. `os::FileChange` notices when a file has been rewritten.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/fs.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/fs.h`](../../../include/oat/os/fs.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Files, paths and time](../../guide/4-os/02-files-and-paths.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::PathInfo`](fs/PathInfo.md) | The kind, size and modified time of a path. |
/// | [`os::DirEntry`](fs/DirEntry.md) | One entry of a directory. |
/// | [`os::FileChange`](fs/FileChange.md) | Notices by polling when a file has been rewritten. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::path_info`](fs/path_info.md) | Reads the kind, size and modified time of a path. |
/// | [`os::exists`](fs/exists.md) | Tests whether anything is at a path. |
/// | [`os::list_dir`](fs/list_dir.md) | Returns the entries of a directory, sorted by name. |
/// | [`os::create_dirs`](fs/create_dirs.md) | Creates a directory and any missing parents. |
/// | [`os::remove`](fs/remove.md) | Removes a file or an empty directory. |
/// | [`os::rename`](fs/rename.md) | Renames a file or directory, and replaces the target. |
/// | [`os::exe_dir`](fs/exe_dir.md) | Returns the directory the executable is in. |
/// | [`os::user_data_dir`](fs/user_data_dir.md) | Returns a per-user directory for saves and settings. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::PathKind`](fs/PathKind.md) | Says whether a path is a file, a directory or something else. |
///
/// ## Error codes
///
/// The two backends choose error codes in different ways. The `posix` backend maps the system's error number, so the code matches the real cause. SDL reports failures as text only, so the `sdl3` backend chooses the code by looking at the path after the failure. On `sdl3`, `path_info` returns `Error::NotFound` for any failure to read the metadata, and opening a file that exists returns `Error::PermissionDenied` even when the real cause is a sharing violation or a lack of file handles. Branch on the code for the common cases, and read [`os::last_error_text`](init.md) for the system's own message.
///
/// On Windows, a path longer than 260 characters fails unless long paths are turned on for the machine and in the application's manifest.
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/file.h`](file.md) | Reading and writing files. |
/// | [`oat/os/path.h`](path.md) | Building and taking apart paths. |
/// | [`oat/os/dylib.h`](dylib.md) | `Library::load_copy`, which works with `FileChange` to reload a library. |
/// | [`oat/os/init.h`](init.md) | `last_error_text`, the system's message for a failure. |
/// | [`oat/array.h`](../array.md) | `Array`, which `list_dir` returns. |

#include "../array.h"
#include "../base.h"
#include "../memory.h"

namespace oat::os {

/// @page PathKind  os::PathKind
/// Says what is at a path. [`PathInfo`](PathInfo.md) and [`DirEntry`](DirEntry.md) hold one.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `File` | A regular file. |
/// | `Directory` | A directory. |
/// | `Other` | Anything else, such as a device or a socket. |
///
/// ## Notes
///
/// On the `posix` backend, a symbolic link is followed, so the kind is that of what the link points to.
///
/// ## Example
///
/// ```cpp
/// Result<os::PathInfo> info = os::path_info(".");
/// OAT_ASSERT(info && info->kind == os::PathKind::Directory);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::path_info`](path_info.md) | Reads the kind of a path. |
/// | [`os::list_dir`](list_dir.md) | Reads the kind of each entry of a directory. |
enum class PathKind : u8 { File, Directory, Other };

/// @page PathInfo  os::PathInfo
/// The kind, size and modified time of a path. [`path_info`](path_info.md) fills a `PathInfo`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `PathKind kind` | What is at the path. |
/// | `u64 size` | The size in bytes. The value is meaningful for files only, and the `posix` backend sets it to 0 for anything else. |
/// | `i64 modified_ns` | When the path was last modified, in nanoseconds since the Unix epoch on the wall clock. |
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::write_entire_file("five.txt", Str("12345")).has_value());
///
/// Result<os::PathInfo> info = os::path_info("five.txt");
/// if (info) {
///   OAT_ASSERT(info->kind == os::PathKind::File && info->size == 5);
///   print("modified at %d ns\n", info->modified_ns);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::path_info`](path_info.md) | Returns a `PathInfo`. |
/// | [`os::PathKind`](PathKind.md) | The type of `kind`. |
/// | [`os::wall_clock`](../time.md) | The current time on the same clock as `modified_ns`. |
struct PathInfo {
  PathKind kind;
  u64 size;        // bytes; meaningful for files
  i64 modified_ns; // wall-clock nanoseconds since the Unix epoch
};

/// @page path_info  os::path_info
/// Reads the kind, size and modified time of what is at `path`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The file or directory to describe. |
///
/// ## Return value
///
/// A [`PathInfo`](PathInfo.md) for `path`.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::NotFound` | Nothing is at `path`. On the `sdl3` backend, any failure to read the metadata returns this code. |
///
/// On the `posix` backend, other failures follow the system's error number.
///
/// ## Notes
///
/// On the `posix` backend, the function follows symbolic links and describes what a link points to.
///
/// ## Example
///
/// ```cpp
/// Result<os::PathInfo> info = os::path_info("settings.txt");
/// if (!info && info.error() == Error::NotFound) {
///   print("no settings yet\n");
/// } else if (info) {
///   print("%u bytes\n", info->size);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::exists`](exists.md) | Tests whether anything is at a path, without the details. |
/// | [`os::FileChange`](FileChange.md) | Calls `path_info` to notice when a file changes. |
[[nodiscard]] Result<PathInfo> path_info(Str path);
/// @page exists  os::exists
/// Tests whether anything is at `path`: a file, a directory or anything else.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to test. |
///
/// ## Return value
///
/// `true` if something is at `path`. `false` if nothing is there, and also if the metadata of `path` cannot be read.
///
/// ## Notes
///
/// On the `posix` backend, the function follows symbolic links, so a link whose target is missing gives `false`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::exists("."));
///
/// if (!os::exists("settings.txt")) {
///   Result<void> made = os::write_entire_file("settings.txt", Str("volume=7\n"));
///   OAT_ASSERT(made.has_value());
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::path_info`](path_info.md) | Reads what is at a path, and says why it failed. |
bool exists(Str path);

/// @page FileChange  os::FileChange
/// A `FileChange` notices when a file has been rewritten. Each call to [`poll`](FileChange/poll.md) reads the file's size and modified time with [`path_info`](path_info.md). The struct uses no file watching from the operating system.
///
/// `poll` returns `true` once for each new version of the file, after the size and the modified time have stayed the same for a settling time of real time. The answer therefore does not depend on how often `poll` is called. The first `poll` only records the file as it is, and returns `false`.
///
/// A `FileChange` that is made with no arguments is ready to use. It owns no resources.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `i64 seen_ns` | The modified time that the last `poll` saw. It starts at 0. |
/// | `u64 seen_size` | The size that the last `poll` saw. It starts at 0. |
/// | `u64 changed_at` | The [`now_ns`](../time.md) time at which the file last looked different. It starts at 0. |
/// | `bool primed` | `true` once the first `poll` has recorded the file. It starts as `false`. |
/// | `bool pending` | `true` while a new version is waiting to settle. It starts as `false`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`poll`](FileChange/poll.md) | Returns `true` once for each new version of a file that has stopped changing. |
/// | [`retry`](FileChange/retry.md) | Makes `poll` report the current version again after another settling time. |
///
/// ## Notes
///
/// Waiting for the file to settle is a guess. Some linkers create the output at its full size and fill it in through a memory map, so the file can look finished while it is still being written. If using the new version fails, for example because a library will not load yet, call `retry`.
///
/// ## Example
///
/// ```cpp
/// os::FileChange settings;
/// OAT_ASSERT(!settings.poll("settings.txt"));   // the first poll only records the file
///
/// // Later, once a frame:
/// if (settings.poll("settings.txt")) print("settings.txt changed\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::path_info`](path_info.md) | Reads the size and modified time that `poll` compares. |
/// | [`os::Library::load_copy`](../dylib/Library/load_copy.md) | Loads a copy of a library that a `FileChange` has seen change. |
struct FileChange {
  i64 seen_ns = 0;      // modified time at the last poll
  u64 seen_size = 0;
  u64 changed_at = 0;   // now_ns() when the file last looked different
  bool primed = false;  // the first sighting is the baseline, not a change
  bool pending = false; // a new version is waiting to settle

  /// @page FileChange/poll  os::FileChange::poll
  /// Reads the size and modified time of the file at `path` and compares them with what the last call saw. Returns `true` once for each new version of the file, when the size and the modified time have not changed for `settle_ns` nanoseconds of [`now_ns`](../../time.md) time.
  ///
  /// The first call that finds the file only records its size and modified time, and returns `false`. A later call that sees a different size or modified time records them, starts the settling time again, and returns `false`.
  ///
  /// Call `poll` as often as you like, for example once a frame. The answer does not depend on how often it is called.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `path` | The file to watch. |
  /// | `settle_ns` | How long, in nanoseconds, the file must stay the same before a new version is reported. The default is 250 milliseconds. |
  ///
  /// ## Return value
  ///
  /// `true` if a new version of the file has stayed the same for `settle_ns` and has not been reported yet. `false` otherwise, and also while nothing is at `path` or what is there is not a regular file.
  ///
  /// ## Notes
  ///
  /// While the file is missing or is not a regular file, `poll` changes nothing in the `FileChange`, so a file that is removed and written again counts as changed only if its size or modified time differs.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::FileChange watch;
  /// OAT_ASSERT(os::write_entire_file("level.txt", Str("v1")).has_value());
  /// OAT_ASSERT(!watch.poll("level.txt"));            // records the first version
  ///
  /// OAT_ASSERT(os::write_entire_file("level.txt", Str("v2, longer")).has_value());
  /// OAT_ASSERT(!watch.poll("level.txt", 0));         // sees the change and starts to wait
  /// bool changed = watch.poll("level.txt", 0);       // true: settled, reported once
  /// print("changed: %s\n", changed);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`retry`](retry.md) | Reports the current version again. |
  /// | [`os::path_info`](../path_info.md) | Reads the size and modified time. |
  bool poll(Str path, u64 settle_ns = 250ull * 1000 * 1000);
  /// @page FileChange/retry  os::FileChange::retry
  /// Makes [`poll`](poll.md) report the current version of the file again, once another `settle_ns` has passed from now. The function sets `pending` and sets `changed_at` to [`now_ns`](../../time.md).
  ///
  /// Call `retry` when using a new version fails, for example because a library that a linker is still writing will not load yet.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::FileChange watch;
  /// if (watch.poll("game.dylib")) {
  ///   Result<os::Library> lib = os::Library::load_copy("game.dylib");
  ///   if (lib) {
  ///     lib->unload();
  ///   } else {
  ///     watch.retry();   // try the same version again later
  ///   }
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`poll`](poll.md) | Reports the version again after `retry`. |
  /// | [`os::Library::load_copy`](../../dylib/Library/load_copy.md) | Loads a library that may not be finished yet. |
  void retry();
};

/// @page DirEntry  os::DirEntry
/// One entry of a directory. [`list_dir`](list_dir.md) returns an array of `DirEntry`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Str name` | One component, without the directory. A zero byte follows it. `list_dir` allocates the characters from its allocator. |
/// | `PathKind kind` | What the entry is. |
///
/// ## Notes
///
/// `name` is the name as the system has it. On Linux and macOS a backslash in a name stays a character of the name, and is not turned into a separator.
///
/// ## Example
///
/// ```cpp
/// Arena arena = Arena::create(h, 16 * 1024);
/// Allocator a = arena.allocator();
///
/// Result<Array<os::DirEntry>> entries = os::list_dir(".", a);
/// if (entries) {
///   for (const os::DirEntry& e : *entries) {
///     if (e.kind == os::PathKind::Directory) print("%s/\n", e.name);
///   }
/// }
///
/// arena.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::list_dir`](list_dir.md) | Returns the entries of a directory. |
/// | [`os::PathKind`](PathKind.md) | The type of `kind`. |
struct DirEntry {
  Str name; // one component, no directory; NUL-terminated
  PathKind kind;
};

/// @page list_dir  os::list_dir
/// Returns the entries of the directory at `path`, sorted by name in byte order. The entries `.` and `..` are left out.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The directory to list. |
/// | `a` | The allocator for the array and for every name. |
///
/// ## Return value
///
/// An [`Array`](../../array/Array.md) of [`DirEntry`](DirEntry.md), one for each entry of the directory. The array and every name are allocated from `a`, so use an arena. When `a` is not an arena, free each name with `a.free(const_cast<char*>(e.name.data()), e.name.size() + 1)` and then the array with `free(a)`.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::NotFound` | Nothing is at `path`. |
/// | `Error::InvalidArgument` | `path` is not a directory. |
/// | `Error::PermissionDenied` | The directory cannot be read. |
///
/// On the `posix` backend, the code follows the system's error number, so other codes are possible. On the `sdl3` backend, the function returns `Error::PermissionDenied` for any failure on a directory that exists. On failure, the function frees everything it allocated.
///
/// ## Notes
///
/// On the `posix` backend, `kind` follows symbolic links and describes what a link points to. If the kind of an entry cannot be read, `kind` is `PathKind::Other`.
///
/// ## Example
///
/// ```cpp
/// Arena arena = Arena::create(h, 16 * 1024);
/// Allocator a = arena.allocator();
///
/// Result<Array<os::DirEntry>> entries = os::list_dir(".", a);
/// if (entries) {
///   for (const os::DirEntry& e : *entries) print("%s\n", e.name);
/// }
///
/// Result<Array<os::DirEntry>> none = os::list_dir("no such directory", a);
/// OAT_ASSERT(!none && none.error() == Error::NotFound);
///
/// arena.destroy();
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::DirEntry`](DirEntry.md) | One entry. |
/// | [`os::create_dirs`](create_dirs.md) | Creates a directory. |
/// | [`Arena`](../../memory/Arena.md) | The allocator to give `list_dir`. |
[[nodiscard]] Result<Array<DirEntry>> list_dir(Str path, Allocator& a);

/// @page create_dirs  os::create_dirs
/// Creates the directory at `path` and any of its parents that are missing. The function succeeds if the directory already exists.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The directory to create. |
///
/// ## Return value
///
/// Nothing, once the directory exists.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::AlreadyExists` | Something that is not a directory is at `path`. |
/// | `Error::Io` | The directory cannot be created, on the `sdl3` backend. |
///
/// On the `posix` backend, other failures follow the system's error number.
///
/// ## Example
///
/// ```cpp
/// Result<void> made = os::create_dirs("saves/slot1");
/// OAT_ASSERT(made && os::exists("saves/slot1"));
///
/// Result<void> again = os::create_dirs("saves/slot1");   // already there: succeeds
/// OAT_ASSERT(again.has_value());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::remove`](remove.md) | Removes an empty directory. |
/// | [`os::user_data_dir`](user_data_dir.md) | Returns a directory that is created for you. |
[[nodiscard]] Result<void> create_dirs(Str path);

/// @page remove  os::remove
/// Removes the file or the empty directory at `path`. The function succeeds if nothing is there.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The file or empty directory to remove. |
///
/// ## Return value
///
/// Nothing, once nothing is at `path`.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::Io` | The path cannot be removed, for example because it is a directory that is not empty. |
///
/// On the `posix` backend, the code follows the system's error number, so other codes are possible. The `posix` backend also succeeds when a part of `path` before the last component is a file rather than a directory.
///
/// ## Notes
///
/// The function does not remove what is inside a directory. Remove the entries one by one first, as [`list_dir`](list_dir.md) lists them.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::write_entire_file("old.txt", Str("x")).has_value());
///
/// Result<void> gone = os::remove("old.txt");
/// OAT_ASSERT(gone && !os::exists("old.txt"));
///
/// Result<void> again = os::remove("old.txt");   // nothing there: succeeds
/// OAT_ASSERT(again.has_value());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::create_dirs`](create_dirs.md) | Creates directories. |
/// | [`os::rename`](rename.md) | Moves a file instead of removing it. |
[[nodiscard]] Result<void> remove(Str path);

/// @page rename  os::rename
/// Renames the file or directory at `from` to `to`. If something is at `to`, the function replaces it.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `from` | The file or directory to rename. |
/// | `to` | The new path. It must be on the same volume as `from`. |
///
/// ## Return value
///
/// Nothing, once `from` has its new name.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::NotFound` | Nothing is at `from`. |
/// | `Error::Io` | The rename failed for another reason, on the `sdl3` backend. |
///
/// On the `posix` backend, the code follows the system's error number, so other codes are possible.
///
/// ## Notes
///
/// [`write_entire_file`](../file/write_entire_file.md) renames a temporary file over its target with this function.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::write_entire_file("draft.txt", Str("text")).has_value());
///
/// Result<void> moved = os::rename("draft.txt", "final.txt");
/// OAT_ASSERT(moved && os::exists("final.txt") && !os::exists("draft.txt"));
///
/// Result<void> missing = os::rename("draft.txt", "other.txt");
/// OAT_ASSERT(!missing && missing.error() == Error::NotFound);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::remove`](remove.md) | Removes a file. |
/// | [`os::write_entire_file`](../file/write_entire_file.md) | Replaces a file through a rename. |
[[nodiscard]] Result<void> rename(Str from, Str to);

/// @page exe_dir  os::exe_dir
/// Returns the directory that the running executable is in, ending with `/`. Inside a macOS `.app` bundle, the `sdl3` backend returns the bundle's `Resources` directory instead.
///
/// ## Return value
///
/// The directory, ending with `/` and followed by a zero byte. The text is empty if the platform cannot tell. The text is stored for the life of the program and is not freed.
///
/// ## Notes
///
/// The first call finds the directory and keeps it, and later calls return the same text. The first call is safe to make from several threads at once.
///
/// On the `posix` backend, the function reads `/proc/self/exe` on Linux, and on macOS it asks the system for the executable's path and resolves symbolic links in it. On the `sdl3` backend, the function asks SDL and turns every `\` into `/`.
///
/// ## Example
///
/// ```cpp
/// Str dir = os::exe_dir();
/// if (!dir.empty()) {
///   Str data = os::join(dir, "data/level1.txt", temp);
///   print("loading %s\n", data);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::user_data_dir`](user_data_dir.md) | A directory the program may write to. |
/// | [`os::join`](../path/join.md) | Joins the directory and a file name. |
Str exe_dir();

/// @page user_data_dir  os::user_data_dir
/// Returns a directory for this user and this application, for saves and settings, and creates it if it is missing.
///
/// | System | Directory |
/// | --- | --- |
/// | Linux | `$XDG_DATA_HOME/org/app/`, or `~/.local/share/org/app/` when `XDG_DATA_HOME` is not set |
/// | macOS | `~/Library/Application Support/org/app/` |
/// | Windows | The folder that SDL chooses under the user's `AppData` |
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `org` | The name of the organization. An empty `org` is left out of the path. |
/// | `app` | The name of the application. |
/// | `a` | The allocator for the text. |
///
/// ## Return value
///
/// The directory, ending with `/` and followed by a zero byte. The text is allocated from `a`. Free it with `a.free(const_cast<char*>(dir.data()), dir.size() + 1)`, or allocate it from an arena.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::NotFound` | The `posix` backend cannot find the home directory. |
/// | `Error::Io` | SDL cannot give or create the directory, on the `sdl3` backend. |
///
/// On the `posix` backend, a failure to create a directory follows the system's error number.
///
/// ## Notes
///
/// The `sdl3` backend asks SDL for the directory. The `posix` backend builds the same path itself, and creates each missing directory with mode `0700`. On macOS, the `posix` backend takes the home directory from the user database, and uses `$HOME` only when the database has no entry. On Linux it uses `$XDG_DATA_HOME`, and then `$HOME`.
///
/// Every `\` in the text is turned into `/`.
///
/// ## Example
///
/// ```cpp
/// Result<Str> dir = os::user_data_dir("example", "notes", h);
/// if (dir) {
///   Str file = os::join(*dir, "settings.txt", temp);
///   print("settings go in %s\n", file);
///   h.free(const_cast<char*>(dir->data()), dir->size() + 1);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::exe_dir`](exe_dir.md) | The directory the executable is in. |
/// | [`os::create_dirs`](create_dirs.md) | Creates more directories inside this one. |
[[nodiscard]] Result<Str> user_data_dir(Str org, Str app, Allocator& a);

} // namespace oat::os
