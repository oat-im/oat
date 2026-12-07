// src/tui/kitty.cpp - the Kitty graphics protocol.

namespace oat::tui {

static constexpr u32 KITTY_CHUNK_RAW = 3072; // 4096 base64 bytes; a multiple of 4, so pixels align

static const char kitty_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

// Standard base64 with '=' padding; writes 4 * ceil(n / 3) bytes.
static void kitty_base64(const u8* src, u32 n, u8* dst) {
  u32 i = 0;
  for (; i + 3 <= n; i += 3, dst += 4) {
    u32 v = static_cast<u32>(src[i]) << 16 | static_cast<u32>(src[i + 1]) << 8 | src[i + 2];
    dst[0] = static_cast<u8>(kitty_b64[v >> 18]);
    dst[1] = static_cast<u8>(kitty_b64[(v >> 12) & 63]);
    dst[2] = static_cast<u8>(kitty_b64[(v >> 6) & 63]);
    dst[3] = static_cast<u8>(kitty_b64[v & 63]);
  }
  if (i == n) return;
  u32 v = static_cast<u32>(src[i]) << 16;
  if (i + 1 < n) v |= static_cast<u32>(src[i + 1]) << 8;
  dst[0] = static_cast<u8>(kitty_b64[v >> 18]);
  dst[1] = static_cast<u8>(kitty_b64[(v >> 12) & 63]);
  dst[2] = i + 1 < n ? static_cast<u8>(kitty_b64[(v >> 6) & 63]) : u8{'='};
  dst[3] = '=';
}

// Finishes an upload whose first command the caller has opened with
// "ESC _ G <keys>,". With `rgba`, alpha is thresholded.
static void kitty_transmit(const u8* data, u64 size, bool rgba, Array<u8>& out, Allocator& a) {
  u8 buf[KITTY_CHUNK_RAW];
  for (u64 at = 0; at < size; at += KITTY_CHUNK_RAW) {
    u32 n = static_cast<u32>(min<u64>(size - at, KITTY_CHUNK_RAW));
    if (at > 0) image_put(out, "\x1b_G", a);
    image_put(out, at + n == size ? "m=0;" : "m=1;", a);
    const u8* src = data + at;
    if (rgba) {
      std::memcpy(buf, src, n);
      for (u32 i = 3; i < n; i += 4) buf[i] = buf[i] < 128 ? 0 : 255;
      src = buf;
    }
    kitty_base64(src, n, out.push_uninitialized((n + 2) / 3 * 4, a));
    image_put(out, "\x1b\\", a);
  }
}

static void kitty_key(Array<u8>& out, Str key, u64 v, Allocator& a) {
  image_put(out, key, a);
  image_put_uint(out, v, a);
}

void kitty_upload(Pixels img, u32 id, Array<u8>& out, Allocator& a) {
  OAT_ASSERT(id != 0);
  if (img.empty()) return;
  kitty_key(out, "\x1b_Ga=t,f=32,s=", img.w, a);
  kitty_key(out, ",v=", img.h, a);
  kitty_key(out, ",i=", id, a);
  image_put(out, ",q=2,", a);
  kitty_transmit(img.rgba, img.size_bytes(), true, out, a);
}

void kitty_upload_png(Span<const u8> png, u32 id, Array<u8>& out, Allocator& a) {
  OAT_ASSERT(id != 0);
  if (png.empty()) return;
  kitty_key(out, "\x1b_Ga=t,f=100,i=", id, a);
  image_put(out, ",q=2,", a);
  kitty_transmit(png.data(), png.size(), false, out, a);
}

void kitty_place(u32 id, u32 placement, u16 cols, u16 rows, Array<u8>& out, Allocator& a) {
  OAT_ASSERT(id != 0 && placement != 0);
  if (cols == 0 || rows == 0) return;
  kitty_key(out, "\x1b_Ga=p,i=", id, a);
  kitty_key(out, ",p=", placement, a);
  kitty_key(out, ",c=", cols, a);
  kitty_key(out, ",r=", rows, a);
  image_put(out, ",C=1,q=2\x1b\\", a);
}

void kitty_remove_placement(u32 id, u32 placement, Array<u8>& out, Allocator& a) {
  OAT_ASSERT(id != 0 && placement != 0);
  kitty_key(out, "\x1b_Ga=d,d=i,i=", id, a);
  kitty_key(out, ",p=", placement, a);
  image_put(out, ",q=2\x1b\\", a);
}

void kitty_free(u32 id, Array<u8>& out, Allocator& a) {
  OAT_ASSERT(id != 0);
  kitty_key(out, "\x1b_Ga=d,d=I,i=", id, a);
  image_put(out, ",q=2\x1b\\", a);
}

void kitty_delete_all(Array<u8>& out, Allocator& a) { image_put(out, "\x1b_Ga=d,d=A,q=2\x1b\\", a); }

} // namespace oat::tui
