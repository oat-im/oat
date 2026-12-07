#include "posix_internal.h"

#include <cerrno>

namespace oat::os {

namespace detail {

Error errno_error(int e) {
  switch (e) {
    case ENOENT: return Error::NotFound;
    case EEXIST: return Error::AlreadyExists;
    case EACCES:
    case EPERM:
    case EROFS: return Error::PermissionDenied;
    case EISDIR:
    case ENOTDIR:
    case EINVAL:
    case ENAMETOOLONG: return Error::InvalidArgument;
#if EWOULDBLOCK != EAGAIN
    case EWOULDBLOCK:
#endif
    case EAGAIN: return Error::WouldBlock;
    case ETIMEDOUT: return Error::Timeout;
    default: return Error::Io;
  }
}

std::unexpected<Error> fail_errno(int e) {
  return fail_errno(std::error_code(e, std::system_category()));
}

std::unexpected<Error> fail_errno(const std::error_code& ec) {
  set_error_text(ec.message().c_str());
  return std::unexpected<Error>(errno_error(ec.value()));
}

} // namespace detail

Result<void> init() { return {}; }

} // namespace oat::os
