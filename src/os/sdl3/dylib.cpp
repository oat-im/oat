#include "sdl3_internal.h"

namespace oat::os::detail {

LibraryHandle* load_object(const char* path) {
  SDL_SharedObject* object = SDL_LoadObject(path);
  if (!object) set_error_text(SDL_GetError());
  return reinterpret_cast<LibraryHandle*>(object);
}

void unload_object(LibraryHandle* object) { SDL_UnloadObject(sdl(object)); }

void* find_symbol(LibraryHandle* object, const char* name) {
  SDL_FunctionPointer fn = SDL_LoadFunction(sdl(object), name);
  if (!fn) set_error_text(SDL_GetError());
  return reinterpret_cast<void*>(fn);
}

// Written out by hand: SDL_CopyFile keeps the original's modified time on
// Windows, and load_copy's sweep tells a new copy from an abandoned one by it.
bool copy_file(const char* from, const char* to) {
  SDL_IOStream* in = SDL_IOFromFile(from, "rb");
  SDL_IOStream* out = in ? SDL_IOFromFile(to, "wb") : nullptr;
  bool ok = out != nullptr;
  char buf[1 << 16];
  while (ok) {
    usize n = SDL_ReadIO(in, buf, sizeof(buf));
    if (n == 0) {
      ok = SDL_GetIOStatus(in) == SDL_IO_STATUS_EOF;
      break;
    }
    ok = SDL_WriteIO(out, buf, n) == n;
  }
  if (out && !SDL_CloseIO(out)) ok = false; // the last bytes are written here
  if (!ok) set_error_text(SDL_GetError());
  if (in) SDL_CloseIO(in);
  return ok;
}

} // namespace oat::os::detail
