// Shared by the sources of every OS backend. Not installed.
#pragma once

#include <oat/oat.h>
#include <oat/os.h>

namespace oat::os::detail {

// Remembers `text` for last_error_text().
void set_error_text(const char* text);

// Remembers `text` and returns `e` as an error result.
std::unexpected<Error> fail(Error e, const char* text);

// A NUL-terminated copy of a string_view for the system. Short strings stay
// on the stack.
struct CStr {
  char small[512];
  char* ptr;
  usize heap_size = 0;

  explicit CStr(Str s) {
    if (s.size() < sizeof(small)) {
      ptr = small;
    } else {
      heap_size = s.size() + 1;
      Allocator h = heap();
      ptr = static_cast<char*>(h.alloc(heap_size, 1));
    }
    if (!s.empty()) std::memcpy(ptr, s.data(), s.size());
    ptr[s.size()] = '\0';
  }
  ~CStr() {
    if (heap_size) {
      Allocator h = heap();
      h.free(ptr, heap_size);
    }
  }
  CStr(const CStr&) = delete;
  CStr& operator=(const CStr&) = delete;

  const char* get() const { return ptr; }
};

// Removes a file, keeping the error text of the failure being reported
// rather than replacing it with that of the clean-up.
void remove_keeping_error(Str path);

// A copy of `s` from `a`, NUL-terminated, with '\' turned into '/'.
Str copy_path(Str s, Allocator& a);

// What each backend provides to the shared library-loading code. On failure
// they remember the system's message and return nullptr or false.
LibraryHandle* load_object(const char* path);
void unload_object(LibraryHandle* object);
void* find_symbol(LibraryHandle* object, const char* name);
bool copy_file(const char* from, const char* to); // creates or replaces `to`

} // namespace oat::os::detail
