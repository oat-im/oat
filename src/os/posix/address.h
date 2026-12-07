// The shape checks parse_address runs before inet_pton. Not installed; the
// fuzz harness includes it too.
#pragma once

#include <oat/base.h>

namespace oat::posix {

// A numeric literal; anything with a ':' is IPv6.
// inet_pton is looser on some systems than on others (macOS takes forms that
// glibc refuses), so the shape of the literal is checked here first.
inline bool is_ipv4_literal(Str s) {
  u32 fields = 0;
  usize i = 0;
  while (i < s.size()) {
    usize start = i;
    u32 value = 0;
    while (i < s.size() && s[i] >= '0' && s[i] <= '9' && i - start < 3)
      value = value * 10 + static_cast<u32>(s[i++] - '0');
    usize digits = i - start;
    if (digits == 0 || value > 255 || (digits > 1 && s[start] == '0')) return false;
    ++fields;
    if (i == s.size()) break;
    if (s[i] != '.' || ++i == s.size()) return false;
  }
  return fields == 4;
}

inline bool is_ipv6_shaped(Str s) {
  for (char c : s) {
    bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    if (!hex && c != ':' && c != '.') return false; // no zone ("%eth0"), no spaces
  }
  return true;
}

} // namespace oat::posix
