#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <vector>

using namespace oat;
using tui::Pixels;

static Str sixel_str(const Array<u8>& a) { return Str(reinterpret_cast<const char*>(a.data), a.len); }

static u8 sixel_pct(u8 c) { return static_cast<u8>((c * 100 + 127) / 255); }

// A strict decoder for what sixel_encode writes. Fills `rgb` with each
// pixel's colour in Sixel's 0-100 units and `set` with whether any colour
// painted it. False on anything malformed: an undefined or redefined register,
// a pixel painted twice, a bit outside the image, stray bytes.
struct SixelImage {
  u32 w = 0, h = 0, registers = 0;
  std::vector<u8> rgb;
  std::vector<bool> set;
};

static bool sixel_number(Str s, usize* i, u32* v) {
  if (*i >= s.size() || s[*i] < '0' || s[*i] > '9') return false;
  *v = 0;
  while (*i < s.size() && s[*i] >= '0' && s[*i] <= '9') *v = *v * 10 + static_cast<u32>(s[(*i)++] - '0');
  return true;
}

static bool sixel_decode(Str s, SixelImage& img) {
  Str head = "\x1bP0;1;0q\"1;1;";
  if (!s.starts_with(head) || !s.ends_with("\x1b\\")) return false;
  usize i = head.size();
  usize end = s.size() - 2;
  if (!sixel_number(s, &i, &img.w) || i >= end || s[i++] != ';' || !sixel_number(s, &i, &img.h))
    return false;
  img.rgb.assign(img.w * img.h * 3, 0);
  img.set.assign(img.w * img.h, false);
  u8 pal[256][3];
  bool defined[256] = {};
  bool palette_done = false;
  i32 cur = -1;
  u32 x = 0, y = 0;
  auto paint = [&](u8 c, u32 n) {
    u32 bits = static_cast<u32>(c - 0x3f);
    if ((bits && cur < 0) || x + n > img.w) return false;
    for (u32 k = 0; k < n; ++k, ++x)
      for (u32 r = 0; r < 6; ++r) {
        if (!(bits >> r & 1)) continue;
        if (x >= img.w || y + r >= img.h) return false;
        u32 p = (y + r) * img.w + x;
        if (img.set[p]) return false;
        img.set[p] = true;
        for (u32 ch = 0; ch < 3; ++ch) img.rgb[p * 3 + ch] = pal[cur][ch];
      }
    return true;
  };
  while (i < end) {
    char c = s[i++];
    if (c == '#') {
      u32 n;
      if (!sixel_number(s, &i, &n) || n > 255) return false;
      if (i < end && s[i] == ';') {
        u32 v[4];
        for (u32& k : v)
          if (s[i++] != ';' || !sixel_number(s, &i, &k)) return false;
        if (palette_done || defined[n] || v[0] != 2 || n != img.registers) return false;
        for (u32 ch = 0; ch < 3; ++ch) pal[n][ch] = static_cast<u8>(v[ch + 1]);
        defined[n] = true;
        ++img.registers;
      } else {
        if (!defined[n]) return false;
        palette_done = true;
        cur = static_cast<i32>(n);
      }
    } else if (c == '!') {
      u32 n;
      if (!sixel_number(s, &i, &n) || n < 4 || i >= end || s[i] < 0x3f || s[i] > 0x7e) return false;
      if (!paint(static_cast<u8>(s[i++]), n)) return false;
    } else if (c == '$') {
      x = 0;
    } else if (c == '-') {
      x = 0;
      y += 6;
      if (y >= img.h) return false; // no '-' after the last band
    } else if (c >= 0x3f && c <= 0x7e) {
      if (!paint(static_cast<u8>(c), 1)) return false;
    } else {
      return false;
    }
  }
  return true;
}

// The image as the decoder should see it, given the colour each opaque pixel maps to.
template <class Map>
static bool sixel_matches(const SixelImage& d, Pixels img, Map map) {
  if (d.w != img.w || d.h != img.h) return false;
  for (u32 p = 0; p < d.w * d.h; ++p) {
    const u8* src = img.rgba + p * 4;
    if (src[3] < 128) {
      if (d.set[p]) return false;
      continue;
    }
    u8 want[3];
    map(src, want);
    if (!d.set[p]) return false;
    for (u32 ch = 0; ch < 3; ++ch)
      if (d.rgb[p * 3 + ch] != sixel_pct(want[ch])) return false;
  }
  return true;
}

static void sixel_exact_map(const u8* src, u8* want) { std::memcpy(want, src, 3); }

static u8 sixel_cube_ref(u8 v) {
  const u8 levels[6] = {0, 95, 135, 175, 215, 255};
  u8 best = 0;
  for (u8 l : levels)
    if ((v > l ? v - l : l - v) <= (v > best ? v - best : best - v)) best = l; // ties go up
  return best;
}

static void sixel_cube_map(const u8* src, u8* want) {
  for (u32 ch = 0; ch < 3; ++ch) want[ch] = sixel_cube_ref(src[ch]);
}

TEST(tui_sixel_tile) {
  Allocator h = heap();
  HeapStats before = heap_stats();
  std::vector<u8> px;
  for (u32 y = 0; y < 16; ++y)
    for (u32 x = 0; x < 16; ++x) {
      if ((x / 4 + y / 4) % 2) px.insert(px.end(), {0, 0, 255, 255});
      else px.insert(px.end(), {255, 0, 0, 255});
    }
  Array<u8> out;
  tui::sixel_encode(Pixels{px.data(), 16, 16}, out, h);
  // Bands of rows 0-5, 6-11 and the short 12-15. N = rows 0-3, o = rows 4-5,
  // B = rows 0-1, { = rows 2-5; '?' is empty and trailing ones are dropped.
  CHECK(sixel_str(out) == "\x1bP0;1;0q\"1;1;16;16"
                          "#0;2;100;0;0#1;2;0;0;100"
                          "#0!4N!4o!4N!4o$#1!4o!4N!4o!4N-"
                          "#1!4B!4{!4B!4{$#0!4{!4B!4{!4B-"
                          "#1!4N!4?!4N$#0!4?!4N!4?!4N"
                          "\x1b\\");
  out.free(h);
  CHECK(heap_stats().live_bytes == before.live_bytes);
}

TEST(tui_sixel_runs_and_transparency) {
  Allocator h = heap();
  // One row: 10 red, 3 blue, 4 of a colour that needs rounding, 2 transparent, 1 red.
  std::vector<u8> px;
  for (u32 i = 0; i < 10; ++i) px.insert(px.end(), {255, 0, 0, 255});
  for (u32 i = 0; i < 3; ++i) px.insert(px.end(), {0, 0, 255, 200});
  for (u32 i = 0; i < 4; ++i) px.insert(px.end(), {128, 64, 200, 128});
  px.insert(px.end(), {255, 0, 0, 127});
  px.insert(px.end(), {9, 9, 9, 0});
  px.insert(px.end(), {255, 0, 0, 255});
  Array<u8> out;
  tui::sixel_encode(Pixels{px.data(), 20, 1}, out, h);
  CHECK(sixel_str(out) == "\x1bP0;1;0q\"1;1;20;1"
                          "#0;2;100;0;0#1;2;0;0;100#2;2;50;25;78"
                          "#0!10@!9?@$#1!10?@@@$#2!13?!4@"
                          "\x1b\\");
  out.free(h);
}

TEST(tui_sixel_short_band) {
  Allocator h = heap();
  // 3 x 8: a full band and a band of 2 rows. Column 1 is transparent.
  std::vector<u8> px;
  for (u32 y = 0; y < 8; ++y)
    for (u32 x = 0; x < 3; ++x) px.insert(px.end(), {10, 20, 30, static_cast<u8>(x == 1 ? 0 : 255)});
  Array<u8> out;
  tui::sixel_encode(Pixels{px.data(), 3, 8}, out, h);
  CHECK(sixel_str(out) == "\x1bP0;1;0q\"1;1;3;8#0;2;4;8;12#0~?~-#0B?B\x1b\\");
  out.free(h);
}

TEST(tui_sixel_transparent_and_empty) {
  Allocator h = heap();
  Array<u8> out;
  u8 clear[2 * 7 * 4] = {};
  tui::sixel_encode(Pixels{clear, 2, 7}, out, h);
  CHECK(sixel_str(out) == "\x1bP0;1;0q\"1;1;2;7-\x1b\\");
  out.clear();
  tui::sixel_encode(Pixels{}, out, h);
  tui::sixel_encode(Pixels{clear, 0, 7}, out, h);
  CHECK(out.len == 0);
  out.free(h);
}

TEST(tui_sixel_cube) {
  Allocator h = heap();
  HeapStats before = heap_stats();
  // 32 x 32 with 1024 distinct colours and a transparent diagonal.
  std::vector<u8> px;
  for (u32 y = 0; y < 32; ++y)
    for (u32 x = 0; x < 32; ++x)
      px.insert(px.end(), {static_cast<u8>(x * 8), static_cast<u8>(y * 8), static_cast<u8>((x + y) * 4),
                           static_cast<u8>(x == y ? 0 : 255)});
  Pixels img{px.data(), 32, 32};
  Array<u8> out;
  tui::sixel_encode(img, out, h);
  SixelImage d;
  CHECK(sixel_decode(sixel_str(out), d));
  CHECK(d.registers > 0 && d.registers <= 216);
  CHECK(sixel_matches(d, img, sixel_cube_map));
  out.free(h);
  CHECK(heap_stats().live_bytes == before.live_bytes);
}

TEST(tui_sixel_exactly_256_colours) {
  Allocator h = heap();
  std::vector<u8> px;
  for (u32 i = 0; i < 256; ++i) px.insert(px.end(), {static_cast<u8>(i), static_cast<u8>(255 - i), 7, 255});
  Pixels img{px.data(), 16, 16};
  Array<u8> out;
  tui::sixel_encode(img, out, h);
  SixelImage d;
  CHECK(sixel_decode(sixel_str(out), d));
  CHECK(d.registers == 256);
  CHECK(sixel_matches(d, img, sixel_exact_map));
  // One more colour falls back to the cube.
  px.insert(px.end(), {1, 1, 1, 255});
  for (u32 i = 0; i < 15; ++i) px.insert(px.end(), {7, 7, 7, 255});
  img = Pixels{px.data(), 17, 16};
  out.clear();
  tui::sixel_encode(img, out, h);
  d = SixelImage{};
  CHECK(sixel_decode(sixel_str(out), d));
  CHECK(sixel_matches(d, img, sixel_cube_map));
  out.free(h);
}

TEST(tui_sixel_roundtrip_random) {
  Allocator h = heap();
  Rng rng = Rng::seeded(99);
  bool ok = true;
  Array<u8> out;
  std::vector<u8> px;
  for (u32 iter = 0; iter < 300 && ok; ++iter) {
    u16 w = static_cast<u16>(rng.range(1, 41));
    u16 ht = static_cast<u16>(rng.range(1, 41));
    u32 colours = rng.range(1, 257);
    std::vector<u8> pal(colours * 3);
    for (u8& c : pal) c = static_cast<u8>(rng.range(0, 256));
    u32 clear_odds = rng.range(0, 4); // 0: none transparent
    px.clear();
    for (u32 i = 0; i < u32{w} * ht; ++i) {
      u32 c = rng.range(0, colours);
      // Runs make the run-length paths likely.
      if (i > 0 && rng.range(0, 3) == 0) {
        u8 prev[4];
        std::memcpy(prev, px.data() + px.size() - 4, 4);
        px.insert(px.end(), prev, prev + 4);
        continue;
      }
      u8 alpha = clear_odds && rng.range(0, 4 + clear_odds) == 0 ? static_cast<u8>(rng.range(0, 128))
                                                                 : static_cast<u8>(rng.range(128, 256));
      px.insert(px.end(), {pal[c * 3], pal[c * 3 + 1], pal[c * 3 + 2], alpha});
    }
    Pixels img{px.data(), w, ht};
    out.clear();
    tui::sixel_encode(img, out, h);
    SixelImage d;
    ok = sixel_decode(sixel_str(out), d) && d.registers <= colours &&
         sixel_matches(d, img, sixel_exact_map);
  }
  CHECK(ok);
  out.free(h);
}
