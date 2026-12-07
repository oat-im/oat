// Shared by the posix backend's sources. Not installed.
#pragma once

#include "../os_internal.h"

#include <oat/posix.h>

#include <system_error>

namespace oat::os::detail {

// The Error for an errno value.
Error errno_error(int e);

// Remembers the system's message for `e` and returns its Error.
std::unexpected<Error> fail_errno(int e);
std::unexpected<Error> fail_errno(const std::error_code& ec);

} // namespace oat::os::detail
