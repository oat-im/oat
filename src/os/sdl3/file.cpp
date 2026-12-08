#include "sdl3_internal.h"

namespace oat::os {

// SDL reports only that opening failed; the path is examined to find out why.
static std::unexpected<Error> file_open_error(Str path, const char* cpath,
                                              bool creates) {
  detail::set_error_text(SDL_GetError());
  SDL_PathInfo info;
  if (SDL_GetPathInfo(cpath, &info) && info.type != SDL_PATHTYPE_NONE) {
    if (info.type == SDL_PATHTYPE_DIRECTORY) return err(Error::InvalidArgument);
    return err(Error::PermissionDenied);
  }
  if (creates) {
    // The file is absent, which is fine for a mode that creates it; if its
    // directory is there, we were not allowed to create it.
    Str dir = parent(path);
    detail::CStr cdir(dir.empty() ? Str(".") : dir);
    if (SDL_GetPathInfo(cdir.get(), &info) && info.type == SDL_PATHTYPE_DIRECTORY)
      return err(Error::PermissionDenied);
  }
  return err(Error::NotFound);
}

Result<File> File::open(Str path, OpenMode mode) {
  const char* sdl_mode = "rb";
  bool creates = false;
  switch (mode) {
    case OpenMode::Read: sdl_mode = "rb"; break;
    case OpenMode::Write:
      sdl_mode = "wb";
      creates = true;
      break;
    case OpenMode::Append:
      sdl_mode = "ab";
      creates = true;
      break;
    case OpenMode::ReadWrite: sdl_mode = "r+b"; break;
  }
  detail::CStr cpath(path);
  SDL_IOStream* io = SDL_IOFromFile(cpath.get(), sdl_mode);
  if (!io) return file_open_error(path, cpath.get(), creates);
  File f;
  f.handle = reinterpret_cast<FileHandle*>(io);
  return f;
}

Result<usize> File::read(Span<u8> out) {
  OAT_ASSERT(handle != nullptr);
  if (out.empty()) return usize{0};
  usize n = SDL_ReadIO(detail::sdl(handle), out.data(), out.size());
  if (n == 0) {
    if (SDL_GetIOStatus(detail::sdl(handle)) == SDL_IO_STATUS_EOF) return err(Error::EndOfStream);
    return detail::fail(Error::Io);
  }
  return n;
}

Result<void> File::write(Span<const u8> bytes) {
  OAT_ASSERT(handle != nullptr);
  if (bytes.empty()) return {};
  if (SDL_WriteIO(detail::sdl(handle), bytes.data(), bytes.size()) != bytes.size())
    return detail::fail(Error::Io);
  return {};
}

Result<u64> File::seek(i64 offset, SeekFrom from) {
  OAT_ASSERT(handle != nullptr);
  // Platforms disagree about seeking before the start; refuse it everywhere.
  if (from == SeekFrom::Start && offset < 0)
    return detail::fail(Error::InvalidArgument, "seek before the start of the file");
  SDL_IOWhence whence = SDL_IO_SEEK_SET;
  if (from == SeekFrom::Current) whence = SDL_IO_SEEK_CUR;
  if (from == SeekFrom::End) whence = SDL_IO_SEEK_END;
  Sint64 pos = SDL_SeekIO(detail::sdl(handle), offset, whence);
  if (pos < 0) return detail::fail(Error::InvalidArgument);
  return static_cast<u64>(pos);
}

Result<u64> File::size() {
  OAT_ASSERT(handle != nullptr);
  Sint64 n = SDL_GetIOSize(detail::sdl(handle));
  if (n < 0) return detail::fail(Error::Io);
  return static_cast<u64>(n);
}

Result<void> File::flush() {
  OAT_ASSERT(handle != nullptr);
  // SDL syncs to the device here: fdatasync, F_FULLFSYNC on Apple systems,
  // FlushFileBuffers on Windows.
  if (!SDL_FlushIO(detail::sdl(handle))) return detail::fail(Error::Io);
  return {};
}

Result<void> File::close() {
  if (!handle) return {};
  SDL_IOStream* io = detail::sdl(handle);
  handle = nullptr;
  if (!SDL_CloseIO(io)) return detail::fail(Error::Io);
  return {};
}

} // namespace oat::os
