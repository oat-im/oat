// The address shape checks of the posix sockets against a strict reference,
// and inet_pton against everything taken as IPv4.
#include "fuzz.h"

#include "address.h"

#include <arpa/inet.h>

using namespace oat;

namespace {

// Four decimal fields 0-255 separated by dots, no leading zeros. Fills `out`.
bool reference_ipv4(Str s, u8 out[4]) {
  u32 field = 0;
  usize start = 0;
  for (usize i = 0; i <= s.size(); ++i) {
    if (i < s.size() && s[i] != '.') continue;
    Str f = s.substr(start, i - start);
    if (field == 4 || f.empty() || f.size() > 3 || (f.size() > 1 && f[0] == '0')) return false;
    u32 v = 0;
    for (char c : f) {
      if (c < '0' || c > '9') return false;
      v = v * 10 + static_cast<u32>(c - '0');
    }
    if (v > 255) return false;
    out[field++] = static_cast<u8>(v);
    start = i + 1;
  }
  return field == 4;
}

bool reference_ipv6_shape(Str s) {
  for (char c : s)
    if (!Str("0123456789abcdefABCDEF:.").contains(c)) return false;
  return true;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  Str s(reinterpret_cast<const char*>(data), size);
  u8 want[4];
  bool v4 = posix::is_ipv4_literal(s);
  FUZZ_CHECK(v4 == reference_ipv4(s, want));
  FUZZ_CHECK(posix::is_ipv6_shaped(s) == reference_ipv6_shape(s));
  if (v4) {
    char text[64];
    FUZZ_CHECK(size < sizeof(text));
    std::memcpy(text, data, size);
    text[size] = '\0';
    in_addr addr;
    FUZZ_CHECK(inet_pton(AF_INET, text, &addr) == 1);
    FUZZ_CHECK(std::memcmp(&addr, want, 4) == 0);
  }
  return 0;
}
