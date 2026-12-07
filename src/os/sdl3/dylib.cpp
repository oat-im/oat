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

bool copy_file(const char* from, const char* to) {
  if (SDL_CopyFile(from, to)) return true;
  set_error_text(SDL_GetError());
  return false;
}

} // namespace oat::os::detail
