#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <string>
#include <vector>

using namespace oat;
using tui::Pixels;

static Str kitty_str(const Array<u8>& a) { return Str(reinterpret_cast<const char*>(a.data), a.len); }

static std::vector<u8> kitty_unbase64(Str s) {
  std::vector<u8> out;
  u32 acc = 0, bits = 0;
  for (char c : s) {
    u32 v;
    if (c >= 'A' && c <= 'Z') v = static_cast<u32>(c - 'A');
    else if (c >= 'a' && c <= 'z') v = static_cast<u32>(c - 'a' + 26);
    else if (c >= '0' && c <= '9') v = static_cast<u32>(c - '0' + 52);
    else if (c == '+') v = 62;
    else if (c == '/') v = 63;
    else break; // '='
    acc = (acc << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back(static_cast<u8>(acc >> bits));
    }
  }
  return out;
}

struct KittyChunk {
  std::string keys; // everything between "ESC _ G" and ';'
  std::string payload;
};

// Splits the output into APC commands; false if anything lies outside them.
static bool kitty_split(Str s, std::vector<KittyChunk>& chunks) {
  while (!s.empty()) {
    if (s.substr(0, 3) != "\x1b_G") return false;
    usize end = s.find("\x1b\\");
    if (end == Str::npos) return false;
    Str body = s.substr(3, end - 3);
    usize semi = body.find(';');
    KittyChunk c;
    c.keys = std::string(body.substr(0, semi));
    if (semi != Str::npos) c.payload = std::string(body.substr(semi + 1));
    chunks.push_back(c);
    s = s.substr(end + 2);
  }
  return true;
}

static std::vector<u8> kitty_checker() {
  std::vector<u8> px;
  for (u32 y = 0; y < 16; ++y)
    for (u32 x = 0; x < 16; ++x) {
      if ((x / 4 + y / 4) % 2) px.insert(px.end(), {0, 0, 255, 255});
      else px.insert(px.end(), {255, 0, 0, 255});
    }
  return px;
}

TEST(tui_kitty_upload_tile) {
  Allocator h = heap();
  std::vector<u8> px = kitty_checker();
  Array<u8> out;
  tui::kitty_upload(Pixels{px.data(), 16, 16}, 7, out, h);
  Str s = kitty_str(out);
  Str head = "\x1b_Ga=t,f=32,s=16,v=16,i=7,q=2,m=0;";
  CHECK(s.starts_with(head));
  // Three red pixels (ff 00 00 ff) open the payload; the last pixel is red too,
  // and 1024 bytes leave one byte over, so the payload ends "/w==".
  CHECK(s.substr(head.size()).starts_with("/wAA//8AAP//AAD/"));
  CHECK(s.ends_with("AAD//wAA/w==\x1b\\"));
  CHECK(s.size() == head.size() + 1368 + 2);
  out.free(h);
}

TEST(tui_kitty_upload_roundtrip_and_alpha) {
  Allocator h = heap();
  const u8 px[] = {1, 2, 3, 255, 4, 5, 6, 127, 7, 8, 9, 128, 10, 11, 12, 0, 200, 100, 50, 1};
  Array<u8> out;
  tui::kitty_upload(Pixels{px, 5, 1}, 1, out, h);
  std::vector<KittyChunk> chunks;
  CHECK(kitty_split(kitty_str(out), chunks));
  CHECK(chunks.size() == 1);
  CHECK(chunks[0].keys == "a=t,f=32,s=5,v=1,i=1,q=2,m=0");
  std::vector<u8> back = kitty_unbase64(chunks[0].payload);
  const u8 expect[] = {1, 2, 3, 255, 4, 5, 6, 0, 7, 8, 9, 255, 10, 11, 12, 0, 200, 100, 50, 0};
  CHECK(back == std::vector<u8>(expect, expect + sizeof(expect)));
  out.free(h);
}

TEST(tui_kitty_upload_three_chunks) {
  Allocator h = heap();
  // 17 x 113 pixels = 7684 bytes: 3072 + 3072 + 1540, the last padded with "==".
  std::vector<u8> px(17 * 113 * 4);
  for (usize i = 0; i < px.size(); ++i) px[i] = static_cast<u8>(i * 7 + i / 5);
  Array<u8> out;
  tui::kitty_upload(Pixels{px.data(), 17, 113}, 42, out, h);
  std::vector<KittyChunk> chunks;
  CHECK(kitty_split(kitty_str(out), chunks));
  CHECK(chunks.size() == 3);
  if (chunks.size() != 3) return;
  CHECK(chunks[0].keys == "a=t,f=32,s=17,v=113,i=42,q=2,m=1");
  CHECK(chunks[1].keys == "m=1");
  CHECK(chunks[2].keys == "m=0");
  CHECK(chunks[0].payload.size() == 4096 && chunks[1].payload.size() == 4096);
  CHECK(chunks[2].payload.size() == 2056 && chunks[2].payload.ends_with("=="));
  CHECK(chunks[0].payload.find('=') == std::string::npos);
  CHECK(chunks[1].payload.find('=') == std::string::npos);
  std::vector<u8> back;
  for (const KittyChunk& c : chunks) {
    std::vector<u8> part = kitty_unbase64(c.payload);
    back.insert(back.end(), part.begin(), part.end());
  }
  for (usize i = 3; i < px.size(); i += 4) px[i] = px[i] < 128 ? 0 : 255;
  CHECK(back == px);
  out.free(h);
}

TEST(tui_kitty_upload_png) {
  Allocator h = heap();
  const u8 png[] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 'h', 'e', 'l', 'l', 'o'};
  Array<u8> out;
  tui::kitty_upload_png(Span<const u8>(png), 3, out, h);
  CHECK(kitty_str(out) == "\x1b_Ga=t,f=100,i=3,q=2,m=0;iVBORw0KGgpoZWxsbw==\x1b\\");
  out.free(h);
}

TEST(tui_kitty_commands) {
  Allocator h = heap();
  Array<u8> out;
  tui::kitty_place(7, 2, 4, 3, out, h);
  CHECK(kitty_str(out) == "\x1b_Ga=p,i=7,p=2,c=4,r=3,C=1,q=2\x1b\\");
  out.clear();
  tui::kitty_remove_placement(7, 2, out, h);
  CHECK(kitty_str(out) == "\x1b_Ga=d,d=i,i=7,p=2,q=2\x1b\\");
  out.clear();
  tui::kitty_free(4294967295u, out, h);
  CHECK(kitty_str(out) == "\x1b_Ga=d,d=I,i=4294967295,q=2\x1b\\");
  out.clear();
  tui::kitty_delete_all(out, h);
  CHECK(kitty_str(out) == "\x1b_Ga=d,d=A,q=2\x1b\\");
  out.free(h);
}

TEST(tui_kitty_empty) {
  Allocator h = heap();
  Array<u8> out;
  u8 px[4] = {1, 2, 3, 255};
  tui::kitty_upload(Pixels{px, 0, 1}, 1, out, h);
  tui::kitty_upload(Pixels{}, 1, out, h);
  tui::kitty_upload_png(Span<const u8>(), 1, out, h);
  tui::kitty_place(1, 1, 0, 2, out, h);
  CHECK(out.len == 0);
#if OAT_DEBUG
  CHECK_ASSERTS(tui::kitty_place(0, 1, 1, 1, out, h)); // ids are never 0
#endif
  out.free(h);
}
