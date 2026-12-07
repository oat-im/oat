#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <vector>

using namespace oat;
using tui::Color;
using tui::Pixels;

static void put_px(std::vector<u8>& v, u8 r, u8 g, u8 b, u8 alpha = 255) {
  v.push_back(r);
  v.push_back(g);
  v.push_back(b);
  v.push_back(alpha);
}

static Pixels view(const std::vector<u8>& v, u16 w, u16 h) { return Pixels{v.data(), w, h}; }

TEST(tui_scale_nearest_up) {
  std::vector<u8> src;
  put_px(src, 1, 0, 0);
  put_px(src, 2, 0, 0);
  put_px(src, 3, 0, 0);
  put_px(src, 4, 0, 0);
  u8 out[4 * 4 * 4];
  Pixels p = tui::scale_nearest(view(src, 2, 2), 4, 4, Span<u8>(out));
  CHECK(p.rgba == out && p.w == 4 && p.h == 4);
  const u8 expect[16] = {1, 1, 2, 2, 1, 1, 2, 2, 3, 3, 4, 4, 3, 3, 4, 4};
  bool ok = true;
  for (u32 i = 0; i < 16; ++i) ok = ok && out[i * 4] == expect[i] && out[i * 4 + 3] == 255;
  CHECK(ok);
}

TEST(tui_scale_nearest_down_and_fractional) {
  std::vector<u8> src;
  for (u8 i = 0; i < 16; ++i) put_px(src, i, 0, 0);
  u8 out[2 * 2 * 4];
  tui::scale_nearest(view(src, 4, 4), 2, 2, Span<u8>(out));
  // Centres of the 2x2 boxes land on source pixels (1, 1), (3, 1), (1, 3), (3, 3).
  CHECK(out[0] == 5 && out[4] == 7 && out[8] == 13 && out[12] == 15);

  std::vector<u8> row;
  put_px(row, 10, 0, 0);
  put_px(row, 20, 0, 0);
  u8 out3[3 * 4];
  tui::scale_nearest(view(row, 2, 1), 3, 1, Span<u8>(out3));
  CHECK(out3[0] == 10 && out3[4] == 20 && out3[8] == 20);

  // 16 -> 24: every source pixel appears once or twice, in order.
  std::vector<u8> line;
  for (u8 i = 0; i < 16; ++i) put_px(line, i, 0, 0);
  u8 out24[24 * 4];
  tui::scale_nearest(view(line, 16, 1), 24, 1, Span<u8>(out24));
  const u8 expect[24] = {0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7, 8, 9, 9, 10, 11, 11, 12, 13, 13, 14, 15, 15};
  bool ok = true;
  for (u32 i = 0; i < 24; ++i) ok = ok && out24[i * 4] == expect[i];
  CHECK(ok);
}

TEST(tui_scale_nearest_empty) {
  u8 out[8] = {9, 9, 9, 9, 9, 9, 9, 9};
  Pixels p = tui::scale_nearest(Pixels{}, 2, 1, Span<u8>(out));
  CHECK(p.w == 2 && p.h == 1 && out[0] == 0 && out[7] == 0); // empty source: transparent
  u8 one[4] = {1, 2, 3, 255};
  p = tui::scale_nearest(Pixels{one, 1, 1}, 0, 5, Span<u8>());
  CHECK(p.empty());
}

TEST(tui_halfblock_odd_height) {
  // 1x3 at native size is 1 cell wide, 2 cells tall: the middle pixel repeats.
  std::vector<u8> src;
  put_px(src, 10, 0, 0);
  put_px(src, 20, 0, 0);
  put_px(src, 30, 0, 0);
  Color up[2], lo[2];
  tui::halfblock(view(src, 1, 3), 1, 2, Span<Color>(up), Span<Color>(lo));
  CHECK(up[0] == Color::rgb(10, 0, 0) && lo[0] == Color::rgb(20, 0, 0));
  CHECK(up[1] == Color::rgb(20, 0, 0) && lo[1] == Color::rgb(30, 0, 0));

  // 1x5 into one cell: boxes of rows [0, 2) and [2, 5).
  std::vector<u8> tall;
  for (u8 v : {u8{10}, u8{20}, u8{30}, u8{40}, u8{60}}) put_px(tall, v, v, v);
  tui::halfblock(view(tall, 1, 5), 1, 1, Span<Color>(up, 1), Span<Color>(lo, 1));
  CHECK(up[0] == Color::rgb(15, 15, 15));
  CHECK(lo[0] == Color::rgb(43, 43, 43)); // 130 / 3 rounded
}

TEST(tui_halfblock_fractional_and_transparent) {
  // 3x1 into 2 columns: boxes [0, 1) and [1, 3); the one row is sampled twice.
  std::vector<u8> src;
  put_px(src, 0, 0, 0);
  put_px(src, 100, 100, 100);
  put_px(src, 201, 0, 0);
  Color up[2], lo[2];
  tui::halfblock(view(src, 3, 1), 2, 1, Span<Color>(up), Span<Color>(lo));
  CHECK(up[0] == Color::rgb(0, 0, 0) && lo[0] == up[0]);
  CHECK(up[1] == Color::rgb(151, 50, 50) && lo[1] == up[1]);

  // 4x2 into one cell. Top row: 3 of 4 transparent, so transparent. Bottom
  // row: 2 of 4, not a majority, so the average of the opaque two.
  std::vector<u8> t;
  put_px(t, 9, 9, 9, 0);
  put_px(t, 9, 9, 9, 127);
  put_px(t, 200, 0, 0, 128);
  put_px(t, 9, 9, 9, 0);
  put_px(t, 100, 0, 0);
  put_px(t, 9, 9, 9, 0);
  put_px(t, 0, 50, 0);
  put_px(t, 9, 9, 9, 3);
  tui::halfblock(view(t, 4, 2), 1, 1, Span<Color>(up, 1), Span<Color>(lo, 1));
  CHECK(up[0] == Color{});
  CHECK(lo[0] == Color::rgb(50, 25, 0));
}

TEST(tui_halfblock_small_source_and_empty) {
  std::vector<u8> src;
  put_px(src, 1, 2, 3);
  Color up[6], lo[6];
  tui::halfblock(view(src, 1, 1), 3, 2, Span<Color>(up), Span<Color>(lo));
  bool ok = true;
  for (u32 i = 0; i < 6; ++i) ok = ok && up[i] == Color::rgb(1, 2, 3) && lo[i] == up[i];
  CHECK(ok);

  tui::halfblock(Pixels{}, 3, 2, Span<Color>(up), Span<Color>(lo));
  ok = true;
  for (u32 i = 0; i < 6; ++i) ok = ok && up[i] == Color{} && lo[i] == Color{};
  CHECK(ok);
  tui::halfblock(view(src, 1, 1), 0, 0, Span<Color>(), Span<Color>());
}

TEST(tui_halfblock_tile) {
  // A 16x16 checkerboard of 4x4 squares at native size: 16 x 8 cells.
  std::vector<u8> src;
  for (u32 y = 0; y < 16; ++y)
    for (u32 x = 0; x < 16; ++x) {
      if ((x / 4 + y / 4) % 2) put_px(src, 0, 0, 255);
      else put_px(src, 255, 0, 0);
    }
  Color up[128], lo[128];
  tui::halfblock(view(src, 16, 16), 16, 8, Span<Color>(up), Span<Color>(lo));
  bool ok = true;
  for (u32 cy = 0; cy < 8; ++cy)
    for (u32 cx = 0; cx < 16; ++cx) {
      Color want = (cx / 4 + cy / 2) % 2 ? Color::rgb(0, 0, 255) : Color::rgb(255, 0, 0);
      ok = ok && up[cy * 16 + cx] == want && lo[cy * 16 + cx] == want;
    }
  CHECK(ok);
}
