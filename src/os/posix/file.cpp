#include "posix_internal.h"

#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace oat::os {

struct FileHandle {
  int fd;
};

static int file_fd(FileHandle* h) {
  OAT_ASSERT(h != nullptr);
  return h->fd;
}

Result<File> File::open(Str path, OpenMode mode) {
  int flags = O_CLOEXEC;
  switch (mode) {
    case OpenMode::Read: flags |= O_RDONLY; break;
    case OpenMode::Write: flags |= O_WRONLY | O_CREAT | O_TRUNC; break;
    case OpenMode::Append: flags |= O_WRONLY | O_CREAT | O_APPEND; break;
    case OpenMode::ReadWrite: flags |= O_RDWR; break;
  }
  detail::CStr cpath(path);
  int fd;
  do {
    fd = ::open(cpath.get(), flags, 0666);
  } while (fd < 0 && errno == EINTR);
  if (fd < 0) return detail::fail_errno(errno);
  // Opening a directory for reading succeeds; reading it would not.
  struct stat st;
  if (fstat(fd, &st) == 0 && S_ISDIR(st.st_mode)) {
    ::close(fd);
    return detail::fail_errno(EISDIR);
  }
  Allocator h = heap();
  File f;
  f.handle = static_cast<FileHandle*>(h.alloc(sizeof(FileHandle), alignof(FileHandle)));
  f.handle->fd = fd;
  return f;
}

Result<usize> File::read(Span<u8> out) {
  int fd = file_fd(handle);
  if (out.empty()) return usize{0};
  ssize_t n;
  do {
    n = ::read(fd, out.data(), out.size());
  } while (n < 0 && errno == EINTR);
  if (n < 0) return detail::fail_errno(errno);
  if (n == 0) return err(Error::EndOfStream);
  return static_cast<usize>(n);
}

Result<void> File::write(Span<const u8> bytes) {
  int fd = file_fd(handle);
  usize done = 0;
  while (done < bytes.size()) {
    ssize_t n = ::write(fd, bytes.data() + done, bytes.size() - done);
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) return detail::fail_errno(errno);
    done += static_cast<usize>(n);
  }
  return {};
}

Result<u64> File::seek(i64 offset, SeekFrom from) {
  int fd = file_fd(handle);
  // Platforms disagree about seeking before the start; refuse it everywhere.
  if (from == SeekFrom::Start && offset < 0)
    return detail::fail(Error::InvalidArgument, "seek before the start of the file");
  int whence = SEEK_SET;
  if (from == SeekFrom::Current) whence = SEEK_CUR;
  if (from == SeekFrom::End) whence = SEEK_END;
  off_t pos = lseek(fd, static_cast<off_t>(offset), whence);
  if (pos < 0) return detail::fail_errno(errno);
  return static_cast<u64>(pos);
}

Result<u64> File::size() {
  struct stat st;
  if (fstat(file_fd(handle), &st) != 0) return detail::fail_errno(errno);
  return static_cast<u64>(st.st_size);
}

Result<void> File::flush() {
  int fd = file_fd(handle);
  int result;
  do {
#if defined(__APPLE__)
    result = fcntl(fd, F_FULLFSYNC); // fsync alone stops at the drive's cache
#else
    result = fdatasync(fd);
#endif
  } while (result < 0 && errno == EINTR);
  if (result < 0) return detail::fail_errno(errno);
  return {};
}

Result<void> File::close() {
  if (!handle) return {};
  int fd = handle->fd;
  Allocator h = heap();
  h.free(handle, sizeof(FileHandle));
  handle = nullptr;
  // Never retried: after EINTR the descriptor is already gone on Linux and
  // macOS, and a retry could close one another thread has just opened.
  if (::close(fd) != 0 && errno != EINTR) return detail::fail_errno(errno);
  return {};
}

} // namespace oat::os
