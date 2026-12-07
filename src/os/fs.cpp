#include "os_internal.h"

namespace oat::os {

bool FileChange::poll(Str path, u64 settle_ns) {
  Result<PathInfo> info = path_info(path);
  if (!info || info->kind != PathKind::File) return false; // missing while being replaced
  u64 now = now_ns();
  if (!primed) {
    primed = true;
    seen_ns = info->modified_ns;
    seen_size = info->size;
    return false;
  }
  if (info->modified_ns != seen_ns || info->size != seen_size) {
    seen_ns = info->modified_ns; // still changing: the clock starts again
    seen_size = info->size;
    changed_at = now;
    pending = true;
    return false;
  }
  if (!pending || now - changed_at < settle_ns) return false;
  pending = false;
  return true;
}

void FileChange::retry() {
  // Report the current version again, after it has had another settle period.
  pending = true;
  changed_at = now_ns();
}

} // namespace oat::os
