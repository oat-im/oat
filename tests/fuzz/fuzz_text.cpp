// Arbitrary bytes as text: clusters, widths, word wrap, intersect, and the
// Buffer drawing calls on a small buffer with positions and clips chosen by
// the input.
//
// Layout: buffer width, height, wrap width, then operations, each an opcode
// and its arguments; text arguments are a length byte and that many bytes.
#include "fuzz.h"

using namespace oat;
using namespace oat::tui;

namespace {

bool is_control(u32 cp) { return cp < 0x20 || (cp >= 0x7f && cp < 0xa0); }

// Valid UTF-8 with no C0 or C1 control.
bool clean_utf8(Str s) {
  for (u32 i = 0; i < s.size();) {
    u32 start = i;
    u32 cp = utf8_decode(s, &i);
    if (is_control(cp)) return false;
    if (cp == 0xfffd && s.substr(start, i - start) != "\xef\xbf\xbd") return false;
  }
  return true;
}

void check_clusters(Str text) {
  u32 sum = 0;
  for (u32 i = 0; i < text.size();) {
    u32 start = i;
    Cluster c = next_cluster(text, &i);
    FUZZ_CHECK(i > start && i <= text.size());
    FUZZ_CHECK(c.width <= 2);
    bool own = c.text.data() == text.data() + start && c.text.size() == i - start;
    FUZZ_CHECK(own || (c.text == " " && c.width == 1));
    sum += c.width;
  }
  FUZZ_CHECK(text_width(text) == sum);
}

void check_wrap(Str text, u16 width) {
  for (u32 i = 0; i < text.size();) {
    u32 start = i;
    Str line = wrap_next_line(text, &i, width);
    FUZZ_CHECK(i > start && i <= text.size());
    FUZZ_CHECK(line.data() >= text.data() + start && line.data() + line.size() <= text.data() + i);
    FUZZ_CHECK(line.find('\n') == Str::npos);
    u32 clusters = 0, w = 0;
    for (u32 k = 0; k < line.size(); ++clusters) w += next_cluster(line, &k).width;
    FUZZ_CHECK(w <= width || clusters == 1);
  }
}

void check_intersect(Rect a, Rect b) {
  Rect got = intersect(a, b);
  u32 x0 = max(a.x, b.x), y0 = max(a.y, b.y);
  u32 x1 = min(fuzz::right(a), fuzz::right(b)), y1 = min(fuzz::bottom(a), fuzz::bottom(b));
  if (x1 <= x0 || y1 <= y0) {
    FUZZ_CHECK(got.empty());
  } else {
    FUZZ_CHECK(got.x == x0 && got.y == y0 && got.w == x1 - x0 && got.h == y1 - y0);
  }
}

void check_buffer(const Buffer& b) {
  for (u16 y = 0; y < b.h; ++y) {
    for (u16 x = 0; x < b.w; ++x) {
      const Cell& c = b.at(x, y);
      FUZZ_CHECK(c.len <= Cell::CAPACITY);
      FUZZ_CHECK(c.width <= 2);
      FUZZ_CHECK(clean_utf8(c.str()));
      if (c.width == 2) FUZZ_CHECK(x + 1 < b.w && b.at(static_cast<u16>(x + 1), y).width == 0);
      if (c.width == 0) FUZZ_CHECK(x > 0 && b.at(static_cast<u16>(x - 1), y).width == 2);
      if (c.width != 0) FUZZ_CHECK(c.len > 0);
    }
  }
}

Rect rect(fuzz::Reader& r) {
  Rect out;
  out.x = fuzz::coord(r);
  out.y = fuzz::coord(r);
  out.w = fuzz::coord(r);
  out.h = fuzz::coord(r);
  return out;
}

Style style(fuzz::Reader& r) {
  Style s;
  u8 k = r.byte();
  s.fg = (k & 1) ? Color::rgb(r.byte(), r.byte(), r.byte()) : Color::indexed(r.byte());
  s.bg = (k & 2) ? Color{} : Color::indexed(r.byte());
  s.attrs = r.byte();
  return s;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  fuzz::Reader r{data, size};
  Allocator a = heap();
  u16 bw = r.byte() % 12, bh = r.byte() % 6;
  u16 wrap_width = fuzz::coord(r);
  Buffer buf = Buffer::create(bw, bh, a);

  while (!r.done()) {
    u8 op = r.byte();
    switch (op % 8) {
    case 0: {
      Str text = r.str(r.byte());
      check_clusters(text);
      check_wrap(text, wrap_width);
      check_wrap(text, static_cast<u16>(op >> 3));
      break;
    }
    case 1: {
      u16 x = fuzz::coord(r), y = fuzz::coord(r);
      Style s = style(r);
      Str text = r.str(r.byte());
      if (op & 8) {
        buf.put(x, y, text, s, rect(r));
      } else {
        u16 end = buf.put(x, y, text, s);
        FUZZ_CHECK(end >= x || end == 0xffff);
      }
      break;
    }
    case 2: {
      u16 x = fuzz::coord(r), y = fuzz::coord(r);
      Style s = style(r);
      Str text = r.str(r.byte());
      if (op & 8) {
        // A cluster made by hand: any bytes, with a width that may not be theirs.
        buf.set(x, y, Cluster{text, static_cast<u8>((op >> 4) % 3)}, s);
      } else {
        for (u32 i = 0; i < text.size();) buf.set(x, y, next_cluster(text, &i), s);
      }
      break;
    }
    case 3: {
      Rect rc = rect(r);
      Style s = style(r);
      buf.fill(rc, r.str(r.byte()), s);
      break;
    }
    case 4: {
      Rect rc = rect(r);
      buf.set_style(rc, style(r));
      break;
    }
    case 5: buf.clear(style(r)); break;
    case 6: {
      Rect ra = rect(r);
      check_intersect(ra, rect(r));
      break;
    }
    default: {
      Str text = r.str(r.byte());
      check_wrap(text, fuzz::coord(r));
      break;
    }
    }
    check_buffer(buf);
  }
  buf.destroy(a);
  return 0;
}
