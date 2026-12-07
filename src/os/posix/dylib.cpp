#include "posix_internal.h"

#include <dlfcn.h>
#include <filesystem>

namespace oat::os::detail {

LibraryHandle* load_object(const char* path) {
  void* object = dlopen(path, RTLD_NOW | RTLD_LOCAL);
  if (!object) set_error_text(dlerror());
  return static_cast<LibraryHandle*>(object);
}

void unload_object(LibraryHandle* object) { dlclose(object); }

void* find_symbol(LibraryHandle* object, const char* name) {
  dlerror(); // a symbol can legitimately be null; only dlerror() tells
  void* address = dlsym(object, name);
  if (!address) {
    const char* text = dlerror();
    set_error_text(text ? text : "symbol is null");
  }
  return address;
}

bool copy_file(const char* from, const char* to) {
  std::error_code ec;
  std::filesystem::copy_file(from, to, std::filesystem::copy_options::overwrite_existing, ec);
  if (!ec) return true;
  set_error_text(ec.message().c_str());
  return false;
}

} // namespace oat::os::detail
