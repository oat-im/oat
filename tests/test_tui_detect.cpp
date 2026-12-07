#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <string>
#include <vector>

using namespace oat;
using namespace oat::tui;

static const std::string QUERY = "\x1b_Gi=31,s=1,v=1,a=q,t=d,f=24;AAAA\x1b\\\x1b[16t\x1b[c";

static const std::string KITTY_OK = "\x1b_Gi=31;OK\x1b\\";
static const std::string KITTY_ERR = "\x1b_Gi=31;EINVAL:unsupported\x1b\\";
static const std::string WT_DA1 = "\x1b[?61;4;6;7;14;21;22;23;24;28;32;42c";
static const std::string WT_DA1_52 = "\x1b[?61;4;6;7;14;21;22;23;24;28;32;42;52c";
static const std::string WT_CELL = "\x1b[6;20;10t";
static const std::string XTERMJS_DA1 = "\x1b[?62;4;9;22c";
static const std::string PLAIN_DA1 = "\x1b[?62;22c";

struct Written {
  std::vector<std::string> calls;
};

static void record(void* ctx, Span<const u8> bytes) {
  static_cast<Written*>(ctx)->calls.emplace_back(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

struct Session {
  Written written;
  Input input;
  Detect detect;
  std::vector<Msg> passed; // what on_msg left to the caller

  explicit Session(DetectHints h = {}, u64 now = 0) { detect = Detect::begin(h, now, record, &written); }

  void reply(const std::string& bytes, u64 now) {
    input.feed(Span<const u8>(reinterpret_cast<const u8*>(bytes.data()), bytes.size()), now);
    Msg m;
    while (input.next(m))
      if (!detect.on_msg(m, now)) passed.push_back(m);
  }
};

static DetectHints hints(Str term, Str colorterm = "", u16 cell_w = 0, u16 cell_h = 0) {
  DetectHints h;
  h.term = term;
  h.colorterm = colorterm;
  h.cell_w = cell_w;
  h.cell_h = cell_h;
  return h;
}

TEST(tui_detect_writes_queries_once) {
  Session s(hints("xterm-256color"));
  CHECK(s.written.calls.size() == 1);
  CHECK(s.written.calls[0] == QUERY);
  CHECK(!s.detect.done);
  CHECK(!s.detect.poll(0));
}

TEST(tui_detect_kitty) {
  Session s(hints("xterm-kitty"));
  s.reply(KITTY_OK + "\x1b[6;36;18t" + PLAIN_DA1, 1000);
  CHECK(s.detect.done && s.passed.empty());
  CHECK(s.detect.caps.graphics == Graphics::Kitty);
  CHECK(s.detect.caps.kitty && !s.detect.caps.sixel);
  CHECK(s.detect.caps.cell_w == 18 && s.detect.caps.cell_h == 36);
  CHECK(s.detect.caps.depth == ColorDepth::TrueColor);
}

TEST(tui_detect_kitty_error_is_not_kitty) {
  Session s(hints("xterm"));
  s.reply(KITTY_ERR + PLAIN_DA1, 0);
  CHECK(s.detect.done && !s.detect.caps.kitty);
  CHECK(s.detect.caps.graphics == Graphics::None);
  CHECK(s.detect.caps.depth == ColorDepth::Indexed256);
}

TEST(tui_detect_sixel_windows_terminal) {
  for (const std::string& da : {WT_DA1, WT_DA1_52}) {
    Session s(hints("xterm-256color"));
    s.reply(WT_CELL + da, 0);
    CHECK(s.detect.done);
    CHECK(s.detect.caps.graphics == Graphics::Sixel);
    CHECK(s.detect.caps.sixel && !s.detect.caps.kitty);
    CHECK(s.detect.caps.cell_w == 10 && s.detect.caps.cell_h == 20);
    CHECK(s.detect.caps.depth == ColorDepth::TrueColor);
  }
}

TEST(tui_detect_sixel_needs_cell_size) {
  Session unsized(hints("xterm-256color"));
  unsized.reply(XTERMJS_DA1, 0);
  CHECK(unsized.detect.done && unsized.detect.caps.sixel);
  CHECK(unsized.detect.caps.graphics == Graphics::None);
  CHECK(unsized.detect.caps.cell_w == 0 && unsized.detect.caps.cell_h == 0);

  Session hinted(hints("xterm-256color", "", 9, 17));
  hinted.reply(XTERMJS_DA1, 0);
  CHECK(hinted.detect.caps.graphics == Graphics::Sixel);
  CHECK(hinted.detect.caps.cell_w == 9 && hinted.detect.caps.cell_h == 17);

  // A reported size wins over the hint.
  Session both(hints("xterm-256color", "", 9, 17));
  both.reply("\x1b[6;16;8t" + XTERMJS_DA1, 0);
  CHECK(both.detect.caps.cell_w == 8 && both.detect.caps.cell_h == 16);
}

TEST(tui_detect_both_kitty_wins) {
  // xterm.js with the image addon and size reports on.
  Session s(hints("xterm-256color"));
  s.reply(KITTY_OK + "\x1b[6;17;9t" + XTERMJS_DA1, 0);
  CHECK(s.detect.caps.kitty && s.detect.caps.sixel);
  CHECK(s.detect.caps.graphics == Graphics::Kitty);
  s.detect.caps.graphics = Graphics::Sixel; // the caller prefers Sixel there
  CHECK(s.detect.caps.graphics == Graphics::Sixel);
}

TEST(tui_detect_neither) {
  Session s(hints("xterm-256color"));
  s.reply(PLAIN_DA1, 0);
  CHECK(s.detect.done);
  CHECK(s.detect.caps.graphics == Graphics::None && !s.detect.caps.sixel && !s.detect.caps.kitty);
  CHECK(s.detect.caps.depth == ColorDepth::Indexed256);

  Session t(hints("xterm-256color", "truecolor"));
  t.reply(PLAIN_DA1, 0);
  CHECK(t.detect.caps.depth == ColorDepth::TrueColor);
  Session u(hints("xterm-256color", "24bit"));
  u.reply(PLAIN_DA1, 0);
  CHECK(u.detect.caps.depth == ColorDepth::TrueColor);
  Session v(hints("xterm-256color", "yes"));
  v.reply(PLAIN_DA1, 0);
  CHECK(v.detect.caps.depth == ColorDepth::Indexed256);
}

TEST(tui_detect_silence_times_out) {
  const u64 start = 5000;
  Session s(hints("vt100", "truecolor", 8, 16), start);
  s.detect.timeout_ns = 200;
  CHECK(!s.detect.poll(start + 199));
  CHECK(s.detect.poll(start + 200));
  CHECK(s.detect.caps.graphics == Graphics::None);
  CHECK(s.detect.caps.depth == ColorDepth::TrueColor);

  Session d(hints("vt100"), start);
  CHECK(!d.detect.poll(start + 999999999));
  CHECK(d.detect.poll(start + 1000000000));
  CHECK(d.detect.caps.graphics == Graphics::None && d.detect.caps.depth == ColorDepth::Indexed256);
}

TEST(tui_detect_late_replies_are_swallowed) {
  Session s(hints("xterm-256color"));
  s.detect.timeout_ns = 100;
  CHECK(s.detect.poll(100));
  Caps before = s.detect.caps;
  s.reply("x" + KITTY_OK + WT_CELL + WT_DA1 + "y", 150);
  CHECK(s.passed.size() == 2);
  CHECK(s.detect.caps.graphics == before.graphics && !s.detect.caps.kitty && !s.detect.caps.sixel);
  CHECK(s.detect.caps.cell_w == 0);

  // A reply that arrives after the timeout but before the caller polled.
  Session t(hints("xterm-256color"));
  t.detect.timeout_ns = 100;
  t.reply(KITTY_OK + WT_DA1, 100);
  CHECK(t.detect.done && t.detect.caps.graphics == Graphics::None);
}

TEST(tui_detect_keys_interleaved) {
  Session s(hints("xterm-256color"));
  // Keystrokes typed while the replies come back, cut across reads.
  std::string all = "ab" + KITTY_OK + "\x1b[A" + WT_CELL + "\r" + WT_DA1 + "z";
  for (size_t i = 0; i < all.size(); i += 4) s.reply(all.substr(i, 4), 0);
  CHECK(s.detect.done);
  CHECK(s.detect.caps.graphics == Graphics::Kitty && s.detect.caps.sixel);
  CHECK(s.passed.size() == 5);
  if (s.passed.size() == 5) {
    CHECK(s.passed[0].key.key == Key::Char && s.passed[0].key.codepoint == 'a');
    CHECK(s.passed[1].key.key == Key::Char && s.passed[1].key.codepoint == 'b');
    CHECK(s.passed[2].key.key == Key::Up);
    CHECK(s.passed[3].key.key == Key::Enter);
    CHECK(s.passed[4].key.key == Key::Char && s.passed[4].key.codepoint == 'z');
  }
}

TEST(tui_detect_multiplexers_skip_queries) {
  for (Str term : {Str("tmux-256color"), Str("screen"), Str("screen.xterm-256color"), Str("tmux")}) {
    Session s(hints(term, "truecolor"));
    CHECK(s.written.calls.empty());
    CHECK(s.detect.done && s.detect.poll(0));
    CHECK(s.detect.caps.graphics == Graphics::None);
    CHECK(s.detect.caps.depth == ColorDepth::TrueColor);
  }
  Session s(hints("screen-256color"));
  CHECK(s.written.calls.empty() && s.detect.caps.depth == ColorDepth::Indexed256);
}

TEST(tui_detect_hint_strings_not_kept) {
  std::string term = "xterm-256color";
  std::string colorterm = "truecolor";
  Written w;
  Detect d = Detect::begin(hints(term, colorterm), 0, record, &w);
  term.assign(100, 'x');
  colorterm.assign(100, 'x');
  Msg m;
  m.kind = MsgKind::Reply;
  m.reply = ReplyMsg{ReplyKind::DeviceAttributes, false, false, 0, 0, 0};
  CHECK(d.on_msg(m, 0));
  CHECK(d.caps.depth == ColorDepth::TrueColor);
  CHECK(!d.on_msg(Msg::make_tick(1), 1));
}

// Found by fuzz_placement: a terminal could claim a 65535-pixel cell, which
// Sixel placements are drawn at. Sizes above 256 are ignored, as are hints
// with a zero side.
TEST(tui_detect_absurd_cell_size) {
  Session s(hints("xterm-256color"));
  s.reply("\x1b[6;65535;65535t" + XTERMJS_DA1, 0);
  CHECK(s.detect.done && s.detect.caps.cell_w == 0 && s.detect.caps.graphics == Graphics::None);

  Session t(hints("xterm-256color", "", 300, 20));
  t.reply("\x1b[6;20;300t" + XTERMJS_DA1, 0);
  CHECK(t.detect.done && t.detect.caps.cell_w == 0 && t.detect.caps.graphics == Graphics::None);

  Session u(hints("xterm-256color", "", 10, 20));
  u.reply("\x1b[6;256;256t" + XTERMJS_DA1, 0);
  CHECK(u.detect.caps.cell_w == 256 && u.detect.caps.graphics == Graphics::Sixel);
}
