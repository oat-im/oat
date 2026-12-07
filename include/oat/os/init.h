// oat/os/init.h - start-up and error text.
#pragma once

#include "../base.h"

namespace oat::os {

// sdl3 backend: routes SDL's allocations through oat::heap(), so they show up
// in heap_stats(). Call it once, before any other SDL call: SDL cannot switch
// allocators after it has allocated, and init() returns InvalidArgument if it
// already has. Safe to call again after it has succeeded.
// posix backend: does nothing and succeeds.
//
// The rest of oat::os works without init(); only the memory tracking needs it.
[[nodiscard]] Result<void> init();

// After an oat::os function returns an error, this is the system's message
// for it. The Error code is oat's reading of the situation (a guess on sdl3,
// which reports failures as text only; the mapped errno on posix); this text
// is what actually happened. Per thread, and valid until the calling thread's
// next oat::os call.
Str last_error_text();

} // namespace oat::os
