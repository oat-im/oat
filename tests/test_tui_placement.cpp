#include "tui_test.h"

#include <vector>

using namespace oat;
using namespace oat::tui;
using tui_test::Capture;

#define UPPER "\xe2\x96\x80" // U+2580
#define LOWER "\xe2\x96\x84" // U+2584
#define DELETE_ALL "\x1b_Ga=d,d=A,q=2\x1b\\"

namespace {

struct Img {
  std::vector<u8> rgba;
  u16 w = 0;
  u16 h = 0;
  Pixels px() const { return Pixels{rgba.data(), w, h}; }
};

// Varied colours, different for each seed.
Img pattern(u16 w, u16 h, u8 seed) {
  Img img{std::vector<u8>(static_cast<usize>(w) * h * 4), w, h};
  u8* p = img.rgba.data();
  for (u32 y = 0; y < h; ++y)
    for (u32 x = 0; x < w; ++x, p += 4) {
      p[0] = static_cast<u8>(x * 7 + seed);
      p[1] = static_cast<u8>(y * 5);
      p[2] = static_cast<u8>(seed * 3 + x + y);
      p[3] = 255;
    }
  return img;
}

Caps kitty_caps() {
  Caps c;
  c.graphics = Graphics::Kitty;
  return c;
}

Caps sixel_caps(u16 cell_w = 2, u16 cell_h = 3) {
  Caps c;
  c.graphics = Graphics::Sixel;
  c.cell_w = cell_w;
  c.cell_h = cell_h;
  return c;
}

// What the encoders write, as a string.
struct Encoded {
  Allocator h = heap();
  Array<u8> a;
  ~Encoded() { a.free(h); }
  std::string str() const { return std::string(reinterpret_cast<const char*>(a.data), a.len); }
};

std::string upload(const Img& img, u32 id) {
  Encoded e;
  kitty_upload(img.px(), id, e.a, e.h);
  return e.str();
}

std::string kplace(u32 id, u32 placement, u16 cols, u16 rows) {
  Encoded e;
  kitty_place(id, placement, cols, rows, e.a, e.h);
  return e.str();
}

std::string kremove(u32 id, u32 placement) {
  Encoded e;
  kitty_remove_placement(id, placement, e.a, e.h);
  return e.str();
}

std::string kfree(u32 id) {
  Encoded e;
  kitty_free(id, e.a, e.h);
  return e.str();
}

std::string sixel(const Img& img) {
  Encoded e;
  sixel_encode(img.px(), e.a, e.h);
  return e.str();
}

std::string sixel_scaled(const Img& img, u16 w, u16 h) {
  std::vector<u8> buf(static_cast<usize>(w) * h * 4);
  Encoded e;
  sixel_encode(scale_nearest(img.px(), w, h, Span<u8>(buf.data(), buf.size())), e.a, e.h);
  return e.str();
}

std::string frame(const std::string& body) { return SYNC_ON + body + SYNC_OFF; }

struct Fixture {
  Allocator h = heap();
  Capture cap;
  Terminal t;
  Str text0; // what view draws on row 0 every frame

  Fixture(u16 w, u16 rows, Caps caps, Str text = Str()) : text0(text) {
    t = Terminal::create(w, rows, caps, Capture::sink, &cap, h);
    frame();
  }
  ~Fixture() { t.destroy(h); }

  Buffer& begin() {
    Buffer& b = t.begin_frame();
    b.put(0, 0, text0, Style{});
    return b;
  }
  const std::string& end() {
    t.end_frame(h);
    return cap.bytes;
  }
  const std::string& frame() {
    begin();
    return end();
  }
};

} // namespace

TEST(tui_placement_kitty_lifecycle) {
  Fixture f(6, 3, kitty_caps());
  Img a = pattern(4, 2, 1), b = pattern(4, 2, 2);
  u32 ia = f.t.add_image(a.px(), f.h);
  u32 ib = f.t.add_image(b.px(), f.h);
  CHECK(ia == 1 && ib == 2);
  CHECK(f.frame() == frame("")); // registering sends nothing

  u32 p = f.t.place(ia, Rect{1, 1, 2, 1}, f.h);
  CHECK(p == 1);
  CHECK(f.frame() == frame(CSI "2;2H" + upload(a, ia) + kplace(ia, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  // A move is one cursor move and one place command; the old cells are repainted.
  f.t.move_placement(p, Rect{3, 0, 2, 1});
  CHECK(f.frame() == frame(CSI "2;2H  " CSI "1;4H" + kplace(ia, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  // Re-pointing removes the old pair before the text and places the new one after it.
  f.t.set_placement_image(p, ib);
  CHECK(f.frame() == frame(kremove(ia, p) + CSI "1;4H" + upload(b, ib) + kplace(ib, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  f.t.remove_placement(p);
  CHECK(f.frame() == frame(kremove(ib, p) + CSI "1;4H  "));
  CHECK(f.frame() == frame(""));

  f.t.remove_image(ia, f.h);
  CHECK(f.frame() == frame(kfree(ia)));
  CHECK(f.frame() == frame(""));

  // The slot of a removed placement is reused.
  CHECK(f.t.place(ib, Rect{0, 0, 1, 1}, f.h) == p);
  CHECK(f.frame() == frame(CSI "1;1H" + kplace(ib, p, 1, 1)));
}

TEST(tui_placement_kitty_upload_once) {
  Fixture f(8, 2, kitty_caps());
  Img big = pattern(40, 40, 3); // 6400 bytes: three chunks
  u32 img = f.t.add_image(big.px(), f.h);
  std::string up = upload(big, img);
  CHECK(up.find("m=1;") != std::string::npos);

  u32 p1 = f.t.place(img, Rect{0, 0, 2, 1}, f.h);
  u32 p2 = f.t.place(img, Rect{4, 1, 2, 1}, f.h);
  CHECK(f.frame() ==
        frame(CSI "1;1H" + up + kplace(img, p1, 2, 1) + CSI "2;5H" + kplace(img, p2, 2, 1)));

  f.t.move_placement(p1, Rect{2, 0, 2, 1});
  CHECK(f.frame() == frame(CSI "1;3H" + kplace(img, p1, 2, 1)));

  u32 p3 = f.t.place(img, Rect{0, 1, 2, 1}, f.h);
  CHECK(f.frame() == frame(CSI "2;1H" + kplace(img, p3, 2, 1)));

  // Removing the image sends one free.
  f.t.remove_placement(p1);
  f.t.remove_placement(p2);
  f.t.remove_placement(p3);
  f.frame();
  f.t.remove_image(img, f.h);
  CHECK(f.frame() == frame(kfree(img)));
  CHECK(f.frame() == frame(""));
}

TEST(tui_placement_kitty_full_redraw) {
  Fixture f(4, 1, kitty_caps());
  Img img = pattern(3, 3, 4);
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{0, 0, 2, 1}, f.h);
  f.frame();

  f.t.invalidate();
  CHECK(f.frame() ==
        frame(DELETE_ALL CSI "1;1H    " CSI "1;1H" + upload(img, id) + kplace(id, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  f.t.resize(5, 1, f.h);
  CHECK(f.frame() ==
        frame(DELETE_ALL CSI "1;1H     " CSI "1;1H" + upload(img, id) + kplace(id, p, 2, 1)));

  // A free still pending at a full redraw is dropped: delete-all freed the image.
  f.t.remove_placement(p);
  f.t.remove_image(id, f.h);
  f.t.invalidate();
  CHECK(f.frame() == frame(DELETE_ALL CSI "1;1H     "));
  CHECK(f.frame() == frame(""));

  // A resize can leave a placement off screen: it is not shown until it fits.
  u32 id2 = f.t.add_image(img.px(), f.h);
  u32 p2 = f.t.place(id2, Rect{3, 0, 2, 1}, f.h);
  f.t.resize(4, 1, f.h);
  CHECK(f.frame() == frame(DELETE_ALL CSI "1;1H    "));
  f.t.resize(5, 1, f.h);
  CHECK(f.frame() ==
        frame(DELETE_ALL CSI "1;1H     " CSI "1;4H" + upload(img, id2) + kplace(id2, p2, 2, 1)));
}

TEST(tui_placement_set_caps) {
  Fixture f(4, 1, kitty_caps());
  Img img = pattern(3, 3, 4);
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{0, 0, 2, 1}, f.h);
  f.frame();

  // Leaving Kitty deletes what the terminal holds, once, and draws half blocks.
  Caps plain;
  plain.depth = ColorDepth::TrueColor;
  f.t.set_caps(plain);
  std::string out = f.frame();
  CHECK(out.find(DELETE_ALL) == sizeof(SYNC_ON) - 1 && out.find("\x1b_G", out.find(DELETE_ALL) + 1) == std::string::npos);
  CHECK(f.t.front.at(0, 0).str() == UPPER || f.t.front.at(0, 0).str() == LOWER);
  CHECK(f.frame() == frame(""));
  f.t.invalidate();
  CHECK(f.frame().find("\x1b_G") == std::string::npos);

  // And back: the image is uploaded again and placed.
  f.t.set_caps(kitty_caps());
  CHECK(f.frame() ==
        frame(DELETE_ALL CSI "1;1H    " CSI "1;1H" + upload(img, id) + kplace(id, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  // Kitty to Sixel deletes too; Sixel to none has nothing to delete.
  f.t.set_caps(sixel_caps());
  out = f.frame();
  CHECK(out.find(DELETE_ALL) != std::string::npos && out.find("\x1bP") != std::string::npos);
  f.t.set_caps(plain);
  CHECK(f.frame().find("\x1b_G") == std::string::npos);
}

TEST(tui_placement_kitty_text_under_and_beside) {
  Fixture f(6, 1, kitty_caps(), "abcdef");
  Img img = pattern(2, 2, 5);
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{1, 0, 2, 1}, f.h);
  // The cells under the image are blanked.
  CHECK(f.frame() == frame(CSI "1;2H  " CSI "1;2H" + upload(img, id) + kplace(id, p, 2, 1)));
  CHECK(f.frame() == frame(""));

  f.text0 = "aXYdef";
  CHECK(f.frame() == frame(""));
  f.text0 = "aXYdeg";
  CHECK(f.frame() == frame(CSI "1;6Hg"));

  // Partly off screen: not shown, and the text comes back; moved inside, shown again.
  f.t.move_placement(p, Rect{5, 0, 2, 1});
  CHECK(f.frame() == frame(kremove(id, p) + CSI "1;2HXY"));
  f.t.move_placement(p, Rect{4, 0, 2, 1});
  CHECK(f.frame() == frame(CSI "1;5H  " CSI "1;5H" + kplace(id, p, 2, 1)));
}

TEST(tui_placement_sixel_lifecycle) {
  Fixture f(6, 2, sixel_caps(), "abcdef");
  Img a = pattern(4, 3, 6), b = pattern(4, 3, 7);
  u32 ia = f.t.add_image(a.px(), f.h);
  u32 ib = f.t.add_image(b.px(), f.h);

  // The text under a new placement is blanked first; every Sixel is followed by a move.
  u32 p = f.t.place(ia, Rect{1, 0, 2, 1}, f.h);
  CHECK(f.frame() == frame(CSI "1;2H  " CSI "1;2H" + sixel(a) + CSI "1;2H"));
  CHECK(f.frame() == frame(""));

  // Text under the image is not sent; text beside it is, without redrawing the image.
  f.text0 = "aXYdef";
  CHECK(f.frame() == frame(""));
  f.text0 = "aXYdeg";
  CHECK(f.frame() == frame(CSI "1;6Hg"));
  f.text0 = "abcdef";

  // A move repaints the old cells and draws at the new position.
  f.t.move_placement(p, Rect{3, 1, 2, 1});
  CHECK(f.frame() == frame(CSI "1;2Hbc" CSI "1;6Hf" CSI "2;4H" + sixel(a) + CSI "2;4H"));
  CHECK(f.frame() == frame(""));

  // Re-pointed: the old cells are repainted (blank, still covered) and the new image drawn.
  f.t.set_placement_image(p, ib);
  CHECK(f.frame() == frame(CSI "2;4H  " CSI "2;4H" + sixel(b) + CSI "2;4H"));

  // Removed: the cells are repainted with the application's text.
  f.t.move_placement(p, Rect{0, 0, 2, 1});
  f.frame();
  f.t.remove_placement(p);
  CHECK(f.frame() == frame(CSI "1;1Hab"));
  CHECK(f.frame() == frame(""));
}

TEST(tui_placement_sixel_scaled_and_cursor) {
  Fixture f(4, 2, sixel_caps(3, 4));
  f.t.show_cursor(0, 1);
  f.frame();
  Img img = pattern(2, 3, 8);
  u32 id = f.t.add_image(img.px(), f.h);
  f.t.place(id, Rect{1, 0, 2, 1}, f.h);
  CHECK(f.frame() == frame(CSI "1;2H" + sixel_scaled(img, 6, 4) + CSI "1;2H" CSI "2;1H"));
  CHECK(f.frame() == frame(""));
}

TEST(tui_placement_sixel_without_cell_size) {
  Img img = pattern(2, 2, 9);
  Fixture f(3, 1, sixel_caps(0, 16), "xyz");
  Fixture g(3, 1, Caps{}, "xyz");
  f.t.place(f.t.add_image(img.px(), f.h), Rect{0, 0, 2, 1}, f.h);
  g.t.place(g.t.add_image(img.px(), g.h), Rect{0, 0, 2, 1}, g.h);
  CHECK(f.frame() == g.frame());
  CHECK(f.cap.bytes.find(UPPER) != std::string::npos);
}

TEST(tui_placement_halfblock) {
  // Three pixel rows over two cells, one transparent pixel.
  Img img = pattern(2, 3, 10);
  img.rgba[3] = 0;
  Caps tc;
  tc.depth = ColorDepth::TrueColor;
  Fixture f(3, 2, tc, "abc");
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{1, 0, 2, 2}, f.h);
  f.frame();

  Color up[4], lo[4];
  halfblock(img.px(), 2, 2, Span<Color>(up, 4), Span<Color>(lo, 4));
  for (u16 y = 0; y < 2; ++y)
    for (u16 x = 0; x < 2; ++x) {
      const Cell& c = f.t.front.at(static_cast<u16>(x + 1), y);
      Color u = up[y * 2 + x], l = lo[y * 2 + x];
      if (u.kind != ColorKind::Default)
        CHECK(c.str() == UPPER && c.fg == u && c.bg == l);
      else if (l.kind != ColorKind::Default)
        CHECK(c.str() == LOWER && c.fg == l && c.bg == Color{});
    }
  CHECK(up[0] == Color{} && f.t.front.at(1, 0).str() == LOWER);
  CHECK(f.frame() == frame(""));

  // Moving needs nothing special: the application's text comes back.
  f.t.move_placement(p, Rect{0, 1, 2, 2});
  f.frame(); // off screen
  CHECK(f.t.front.at(1, 0).str() == "b" && f.t.front.at(1, 1).str() == " ");
  f.t.remove_placement(p);
  CHECK(f.frame() == frame(""));
}

TEST(tui_placement_halfblock_bytes) {
  Img img{{255, 0, 0, 255, 0, 0, 255, 255}, 1, 2}; // red over blue
  Fixture f(2, 1, Caps{}, "ab");
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{0, 0, 1, 1}, f.h);
  CHECK(f.frame() == frame(CSI "1;1H" CSI "38;5;196;48;5;21m" UPPER CSI "0m"));

  Img low{{0, 0, 0, 0, 0, 255, 0, 255}, 1, 2}; // transparent over green
  f.t.set_placement_image(p, f.t.add_image(low.px(), f.h));
  CHECK(f.frame() == frame(CSI "1;1H" CSI "38;5;46m" LOWER CSI "0m"));

  Img clear{{0, 0, 0, 0, 0, 0, 0, 0}, 1, 2};
  f.t.set_placement_image(p, f.t.add_image(clear.px(), f.h));
  CHECK(f.frame() == frame(CSI "1;1Ha"));
  f.t.remove_image(id, f.h);
}

TEST(tui_placement_errors) {
#if OAT_DEBUG
  Fixture f(4, 2, kitty_caps());
  Img img = pattern(2, 2, 11);
  u32 id = f.t.add_image(img.px(), f.h);
  u32 p = f.t.place(id, Rect{0, 0, 2, 2}, f.h);
  CHECK_ASSERTS(f.t.remove_image(id, f.h));
  CHECK_ASSERTS(f.t.place(id + 1, Rect{}, f.h));
  CHECK_ASSERTS(f.t.move_placement(p + 1, Rect{}));

  // Empty rects are not shown and cannot overlap.
  u32 e = f.t.place(id, Rect{1, 1, 0, 0}, f.h);
  f.frame();
  f.t.move_placement(e, Rect{1, 1, 2, 1});
  CHECK_ASSERTS(f.t.end_frame(f.h));

  Fixture g(4, 2, Caps{});
  u32 gi = g.t.add_image(img.px(), g.h);
  g.t.place(gi, Rect{0, 0, 2, 1}, g.h);
  g.t.place(gi, Rect{1, 0, 1, 1}, g.h);
  CHECK_ASSERTS(g.t.end_frame(g.h));
#endif
}

TEST(tui_placement_no_leak) {
  u64 before = heap_stats().live_bytes;
  {
    Img img = pattern(5, 7, 12);
    for (Caps caps : {kitty_caps(), sixel_caps(), Caps{}}) {
      Fixture f(6, 3, caps, "abcdef");
      u32 a = f.t.add_image(img.px(), f.h);
      u32 b = f.t.add_image(img.px(), f.h);
      u32 p = f.t.place(a, Rect{0, 0, 2, 2}, f.h);
      f.t.place(b, Rect{3, 1, 3, 2}, f.h);
      f.frame();
      f.t.set_placement_image(p, b);
      f.t.remove_image(a, f.h);
      f.frame();
      f.t.remove_placement(p);
      f.frame();
    }
  }
  CHECK(heap_stats().live_bytes == before);
}

// Found by fuzz_placement: with the cell size a terminal may claim, a
// placement more than 65535 pixels wide tripped an assert. It is not shown.
TEST(tui_placement_sixel_too_large) {
  Fixture f(20, 2, sixel_caps(0xffff, 3));
  Img a = pattern(3, 3, 1);
  u32 p = f.t.place(f.t.add_image(a.px(), f.h), Rect{0, 0, 2, 1}, f.h);
  CHECK(f.frame() == frame(""));
  f.t.move_placement(p, Rect{0, 0, 1, 1});
  std::string out = f.frame();
  CHECK(out.find("\x1bP") != std::string::npos);
}
