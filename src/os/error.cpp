#include "os_internal.h"

namespace oat::os {

namespace detail {

static thread_local char t_error_text[256];

void set_error_text(const char* text) {
  usize n = text ? std::strlen(text) : 0;
  if (n >= sizeof(t_error_text)) n = sizeof(t_error_text) - 1;
  if (n) std::memcpy(t_error_text, text, n);
  t_error_text[n] = '\0';
}

std::unexpected<Error> fail(Error e, const char* text) {
  set_error_text(text);
  return std::unexpected<Error>(e);
}

void remove_keeping_error(Str path) {
  char saved[256];
  Str text = last_error_text();
  std::memcpy(saved, text.data(), text.size());
  saved[text.size()] = '\0';
  (void)remove(path);
  set_error_text(saved);
}

Str copy_path(Str s, Allocator& a) {
  char* p = static_cast<char*>(a.alloc(s.size() + 1, 1));
  for (usize i = 0; i < s.size(); ++i) p[i] = s[i] == '\\' ? '/' : s[i];
  p[s.size()] = '\0';
  return Str(p, s.size());
}

} // namespace detail

Str last_error_text() { return Str(detail::t_error_text); }

} // namespace oat::os
