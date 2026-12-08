#include "tui_test.h"

#include <vector>

using namespace oat;
using namespace oat::tui;

static std::vector<std::pair<std::string, u8>> clusters(Str s) {
  std::vector<std::pair<std::string, u8>> out;
  for (u32 i = 0; i < s.size();) {
    Cluster c = next_cluster(s, &i);
    out.emplace_back(std::string(c.text), c.width);
  }
  return out;
}

static bool one_cluster(Str s, u8 width) {
  auto c = clusters(s);
  return c.size() == 1 && c[0].first == std::string(s) && c[0].second == width;
}

TEST(tui_width_codepoints) {
  CHECK(codepoint_width('a') == 1);
  CHECK(codepoint_width(' ') == 1);
  CHECK(codepoint_width('~') == 1);
  CHECK(codepoint_width(0x4e16) == 2);   // CJK
  CHECK(codepoint_width(0xd55c) == 2);   // Hangul syllable
  CHECK(codepoint_width(0xff21) == 2);   // fullwidth A
  CHECK(codepoint_width(0x1f600) == 2);  // emoji presentation
  CHECK(codepoint_width(0x2764) == 1);   // text presentation emoji
  CHECK(codepoint_width(0x00b1) == 1);   // East Asian Ambiguous
  CHECK(codepoint_width(0x0301) == 0);   // Mn
  CHECK(codepoint_width(0x20e3) == 0);   // Me
  CHECK(codepoint_width(0x0903) == 0);   // Mc
  CHECK(codepoint_width(0x200d) == 0);   // ZWJ
  CHECK(codepoint_width(0xfe0f) == 0);   // variation selector
  CHECK(codepoint_width(0xe0100) == 0);  // variation selector supplement
  CHECK(codepoint_width(0x00ad) == 0);   // Cf
  CHECK(codepoint_width(0x1160) == 0);   // Hangul medial vowel
  CHECK(codepoint_width(0x20000) == 2);  // plane 2
  CHECK(codepoint_width(0x3fffd) == 2);  // unassigned, plane 3
  CHECK(codepoint_width(0x0007) == 1);   // controls are drawn as a space
  CHECK(codepoint_width(0x0085) == 1);
  CHECK(codepoint_width(0x10ffff) == 1);
  CHECK(codepoint_width(0x110000) == 1);
}

TEST(tui_width_clusters) {
  CHECK(text_width("") == 0);
  CHECK(text_width("abc") == 3);
  CHECK(text_width("ab" SHI) == 4);
  CHECK(one_cluster("x", 1));
  CHECK(one_cluster(SHI, 2));
  CHECK(one_cluster(GRIN, 2));
  CHECK(one_cluster(HEART, 1));
  CHECK(one_cluster(HEART VS16, 2));
  CHECK(one_cluster("e" ACUTE, 1));
  CHECK(one_cluster("e" ACUTE ACUTE, 1));
  CHECK(one_cluster(FLAG_JP, 2));
  CHECK(one_cluster(MAN ZWJ WOMAN ZWJ GIRL, 2));
  CHECK(one_cluster(MAN ZWJ WOMAN ZWJ GIRL ZWJ BOY, 2));
  CHECK(one_cluster("\xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd", 2)); // thumbs up, medium skin tone
  CHECK(one_cluster("1" VS16 "\xe2\x83\xa3", 2));             // keycap one
  CHECK(text_width("1" VS16) == 2);

  // Three regional indicators: a pair, then a lone one.
  auto rs = clusters(FLAG_JP "\xf0\x9f\x87\xaf");
  CHECK(rs.size() == 2 && rs[0].first == FLAG_JP && rs[1].second == 2);

  // Controls become a single space and never take marks.
  auto cs = clusters("a\tb\x1b" ACUTE);
  CHECK(cs.size() == 5);
  CHECK(cs[1].first == " " && cs[1].second == 1);
  CHECK(cs[3].first == " " && cs[4].first == ACUTE && cs[4].second == 0);
  CHECK(text_width("a\tb") == 3);

  // A lone mark is a cluster of width 0; malformed bytes are one U+FFFD each.
  CHECK(one_cluster(ACUTE, 0));
  auto bad = clusters("\xff" "a\xe4\xb8");
  CHECK(bad.size() == 4 && bad[0].second == 1 && bad[1].first == "a");
  // ASCII before a mark: the fast path must not split them.
  auto mixed = clusters("ab" ACUTE "c");
  CHECK(mixed.size() == 3 && mixed[1].first == "b" ACUTE);
}

TEST(tui_width_cell_storage) {
  Allocator h = heap();
  Buffer b = Buffer::create(8, 1, h);
  b.put(0, 0, HEART VS16 "e" ACUTE MAN ZWJ WOMAN ZWJ GIRL ZWJ BOY FLAG_JP, Style{});
  CHECK(b.at(0, 0).str() == HEART VS16 && b.at(0, 0).width == 2 && b.at(1, 0).width == 0);
  CHECK(b.at(2, 0).str() == "e" ACUTE && b.at(2, 0).width == 1);
  CHECK(b.at(3, 0).str() == FFFD && b.at(3, 0).width == 1); // too long: U+FFFD and a blank
  CHECK(b.at(4, 0).str() == " " && b.at(4, 0).width == 1);
  CHECK(b.at(5, 0).str() == FLAG_JP && b.at(5, 0).width == 2);
  CHECK(b.at(7, 0).str() == " ");
  // 20 bytes still fit inline.
  b.put(0, 0, MAN ZWJ WOMAN ZWJ GIRL, Style{});
  CHECK(b.at(0, 0).len == 18);
  b.put(0, 0, "e" ACUTE ACUTE ACUTE ACUTE ACUTE ACUTE ACUTE ACUTE "\xe2\x83\xa3", Style{});
  CHECK(b.at(0, 0).len == 20 && b.at(0, 0).width == 1);
  b.destroy(h);
}

static std::vector<std::string> wrap(Str s, u16 w) {
  std::vector<std::string> lines;
  for (u32 i = 0; i < s.size();) lines.emplace_back(wrap_next_line(s, &i, w));
  return lines;
}

TEST(tui_width_wrap) {
  using V = std::vector<std::string>;
  CHECK(wrap("", 5).empty());
  CHECK((wrap("hello world", 5) == V{"hello", "world"}));
  CHECK((wrap("ab cd ef", 5) == V{"ab cd", "ef"}));
  CHECK((wrap("abc defgh", 5) == V{"abc", "defgh"}));
  CHECK((wrap("abcdefgh", 3) == V{"abc", "def", "gh"}));
  CHECK((wrap("a  \nb", 1) == V{"a", "b"}));
  CHECK((wrap("one  two", 4) == V{"one", "two"})); // the width runs out at the second space
  CHECK((wrap("hello \nworld", 5) == V{"hello", "world"}));
  CHECK((wrap("a\n\nb", 5) == V{"a", "", "b"}));
  CHECK((wrap("  ab", 5) == V{"  ab"}));
  CHECK((wrap(SHI SHI SHI, 5) == V{SHI SHI, SHI}));
  CHECK((wrap(SHI "x", 1) == V{SHI, "x"}));
  CHECK((wrap("ab", 0) == V{"a", "b"}));
  CHECK((wrap("e" ACUTE "e" ACUTE "e" ACUTE, 2) == V{"e" ACUTE "e" ACUTE, "e" ACUTE}));
}

// Found by fuzz_text: malformed bytes were stored as they came, so a lone
// continuation byte or a raw C1 control (0x9b is CSI) reached the terminal.
TEST(tui_width_cell_malformed) {
  Allocator h = heap();
  Buffer b = Buffer::create(5, 1, h);
  b.put(0, 0, "\x96" "a\x9b" "\xc3", Style{});
  CHECK(b.at(0, 0).str() == FFFD && b.at(1, 0).str() == "a");
  CHECK(b.at(2, 0).str() == FFFD && b.at(3, 0).str() == FFFD && b.at(4, 0).str() == " ");
  u32 i = 0;
  b.set(4, 0, next_cluster("\xe4\xb8", &i), Style{});
  CHECK(b.at(4, 0).str() == FFFD && b.at(4, 0).width == 1);
  b.destroy(h);
}

// Found in review: put never passes a control character on, but set took a
// hand-made cluster as it came, ESC and all.
TEST(tui_width_cell_control) {
  Allocator h = heap();
  Buffer b = Buffer::create(6, 1, h);
  Str controls[] = {"\x1b", "\x07", "\x7f", "\xc2\x9b", "a\x1b[31m"};
  for (u16 x = 0; x < 5; ++x) {
    b.set(x, 0, Cluster{controls[x], 1}, Style{});
    CHECK(b.at(x, 0).str() == FFFD && b.at(x, 0).width == 1);
  }
  b.set(4, 0, Cluster{Str("\x1b]0;x\x07"), 2}, Style{}); // a wide one: U+FFFD and a blank
  CHECK(b.at(4, 0).str() == FFFD && b.at(5, 0).str() == " ");
  b.set(0, 0, Cluster{Str("\xc2\xa0"), 1}, Style{}); // U+00A0 is the first that is not a control
  CHECK(b.at(0, 0).str() == "\xc2\xa0");
  b.set(0, 0, Cluster{Str(), 1}, Style{}); // no text: nothing is written
  CHECK(b.at(0, 0).str() == "\xc2\xa0");
  b.destroy(h);
}
