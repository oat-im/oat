#include "test.h"

#include <oat/oat.h>
#include <oat/tui.h>

#include <cstdio>
#include <string>
#include <vector>

using namespace oat;
using namespace oat::tui;

// Messages are written out as text so a whole run compares as one string.
// The chunks of a paste are joined, since how a paste is cut depends on the feeds.

static std::string mods_str(u8 m) {
  std::string s;
  if (m & mod::Ctrl) s += "C-";
  if (m & mod::Alt) s += "A-";
  if (m & mod::Shift) s += "S-";
  return s;
}

static const char* const key_names[] = {"Char", "Enter", "Tab", "Backspace", "Esc", "Up", "Down",
                                        "Left", "Right", "Home", "End", "PageUp", "PageDown", "Insert",
                                        "Delete", "F1", "F2", "F3", "F4", "F5", "F6",
                                        "F7", "F8", "F9", "F10", "F11", "F12"};

static std::string K(Key k, u8 m = 0) { return mods_str(m) + key_names[static_cast<u32>(k)] + " "; }

static std::string C(u32 cp, u8 m = 0) {
  char buf[16];
  if (cp > 0x20 && cp < 0x7f) std::snprintf(buf, sizeof buf, "'%c'", static_cast<char>(cp));
  else std::snprintf(buf, sizeof buf, "U+%04X", cp);
  return mods_str(m) + buf + " ";
}

static const char* const mouse_kinds[] = {"press", "release", "motion", "wheelup", "wheeldown"};
static const char* const mouse_buttons[] = {"left", "middle", "right", "none"};

static std::string M(MouseKind k, MouseButton b, u8 m, u32 x, u32 y) {
  char buf[96];
  std::snprintf(buf, sizeof buf, "M(%s,%s,%s%u,%u) ", mouse_kinds[static_cast<u32>(k)],
                mouse_buttons[static_cast<u32>(b)], mods_str(m).c_str(), x, y);
  return buf;
}

static std::string escape(const std::string& s) {
  std::string out;
  for (unsigned char c : s) {
    if (c >= 0x20 && c < 0x7f && c != '\\') {
      out += static_cast<char>(c);
    } else {
      char buf[8];
      std::snprintf(buf, sizeof buf, "\\x%02x", c);
      out += buf;
    }
  }
  return out;
}

static std::string P(const std::string& content, bool truncated = false) {
  return "P(" + escape(content) + ")" + (truncated ? "!" : "") + " ";
}

static std::string DA(bool sixel) { return sixel ? "DA(sixel) " : "DA() "; }

static std::string CELL(u32 h, u32 w) { return "CELL(" + std::to_string(h) + "x" + std::to_string(w) + ") "; }

static std::string KITTY(u32 id, bool ok) { return "KITTY(" + std::to_string(id) + (ok ? ",ok) " : ",err) "); }

struct Transcript {
  std::string out;
  std::string paste;
  bool in_paste = false;

  void take(const Msg& m) {
    switch (m.kind) {
    case MsgKind::Key:
      out += m.key.key == Key::Char ? C(m.key.codepoint, m.key.mods) : K(m.key.key, m.key.mods);
      if (m.key.key != Key::Char) CHECK(m.key.codepoint == 0);
      break;
    case MsgKind::Mouse:
      out += M(m.mouse.kind, m.mouse.button, m.mouse.mods, m.mouse.x, m.mouse.y);
      break;
    case MsgKind::Paste:
      CHECK(m.paste.len > 0 || m.paste.last);
      CHECK(!m.paste.truncated || m.paste.last);
      paste.append(m.paste.str());
      in_paste = !m.paste.last;
      if (m.paste.last) {
        out += P(paste, m.paste.truncated);
        paste.clear();
      }
      break;
    case MsgKind::Reply:
      if (m.reply.kind == ReplyKind::DeviceAttributes) out += DA(m.reply.sixel);
      if (m.reply.kind == ReplyKind::CellSize) out += CELL(m.reply.cell_h, m.reply.cell_w);
      if (m.reply.kind == ReplyKind::Kitty) out += KITTY(m.reply.image_id, m.reply.ok);
      break;
    default: CHECK(false);
    }
  }
};

// Feeds `bytes` cut at `cuts` (ascending), each piece from its own heap copy
// that is freed after the messages of that feed are read, then flushes.
static std::string parse_cuts(const std::string& bytes, const std::vector<size_t>& cuts, Input proto = {}) {
  Input in = proto;
  Transcript t;
  size_t at = 0;
  std::vector<Msg> msgs;
  for (size_t i = 0; i <= cuts.size(); ++i) {
    size_t end = i < cuts.size() ? cuts[i] : bytes.size();
    std::vector<u8> piece(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(end));
    in.feed(Span<const u8>(piece.data(), piece.size()), 0);
    Msg m;
    msgs.clear();
    while (in.next(m)) msgs.push_back(m);
    for (const Msg& x : msgs) t.take(x);
    at = end;
  }
  in.flush(1000ull * 1000 * 1000 * 1000);
  Msg m;
  while (in.next(m)) t.take(m);
  CHECK(!in.has_pending());
  if (t.in_paste) t.out += "P(" + escape(t.paste) + "... ";
  return t.out;
}

static std::string parse(const std::string& bytes, Input proto = {}) { return parse_cuts(bytes, {}, proto); }

// Whole, cut once at every offset, and one byte at a time: all the same.
static void check_splits(const std::string& bytes, const std::string& expect, Input proto = {}) {
  std::string whole = parse(bytes, proto);
  CHECK(whole == expect);
  if (whole != expect)
    std::printf("  input  %s\n  expect %s\n  got    %s\n", escape(bytes).c_str(), expect.c_str(), whole.c_str());
  for (size_t cut = 1; cut < bytes.size(); ++cut) {
    std::string got = parse_cuts(bytes, {cut}, proto);
    CHECK(got == expect);
    if (got != expect)
      std::printf("  input  %s cut at %zu\n  expect %s\n  got    %s\n", escape(bytes).c_str(), cut, expect.c_str(),
                  got.c_str());
  }
  std::vector<size_t> every;
  for (size_t i = 1; i < bytes.size(); ++i) every.push_back(i);
  CHECK(parse_cuts(bytes, every, proto) == expect);
}

static const std::string ESC = "\x1b";
static const std::string CSI = "\x1b[";

struct Case {
  std::string bytes;
  std::string expect;
};

static std::vector<Case> corpus() {
  std::vector<Case> v = {
    {"a", C('a')},
    {"Az ~", C('A') + C('z') + C(' ') + C('~')},
    {"\r\t\x7f\x08", K(Key::Enter) + K(Key::Tab) + K(Key::Backspace) + K(Key::Backspace)},
    {std::string(1, '\0'), C(' ', mod::Ctrl)},
    {"\x01\x03\x0a\x1a", C('a', mod::Ctrl) + C('c', mod::Ctrl) + C('j', mod::Ctrl) + C('z', mod::Ctrl)},
    {"\x1c\x1d\x1e\x1f", C('\\', mod::Ctrl) + C(']', mod::Ctrl) + C('^', mod::Ctrl) + C('_', mod::Ctrl)},
    {"\xc3\xa9\xe2\x82\xac\xf0\x9f\x98\x80", C(0xe9) + C(0x20ac) + C(0x1f600)},
    {ESC + "a" + ESC + "\r" + ESC + "\x7f" + ESC + "\x01" + ESC + "\xc3\xa9",
     C('a', mod::Alt) + K(Key::Enter, mod::Alt) + K(Key::Backspace, mod::Alt) + C('a', mod::Ctrl | mod::Alt) +
       C(0xe9, mod::Alt)},
    {ESC + std::string(1, '\0'), C(' ', mod::Ctrl | mod::Alt)},
    {ESC, K(Key::Esc)},
    {ESC + ESC, K(Key::Esc) + K(Key::Esc)},
    {ESC + ESC + "[A", K(Key::Esc) + K(Key::Up)},
    {CSI + "A" + CSI + "B" + CSI + "C" + CSI + "D", K(Key::Up) + K(Key::Down) + K(Key::Right) + K(Key::Left)},
    {CSI + "H" + CSI + "F" + CSI + "Z", K(Key::Home) + K(Key::End) + K(Key::Tab, mod::Shift)},
    {CSI + "1~" + CSI + "7~" + CSI + "2~" + CSI + "3~" + CSI + "4~" + CSI + "8~" + CSI + "5~" + CSI + "6~",
     K(Key::Home) + K(Key::Home) + K(Key::Insert) + K(Key::Delete) + K(Key::End) + K(Key::End) + K(Key::PageUp) +
       K(Key::PageDown)},
    {CSI + "11~" + CSI + "12~" + CSI + "13~" + CSI + "14~" + CSI + "15~" + CSI + "17~" + CSI + "18~" + CSI + "19~" +
       CSI + "20~" + CSI + "21~" + CSI + "23~" + CSI + "24~",
     K(Key::F1) + K(Key::F2) + K(Key::F3) + K(Key::F4) + K(Key::F5) + K(Key::F6) + K(Key::F7) + K(Key::F8) +
       K(Key::F9) + K(Key::F10) + K(Key::F11) + K(Key::F12)},
    {CSI + "1;5A" + CSI + "3;3~" + CSI + "1;2P" + CSI + "15;8~",
     K(Key::Up, mod::Ctrl) + K(Key::Delete, mod::Alt) + K(Key::F1, mod::Shift) +
       K(Key::F5, mod::Shift | mod::Alt | mod::Ctrl)},
    {ESC + "OA" + ESC + "OB" + ESC + "OC" + ESC + "OD" + ESC + "OH" + ESC + "OF",
     K(Key::Up) + K(Key::Down) + K(Key::Right) + K(Key::Left) + K(Key::Home) + K(Key::End)},
    {ESC + "OP" + ESC + "OQ" + ESC + "OR" + ESC + "OS" + ESC + "O2P",
     K(Key::F1) + K(Key::F2) + K(Key::F3) + K(Key::F4) + K(Key::F1, mod::Shift)},
    {ESC + "O x", C('O', mod::Alt) + C(' ') + C('x')},
    {CSI + "99~" + CSI + "I" + CSI + "O" + CSI + ">1;2c" + CSI + "1$y" + CSI + "1:2A" + "q", C('q')},
    {CSI + "<0;1;1M" + CSI + "<0;1;1m", M(MouseKind::Press, MouseButton::Left, 0, 0, 0) +
                                            M(MouseKind::Release, MouseButton::Left, 0, 0, 0)},
    {CSI + "<1;10;20M" + CSI + "<2;300;200m", M(MouseKind::Press, MouseButton::Middle, 0, 9, 19) +
                                                  M(MouseKind::Release, MouseButton::Right, 0, 299, 199)},
    {CSI + "<35;5;6M" + CSI + "<32;5;6M", M(MouseKind::Motion, MouseButton::None, 0, 4, 5) +
                                              M(MouseKind::Motion, MouseButton::Left, 0, 4, 5)},
    {CSI + "<64;3;4M" + CSI + "<65;3;4M" + CSI + "<66;3;4M",
     M(MouseKind::WheelUp, MouseButton::None, 0, 2, 3) + M(MouseKind::WheelDown, MouseButton::None, 0, 2, 3)},
    {CSI + "<28;3;4M" + CSI + "<80;3;4M", M(MouseKind::Press, MouseButton::Left, mod::Shift | mod::Alt | mod::Ctrl, 2, 3) +
                                              M(MouseKind::WheelUp, MouseButton::None, mod::Ctrl, 2, 3)},
    {CSI + "<0;65535;9999M" + CSI + "<0;99999;0M", M(MouseKind::Press, MouseButton::Left, 0, 65534, 9998) +
                                                       M(MouseKind::Press, MouseButton::Left, 0, 65534, 0)},
    {CSI + "200~hello" + CSI + "201~", P("hello")},
    {CSI + "200~" + CSI + "201~", P("")},
    {CSI + "200~a" + CSI + "Ab\r\x03" + ESC + ESC + "[20" + CSI + "200~" + CSI + "201~x",
     P("a" + CSI + "Ab\r\x03" + ESC + ESC + "[20" + CSI + "200~") + C('x')},
    {CSI + "?62;4;9;22c" + CSI + "?62;9;22c" + CSI + "?c", DA(true) + DA(false) + DA(false)},
    {CSI + "6;20;10t" + CSI + "4;600;800t", CELL(20, 10)},
    {ESC + "_Gi=31;OK" + ESC + "\\" + ESC + "_Gi=31;ENOENT:no such file" + ESC + "\\" + ESC + "_Gi=7,I=3;OK" + ESC +
       "\\",
     KITTY(31, true) + KITTY(31, false) + KITTY(7, true)},
    {ESC + "]0;title\x07" + ESC + "]11;rgb:0/0/0" + ESC + "\\" + ESC + "Pdcs" + ESC + "\\" + ESC + "_Xapc" + ESC +
       "\\" + ESC + "Xsos" + ESC + "\\" + ESC + "^pm" + ESC + "\\" + "k",
     C('k')},
    {ESC + "P\x07still" + ESC + "\\" + "k", C('k')},
    {ESC + "]unterminated" + CSI + "A", K(Key::Up)},
    {"\x80\xbf\xff\xfe", C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd)},
    {"\xc0\xaf\xe0\x80\xaf\xf0\x80\x80\xaf",
     C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd)},
    {"\xed\xa0\x80" "a", C(0xfffd) + C(0xfffd) + C(0xfffd) + C('a')},
    {"\xf4\x90\x80\x80", C(0xfffd) + C(0xfffd) + C(0xfffd) + C(0xfffd)},
    {"\xe2\x82" "a", C(0xfffd) + C(0xfffd) + C('a')},
    {"\xe2\x82", C(0xfffd) + C(0xfffd)},
    {ESC + "[", C('[', mod::Alt)},
    {ESC + "O", C('O', mod::Alt)},
    {ESC + "P", C('P', mod::Alt)},
    {ESC + "[1;", K(Key::Esc) + C('[') + C('1') + C(';')},
    {ESC + "]x" + ESC, K(Key::Esc) + C(']') + C('x') + K(Key::Esc)},
  };
  return v;
}

TEST(tui_input_corpus_splits) {
  for (const Case& c : corpus()) check_splits(c.bytes, c.expect);
}

TEST(tui_input_corpus_concatenated) {
  // Everything that is complete on its own, back to back, cut at every offset.
  std::string bytes;
  std::string expect;
  for (const Case& c : corpus()) {
    Input in;
    in.feed(Span<const u8>(reinterpret_cast<const u8*>(c.bytes.data()), c.bytes.size()), 0);
    Msg m;
    while (in.next(m)) {
    }
    if (in.has_pending() || in.mode != Input::Mode::Normal) continue;
    bytes += c.bytes;
    expect += c.expect;
  }
  CHECK(parse(bytes) == expect);
  for (size_t cut = 1; cut < bytes.size(); cut += 3) CHECK(parse_cuts(bytes, {cut, cut + 1}) == expect);
}

TEST(tui_input_modifier_forms) {
  const struct {
    char final;
    Key key;
  } letters[] = {{'A', Key::Up},   {'B', Key::Down}, {'C', Key::Right}, {'D', Key::Left}, {'H', Key::Home},
                 {'F', Key::End},  {'P', Key::F1},   {'Q', Key::F2},    {'R', Key::F3},   {'S', Key::F4}};
  const struct {
    u32 n;
    Key key;
  } tildes[] = {{1, Key::Home}, {7, Key::Home},   {2, Key::Insert}, {3, Key::Delete}, {4, Key::End},
                {8, Key::End},  {5, Key::PageUp}, {6, Key::PageDown}, {11, Key::F1},  {12, Key::F2},
                {13, Key::F3},  {14, Key::F4},    {15, Key::F5},    {17, Key::F6},    {18, Key::F7},
                {19, Key::F8},  {20, Key::F9},    {21, Key::F10},   {23, Key::F11},   {24, Key::F12}};
  for (u8 mods = 0; mods < 8; ++mods) {
    std::string m = std::to_string(mods + 1);
    for (const auto& l : letters) {
      check_splits(CSI + "1;" + m + l.final, K(l.key, mods));
      if (mods > 0) check_splits(ESC + "O" + m + l.final, K(l.key, mods));
    }
    for (const auto& t : tildes) check_splits(CSI + std::to_string(t.n) + ";" + m + "~", K(t.key, mods));
    check_splits(CSI + "1;" + m + "Z", K(Key::Tab, static_cast<u8>(mods | mod::Shift)));
  }
}

TEST(tui_input_mouse_all_modifiers) {
  for (u32 mods = 0; mods < 8; ++mods) {
    u32 bits = mods * 4;
    u8 expect = static_cast<u8>(((mods & 1) ? mod::Shift : 0) | ((mods & 2) ? mod::Alt : 0) | ((mods & 4) ? mod::Ctrl : 0));
    for (u32 button = 0; button < 3; ++button) {
      std::string b = std::to_string(button + bits);
      std::string mb = std::to_string(button + bits + 32);
      MouseButton btn = static_cast<MouseButton>(button);
      check_splits(CSI + "<" + b + ";1000;2000M" + CSI + "<" + b + ";1000;2000m" + CSI + "<" + mb + ";7;8M",
                   M(MouseKind::Press, btn, expect, 999, 1999) + M(MouseKind::Release, btn, expect, 999, 1999) +
                     M(MouseKind::Motion, btn, expect, 6, 7));
    }
    check_splits(CSI + "<" + std::to_string(64 + bits) + ";1;1M" + CSI + "<" + std::to_string(65 + bits) + ";1;1M",
                 M(MouseKind::WheelUp, MouseButton::None, expect, 0, 0) +
                   M(MouseKind::WheelDown, MouseButton::None, expect, 0, 0));
  }
}

TEST(tui_input_paste_end_marker_split) {
  std::string end = CSI + "201~";
  std::string bytes = "x" + CSI + "200~pa" + ESC + "[20" + ESC + "st" + end + "y";
  std::string expect = C('x') + P("pa" + ESC + "[20" + ESC + "st") + C('y');
  check_splits(bytes, expect);
  // Near misses: every proper prefix of the marker inside the content.
  for (size_t i = 1; i < end.size(); ++i) {
    std::string content = "<" + end.substr(0, i) + ">" + end.substr(0, i);
    check_splits(CSI + "200~" + content + end + "z", P(content) + C('z'));
  }
}

TEST(tui_input_paste_chunks_point_into_feed) {
  Input in;
  std::string a = CSI + "200~hello " + ESC + "[2";
  std::string b = "x world" + CSI + "201~k";
  std::vector<Msg> msgs;
  Msg m;
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(a.data()), a.size()), 0);
  while (in.next(m)) msgs.push_back(m);
  CHECK(msgs.size() == 1 && msgs[0].kind == MsgKind::Paste && msgs[0].paste.str() == "hello ");
  CHECK(msgs[0].paste.data == reinterpret_cast<const u8*>(a.data()) + 6 && !msgs[0].paste.last);
  msgs.clear();
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(b.data()), b.size()), 0);
  while (in.next(m)) msgs.push_back(m);
  CHECK(msgs.size() == 3);
  CHECK(msgs[0].paste.str() == ESC + "[2" && !msgs[0].paste.last); // held back a feed, then found to be content
  CHECK(msgs[1].paste.str() == "x world" && msgs[1].paste.last && !msgs[1].paste.truncated);
  CHECK(msgs[1].paste.data == reinterpret_cast<const u8*>(b.data()));
  CHECK(msgs[2].kind == MsgKind::Key && msgs[2].key.codepoint == 'k');
}

TEST(tui_input_paste_cap) {
  Input proto;
  proto.paste_cap = 10;
  std::string content = "0123456789abcdef" + CSI + "A";
  check_splits(CSI + "200~" + content + CSI + "201~" + "z", P("0123456789", true) + C('z'), proto);
  check_splits(CSI + "200~0123456789" + CSI + "201~", P("0123456789"), proto);
  check_splits(CSI + "200~0123456789" + CSI + "20" + CSI + "201~", P("0123456789", true), proto);
  proto.paste_cap = 0;
  check_splits(CSI + "200~abc" + CSI + "201~" + CSI + "200~" + CSI + "201~", P("", true) + P(""), proto);

  Input big;
  std::string huge(100 * 1024, 'q');
  std::string got = parse(CSI + "200~" + huge + CSI + "201~", big);
  CHECK(got == P(huge.substr(0, 64 * 1024), true));
}

TEST(tui_input_bounds) {
  // 64 bytes of CSI is fine, 65 is skipped through its final byte.
  std::string ok = CSI + std::string(60, '0') + "1A";
  CHECK(ok.size() == 64);
  check_splits(ok + "k", K(Key::Up) + C('k'));
  std::string longer = CSI + std::string(61, '0') + "1A";
  check_splits(longer + "k", C('k'));
  check_splits(CSI + std::string(500, '1') + "~k" + CSI + "B", C('k') + K(Key::Down));
  check_splits(CSI + std::string(500, '1') + "\x01" + "k", C('a', mod::Ctrl) + C('k'));

  // Strings: up to 256 bytes with the terminator are read, longer ones skipped.
  std::string body = "Gi=31;" + std::string(256 - 2 - 6 - 2, 'x');
  std::string kitty = ESC + "_" + body + ESC + "\\";
  CHECK(kitty.size() == 256);
  check_splits(kitty + "k", KITTY(31, false) + C('k'));
  check_splits(ESC + "_" + body + "x" + ESC + "\\" + "k", C('k'));
  check_splits(ESC + "_Gi=31;" + std::string(5000, 'x') + ESC + "\\" + CSI + "A", K(Key::Up));
  check_splits(ESC + "]" + std::string(1000, 'x') + "\x07" + "k", C('k'));
  check_splits(ESC + "P" + std::string(1000, '\x07') + ESC + "\\" + "k", C('k'));
  check_splits(ESC + "]" + std::string(1000, 'x') + CSI + "A", K(Key::Up));

  // Parameters: 16 kept, more makes the sequence mean nothing; values saturate.
  std::string sixteen;
  for (int i = 0; i < 15; ++i) sixteen += "1;";
  check_splits(CSI + "?" + sixteen + "4c" + CSI + "?" + sixteen + "1;4c", DA(true) + DA(true));
  check_splits(CSI + sixteen + "1;1A" + CSI + "1;99999999999999A" + CSI + "99999999~" + CSI + "6;99999;99999t",
               K(Key::Up, mod::Alt | mod::Ctrl) + CELL(65535, 65535));
}

TEST(tui_input_esc_timeout) {
  Input in;
  Msg m;
  std::string esc = ESC;
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(esc.data()), 1), 1000);
  CHECK(!in.next(m));
  CHECK(in.has_pending());
  in.flush(1000 + in.esc_timeout_ns - 1);
  CHECK(!in.next(m));
  in.flush(1000 + in.esc_timeout_ns);
  CHECK(in.next(m) && m.kind == MsgKind::Key && m.key.key == Key::Esc && m.key.mods == 0);
  CHECK(!in.next(m) && !in.has_pending());

  // A CSI that stalls part way: the wait restarts with each feed that adds to it.
  in.esc_timeout_ns = 500;
  std::string a = ESC + "[1";
  std::string b = ";5";
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(a.data()), a.size()), 0);
  CHECK(!in.next(m));
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(b.data()), b.size()), 400);
  CHECK(!in.next(m));
  in.flush(800);
  CHECK(!in.next(m));
  in.flush(900);
  Transcript t;
  while (in.next(m)) t.take(m);
  CHECK(t.out == K(Key::Esc) + C('[') + C('1') + C(';') + C('5'));

  // The same CSI finishing before the flush is a key.
  std::string c = "C";
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(a.data()), a.size()), 0);
  CHECK(!in.next(m));
  in.feed(Span<const u8>(reinterpret_cast<const u8*>(c.data()), 1), 10000);
  CHECK(in.next(m) && m.key.key == Key::Right && m.key.mods == 0);
  CHECK(!in.next(m));
}

// Found in review: a string or CSI too long to keep whose end never came left
// the parser skipping for good, so every later key was swallowed.
TEST(tui_input_unterminated_skip_recovers) {
  auto bytes = [](const std::string& s) {
    return Span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size());
  };
  std::string openers[] = {ESC + "]" + std::string(300, 'x'), ESC + "P" + std::string(300, 'x'),
                           CSI + std::string(100, '1')};
  for (const std::string& opener : openers) {
    Input in;
    Msg m;
    in.feed(bytes(opener), 1000);
    CHECK(!in.next(m));
    CHECK(in.has_pending()); // so the loop wakes up to flush
    in.flush(1000 + in.esc_timeout_ns - 1);
    CHECK(!in.next(m) && in.has_pending());

    // More of it restarts the wait.
    std::string more = "1";
    in.feed(bytes(more), 2000);
    CHECK(!in.next(m));
    in.flush(1000 + in.esc_timeout_ns);
    CHECK(!in.next(m) && in.has_pending());

    in.flush(2000 + in.esc_timeout_ns);
    CHECK(!in.next(m) && !in.has_pending());
    std::string keys = "k" + CSI + "A";
    in.feed(bytes(keys), 3000 + in.esc_timeout_ns);
    Transcript t;
    while (in.next(m)) t.take(m);
    CHECK(t.out == C('k') + K(Key::Up));
  }

  // An ESC that might have started the terminator goes with the string.
  Input in;
  Msg m;
  std::string cut = ESC + "_" + std::string(300, 'x') + ESC;
  in.feed(bytes(cut), 0);
  CHECK(!in.next(m));
  in.flush(in.esc_timeout_ns);
  CHECK(!in.next(m) && !in.has_pending());
  std::string key = "k";
  in.feed(bytes(key), in.esc_timeout_ns + 1);
  CHECK(in.next(m) && m.key == (KeyMsg{Key::Char, 0, 'k'}));
  CHECK(!in.next(m));

  // A paste has no such timeout: it lasts until its end marker.
  in = Input{};
  std::string start = CSI + "200~abc";
  in.feed(bytes(start), 0);
  Transcript t;
  while (in.next(m)) t.take(m);
  in.flush(1000ull * 1000 * 1000 * 1000);
  while (in.next(m)) t.take(m);
  std::string rest = "k" + CSI + "201~";
  in.feed(bytes(rest), 1000ull * 1000 * 1000 * 1000);
  while (in.next(m)) t.take(m);
  CHECK(t.out == P("abck"));
}

#if OAT_DEBUG
TEST(tui_input_feed_precondition) {
  // feed and flush need the previous input drained: next() must have returned false.
  Input in;
  const u8 c[1] = {'C'};
  in.feed(Span<const u8>(c, 1), 0);
  CHECK_ASSERTS(in.feed(Span<const u8>(c, 1), 0));
  CHECK_ASSERTS(in.flush(0));
}
#endif

TEST(tui_input_msg_helpers) {
  static_assert(__is_trivially_copyable(Msg));
  Msg r = Msg::make_resize(120, 40);
  CHECK(r.kind == MsgKind::Resize && r.resize.cols == 120 && r.resize.rows == 40);
  Msg t = Msg::make_tick(123456789ull);
  CHECK(t.kind == MsgKind::Tick && t.tick.now_ns == 123456789ull);
  Msg u = Msg::make_user(7, 0xdeadbeefcafeull);
  CHECK(u.kind == MsgKind::User && u.user.id == 7 && u.user.payload == 0xdeadbeefcafeull);
  Msg k = Msg::make_char('x', mod::Ctrl);
  CHECK(k.kind == MsgKind::Key && k.key == (KeyMsg{Key::Char, mod::Ctrl, 'x'}));
}

static const char* const fragments[] = {
  "\x1b", "\x1b[", "\x1b[A", "\x1b[1;5C", "\x1b[3~", "\x1b[15;2~", "\x1bO", "\x1bOP", "\x1bO5A",
  "\x1b[<0;10;20M", "\x1b[<35;1;1m", "\x1b[<64;5;5M", "\x1b[200~", "\x1b[201~", "\x1b[2", "\x1b[20",
  "\x1b[?62;4;22c", "\x1b[6;20;10t", "\x1b_Gi=31;OK\x1b\\", "\x1b_G", "\x1b]0;t\x07", "\x1b]", "\x1bP",
  "\x1b\\", "\x07", "\r", "\x7f", "a", "Z", ";", "1", "~", "\xc3\xa9", "\xe2\x82", "\xac", "\xf0\x9f",
  "\x98\x80", "\xed\xa0\x80", "\x80", "\xff", "\x1b[999999;", "\x1bX", "\x1b^",
};

TEST(tui_input_fuzz) {
  Rng rng = Rng::seeded(0x7475692d696e70ull);
  Input in;
  in.paste_cap = 200;
  std::vector<u8> buf;
  std::vector<u8> piece;
  u64 now = 0;
  u64 sum = 0;
  usize count = 0;
  for (u32 iter = 0; iter < 100000; ++iter) {
    buf.clear();
    u32 parts = rng.range(1, 12);
    for (u32 p = 0; p < parts; ++p) {
      if (rng.range(0, 3) == 0) {
        u32 n = rng.range(1, 16);
        for (u32 i = 0; i < n; ++i) buf.push_back(static_cast<u8>(rng.next_u64()));
      } else if (rng.range(0, 40) == 0) {
        u32 n = rng.range(1, 400);
        u8 fill = static_cast<u8>(rng.range(0x20, 0x40));
        for (u32 i = 0; i < n; ++i) buf.push_back(fill);
      } else {
        const char* f = fragments[rng.range(0, array_count(fragments))];
        buf.insert(buf.end(), f, f + std::strlen(f));
      }
    }
    size_t at = 0;
    while (at < buf.size()) {
      size_t len = rng.range(1, static_cast<u32>(buf.size() - at) + 1);
      piece.assign(buf.begin() + static_cast<std::ptrdiff_t>(at), buf.begin() + static_cast<std::ptrdiff_t>(at + len));
      at += len;
      now += rng.range(0, 30) * 1000ull * 1000;
      in.feed(Span<const u8>(piece.data(), piece.size()), now);
      Msg m;
      while (in.next(m)) {
        ++count;
        if (m.kind == MsgKind::Paste) {
          CHECK(m.paste.len <= in.paste_cap);
          for (u32 i = 0; i < m.paste.len; ++i) sum += m.paste.data[i];
        }
      }
      CHECK(in.pending_len < Input::PENDING);
      if (rng.range(0, 4) == 0) {
        in.flush(now);
        while (in.next(m)) ++count;
      }
    }
  }
  CHECK(count > 100000);
  (void)sum;
}

TEST(tui_input_fuzz_split_invariance) {
  // Random input reads the same whole and cut anywhere.
  Rng rng = Rng::seeded(42);
  Input proto;
  proto.paste_cap = 50;
  for (u32 iter = 0; iter < 3000; ++iter) {
    std::string bytes;
    u32 parts = rng.range(1, 10);
    for (u32 p = 0; p < parts; ++p) {
      if (rng.range(0, 4) == 0) {
        bytes += static_cast<char>(rng.next_u64());
      } else {
        bytes += fragments[rng.range(0, array_count(fragments))];
      }
    }
    std::string whole = parse(bytes, proto);
    std::vector<size_t> cuts;
    for (size_t i = 1; i < bytes.size(); ++i)
      if (rng.range(0, 3) == 0) cuts.push_back(i);
    std::string split = parse_cuts(bytes, cuts, proto);
    CHECK(split == whole);
    if (split != whole)
      std::printf("  input %s\n  whole %s\n  split %s\n", escape(bytes).c_str(), whole.c_str(), split.c_str());
  }
}
