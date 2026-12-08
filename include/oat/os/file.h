// oat/os/file.h - file I/O.
//
// Error codes: see the note at the top of os/fs.h.
#pragma once

/// @header
/// `os::read_entire_file` and `os::write_entire_file` read and replace a whole file in one call. `os::File` reads and writes a file in parts.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/os/file.h>`, or `<oat/os.h>` for all of the OS layer |
/// | Source | [`include/oat/os/file.h`](../../../include/oat/os/file.h) |
/// | Library | `oat::sdl3` or `oat::posix`; `oat::os` names whichever one the build of oat has |
/// | Namespace | `oat::os` |
/// | Guide | [Files, paths and time](../../guide/4-os/02-files-and-paths.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::File`](file/File.md) | An open file that is read and written in parts. |
/// | [`os::FileHandle`](file/FileHandle.md) | The backend's file, declared in the header and defined by each backend. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::read_entire_file`](file/read_entire_file.md) | Reads a whole file into memory. |
/// | [`os::write_entire_file`](file/write_entire_file.md) | Replaces a file so that a crash leaves either the old or the new contents. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::OpenMode`](file/OpenMode.md) | Says how `File::open` opens a file. |
/// | [`os::SeekFrom`](file/SeekFrom.md) | Names the point that `File::seek` counts from. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/os/fs.h`](fs.md) | Directories, file metadata, `rename` and `remove`. |
/// | [`oat/os/path.h`](path.md) | Building and taking apart paths. |
/// | [`oat/os/init.h`](init.md) | `last_error_text`, the system's message for a failure. |
/// | [`oat/memory.h`](../memory.md) | `Allocator` and `Arena`. |

#include "../base.h"
#include "../memory.h"

namespace oat::os {

/// @page FileHandle  os::FileHandle
/// `FileHandle` is the backend's open file. The header declares it and each backend defines it, so a program only holds pointers to it, in [`File::handle`](File.md).
///
/// On the `posix` backend, a `FileHandle` holds the file descriptor. On the `sdl3` backend, a `FileHandle*` is SDL's `SDL_IOStream*`.
///
/// ## Example
///
/// ```cpp
/// os::File file;
/// OAT_ASSERT(file.handle == nullptr);
///
/// Result<os::File> opened = os::File::open("out.txt", os::OpenMode::Write);
/// if (opened) {
///   os::FileHandle* handle = opened->handle;
///   OAT_ASSERT(handle != nullptr);
///   (void)opened->close();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::File`](File.md) | Holds a pointer to a `FileHandle`. |
struct FileHandle; // defined by the backend

/// @page read_entire_file  os::read_entire_file
/// Reads the whole file at `path` into memory allocated from `a`. The function opens the file, reads its size, allocates that many bytes and one more, reads until the buffer is full, and closes the file.
///
/// The buffer has one zero byte after the end, so text in it can be used as a C string.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The file to read. |
/// | `a` | The allocator for the bytes. |
///
/// ## Return value
///
/// The bytes of the file. Free them with `a.free(bytes.data(), bytes.size() + 1)`, or allocate them from an arena.
///
/// ## Errors
///
/// | Error | When |
/// | --- | --- |
/// | `Error::Io` | Fewer bytes could be read than the size the file had when it was opened, because the file shrank or a read failed. |
///
/// Errors from [`File::open`](File/open.md) and [`File::size`](File/size.md) are returned as they are. `Error::NotFound` means that nothing is at `path`. On failure, the function frees the buffer and closes the file.
///
/// ## Notes
///
/// The function reads only as many bytes as the size it found when it opened the file. Bytes that another program adds while the function reads are not read, and that is not an error.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::write_entire_file("hello.txt", Str("hello\n")).has_value());
///
/// Result<Span<u8>> bytes = os::read_entire_file("hello.txt", h);
/// if (bytes) {
///   OAT_ASSERT(bytes->size() == 6 && bytes->data()[6] == 0);
///   print("%s", reinterpret_cast<const char*>(bytes->data()));   // hello
///   h.free(bytes->data(), bytes->size() + 1);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::write_entire_file`](write_entire_file.md) | Replaces a whole file. |
/// | [`File::read`](File/read.md) | Reads a file in parts. |
/// | [`Allocator`](../../memory/Allocator.md) | Where the bytes come from. |
[[nodiscard]] Result<Span<u8>> read_entire_file(Str path, Allocator& a);

/// @page write_entire_file  os::write_entire_file
/// ```cpp nocheck
/// [[nodiscard]] Result<void> write_entire_file(Str path, Span<const u8> bytes);   // (1)
/// [[nodiscard]] Result<void> write_entire_file(Str path, Str text);               // (2)
/// ```
///
/// Replaces the file at `path` with new contents, or creates it.
///
/// 1. Writes `bytes`.
/// 2. Writes the characters of `text`.
///
/// The function writes `<path>.tmp`, forces its contents onto the disk, and then renames it over `path`. After a crash or a power cut, `path` holds either the whole old contents or the whole new contents, never part of a file. Whether the rename itself has reached the disk when the power goes is up to the file system, and either outcome is a whole file.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `path` | The file to replace or create. |
/// | `bytes`, `text` | The new contents. |
///
/// ## Return value
///
/// Nothing, once the new contents are in place.
///
/// ## Errors
///
/// The function returns the first error from opening, writing, flushing or closing `<path>.tmp`, or from renaming it over `path`. See [`File::open`](File/open.md) and [`os::rename`](../fs/rename.md) for the codes. If a step fails, the function removes `<path>.tmp` and keeps the error text of the first failure for [`os::last_error_text`](../init.md).
///
/// ## Notes
///
/// Forcing the data onto the disk can take tens of milliseconds on some disks. Use `write_entire_file` for saves and settings, and use [`File`](File.md) for large amounts of output.
///
/// A file that is already at `<path>.tmp` is replaced. The temporary file is in the same directory as `path`, so the rename stays on one volume.
///
/// ## Example
///
/// ```cpp
/// Result<void> saved = os::write_entire_file("settings.txt", Str("volume=7\n"));
/// if (!saved) print("save failed: %s\n", os::last_error_text());
///
/// const u8 header[] = {0x4f, 0x41, 0x54, 0x01};
/// Result<void> wrote = os::write_entire_file("save.bin", Span<const u8>(header));
/// OAT_ASSERT(wrote.has_value());
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::read_entire_file`](read_entire_file.md) | Reads a whole file. |
/// | [`File::flush`](File/flush.md) | Forces written data onto the disk. |
/// | [`os::rename`](../fs/rename.md) | Replaces one file with another. |
[[nodiscard]] Result<void> write_entire_file(Str path, Span<const u8> bytes);
[[nodiscard]] Result<void> write_entire_file(Str path, Str text);

/// @page OpenMode  os::OpenMode
/// ```cpp nocheck
/// enum class OpenMode : u8 {
///   Read,
///   Write,
///   Append,
///   ReadWrite,
/// };
/// ```
///
/// Says how [`File::open`](File/open.md) opens a file: for reading, writing or both, and whether the file is created or emptied.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Read` | Opens the file for reading. The file must exist. |
/// | `Write` | Opens the file for writing. The file is created if it is missing, or emptied if it exists. |
/// | `Append` | Opens the file for writing at the end. The file is created if it is missing, and every write goes to the end. |
/// | `ReadWrite` | Opens the file for reading and writing. The file must exist, and its contents are kept. |
///
/// ## Notes
///
/// A mode that needs the file to exist returns `Error::NotFound` from `File::open` when nothing is at the path.
///
/// ## Example
///
/// ```cpp
/// OAT_ASSERT(os::write_entire_file("count.txt", Str("0")).has_value());
///
/// Result<os::File> file = os::File::open("count.txt", os::OpenMode::ReadWrite);
/// if (file) {
///   const u8 digit[] = {'1'};
///   Result<void> wrote = file->write(digit);   // replaces the first byte
///   OAT_ASSERT(wrote);
///   (void)file->close();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`File::open`](File/open.md) | Takes an `OpenMode`. |
/// | [`os::SeekFrom`](SeekFrom.md) | The points that `File::seek` counts from. |
enum class OpenMode : u8 {
  Read,      // must exist
  Write,     // created or truncated
  Append,    // created if missing; writes go to the end
  ReadWrite, // must exist; contents kept
};

/// @page SeekFrom  os::SeekFrom
/// Names the point that [`File::seek`](File/seek.md) counts its offset from.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Start` | Counts from the start of the file. A negative offset is refused. |
/// | `Current` | Counts from the current position. |
/// | `End` | Counts from the end of the file. |
///
/// ## Example
///
/// ```cpp
/// Result<os::File> file = os::File::open("data.bin", os::OpenMode::Read);
/// if (file) {
///   Result<u64> at = file->seek(4, os::SeekFrom::Start);
///   Result<u64> on = file->seek(2, os::SeekFrom::Current);
///   OAT_ASSERT(at && on && *on == 6);
///   (void)file->close();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`File::seek`](File/seek.md) | Takes a `SeekFrom`. |
/// | [`os::OpenMode`](OpenMode.md) | The ways a file can be opened. |
enum class SeekFrom : u8 { Start, Current, End };

/// @page File  os::File
/// A `File` is an open file that is read and written in parts. It holds a pointer to the backend's open file. [`open`](File/open.md) makes one, and [`close`](File/close.md) releases it. A `File` that `open` did not return has `handle` set to `nullptr`.
///
/// `File` has no destructor. A program that opens a file calls `close` on it, or the handle stays open.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `FileHandle* handle` | The backend's file, or `nullptr` if the file is not open. It starts as `nullptr`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`open`](File/open.md) | Opens the file at a path in an [`OpenMode`](OpenMode.md). This function is static. |
/// | [`read`](File/read.md) | Reads up to the size of a buffer and returns how many bytes it read. |
/// | [`write`](File/write.md) | Writes all of a buffer, or fails. |
/// | [`seek`](File/seek.md) | Moves the position and returns the new position from the start. |
/// | [`size`](File/size.md) | Returns the size of the file in bytes. |
/// | [`flush`](File/flush.md) | Forces everything written so far onto the disk. |
/// | [`close`](File/close.md) | Releases the handle. |
/// | [`is_open`](File/is_open.md) | Tests whether `handle` is not `nullptr`. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`os::read_entire_file`](read_entire_file.md) | Reads a whole file into memory. |
/// | [`os::write_entire_file`](write_entire_file.md) | Replaces a whole file. |
///
/// ## Notes
///
/// `read`, `write`, `seek`, `size` and `flush` assert that the file is open.
///
/// Error codes depend on the backend. The `posix` backend maps the system's error number. The `sdl3` backend reports most failures of `read`, `write`, `size`, `flush` and `close` as `Error::Io`. [`os::last_error_text`](../init.md) returns the system's own message for the last failure.
///
/// ## Example
///
/// ```cpp
/// Result<os::File> file = os::File::open("log.txt", os::OpenMode::Write);
/// if (file) {
///   const u8 line[] = {'o', 'k', '\n'};
///   Result<void> wrote = file->write(line);
///   Result<u64> size = file->size();
///   OAT_ASSERT(wrote && size && *size == 3);
///   Result<void> closed = file->close();
///   OAT_ASSERT(closed && !file->is_open());
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`os::OpenMode`](OpenMode.md) | The ways a file can be opened. |
/// | [`os::read_entire_file`](read_entire_file.md) | Reads a whole file without a `File`. |
struct File {
  FileHandle* handle = nullptr;

  /// @page File/open  os::File::open
  /// Opens the file at `path` in `mode` and returns a [`File`](../File.md) that holds it. In `OpenMode::Append`, every write goes to the end of the file.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `path` | The file to open, as UTF-8 text. |
  /// | `mode` | How to open the file. [`OpenMode`](../OpenMode.md) says which modes create the file and which empty it. |
  ///
  /// ## Return value
  ///
  /// The open file. Release it with [`close`](close.md).
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::NotFound` | `mode` is `Read` or `ReadWrite` and nothing is at `path`, or the directory that would hold a new file does not exist. |
  /// | `Error::InvalidArgument` | `path` is a directory. |
  /// | `Error::PermissionDenied` | The file exists but cannot be opened, or the file cannot be created in its directory. |
  ///
  /// The `posix` backend maps the system's error number, so other codes are possible, and `Error::Io` stands for any error number that has no code of its own. The `sdl3` backend looks at the path after a failure, and returns `Error::PermissionDenied` for any file that exists but cannot be opened, whatever the real cause was. [`os::last_error_text`](../../init.md) returns the system's own message.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend, the function asks the system to create a new file with the permission bits `0666`. The descriptor is not passed on to a program that the process starts with `exec`. The handle is allocated from [`heap`](../../../memory.md), and `close` frees it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> missing = os::File::open("no such file.txt", os::OpenMode::Read);
  /// OAT_ASSERT(!missing && missing.error() == Error::NotFound);
  ///
  /// Result<os::File> file = os::File::open("scores.txt", os::OpenMode::Append);
  /// if (file) {
  ///   OAT_ASSERT(file->is_open());
  ///   (void)file->close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`close`](close.md) | Releases what `open` returns. |
  /// | [`os::OpenMode`](../OpenMode.md) | The ways a file can be opened. |
  /// | [`os::path_info`](../../fs/path_info.md) | Tells whether a path is a file or a directory before opening it. |
  [[nodiscard]] static Result<File> open(Str path, OpenMode mode);

  /// @page File/read  os::File::read
  /// Reads up to `out.size()` bytes from the current position into `out`, and moves the position past them. The function can read fewer bytes than asked for, so a loop that needs a full buffer calls it again.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives the bytes. An empty `out` reads nothing. |
  ///
  /// ## Return value
  ///
  /// The number of bytes read, from 1 to `out.size()`. If `out` is empty, the function returns 0.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::EndOfStream` | The position is at the end of the file and `out` is not empty. |
  /// | `Error::Io` | The read failed. On the `posix` backend the code follows the system's error number instead. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the file is open.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> file = os::File::open("data.bin", os::OpenMode::Read);
  /// if (file) {
  ///   u8 buf[256];
  ///   usize total = 0;
  ///   for (;;) {
  ///     Result<usize> n = file->read(buf);
  ///     if (!n) {
  ///       if (n.error() != Error::EndOfStream) print("read failed: %s\n", os::last_error_text());
  ///       break;
  ///     }
  ///     total += *n;
  ///   }
  ///   print("%u bytes\n", total);
  ///   (void)file->close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`write`](write.md) | Writes bytes at the position. |
  /// | [`os::read_entire_file`](../read_entire_file.md) | Reads a whole file in one call. |
  [[nodiscard]] Result<usize> read(Span<u8> out);
  /// @page File/write  os::File::write
  /// Writes all of `bytes` at the current position, or fails. In `OpenMode::Append` the bytes go to the end of the file. The bytes may wait in the operating system's cache; [`flush`](flush.md) forces them onto the disk.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bytes` | The bytes to write. An empty span writes nothing and succeeds. |
  ///
  /// ## Return value
  ///
  /// Nothing, if every byte was written.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The write failed. On the `posix` backend the code follows the system's error number instead. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the file is open.
  ///
  /// ## Notes
  ///
  /// On the `posix` backend, the function repeats the system call until every byte is written, and tries again after a signal interrupts it. Some bytes may be in the file when a later part of the write fails.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> file = os::File::open("out.bin", os::OpenMode::Write);
  /// if (file) {
  ///   const u8 header[] = {0x4f, 0x41, 0x54, 0x01};
  ///   Result<void> wrote = file->write(header);
  ///   if (!wrote) print("write failed: %s\n", os::last_error_text());
  ///   (void)file->close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`read`](read.md) | Reads bytes from the position. |
  /// | [`flush`](flush.md) | Forces written bytes onto the disk. |
  /// | [`os::write_entire_file`](../write_entire_file.md) | Replaces a whole file in one call. |
  [[nodiscard]] Result<void> write(Span<const u8> bytes);
  /// @page File/seek  os::File::seek
  /// Moves the position to `offset` bytes from the point that `from` names. The next [`read`](read.md) or [`write`](write.md) starts there.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `offset` | The distance in bytes. A negative value counts back from the point. |
  /// | `from` | The point to count from: the start, the current position or the end. See [`SeekFrom`](../SeekFrom.md). |
  ///
  /// ## Return value
  ///
  /// The new position, in bytes from the start of the file.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::InvalidArgument` | `from` is `SeekFrom::Start` and `offset` is negative. On the `sdl3` backend, any other failure of the seek also returns this code. |
  ///
  /// On the `posix` backend, other failures follow the system's error number.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the file is open.
  ///
  /// ## Notes
  ///
  /// The function refuses a negative offset from the start on every backend, because systems differ in what they do with one.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> file = os::File::open("data.bin", os::OpenMode::Read);
  /// if (file) {
  ///   Result<u64> end = file->seek(0, os::SeekFrom::End);
  ///   Result<u64> size = file->size();
  ///   OAT_ASSERT(end && size && *end == *size);
  ///
  ///   Result<u64> start = file->seek(0, os::SeekFrom::Start);
  ///   OAT_ASSERT(start && *start == 0);
  ///
  ///   Result<u64> bad = file->seek(-1, os::SeekFrom::Start);
  ///   OAT_ASSERT(!bad && bad.error() == Error::InvalidArgument);
  ///   (void)file->close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`os::SeekFrom`](../SeekFrom.md) | The points that `seek` counts from. |
  /// | [`size`](size.md) | Returns the size of the file. |
  [[nodiscard]] Result<u64> seek(i64 offset, SeekFrom from);
  /// @page File/size  os::File::size
  /// Returns the size of the open file in bytes. The position does not move.
  ///
  /// ## Return value
  ///
  /// The size in bytes.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The size cannot be read. On the `posix` backend the code follows the system's error number instead. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the file is open.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// OAT_ASSERT(os::write_entire_file("five.txt", Str("12345")).has_value());
  ///
  /// Result<os::File> file = os::File::open("five.txt", os::OpenMode::Read);
  /// if (file) {
  ///   Result<u64> size = file->size();
  ///   OAT_ASSERT(size && *size == 5);
  ///   (void)file->close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`seek`](seek.md) | Moves the position, for example to the end. |
  /// | [`os::path_info`](../../fs/path_info.md) | Reads the size of a file without opening it. |
  [[nodiscard]] Result<u64> size();
  /// @page File/flush  os::File::flush
  /// Forces everything written so far onto the disk, past the operating system's cache.
  ///
  /// The function waits for the disk, so it is slow. Call it only for data that must survive a power cut.
  ///
  /// ## Return value
  ///
  /// Nothing, once the data is on the disk.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | The data could not be forced onto the disk. On the `posix` backend the code follows the system's error number instead. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the file is open.
  ///
  /// ## Notes
  ///
  /// On Apple systems the function asks for a full sync (`F_FULLFSYNC`), because an ordinary `fsync` there stops at the drive's own cache. On other `posix` systems it calls `fdatasync`. On the `sdl3` backend, SDL makes the same calls, and calls `FlushFileBuffers` on Windows.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> file = os::File::open("journal.bin", os::OpenMode::Append);
  /// if (file) {
  ///   const u8 record[] = {1, 2, 3, 4};
  ///   Result<void> done = file->write(record);
  ///   if (done) done = file->flush();
  ///   Result<void> closed = file->close();
  ///   OAT_ASSERT(done && closed);
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`close`](close.md) | Releases the file without forcing the data onto the disk. |
  /// | [`os::write_entire_file`](../write_entire_file.md) | Writes, flushes and renames in one call. |
  [[nodiscard]] Result<void> flush();
  /// @page File/close  os::File::close
  /// Hands buffered writes to the operating system and releases the handle. The handle is released and `handle` is set to `nullptr` even if `close` fails. If the file is not open, the function does nothing and succeeds.
  ///
  /// `close` does not force the data onto the disk. Call [`flush`](flush.md) first if the data must survive a power cut.
  ///
  /// ## Return value
  ///
  /// Nothing, if the buffered writes reached the operating system.
  ///
  /// ## Errors
  ///
  /// | Error | When |
  /// | --- | --- |
  /// | `Error::Io` | Handing over the buffered writes failed. On the `posix` backend the code follows the system's error number instead. |
  ///
  /// ## Notes
  ///
  /// On the `posix` backend, the function never calls `close` on the descriptor a second time. If a signal interrupts the call, the descriptor is already gone on Linux and macOS, and the function reports success.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// Result<os::File> file = os::File::open("out.txt", os::OpenMode::Write);
  /// if (file) {
  ///   Result<void> closed = file->close();
  ///   OAT_ASSERT(closed && !file->is_open());
  ///
  ///   Result<void> again = file->close();   // not open: does nothing
  ///   OAT_ASSERT(again.has_value());
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`open`](open.md) | Makes the handle that `close` releases. |
  /// | [`flush`](flush.md) | Forces the data onto the disk before closing. |
  [[nodiscard]] Result<void> close();

  /// @page File/is_open  os::File::is_open
  /// Tests whether the file is open, which is whether `handle` is not `nullptr`.
  ///
  /// ## Return value
  ///
  /// `true` if `handle` is not `nullptr`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// os::File none;
  /// OAT_ASSERT(!none.is_open());
  ///
  /// Result<os::File> file = os::File::open("out.txt", os::OpenMode::Write);
  /// if (file) {
  ///   OAT_ASSERT(file->is_open());
  ///   (void)file->close();
  ///   OAT_ASSERT(!file->is_open());
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`open`](open.md) | Opens a file. |
  /// | [`close`](close.md) | Sets `handle` back to `nullptr`. |
  bool is_open() const { return handle != nullptr; }
};

} // namespace oat::os
