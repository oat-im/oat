// The image functions on sizes and pixels chosen by the input: 0, 1, odd,
// not multiples of 6, up to a few hundred pixels.
//
// Checks scale_nearest against its definition, that Sixel decodes back to the
// image (exact up to 256 colours, the cube otherwise), that Kitty base64
// decodes back to the thresholded pixels, and that no scratch memory leaks.
#include "decode.h"

#include <set>

using namespace oat;
using namespace oat::tui;

namespace {

u16 dimension(fuzz::Reader& r) {
  u8 b = r.byte();
  if (b < 128) return static_cast<u16>(b % 16);
  if (b < 240) return static_cast<u16>(b - 100);
  return static_cast<u16>(64 * (b - 238)); // up to 1088 for kitty chunking and long runs
}

// w x h pixels from the input: raw bytes, a small palette, or runs.
std::vector<u8> pixels(fuzz::Reader& r, u16 w, u16 h) {
  usize n = static_cast<usize>(w) * h * 4;
  std::vector<u8> px(n);
  u8 mode = r.byte();
  Span<const u8> src = r.take(r.byte() + 1u);
  if (src.empty()) return px;
  u8 palette[16][4];
  for (u32 i = 0; i < 16; ++i)
    for (u32 c = 0; c < 4; ++c) palette[i][c] = src[(i * 4 + c) % src.size()];
  for (usize p = 0; p < n / 4; ++p) {
    u8 s = src[p % src.size()];
    switch (mode % 3) {
    case 0:
      for (u32 c = 0; c < 4; ++c) px[p * 4 + c] = src[(p * 4 + c) % src.size()];
      break;
    case 1: std::memcpy(&px[p * 4], palette[s % (1 + mode / 3 % 16)], 4); break;
    default: std::memcpy(&px[p * 4], palette[(p / (1 + s)) % 16], 4); break;
    }
  }
  return px;
}

u32 colours(Pixels img) {
  std::set<u32> seen;
  for (usize p = 0; p < static_cast<usize>(img.w) * img.h; ++p) {
    const u8* q = img.rgba + p * 4;
    if (q[3] >= 128) seen.insert(static_cast<u32>(q[0]) << 16 | static_cast<u32>(q[1]) << 8 | q[2]);
  }
  return static_cast<u32>(seen.size());
}

void check_sixel(Pixels img, Allocator& a) {
  Array<u8> out;
  sixel_encode(img, out, a);
  Str s(reinterpret_cast<const char*>(out.data), out.len);
  if (img.empty()) {
    FUZZ_CHECK(s.empty());
  } else {
    fuzz::SixelImage d;
    FUZZ_CHECK(fuzz::sixel_decode(s, d));
    FUZZ_CHECK(fuzz::sixel_matches(d, img, colours(img) > 256));
  }
  out.free(a);
}

void check_kitty(Pixels img, u32 id, Allocator& a) {
  Array<u8> out;
  kitty_upload(img, id, out, a);
  Str s(reinterpret_cast<const char*>(out.data), out.len);
  if (img.empty()) {
    FUZZ_CHECK(s.empty());
    out.free(a);
    return;
  }
  fuzz::KittyStream k;
  u32 uploads = 0;
  usize i = 0;
  while (i < s.size()) {
    FUZZ_CHECK(s.substr(i, 2) == "\x1b_");
    usize end = s.find("\x1b\\", i);
    FUZZ_CHECK(end != Str::npos);
    FUZZ_CHECK(k.command(s.substr(i + 2, end - i - 2), [&](Str keys, const std::string& bytes) {
      ++uploads;
      FUZZ_CHECK(fuzz::kitty_value(keys, "f") == "32");
      FUZZ_CHECK(fuzz::kitty_value(keys, "s") == std::to_string(img.w));
      FUZZ_CHECK(fuzz::kitty_value(keys, "v") == std::to_string(img.h));
      FUZZ_CHECK(fuzz::kitty_value(keys, "i") == std::to_string(id));
      FUZZ_CHECK(fuzz::kitty_value(keys, "q") == "2");
      FUZZ_CHECK(bytes.size() == img.size_bytes());
      for (usize p = 0; p < bytes.size(); ++p) {
        u8 want = img.rgba[p];
        if (p % 4 == 3) want = want < 128 ? 0 : 255;
        FUZZ_CHECK(static_cast<u8>(bytes[p]) == want);
      }
    }));
    i = end + 2;
  }
  FUZZ_CHECK(uploads == 1 && !k.uploading);
  out.free(a);
}

void check_png(Span<const u8> png, u32 id, Allocator& a) {
  Array<u8> out;
  kitty_upload_png(png, id, out, a);
  Str s(reinterpret_cast<const char*>(out.data), out.len);
  fuzz::KittyStream k;
  u32 uploads = 0;
  usize i = 0;
  while (i < s.size()) {
    FUZZ_CHECK(s.substr(i, 2) == "\x1b_");
    usize end = s.find("\x1b\\", i);
    FUZZ_CHECK(end != Str::npos);
    FUZZ_CHECK(k.command(s.substr(i + 2, end - i - 2), [&](Str keys, const std::string& bytes) {
      ++uploads;
      FUZZ_CHECK(fuzz::kitty_value(keys, "f") == "100");
      FUZZ_CHECK(bytes.size() == png.size() && std::memcmp(bytes.data(), png.data(), png.size()) == 0);
    }));
    i = end + 2;
  }
  FUZZ_CHECK(uploads == (png.empty() ? 0u : 1u) && !k.uploading);
  out.free(a);
}

void check_scale(Pixels src, u16 w, u16 h) {
  std::vector<u8> out(static_cast<usize>(w) * h * 4 + 1, 0xa5);
  Pixels d = scale_nearest(src, w, h, Span<u8>(out.data(), out.size() - 1));
  FUZZ_CHECK(d.rgba == out.data() && d.w == w && d.h == h);
  FUZZ_CHECK(out.back() == 0xa5);
  for (u32 y = 0; y < h; ++y)
    for (u32 x = 0; x < w; ++x) {
      const u8* got = &out[(static_cast<usize>(y) * w + x) * 4];
      if (src.empty()) {
        FUZZ_CHECK(got[0] == 0 && got[1] == 0 && got[2] == 0 && got[3] == 0);
        continue;
      }
      u64 sx = (2ull * x + 1) * src.w / (2ull * w), sy = (2ull * y + 1) * src.h / (2ull * h);
      FUZZ_CHECK(std::memcmp(got, src.rgba + (sy * src.w + sx) * 4, 4) == 0);
    }
}

void check_halfblock(Pixels img, u16 cols, u16 rows) {
  usize n = static_cast<usize>(cols) * rows;
  std::vector<Color> upper(n + 1, Color::indexed(7)), lower(n + 1, Color::indexed(7));
  halfblock(img, cols, rows, Span<Color>(upper.data(), n), Span<Color>(lower.data(), n));
  FUZZ_CHECK(upper[n] == Color::indexed(7) && lower[n] == Color::indexed(7));
  for (usize i = 0; i < n; ++i) {
    FUZZ_CHECK(upper[i].kind != ColorKind::Indexed && lower[i].kind != ColorKind::Indexed);
    if (img.empty()) FUZZ_CHECK(upper[i] == Color{} && lower[i] == Color{});
  }
  // Growing or keeping a size takes the pixel under the centre.
  if (!img.empty() && cols >= img.w && 2u * rows >= img.h) {
    for (u32 y = 0; y < 2u * rows; ++y)
      for (u32 x = 0; x < cols; ++x) {
        u64 sx = (2ull * x + 1) * img.w / (2ull * cols), sy = (2ull * y + 1) * img.h / (4ull * rows);
        const u8* p = img.rgba + (sy * img.w + sx) * 4;
        Color want = p[3] < 128 ? Color{} : Color::rgb(p[0], p[1], p[2]);
        FUZZ_CHECK((y % 2 ? lower : upper)[(y / 2) * cols + x] == want);
      }
  }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  fuzz::Reader r{data, size};
  Allocator a = heap();
  u64 before = heap_stats().live_bytes;

  u8 which = r.byte();
  u16 w = dimension(r), h = dimension(r);
  if (static_cast<u32>(w) * h > 300 * 300) h = static_cast<u16>(300 * 300 / max<u16>(w, 1));
  std::vector<u8> px = pixels(r, w, h);
  Pixels img{px.data(), w, h};

  switch (which % 5) {
  case 0: check_sixel(img, a); break;
  case 1: check_kitty(img, 1 + r.u32le() % 0xfffffffe, a); break;
  case 2: check_png(r.take(r.u16le() % 20000), 1 + r.byte(), a); break;
  case 3: {
    u16 dw = dimension(r), dh = dimension(r);
    if (static_cast<u32>(dw) * dh > 300 * 300) dh = static_cast<u16>(300 * 300 / max<u16>(dw, 1));
    check_scale(img, dw, dh);
    if (!img.empty() && static_cast<u32>(dw) * dh > 0) {
      std::vector<u8> scaled(static_cast<usize>(dw) * dh * 4);
      check_sixel(scale_nearest(img, dw, dh, Span<u8>(scaled.data(), scaled.size())), a);
    }
    break;
  }
  default: check_halfblock(img, static_cast<u16>(r.byte() % 64), static_cast<u16>(r.byte() % 32)); break;
  }
  FUZZ_CHECK(heap_stats().live_bytes == before);
  return 0;
}
