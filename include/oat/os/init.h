// oat/os/init.h - start-up and error text.
#pragma once

/// @header
/// `os::init` prepares the OS layer at start-up. `os::last_error_text` returns the system's message for the last failure of an `oat::os` call.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/init.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/init.h`](../../../include/oat/os/init.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Choosing a backend](../../guide/4-os/01-backends.md) |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::init`](init/init.md) | Sends SDL's memory allocations through `oat::heap()` on the `sdl3` backend. |
/// | [`os::last_error_text`](init/last_error_text.md) | Returns the system's message for the calling thread's last failure. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/base.h`](../base.md) | `Result` and `Error`. |
/// | [`oat/os/fs.h`](fs.md) | How each backend chooses the error code for file system calls. |
/// | [`oat/os/file.h`](file.md) | File reading and writing, which fail with these codes. |

#include "../base.h"

namespace oat::os {

/// @page init  os::init
/// On the `sdl3` backend, makes SDL allocate through [`heap()`](../../memory.md), so that [`heap_stats()`](../../memory.md) counts SDL's memory. On the `posix` backend, `init` does nothing and succeeds.
///
/// Call `init` once, before any other SDL call. SDL cannot change its allocator after it has allocated memory. A second call after one that succeeded does nothing and succeeds.
///
/// ## Return value
///
/// Nothing, on success.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::InvalidArgument` | On the `sdl3` backend, SDL has already allocated memory. |
/// | `Error::Unknown` | On the `sdl3` backend, SDL refused the new memory functions. |
///
/// ## Notes
///
/// The rest of `oat::os` works without `init`. Only the counting of SDL's memory needs it.
///
/// Each block that SDL allocates through `heap()` carries a 16-byte header that holds its size, so `heap_stats()` counts 16 bytes more than SDL asked for.
///
/// ## Example
///
/// ```cpp
/// Result<void> started = os::init();
/// if (!started) print("init failed: %s\n", os::last_error_text());
///
/// Result<void> again = os::init();  // does nothing after a success
/// OAT_ASSERT(!started || again.has_value());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::last_error_text`](last_error_text.md) | The text that explains a failure. |
/// | [`Result`](../../base/Result.md) | The type that `init` returns. |
[[nodiscard]] Result<void> init();

/// @page last_error_text  os::last_error_text
/// Returns the system's own text for the last failure of an `oat::os` call on the calling thread. The text stays valid until the calling thread's next `oat::os` call.
///
/// ## Return value
///
/// The text, at most 255 bytes long. A longer message is cut at 255 bytes. The text is empty on a thread where no `oat::os` call has failed.
///
/// ## Notes
///
/// Every `oat::os` call that can fail returns a [`Result`](../../base/Result.md). The `Error` code in the `Result` is chosen by oat, and the text from `last_error_text` comes from the system. On the `posix` backend the code is mapped from the system's error number. SDL reports failures as text only, so on the `sdl3` backend the code is oat's best guess. Branch on the code, and show the text to people.
///
/// Each thread has its own error text.
///
/// ## Example
///
/// ```cpp
/// Result<Span<u8>> bytes = os::read_entire_file("missing.txt", temp);
/// if (!bytes) {
///   print("could not read missing.txt: %s\n", os::last_error_text());
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::init`](init.md) | Sets the text when it fails. |
/// | [`Error`](../../base/Error.md) | The codes that oat chooses. |
Str last_error_text();

} // namespace oat::os
