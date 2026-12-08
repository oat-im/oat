#include "tui_test.h"

using namespace oat;
using namespace oat::tui;
using tui_test::Capture;
using tui_test::row;

namespace {

struct Fixture {
  Allocator h = heap();
  Capture cap;
  Terminal t;

  explicit Fixture(u16 w = 4, u16 rows = 2, Caps caps = Caps{}) {
    t = Terminal::create(w, rows, caps, Capture::sink, &cap, h);
    frame(); // the first, full, frame
  }
  ~Fixture() { t.destroy(h); }

  Buffer& begin() { return t.begin_frame(); }
  const std::string& end() {
    t.end_frame(h);
    return cap.bytes;
  }
  const std::string& frame() {
    t.begin_frame();
    return end();
  }
};

} // namespace

TEST(tui_render_first_frame_is_full) {
  Allocator h = heap();
  Capture cap;
  Terminal t = Terminal::create(4, 2, Caps{}, Capture::sink, &cap, h);
  t.begin_frame().put(1, 1, "ab", Style{});
  t.end_frame(h);
  CHECK(cap.bytes == SYNC_ON CSI "1;1H    " CSI "2;1H ab " SYNC_OFF);
  CHECK(cap.calls == 1);
  t.destroy(h);
}

TEST(tui_render_unchanged_frame) {
  Fixture f;
  f.begin().put(0, 0, "hi", Style{});
  f.end();
  f.begin().put(0, 0, "hi", Style{});
  CHECK(f.end() == SYNC_ON SYNC_OFF);
  CHECK(f.frame() == SYNC_ON CSI "1;1H  " SYNC_OFF);
  CHECK(f.frame() == SYNC_ON SYNC_OFF);
  CHECK(f.cap.calls == 5);
}

TEST(tui_render_single_cell_and_runs) {
  Fixture f;
  f.begin().put(2, 1, "x", Style{});
  CHECK(f.end() == SYNC_ON CSI "2;3Hx" SYNC_OFF);

  Buffer& b = f.begin();
  b.put(2, 1, "x", Style{});
  b.put(0, 0, "abc", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Habc" SYNC_OFF);

  // Two separate runs on one row: a move each.
  Buffer& c = f.begin();
  c.put(2, 1, "x", Style{});
  c.put(0, 0, "xbcy", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Hx" CSI "1;4Hy" SYNC_OFF);

  // A change in the last column and at the start of the next row: the
  // cursor after the last column is not trusted.
  Buffer& d = f.begin();
  d.put(0, 0, "xbcq", Style{});
  d.put(0, 1, "r x", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;4Hq" CSI "2;1Hr" SYNC_OFF);
}

TEST(tui_render_styles) {
  Fixture f;
  Style red_bold{Color::indexed(1), Color{}, attr::Bold};
  f.begin().put(1, 0, "ab", red_bold);
  CHECK(f.end() == SYNC_ON CSI "1;2H" CSI "1;31mab" CSI "0m" SYNC_OFF);

  // Within one frame: add an attribute, then drop one (a reset), then plain.
  Buffer& b = f.begin();
  b.put(0, 0, "a", red_bold);
  b.put(1, 0, "b", Style{Color::indexed(1), Color{}, attr::Bold | attr::Underline});
  b.put(2, 0, "c", Style{Color::indexed(10), Color::indexed(200), 0});
  b.put(3, 0, "d", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1H" CSI "1;31ma" CSI "4mb" CSI "0;92;48;5;200mc" CSI "0md" SYNC_OFF);

  // The frame ends in the default style: no reset.
  Buffer& c = f.begin();
  c.put(0, 0, "a", red_bold);
  c.put(1, 0, "b", Style{Color::indexed(1), Color{}, attr::Bold | attr::Underline});
  c.put(2, 0, "c", Style{Color::indexed(10), Color::indexed(200), 0});
  c.put(3, 0, "e", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;4He" SYNC_OFF);

  // Every attribute, and colour changes without attribute changes.
  Fixture g;
  Buffer& d = g.begin();
  d.put(0, 0, "x", Style{Color{}, Color{}, 63});
  d.put(0, 1, "y", Style{Color::indexed(3), Color::indexed(4), 0});
  d.put(1, 1, "z", Style{Color::indexed(3), Color::indexed(12), 0});
  CHECK(g.end() == SYNC_ON CSI "1;1H" CSI "1;2;3;4;7;9mx" CSI "2;1H" CSI "0;33;44my" CSI "104mz" CSI "0m" SYNC_OFF);
}

TEST(tui_render_colors) {
  CHECK(rgb_to_256(0, 0, 0) == 16);
  CHECK(rgb_to_256(255, 255, 255) == 231);
  CHECK(rgb_to_256(255, 0, 0) == 196);
  CHECK(rgb_to_256(95, 135, 175) == 67);
  CHECK(rgb_to_256(100, 140, 170) == 67);
  CHECK(rgb_to_256(128, 128, 128) == 244);
  CHECK(rgb_to_256(8, 8, 8) == 232);
  CHECK(rgb_to_256(238, 238, 238) == 255);
  CHECK(rgb_to_256(30, 30, 30) == 234);
  CHECK(rgb_to_256(130, 128, 126) == 244);

  Style s{Color::rgb(255, 0, 0), Color::rgb(128, 128, 128), 0};
  Fixture f(1, 1);
  f.begin().put(0, 0, "x", s);
  CHECK(f.end() == SYNC_ON CSI "1;1H" CSI "38;5;196;48;5;244mx" CSI "0m" SYNC_OFF);

  Caps tc;
  tc.depth = ColorDepth::TrueColor;
  Fixture g(1, 1, tc);
  g.begin().put(0, 0, "x", s);
  CHECK(g.end() == SYNC_ON CSI "1;1H" CSI "38;2;255;0;0;48;2;128;128;128mx" CSI "0m" SYNC_OFF);
}

TEST(tui_render_wide_overwrite) {
  Fixture f;
  f.begin().put(0, 0, SHI, Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1H" SHI SYNC_OFF);

  // Over the right half: the left half becomes a space.
  Buffer& b = f.begin();
  b.put(0, 0, SHI, Style{});
  b.put(1, 0, "x", Style{});
  CHECK(row(b, 0) == " x  ");
  CHECK(f.end() == SYNC_ON CSI "1;1H x" SYNC_OFF);

  f.begin().put(0, 0, SHI, Style{});
  f.end();
  // Over the left half: the right half becomes a space.
  Buffer& c = f.begin();
  c.put(0, 0, SHI, Style{});
  c.put(0, 0, "y", Style{});
  CHECK(row(c, 0) == "y   ");
  CHECK(f.end() == SYNC_ON CSI "1;1Hy " SYNC_OFF);

  // A wide glyph over the right half of another and the left half of a third.
  Buffer& d = f.begin();
  d.put(0, 0, SHI SHI, Style{});
  d.set(1, 0, Cluster{SHI, 2}, Style{});
  CHECK(row(d, 0) == " " SHI " ");
  CHECK(d.at(1, 0).width == 2 && d.at(2, 0).width == 0 && d.at(3, 0).width == 1);
  f.end();
}

TEST(tui_render_wide_last_column) {
  Fixture f;
  Buffer& b = f.begin();
  b.put(3, 0, SHI, Style{});
  b.put(2, 1, SHI "x", Style{});
  CHECK(row(b, 0) == "    " && b.at(3, 0).width == 1);
  CHECK(row(b, 1) == "  " SHI);
  CHECK(f.end() == SYNC_ON CSI "2;3H" SHI SYNC_OFF);

  // Cut by a clip edge, on either side.
  Buffer& c = f.begin();
  c.put(0, 0, "a" SHI "b", Style{}, Rect{2, 0, 2, 1});
  CHECK(row(c, 0) == "  " " b");
  c.put(0, 1, "ab" SHI, Style{}, Rect{0, 1, 3, 1});
  CHECK(row(c, 1) == "ab  ");
  f.end();
}

TEST(tui_render_cluster_forces_move) {
  Fixture f;
  f.begin().put(0, 0, "e" ACUTE "b", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1He" ACUTE CSI "1;2Hb" SYNC_OFF);
  f.begin().put(0, 1, SHI "b", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1H  " CSI "2;1H" SHI CSI "2;3Hb" SYNC_OFF);
}

TEST(tui_render_resize_and_full_redraw) {
  Fixture f;
  f.t.resize(2, 1, f.h);
  f.begin().put(0, 0, "ab", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Hab" SYNC_OFF);
  CHECK(f.t.front.w == 2 && f.t.back.w == 2 && f.t.flags.len == 2);
  f.t.invalidate();
  f.begin().put(0, 0, "ab", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Hab" SYNC_OFF);
  CHECK(f.frame() == SYNC_ON CSI "1;1H  " SYNC_OFF);

  Caps kitty;
  kitty.graphics = Graphics::Kitty;
  Allocator h = heap();
  Capture cap;
  Terminal t = Terminal::create(2, 1, kitty, Capture::sink, &cap, h);
  t.begin_frame();
  t.end_frame(h);
  CHECK(cap.bytes == SYNC_ON "\x1b_Ga=d,d=A,q=2\x1b\\" CSI "1;1H  " SYNC_OFF);
  t.begin_frame();
  t.end_frame(h);
  CHECK(cap.bytes == SYNC_ON SYNC_OFF);
  t.resize(1, 1, h);
  t.begin_frame();
  t.end_frame(h);
  CHECK(cap.bytes == SYNC_ON "\x1b_Ga=d,d=A,q=2\x1b\\" CSI "1;1H " SYNC_OFF);
  t.destroy(h);

  // Zero-sized terminals draw nothing and do not crash.
  Fixture z(0, 0);
  CHECK(z.frame() == SYNC_ON SYNC_OFF);
}

TEST(tui_render_cursor) {
  Fixture f;
  f.t.show_cursor(1, 0);
  CHECK(f.frame() == SYNC_ON CSI "1;2H" CSI "?25h" SYNC_OFF);
  CHECK(f.frame() == SYNC_ON SYNC_OFF);
  f.begin().put(3, 1, "x", Style{});
  CHECK(f.end() == SYNC_ON CSI "2;4Hx" CSI "1;2H" SYNC_OFF);
  f.t.show_cursor(2, 1);
  f.begin().put(3, 1, "x", Style{});
  CHECK(f.end() == SYNC_ON CSI "2;3H" SYNC_OFF);
  // The cursor already sits after the cell just drawn: no move.
  f.t.show_cursor(1, 0);
  Buffer& b = f.begin();
  b.put(0, 0, "a", Style{});
  b.put(3, 1, "x", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Ha" SYNC_OFF);
  f.t.hide_cursor();
  CHECK(f.frame() == SYNC_ON CSI "1;1H " CSI "2;4H " CSI "?25l" SYNC_OFF);
  CHECK(f.frame() == SYNC_ON SYNC_OFF);
}

TEST(tui_render_session) {
  Capture cap;
  enter(Capture::sink, &cap, false);
  CHECK(cap.bytes == CSI "?1049h" CSI "?25l" CSI "?2004h");
  enter(Capture::sink, &cap, true);
  CHECK(cap.bytes == CSI "?1049h" CSI "?25l" CSI "?2004h" CSI "?1000h" CSI "?1002h" CSI "?1006h");
  leave(Capture::sink, &cap, false);
  CHECK(cap.bytes == CSI "?2004l" CSI "0m" CSI "?25h" CSI "?1049l");
  leave(Capture::sink, &cap, true);
  CHECK(cap.bytes == CSI "?1006l" CSI "?1002l" CSI "?1000l" CSI "?2004l" CSI "0m" CSI "?25h" CSI "?1049l");
  CHECK(cap.calls == 4);
}

TEST(tui_render_flags) {
  Fixture f;
  f.begin().put(0, 0, "ab", Style{});
  f.end();

  // Force re-emits an unchanged cell.
  f.begin().put(0, 0, "ab", Style{});
  f.t.mark(Rect{1, 0, 1, 1}, cell_flag::Force);
  CHECK(f.end() == SYNC_ON CSI "1;2Hb" SYNC_OFF);
  for (u8 v : f.t.flags) CHECK(v == 0);

  // Skip leaves a changed cell out, and it is redrawn once it is no longer skipped.
  Buffer& b = f.begin();
  b.put(0, 0, "xy", Style{});
  f.t.mark(Rect{0, 0, 1, 1}, cell_flag::Skip);
  CHECK(f.end() == SYNC_ON CSI "1;2Hy" SYNC_OFF);
  for (u8 v : f.t.flags) CHECK(v == 0);
  f.begin().put(0, 0, "xy", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Hx" SYNC_OFF);

  // Skip wins over Force and over a full redraw; marks are clipped.
  f.t.invalidate();
  f.begin().put(0, 0, "xy", Style{});
  f.t.mark(Rect{0, 0, 9, 1}, cell_flag::Skip | cell_flag::Force);
  CHECK(f.end() == SYNC_ON CSI "2;1H    " SYNC_OFF);

  // A forced continuation re-emits its wide glyph.
  f.begin().put(0, 0, SHI, Style{});
  f.end();
  f.begin().put(0, 0, SHI, Style{});
  f.t.mark(Rect{1, 0, 1, 1}, cell_flag::Force);
  CHECK(f.end() == SYNC_ON CSI "1;1H" SHI SYNC_OFF);
  CHECK(f.cap.calls == 8);
}

TEST(tui_render_long_cluster) {
  Fixture f;
  Buffer& b = f.begin();
  b.put(0, 0, MAN ZWJ WOMAN ZWJ GIRL ZWJ BOY "x", Style{});
  CHECK(b.at(0, 0).str() == FFFD && b.at(0, 0).width == 1 && b.at(1, 0).str() == " ");
  CHECK(row(b, 0) == FFFD " x ");
  CHECK(f.end() == SYNC_ON CSI "1;1H" FFFD CSI "1;3Hx" SYNC_OFF);

  // Found by fuzz_render: the blank column after the U+FFFD kept the character
  // it showed before.
  Buffer& b2 = f.begin();
  b2.put(0, 0, "ab", Style{});
  f.end();
  Buffer& b3 = f.begin();
  b3.put(0, 0, MAN ZWJ WOMAN ZWJ GIRL ZWJ BOY, Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1H" FFFD " " SYNC_OFF);
}

// Found by fuzz_render: attribute bits with no SGR code made an empty SGR,
// which resets the colours too.
TEST(tui_render_unknown_attrs) {
  Fixture f;
  Buffer& b = f.begin();
  b.put(0, 0, "a", Style{Color{}, Color::indexed(32), 0});
  b.put(1, 0, "b", Style{Color{}, Color::indexed(32), 128});
  CHECK(f.end() == SYNC_ON CSI "1;1H" CSI "48;5;32mab" CSI "0m" SYNC_OFF);
}

// Found by fuzz_render: an emoji modifier right after a letter was sent
// without a cursor move, so the terminal joined the two into one cluster.
TEST(tui_render_modifier_after_letter) {
  Fixture f;
  Buffer& b = f.begin();
  b.put(0, 0, "a", Style{});
  b.put(1, 0, "\xf0\x9f\x8f\xbb", Style{});
  CHECK(f.end() == SYNC_ON CSI "1;1Ha" CSI "1;2H\xf0\x9f\x8f\xbb" SYNC_OFF);
}
