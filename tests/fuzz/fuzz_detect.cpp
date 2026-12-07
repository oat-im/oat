// Terminal bytes through tui::Input and every message through tui::Detect,
// with hints, feed times and polls chosen by the input.
//
// Checks that the caps never change once final, that Sixel and Kitty are only
// chosen when they can work, and that nothing is written after begin.
#include "fuzz.h"

#include <vector>

using namespace oat;
using namespace oat::tui;

namespace {

u32 g_sink_calls = 0;

void count_sink(void*, Span<const u8>) { ++g_sink_calls; }

bool same_caps(const Caps& a, const Caps& b) {
  return a.graphics == b.graphics && a.depth == b.depth && a.sixel == b.sixel && a.kitty == b.kitty &&
         a.cell_w == b.cell_w && a.cell_h == b.cell_h;
}

struct Watch {
  Detect d;
  Caps final_caps;
  bool was_done = false;

  void check() {
    if (was_done) {
      FUZZ_CHECK(d.done);
      FUZZ_CHECK(same_caps(d.caps, final_caps));
    } else if (d.done) {
      was_done = true;
      final_caps = d.caps;
    }
    if (!d.done) return;
    const Caps& c = d.caps;
    if (c.graphics == Graphics::Sixel) FUZZ_CHECK(c.sixel && c.cell_w > 0 && c.cell_h > 0);
    if (c.graphics == Graphics::Kitty) FUZZ_CHECK(c.kitty);
    FUZZ_CHECK(c.cell_w <= 256 && c.cell_h <= 256);
    FUZZ_CHECK(static_cast<u8>(c.graphics) <= static_cast<u8>(Graphics::Kitty));
    FUZZ_CHECK(static_cast<u8>(c.depth) <= static_cast<u8>(ColorDepth::TrueColor));
  }
};

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const u8* data, usize size) {
  static constexpr Str TERMS[] = {"",       "xterm-256color", "xterm-kitty",   "screen",
                                  "screen.xterm-256color", "tmux-256color", "tmux", "scree",
                                  "foot",   "xterm-ghostty"};
  static constexpr Str COLORTERMS[] = {"", "truecolor", "24bit", "yes", "TRUECOLOR"};
  static constexpr u16 CELLS[] = {0, 1, 8, 10, 16, 20, 0xffff};

  fuzz::Reader r{data, size};
  DetectHints hints;
  hints.term = TERMS[r.pick(array_count(TERMS))];
  hints.colorterm = COLORTERMS[r.pick(array_count(COLORTERMS))];
  hints.cell_w = CELLS[r.pick(array_count(CELLS))];
  hints.cell_h = CELLS[r.pick(array_count(CELLS))];
  u64 t = r.u32le();

  g_sink_calls = 0;
  Watch w;
  w.d = Detect::begin(hints, t, count_sink, nullptr);
  bool multiplexer = hints.term.starts_with("screen") || hints.term.starts_with("tmux");
  FUZZ_CHECK(g_sink_calls == (multiplexer ? 0u : 1u));
  FUZZ_CHECK(w.d.done == multiplexer);
  u32 calls = g_sink_calls;
  w.check();

  Input in;
  u32 nsplits = r.pick(9);
  u8 lens[8], actions[8];
  for (u32 i = 0; i < nsplits; ++i) {
    lens[i] = r.byte();
    actions[i] = r.byte();
  }
  Span<const u8> bytes = r.take(r.left());
  u64 step = w.d.timeout_ns / 8;
  usize at = 0;
  for (u32 i = 0; i <= nsplits; ++i) {
    usize n = i < nsplits ? min<usize>(lens[i], bytes.size() - at) : bytes.size() - at;
    std::vector<u8> copy(bytes.begin() + static_cast<isize>(at), bytes.begin() + static_cast<isize>(at + n));
    at += n;
    in.feed(Span<const u8>(copy.data(), copy.size()), t);
    Msg m;
    while (in.next(m)) {
      bool taken = w.d.on_msg(m, t);
      FUZZ_CHECK(taken == (m.kind == MsgKind::Reply));
      w.check();
    }
    u8 a = i < nsplits ? actions[i] : 0;
    t += (a & 15) * step;
    if (a & 16) {
      in.flush(t);
      while (in.next(m)) {
        w.d.on_msg(m, t);
        w.check();
      }
    }
    if (a & 32) {
      bool done = w.d.poll(t);
      FUZZ_CHECK(done == w.d.done);
      w.check();
    }
  }
  FUZZ_CHECK(w.d.poll(t + w.d.timeout_ns));
  w.check();
  FUZZ_CHECK(g_sink_calls == calls);
  return 0;
}
