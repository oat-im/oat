// src/tui/image.cpp - scaling, half blocks, and the byte appenders the
// Kitty and Sixel encoders share (they follow this file in the unity build).

namespace oat::tui {

static void image_put(Array<u8>& out, Str s, Allocator& a) {
  out.push_many(Span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size()), a);
}

static void image_put_byte(Array<u8>& out, u8 c, Allocator& a) { out.push(c, a); }

static void image_put_uint(Array<u8>& out, u64 v, Allocator& a) {
  u8 digits[20];
  u32 n = 0;
  do {
    digits[n++] = static_cast<u8>('0' + v % 10);
    v /= 10;
  } while (v);
  u8* dst = out.push_uninitialized(n, a);
  for (u32 i = 0; i < n; ++i) dst[i] = digits[n - 1 - i];
}

// The source index under the centre of destination index d of n, for a
// source of length len.
static u32 image_centre(u32 d, u32 n, u32 len) {
  return static_cast<u32>((static_cast<u64>(2 * d + 1) * len) / (2 * static_cast<u64>(n)));
}

Pixels scale_nearest(Pixels src, u16 w, u16 h, Span<u8> out) {
  Pixels dst{out.data(), w, h};
  OAT_ASSERT(out.size() >= dst.size_bytes());
  if (dst.empty()) return dst;
  if (src.empty()) {
    std::memset(out.data(), 0, dst.size_bytes());
    return dst;
  }
  u8* p = out.data();
  for (u32 y = 0; y < h; ++y) {
    const u8* row = src.rgba + static_cast<usize>(image_centre(y, h, src.h)) * src.w * 4;
    for (u32 x = 0; x < w; ++x, p += 4) std::memcpy(p, row + image_centre(x, w, src.w) * 4, 4);
  }
  return dst;
}

// The source range [*lo, *hi) behind destination index d of n.
static void image_box(u32 d, u32 n, u32 len, u32* lo, u32* hi) {
  if (n >= len) {
    *lo = image_centre(d, n, len);
    *hi = *lo + 1;
  } else {
    *lo = static_cast<u32>(static_cast<u64>(d) * len / n);
    *hi = static_cast<u32>(static_cast<u64>(d + 1) * len / n);
  }
}

static Color image_box_color(Pixels img, u32 x0, u32 x1, u32 y0, u32 y1) {
  u64 sum[3] = {};
  u32 opaque = 0;
  for (u32 y = y0; y < y1; ++y) {
    const u8* p = img.rgba + (static_cast<usize>(y) * img.w + x0) * 4;
    for (u32 x = x0; x < x1; ++x, p += 4) {
      if (p[3] < 128) continue;
      sum[0] += p[0];
      sum[1] += p[1];
      sum[2] += p[2];
      ++opaque;
    }
  }
  u32 total = (x1 - x0) * (y1 - y0);
  if (opaque * 2 < total) return Color{};
  return Color::rgb(static_cast<u8>((sum[0] + opaque / 2) / opaque),
                    static_cast<u8>((sum[1] + opaque / 2) / opaque),
                    static_cast<u8>((sum[2] + opaque / 2) / opaque));
}

void halfblock(Pixels img, u16 cols, u16 rows, Span<Color> upper, Span<Color> lower) {
  usize cells = static_cast<usize>(cols) * rows;
  OAT_ASSERT(upper.size() >= cells && lower.size() >= cells);
  u32 dh = 2u * rows;
  for (u32 cy = 0; cy < rows; ++cy) {
    for (u32 cx = 0; cx < cols; ++cx) {
      usize i = static_cast<usize>(cy) * cols + cx;
      if (img.empty()) {
        upper[i] = Color{};
        lower[i] = Color{};
        continue;
      }
      u32 x0, x1, y0, y1;
      image_box(cx, cols, img.w, &x0, &x1);
      image_box(2 * cy, dh, img.h, &y0, &y1);
      upper[i] = image_box_color(img, x0, x1, y0, y1);
      image_box(2 * cy + 1, dh, img.h, &y0, &y1);
      lower[i] = image_box_color(img, x0, x1, y0, y1);
    }
  }
}

} // namespace oat::tui
