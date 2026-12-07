// Strict decoders for what the image encoders write, shared by fuzz_image and
// fuzz_placement. Each returns false on anything malformed.
#pragma once

#include "fuzz.h"

#include <string>
#include <vector>

namespace fuzz {

// ---------------------------------------------------------------------------
// Sixel, as sixel_encode writes it (see tests/test_tui_sixel.cpp): rgb is each
// pixel's colour in Sixel's 0-100 units, set whether any colour painted it.
// ---------------------------------------------------------------------------

struct SixelImage {
  u32 w = 0, h = 0, registers = 0;
  std::vector<u8> rgb;
  std::vector<bool> set;
};

inline bool sixel_number(Str s, usize* i, u32* v) {
  if (*i >= s.size() || s[*i] < '0' || s[*i] > '9') return false;
  *v = 0;
  while (*i < s.size() && s[*i] >= '0' && s[*i] <= '9') {
    *v = *v * 10 + static_cast<u32>(s[(*i)++] - '0');
    if (*v > 1000000) return false;
  }
  return true;
}

inline bool sixel_decode(Str s, SixelImage& img) {
  Str head = "\x1bP0;1;0q\"1;1;";
  if (!s.starts_with(head) || !s.ends_with("\x1b\\")) return false;
  usize i = head.size();
  usize end = s.size() - 2;
  if (!sixel_number(s, &i, &img.w) || i >= end || s[i++] != ';' || !sixel_number(s, &i, &img.h))
    return false;
  if (static_cast<u64>(img.w) * img.h > 64u * 1024 * 1024) return false;
  img.rgb.assign(static_cast<usize>(img.w) * img.h * 3, 0);
  img.set.assign(static_cast<usize>(img.w) * img.h, false);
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
        if (y + r >= img.h) return false;
        usize p = static_cast<usize>(y + r) * img.w + x;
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
          if (i >= end || s[i++] != ';' || !sixel_number(s, &i, &k)) return false;
        if (palette_done || defined[n] || v[0] != 2 || n != img.registers) return false;
        for (u32 ch = 0; ch < 3; ++ch) {
          if (v[ch + 1] > 100) return false;
          pal[n][ch] = static_cast<u8>(v[ch + 1]);
        }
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

inline u8 sixel_pct(u8 c) { return static_cast<u8>((c * 100 + 127) / 255); }

inline u8 cube_level(u8 v) {
  static constexpr u8 LEVELS[6] = {0, 95, 135, 175, 215, 255};
  u8 best = 0;
  auto dist = [&](u8 l) { return v > l ? v - l : l - v; };
  for (u8 l : LEVELS)
    if (dist(l) <= dist(best)) best = l; // ties go up
  return best;
}

// The decoded image is `img`, each opaque colour exact or cube-mapped.
inline bool sixel_matches(const SixelImage& d, tui::Pixels img, bool cube) {
  if (d.w != img.w || d.h != img.h) return false;
  for (usize p = 0; p < static_cast<usize>(d.w) * d.h; ++p) {
    const u8* src = img.rgba + p * 4;
    if (src[3] < 128) {
      if (d.set[p]) return false;
      continue;
    }
    if (!d.set[p]) return false;
    for (u32 ch = 0; ch < 3; ++ch) {
      u8 want = cube ? cube_level(src[ch]) : src[ch];
      if (d.rgb[p * 3 + ch] != sixel_pct(want)) return false;
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Kitty graphics: the APC commands in a stream, and uploads decoded.
// ---------------------------------------------------------------------------

inline i32 base64_value(char c) {
  if (c >= 'A' && c <= 'Z') return c - 'A';
  if (c >= 'a' && c <= 'z') return c - 'a' + 26;
  if (c >= '0' && c <= '9') return c - '0' + 52;
  if (c == '+') return 62;
  if (c == '/') return 63;
  return -1;
}

// Appends the bytes of standard padded base64.
inline bool base64_decode(Str s, std::string& out) {
  if (s.size() % 4) return false;
  for (usize i = 0; i < s.size(); i += 4) {
    bool final = i + 4 == s.size();
    u32 pad = (s[i + 3] == '=') + (s[i + 2] == '=');
    if (pad && !final) return false;
    if (s[i + 2] == '=' && s[i + 3] != '=') return false;
    u32 v = 0;
    for (u32 k = 0; k < 4 - pad; ++k) {
      i32 d = base64_value(s[i + k]);
      if (d < 0) return false;
      v |= static_cast<u32>(d) << (18 - 6 * k);
    }
    for (u32 k = 0; k < 3 - pad; ++k) out.push_back(static_cast<char>(v >> (16 - 8 * k) & 0xff));
  }
  return true;
}

struct KittyCommand {
  Str keys;    // before ';', or all of it
  Str payload; // after ';'
};

// The value of key `k` in "a=t,f=32,...", or empty.
inline Str kitty_value(Str keys, Str k) {
  usize i = 0;
  while (i <= keys.size()) {
    usize end = keys.find(',', i);
    if (end == Str::npos) end = keys.size();
    Str kv = keys.substr(i, end - i);
    if (kv.size() > k.size() && kv.starts_with(k) && kv[k.size()] == '=') return kv.substr(k.size() + 1);
    i = end + 1;
  }
  return {};
}

// Follows the Kitty commands of a stream: chunked uploads well formed
// (at most 4096 base64 bytes a chunk, all but the last a multiple of 4).
struct KittyStream {
  bool uploading = false;
  std::string data; // the current upload's bytes
  Str start_keys;

  // `body` is what lies between ESC _ and ESC '\'. Calls done(keys, bytes) when an upload completes.
  template <class Done>
  bool command(Str body, Done done) {
    if (body.empty() || body[0] != 'G') return false;
    body.remove_prefix(1);
    usize semi = body.find(';');
    Str keys = semi == Str::npos ? body : body.substr(0, semi);
    Str payload = semi == Str::npos ? Str() : body.substr(semi + 1);
    Str m = kitty_value(keys, "m");
    if (payload.size() > 4096) return false;
    if (uploading) {
      if (!keys.starts_with("m=") || keys.size() != 3) return false;
    } else if (kitty_value(keys, "a") == "t") {
      uploading = true;
      start_keys = keys;
      data.clear();
    } else {
      return payload.empty() && m.empty();
    }
    if (m != "0" && m != "1") return false;
    if (m == "1" && (payload.size() % 4 || payload.find('=') != Str::npos)) return false;
    if (!base64_decode(payload, data)) return false;
    if (m == "0") {
      uploading = false;
      done(start_keys, data);
    }
    return true;
  }
};

} // namespace fuzz
