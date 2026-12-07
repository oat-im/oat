#include "sdl3_internal.h"

#include <atomic>

namespace oat::os {

// SDL's allocator interface does not pass sizes back to free, and oat's does
// not remember them, so each block carries its size in a 16-byte header.
static constexpr usize SDL_BLOCK_HEADER = 16;

static void* SDLCALL sdl_malloc(size_t size) {
  Allocator h = heap();
  u64* base = static_cast<u64*>(h.alloc(size + SDL_BLOCK_HEADER, SDL_BLOCK_HEADER));
  base[0] = size;
  return base + 2;
}

static void* SDLCALL sdl_calloc(size_t count, size_t size) {
  if (size != 0 && count > (~usize{0} - SDL_BLOCK_HEADER) / size) return nullptr;
  void* p = sdl_malloc(count * size);
  std::memset(p, 0, count * size);
  return p;
}

static void* SDLCALL sdl_realloc(void* mem, size_t size) {
  if (!mem) return sdl_malloc(size);
  Allocator h = heap();
  u64* base = static_cast<u64*>(mem) - 2;
  base = static_cast<u64*>(h.resize(base, static_cast<usize>(base[0]) + SDL_BLOCK_HEADER,
                                    size + SDL_BLOCK_HEADER, SDL_BLOCK_HEADER));
  base[0] = size;
  return base + 2;
}

static void SDLCALL sdl_free(void* mem) {
  if (!mem) return;
  Allocator h = heap();
  u64* base = static_cast<u64*>(mem) - 2;
  h.free(base, static_cast<usize>(base[0]) + SDL_BLOCK_HEADER);
}

static std::atomic<bool> g_initialized{false};

Result<void> init() {
  if (g_initialized.load()) return {};
  if (SDL_GetNumAllocations() > 0)
    return detail::fail(Error::InvalidArgument,
                        "oat::os::init must run before SDL has allocated any memory");
  if (!SDL_SetMemoryFunctions(sdl_malloc, sdl_calloc, sdl_realloc, sdl_free))
    return detail::fail(Error::Unknown);
  g_initialized.store(true);
  return {};
}

} // namespace oat::os
