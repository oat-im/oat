// Helpers shared by the oat_tui tests. Non-ASCII text is written as escapes
// (the sources must not depend on the compiler's source charset); these
// names keep the expected strings readable.
#pragma once

#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <string>

#define SHI "\xe4\xb8\x96"            // U+4E16, wide
#define ACUTE "\xcc\x81"              // U+0301 combining acute accent
#define HEART "\xe2\x9d\xa4"          // U+2764, text-presentation emoji
#define VS16 "\xef\xb8\x8f"           // U+FE0F
#define ZWJ "\xe2\x80\x8d"            // U+200D
#define GRIN "\xf0\x9f\x98\x80"       // U+1F600
#define MAN "\xf0\x9f\x91\xa8"        // U+1F468
#define WOMAN "\xf0\x9f\x91\xa9"      // U+1F469
#define GIRL "\xf0\x9f\x91\xa7"       // U+1F467
#define BOY "\xf0\x9f\x91\xa6"        // U+1F466
#define FLAG_JP "\xf0\x9f\x87\xaf\xf0\x9f\x87\xb5"
#define FFFD "\xef\xbf\xbd"
#define CSI "\x1b["
#define SYNC_ON CSI "?2026h"
#define SYNC_OFF CSI "?2026l"

namespace tui_test {

struct Capture {
  std::string bytes;
  int calls = 0;

  static void sink(void* ctx, oat::Span<const oat::u8> b) {
    Capture* c = static_cast<Capture*>(ctx);
    c->bytes.assign(reinterpret_cast<const char*>(b.data()), b.size());
    ++c->calls;
  }
};

// Row y as text: each cell's cluster, continuation cells skipped.
inline std::string row(const oat::tui::Buffer& b, oat::u16 y) {
  std::string s;
  for (oat::u16 x = 0; x < b.w; ++x) {
    const oat::tui::Cell& c = b.at(x, y);
    if (c.width != 0) s.append(c.text, c.len);
  }
  return s;
}

// Row y as it looks: like row(), with a reversed space, a solid cell, as '#'.
inline std::string look(const oat::tui::Buffer& b, oat::u16 y) {
  std::string s;
  for (oat::u16 x = 0; x < b.w; ++x) {
    const oat::tui::Cell& c = b.at(x, y);
    if (c.width == 0) continue;
    if ((c.attrs & oat::tui::attr::Reverse) && c.str() == " ") s += '#';
    else s.append(c.text, c.len);
  }
  return s;
}

// The braille character with these dot bits (U+2800 + bits).
inline std::string braille(unsigned bits) {
  return {'\xe2', static_cast<char>(0xa0 | bits >> 6), static_cast<char>(0x80 | (bits & 0x3f))};
}

} // namespace tui_test
