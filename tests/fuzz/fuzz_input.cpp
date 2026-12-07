// Bytes into tui::Input, split into feeds and flushes chosen by the input.
//
// Layout: config byte, split count, (length, action) per split, then the
// bytes. Checks that every message is well formed, that pastes are bounded and
// properly ended, that a late flush leaves nothing pending and the parser
// reading keys again, and that feeding the bytes whole or split gives the
// same messages.
#include "fuzz.h"

#include <string>
#include <vector>

using namespace oat;
using namespace oat::tui;

namespace {

constexpr u8 PASTE_END[6] = {0x1b, '[', '2', '0', '1', '~'};

// A message as runs are compared: a paste is one event with all its bytes.
struct Event {
  Msg msg;
  std::string paste;
  bool truncated = false;
};

bool same(const Event& a, const Event& b) {
  if (a.msg.kind != b.msg.kind) return false;
  switch (a.msg.kind) {
  case MsgKind::Key: return a.msg.key == b.msg.key;
  case MsgKind::Mouse: return a.msg.mouse == b.msg.mouse;
  case MsgKind::Reply: return a.msg.reply == b.msg.reply;
  case MsgKind::Paste: return a.paste == b.paste && a.truncated == b.truncated;
  default: return false;
  }
}

bool within(const void* p, u32 n, const void* base, usize size) {
  const u8* b = static_cast<const u8*>(base);
  const u8* q = static_cast<const u8*>(p);
  return q >= b && q + n <= b + size;
}

struct Run {
  Input in;
  std::vector<Event> events;
  bool in_paste = false;
  u32 paste_total = 0;

  void check(const Msg& m, Span<const u8> fed) {
    switch (m.kind) {
    case MsgKind::Key: {
      FUZZ_CHECK(!in_paste);
      const KeyMsg& k = m.key;
      FUZZ_CHECK(static_cast<u8>(k.key) <= static_cast<u8>(Key::F12));
      FUZZ_CHECK((k.mods & ~7) == 0);
      if (k.key == Key::Char)
        FUZZ_CHECK(k.codepoint <= 0x10ffff && (k.codepoint < 0xd800 || k.codepoint > 0xdfff));
      else
        FUZZ_CHECK(k.codepoint == 0);
      break;
    }
    case MsgKind::Mouse: {
      FUZZ_CHECK(!in_paste);
      const MouseMsg& mo = m.mouse;
      FUZZ_CHECK(static_cast<u8>(mo.kind) <= static_cast<u8>(MouseKind::WheelDown));
      FUZZ_CHECK(static_cast<u8>(mo.button) <= static_cast<u8>(MouseButton::None));
      FUZZ_CHECK((mo.mods & ~7) == 0);
      FUZZ_CHECK(mo.x < 0xffff && mo.y < 0xffff);
      if (mo.kind == MouseKind::WheelUp || mo.kind == MouseKind::WheelDown)
        FUZZ_CHECK(mo.button == MouseButton::None);
      break;
    }
    case MsgKind::Reply: {
      FUZZ_CHECK(!in_paste);
      const ReplyMsg& r = m.reply;
      FUZZ_CHECK(static_cast<u8>(r.kind) <= static_cast<u8>(ReplyKind::Kitty));
      if (r.kind != ReplyKind::DeviceAttributes) FUZZ_CHECK(!r.sixel);
      if (r.kind != ReplyKind::Kitty) FUZZ_CHECK(!r.ok && r.image_id == 0);
      if (r.kind != ReplyKind::CellSize) FUZZ_CHECK(r.cell_w == 0 && r.cell_h == 0);
      break;
    }
    case MsgKind::Paste: {
      const PasteMsg& p = m.paste;
      // The bytes are in the feed, in the parser, or a held back piece of the end marker.
      if (p.len > 0)
        FUZZ_CHECK(within(p.data, p.len, fed.data(), fed.size()) ||
                   within(p.data, p.len, &in, sizeof(in)) ||
                   (p.len < sizeof(PASTE_END) && std::memcmp(p.data, PASTE_END, p.len) == 0));
      FUZZ_CHECK(!p.truncated || p.last);
      paste_total += p.len;
      FUZZ_CHECK(paste_total <= in.paste_cap);
      if (!in_paste) events.push_back(Event{m, {}, false});
      Event& e = events.back();
      e.paste.append(reinterpret_cast<const char*>(p.data), p.len); // ASan: still valid
      e.truncated = p.truncated;
      in_paste = !p.last;
      if (p.last) paste_total = 0;
      return;
    }
    default: FUZZ_CHECK(false);
    }
    events.push_back(Event{m, {}, false});
  }

  void drain(Span<const u8> fed) {
    Msg m;
    while (in.next(m)) check(m, fed);
  }

  // A copy of the bytes in its own allocation, so ASan sees any read after the feed.
  void feed(Span<const u8> bytes, u64 now) {
    std::vector<u8> copy(bytes.begin(), bytes.end());
    Span<const u8> fed(copy.data(), copy.size());
    in.feed(fed, now);
    drain(fed);
  }

  void flush(u64 now) {
    in.flush(now);
    drain({});
  }

  // Resolves whatever is left; nothing may stay pending. Then the parser must
  // be listening again: outside a paste, which lasts until its end marker, a
  // key typed now arrives as that key.
  void finish(u64 now) {
    flush(now + in.esc_timeout_ns + 1);
    FUZZ_CHECK(!in.has_pending());
    if (in.mode == Input::Mode::Paste) return;
    FUZZ_CHECK(in.mode == Input::Mode::Normal);
    usize before = events.size();
    const u8 key = 'a';
    feed(Span<const u8>(&key, 1), now + in.esc_timeout_ns + 2);
    FUZZ_CHECK(events.size() == before + 1);
    const Msg& m = events.back().msg;
    FUZZ_CHECK(m.kind == MsgKind::Key && m.key == (KeyMsg{Key::Char, 0, 'a'}));
  }
};

void configure(Input& in, u8 config) {
  static constexpr u64 TIMEOUTS[4] = {0, 1, 50ull * 1000 * 1000, 1000ull * 1000 * 1000 * 1000};
  static constexpr u32 CAPS[4] = {0, 1, 7, 64 * 1024};
  in.esc_timeout_ns = TIMEOUTS[config & 3];
  in.paste_cap = CAPS[(config >> 2) & 3];
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  fuzz::Reader r{data, size};
  u8 config = r.byte();
  u32 nsplits = r.pick(17);
  u8 lens[16], actions[16];
  for (u32 i = 0; i < nsplits; ++i) {
    lens[i] = r.byte();
    actions[i] = r.byte();
  }
  Span<const u8> bytes = r.take(r.left());

  // Split into feeds with time passing and flushes in between: invariants only.
  {
    Run run;
    configure(run.in, config);
    u64 t = 1000;
    usize at = 0;
    for (u32 i = 0; i <= nsplits; ++i) {
      usize n = i < nsplits ? min<usize>(lens[i], bytes.size() - at) : bytes.size() - at;
      run.feed(bytes.subspan(at, n), t);
      at += n;
      if (i == nsplits) break;
      u8 a = actions[i];
      u64 step = run.in.esc_timeout_ns / 4 + 1;
      switch (a & 3) {
      case 1: run.flush(t + run.in.esc_timeout_ns - 1); break;
      case 2: run.flush(t + run.in.esc_timeout_ns); break;
      case 3: run.flush(t + (a >> 2) * step); break;
      default: break;
      }
      t += (a >> 4) * step;
    }
    run.finish(t);
  }

  // Whole against split, with no time passing: the same messages.
  Run whole, split;
  configure(whole.in, config);
  configure(split.in, config);
  whole.feed(bytes, 0);
  usize at = 0;
  for (u32 i = 0; i <= nsplits; ++i) {
    usize n = i < nsplits ? min<usize>(lens[i], bytes.size() - at) : bytes.size() - at;
    split.feed(bytes.subspan(at, n), 0);
    at += n;
  }
  FUZZ_CHECK(whole.in.has_pending() == split.in.has_pending());
  whole.finish(0);
  split.finish(0);
  FUZZ_CHECK(whole.events.size() == split.events.size());
  for (usize i = 0; i < whole.events.size(); ++i) FUZZ_CHECK(same(whole.events[i], split.events[i]));
  return 0;
}
