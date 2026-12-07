// src/tui/sixel.cpp - Sixel images.

namespace oat::tui {

static constexpr u16 SIXEL_NONE = 0xffff; // a transparent pixel's register

struct SixelPalette {
  u8 rgb[256][3];
  u32 len = 0;
};

// The nearest of the xterm cube levels 0, 95, 135, 175, 215, 255; ties go up.
static u32 sixel_cube_level(u8 v) {
  if (v < 48) return 0;
  if (v < 115) return 1;
  return (v - 35u) / 40u;
}

static constexpr u8 sixel_levels[6] = {0, 95, 135, 175, 215, 255};

// Gives every pixel a register in `regs`. False if the image has more than
// 256 distinct opaque colours.
static bool sixel_exact(Pixels img, u16* regs, SixelPalette* pal) {
  // Open addressing over 1024 slots holds 257 colours at most a quarter full.
  // A key is 0x01RRGGBB, so 0 marks an empty slot.
  u32 keys[1024] = {};
  u16 vals[1024];
  u32 last_key = 0;
  u16 last_reg = 0;
  usize n = static_cast<usize>(img.w) * img.h;
  for (usize i = 0; i < n; ++i) {
    const u8* p = img.rgba + i * 4;
    if (p[3] < 128) {
      regs[i] = SIXEL_NONE;
      continue;
    }
    u32 key = 0x1000000u | static_cast<u32>(p[0]) << 16 | static_cast<u32>(p[1]) << 8 | p[2];
    if (key != last_key) {
      u32 slot = (key * 2654435769u) >> 22;
      while (keys[slot] && keys[slot] != key) slot = (slot + 1) & 1023;
      if (!keys[slot]) {
        if (pal->len == 256) return false;
        keys[slot] = key;
        vals[slot] = static_cast<u16>(pal->len);
        std::memcpy(pal->rgb[pal->len++], p, 3);
      }
      last_key = key;
      last_reg = vals[slot];
    }
    regs[i] = last_reg;
  }
  return true;
}

static void sixel_cube(Pixels img, u16* regs, SixelPalette* pal) {
  u16 reg_of[216];
  for (u16& r : reg_of) r = SIXEL_NONE;
  pal->len = 0;
  usize n = static_cast<usize>(img.w) * img.h;
  for (usize i = 0; i < n; ++i) {
    const u8* p = img.rgba + i * 4;
    if (p[3] < 128) {
      regs[i] = SIXEL_NONE;
      continue;
    }
    u32 r = sixel_cube_level(p[0]), g = sixel_cube_level(p[1]), b = sixel_cube_level(p[2]);
    u32 c = r * 36 + g * 6 + b;
    if (reg_of[c] == SIXEL_NONE) {
      reg_of[c] = static_cast<u16>(pal->len);
      u8* dst = pal->rgb[pal->len++];
      dst[0] = sixel_levels[r];
      dst[1] = sixel_levels[g];
      dst[2] = sixel_levels[b];
    }
    regs[i] = reg_of[c];
  }
}

// `n` copies of sixel character `c`, run-length coded from 4 up.
static void sixel_run(Array<u8>& out, u8 c, u32 n, Allocator& a) {
  if (n >= 4) {
    image_put_byte(out, '!', a);
    image_put_uint(out, n, a);
    image_put_byte(out, c, a);
  } else {
    for (u32 i = 0; i < n; ++i) image_put_byte(out, c, a);
  }
}

void sixel_encode(Pixels img, Array<u8>& out, Allocator& a) {
  if (img.empty()) return;
  u32 w = img.w;
  usize pixels = static_cast<usize>(w) * img.h;
  u16* regs = static_cast<u16*>(a.alloc(pixels * sizeof(u16), alignof(u16)));
  SixelPalette pal;
  if (!sixel_exact(img, regs, &pal)) sixel_cube(img, regs, &pal);

  image_put(out, "\x1bP0;1;0q\"1;1;", a);
  image_put_uint(out, img.w, a);
  image_put_byte(out, ';', a);
  image_put_uint(out, img.h, a);
  for (u32 i = 0; i < pal.len; ++i) {
    image_put_byte(out, '#', a);
    image_put_uint(out, i, a);
    image_put(out, ";2", a);
    for (u8 c : pal.rgb[i]) {
      image_put_byte(out, ';', a);
      image_put_uint(out, (c * 100u + 127u) / 255u, a);
    }
  }

  // One row of sixels per colour in the band, in order of first appearance
  // in the band; `slot_of` is valid where `seen` holds the band number.
  usize bits_size = static_cast<usize>(pal.len) * w;
  u8* bits = static_cast<u8*>(a.alloc(bits_size, 1)); // null when every pixel is transparent
  if (bits) std::memset(bits, 0, bits_size);
  u32 seen[256];
  u16 slot_of[256];
  u16 slot_reg[256];
  u32 lo[256];
  u32 hi[256];
  for (u32& s : seen) s = U32_MAX;
  u32 bands = (img.h + 5u) / 6u;
  for (u32 band = 0; band < bands; ++band) {
    u32 y0 = band * 6;
    u32 rows = min(6u, img.h - y0);
    u32 slots = 0;
    for (u32 r = 0; r < rows; ++r) {
      const u16* row = regs + static_cast<usize>(y0 + r) * w;
      u8 bit = static_cast<u8>(1u << r);
      for (u32 x = 0; x < w; ++x) {
        u16 reg = row[x];
        if (reg == SIXEL_NONE) continue;
        if (seen[reg] != band) {
          seen[reg] = band;
          slot_of[reg] = static_cast<u16>(slots);
          slot_reg[slots] = reg;
          lo[slots] = x;
          hi[slots] = x;
          ++slots;
        }
        u32 s = slot_of[reg];
        bits[static_cast<usize>(s) * w + x] |= bit;
        lo[s] = min(lo[s], x);
        hi[s] = max(hi[s], x);
      }
    }
    for (u32 s = 0; s < slots; ++s) {
      if (s > 0) image_put_byte(out, '$', a);
      image_put_byte(out, '#', a);
      image_put_uint(out, slot_reg[s], a);
      sixel_run(out, '?', lo[s], a);
      u8* line = bits + static_cast<usize>(s) * w;
      for (u32 x = lo[s]; x <= hi[s];) {
        u32 end = x + 1;
        while (end <= hi[s] && line[end] == line[x]) ++end;
        sixel_run(out, static_cast<u8>(0x3f + line[x]), end - x, a);
        x = end;
      }
      std::memset(line + lo[s], 0, hi[s] - lo[s] + 1);
    }
    if (band + 1 < bands) image_put_byte(out, '-', a);
  }
  image_put(out, "\x1b\\", a);

  a.free(bits, bits_size);
  a.free(regs, pixels * sizeof(u16));
}

} // namespace oat::tui
