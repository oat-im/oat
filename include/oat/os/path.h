// oat/os/path.h - path string helpers. Pure string work: nothing here touches
// the file system. Paths are UTF-8 with '/' separators.
//
// These helpers take a backslash for a separator on every system. On Linux
// and macOS it can also be a character in a file name: list_dir returns such
// a name as it is and the file functions take it as it is, but join and
// normalize would turn it into '/'. Build that one path by hand.
#pragma once

/// @header
/// Functions that take paths apart and put them together. They work on the text only and never touch the file system.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/path.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/path.h`](../../../include/oat/os/path.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Files, paths and time](../../guide/4-os/02-files-and-paths.md) |
///
/// Paths are UTF-8 text with `/` between components. Every function in this header also treats a `\` as a separator, on every system.
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::filename`](path/filename.md) | Returns the last component. |
/// | [`os::extension`](path/extension.md) | Returns the extension of the last component, with its dot. |
/// | [`os::stem`](path/stem.md) | Returns the last component without its extension. |
/// | [`os::parent`](path/parent.md) | Returns everything before the last component. |
/// | [`os::is_absolute`](path/is_absolute.md) | Tests whether a path starts at a root. |
/// | [`os::join`](path/join.md) | Joins two paths with one separator. |
/// | [`os::normalize`](path/normalize.md) | Removes repeated separators and resolves `.` and `..` components. |
///
/// ## Notes
///
/// `filename`, `extension`, `stem`, `parent` and `is_absolute` return a view into the path, or a test of it, and allocate nothing. `join` and `normalize` allocate the result and put a zero byte after it.
///
/// On Linux and macOS a backslash can also be a character in a file name. [`list_dir`](fs/list_dir.md) returns such a name as it is, and the file functions take it as it is, but `join` and `normalize` turn the backslash into `/`, and `filename` splits the name at it. Build such a path by hand.
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/fs.h`](fs.md) | Functions that use paths on the file system. |
/// | [`oat/os/file.h`](file.md) | Reading and writing files. |
/// | [`oat/str.h`](../str.md) | `Str`, the type of a path. |

#include "../base.h"
#include "../memory.h"

namespace oat::os {

/// @page filename  os::filename
/// Returns the last component of `path`: the text after the last `/` or `\`. If `path` has no separator, the whole of `path` is the last component.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to take apart. |
///
/// ## Return value
///
/// A view into `path`, valid for as long as `path` is. The view is empty if `path` ends with a separator.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::filename("a/b/c.txt") == "c.txt");
/// OAT_ASSERT(os::filename("a\\b\\c.txt") == "c.txt");
/// OAT_ASSERT(os::filename("c.txt") == "c.txt");
/// OAT_ASSERT(os::filename("a/b/") == "");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::parent`](parent.md) | Returns everything before the last component. |
/// | [`os::stem`](stem.md) | Returns the last component without its extension. |
/// | [`os::join`](join.md) | Puts a directory and a file name together. |
Str filename(Str path);

/// @page extension  os::extension
/// Returns the extension of the last component of `path`, with its dot: the text from the last `.` of the component to its end.
///
/// A dot at the start of the component, as in `.gitignore`, does not begin an extension. The components `.` and `..` have no extension.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to take apart. |
///
/// ## Return value
///
/// A view into `path`, valid for as long as `path` is. The view is empty if the last component has no extension. A component that ends with a dot, as in `file.`, gives `"."`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::extension("a/b.tar.gz") == ".gz");
/// OAT_ASSERT(os::extension("notes.txt") == ".txt");
/// OAT_ASSERT(os::extension(".gitignore") == "");
/// OAT_ASSERT(os::extension("dir.d/README") == "");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::stem`](stem.md) | Returns the last component without its extension. |
/// | [`os::filename`](filename.md) | Returns the last component. |
Str extension(Str path);

/// @page stem  os::stem
/// Returns the last component of `path` without its extension. The result is [`filename`](filename.md) with the text of [`extension`](extension.md) removed from its end.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to take apart. |
///
/// ## Return value
///
/// A view into `path`, valid for as long as `path` is. A component with no extension is returned whole.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::stem("a/b.tar.gz") == "b.tar");
/// OAT_ASSERT(os::stem("saves/game.sav") == "game");
/// OAT_ASSERT(os::stem(".gitignore") == ".gitignore");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::extension`](extension.md) | Returns the part that `stem` leaves out. |
/// | [`os::filename`](filename.md) | Returns the last component with its extension. |
Str stem(Str path);

/// @page parent  os::parent
/// Returns everything before the last component of `path`, without the separator between them. A root is kept whole: the parent of `/a` is `/`, and the parent of `C:/a` is `C:/`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to take apart. |
///
/// ## Return value
///
/// A view into `path`, valid for as long as `path` is. The view is empty if `path` has no separator. A `\` in the view is left as it is.
///
/// ## Notes
///
/// If `path` ends with a separator, the last component is empty, so the parent is `path` without that separator: the parent of `a/b/` is `a/b`.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::parent("a/b/c") == "a/b");
/// OAT_ASSERT(os::parent("/a") == "/");
/// OAT_ASSERT(os::parent("C:/a") == "C:/");
/// OAT_ASSERT(os::parent("a") == "");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::filename`](filename.md) | Returns the last component. |
/// | [`os::normalize`](normalize.md) | Resolves `..` components in a path. |
Str parent(Str path);

/// @page is_absolute  os::is_absolute
/// Tests whether `path` starts at a root: with a separator, or with a drive letter, a colon and a separator, as in `C:/`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to test. |
///
/// ## Return value
///
/// `true` if `path` starts with `/` or `\`, or with a letter from `A` to `Z` or `a` to `z`, a `:` and a separator. `false` otherwise, including for an empty path and for `C:a`, which has a drive but no root.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::is_absolute("/usr/share"));
/// OAT_ASSERT(os::is_absolute("C:\\Users"));
/// OAT_ASSERT(!os::is_absolute("saves/game.sav"));
/// OAT_ASSERT(!os::is_absolute("C:saves"));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::join`](join.md) | Returns the right-hand path when it is absolute. |
/// | [`os::normalize`](normalize.md) | Keeps the root of an absolute path. |
bool is_absolute(Str path);

/// @page join  os::join
/// Returns `left`, then `/`, then `right`, with no doubled separator. If `left` already ends with a separator, no `/` is added.
///
/// If `right` is absolute, or `left` is empty, the result is `right`. If `right` is empty, the result is `left`. Every `\` in the result becomes `/`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `left` | The first path, usually a directory. |
/// | `right` | The path to add after it. |
/// | `a` | The allocator for the result. |
///
/// ## Return value
///
/// The joined path, allocated from `a` and followed by a zero byte. Free it with `a.free(const_cast<char*>(p.data()), p.size() + 1)`, or allocate it from an arena.
///
/// ## Notes
///
/// `join` does not resolve `.` or `..` components. Pass the result to [`normalize`](normalize.md) to tidy it.
///
/// ## Example
///
/// ```cpp
/// Str path = os::join("saves", "slot1/game.sav", temp);
/// OAT_ASSERT(path == "saves/slot1/game.sav");
///
/// OAT_ASSERT(os::join("saves/", "game.sav", temp) == "saves/game.sav");
/// OAT_ASSERT(os::join("saves", "/tmp/x", temp) == "/tmp/x");
/// OAT_ASSERT(os::join("a\\b", "c", temp) == "a/b/c");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::normalize`](normalize.md) | Resolves `.` and `..` components. |
/// | [`os::parent`](parent.md) | Takes off the last component. |
Str join(Str left, Str right, Allocator& a);

/// @page normalize  os::normalize
/// Returns `path` with every `\` turned into `/`, repeated separators collapsed, `.` components removed, and each `..` component resolved against the component before it where there is one. A trailing separator is dropped.
///
/// A leading `..` that cannot be resolved is kept. A root is never removed: `/`, a drive such as `C:` or `C:/`, or the `//server/share` at the start of a UNC path. A `..` directly after a root is dropped.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The path to tidy. |
/// | `a` | The allocator for the result. |
///
/// ## Return value
///
/// The tidied path, allocated from `a` and followed by a zero byte. An empty result is `"."`.
///
/// ## Notes
///
/// The function allocates `path.size() + 1` bytes, or 2 bytes for an empty `path`, which can be more than the result needs. Allocate the result from an arena, or free it with the size of `path`.
///
/// `normalize` works on the text only. It does not follow symbolic links, so `a/link/..` gives `a` even if `link` points somewhere else.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::normalize("a/./b/../c", temp) == "a/c");
/// OAT_ASSERT(os::normalize("C:\\a\\..\\b", temp) == "C:/b");
/// OAT_ASSERT(os::normalize("../a", temp) == "../a");
/// OAT_ASSERT(os::normalize("/../a", temp) == "/a");
/// OAT_ASSERT(os::normalize("//server/share/x/../y", temp) == "//server/share/y");
/// OAT_ASSERT(os::normalize("", temp) == ".");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::join`](join.md) | Puts two paths together without resolving them. |
/// | [`os::is_absolute`](is_absolute.md) | Tests whether a path has a root. |
Str normalize(Str path, Allocator& a);

} // namespace oat::os
