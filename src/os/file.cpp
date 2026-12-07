#include "os_internal.h"

namespace oat::os {

Result<Span<u8>> read_entire_file(Str path, Allocator& a) {
  OAT_TRY(file, File::open(path, OpenMode::Read));
  Result<u64> size = file.size();
  if (!size) {
    (void)file.close();
    return std::unexpected(size.error());
  }
  usize total = static_cast<usize>(*size);
  u8* data = static_cast<u8*>(a.alloc(total + 1, 1));
  usize got = 0;
  while (got < total) {
    Result<usize> n = file.read(Span<u8>(data + got, total - got));
    if (!n) break;
    got += *n;
  }
  (void)file.close();
  if (got != total) {
    // The file changed size while it was being read, or the device failed.
    a.free(data, total + 1);
    return detail::fail(Error::Io, "read_entire_file: short read");
  }
  data[total] = 0;
  return Span<u8>(data, total);
}

Result<void> write_entire_file(Str path, Span<const u8> bytes) {
  Allocator h = heap();
  StrBuf tmp;
  tmp.append(path, h);
  tmp.append(".tmp", h);

  Result<void> result;
  Result<File> file = File::open(tmp.view(), OpenMode::Write);
  if (!file) {
    result = std::unexpected(file.error());
  } else {
    result = file->write(bytes);
    // The data must be on disk before the rename, or a power cut could leave
    // the new name pointing at a file whose contents never arrived.
    if (result) result = file->flush();
    Result<void> closed = file->close();
    if (result && !closed) result = closed;
    if (result) result = rename(tmp.view(), path);
    if (!result) detail::remove_keeping_error(tmp.view());
  }
  tmp.free(h);
  return result;
}

Result<void> write_entire_file(Str path, Str text) {
  return write_entire_file(
      path, Span<const u8>(reinterpret_cast<const u8*>(text.data()), text.size()));
}

} // namespace oat::os
