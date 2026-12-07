// oat/tui/input.h - turns the bytes a terminal sends into messages.
//
//   input.feed(bytes, now_ns);
//   while (input.next(msg)) handle(msg);
//   ...and from the tick, so a lone Esc is not held forever:
//   input.flush(now_ns);
//   while (input.next(msg)) handle(msg);
//
// An unfinished sequence at the end of the bytes (a lone ESC, half a UTF-8
// character, a CSI cut by a read) waits in a fixed buffer for the next feed.
// flush() past esc_timeout_ns gives up waiting: the first byte becomes Esc
// (or U+FFFD) and the rest is read again as ordinary input. A lone ESC plus
// one byte (ESC [, ESC O, ESC P...) becomes Alt plus that key instead.
//
// Nothing allocates, and every sequence is bounded: a CSI longer than 64
// bytes or a string (DCS, OSC, APC, SOS, PM) longer than 256 is skipped
// through its end and produces nothing. If the end never comes, flush() gives
// up on it the same way: esc_timeout_ns after its last byte, input is read
// normally again. A paste is different: it lasts until its end marker however
// long that takes, since giving up would turn the rest of a slow paste into keys.
#pragma once

#include "msg.h"

namespace oat::tui {

struct Input {
  static constexpr u32 PENDING = 260; // the longest unfinished sequence, plus room to finish it
  static constexpr u32 MAX_CSI = 64;
  static constexpr u32 MAX_STRING = 256;
  static constexpr u32 MAX_PARAMS = 16;

  enum class Mode : u8 { Normal, Paste, SkipCsi, SkipString };

  u64 esc_timeout_ns = 50ull * 1000 * 1000; // raise it for input that comes over a network
  u32 paste_cap = 64 * 1024;                // bytes kept per paste; the rest are dropped

  // The current feed.
  const u8* in = nullptr;
  u32 in_len = 0;
  u32 in_pos = 0;
  u64 feed_ns = 0;
  bool draining = false; // next() has not yet returned false
  bool forcing = false;  // flush() is resolving the pending bytes

  Mode mode = Mode::Normal;
  bool skip_esc = false; // SkipString saw an ESC at the end of a feed
  bool skip_bel = false; // SkipString ends at BEL too (OSC)
  u64 skip_ns = 0;       // when the skipped sequence last got a byte

  // The unfinished sequence from an earlier feed.
  u8 pending[PENDING] = {};
  u32 pending_len = 0;
  u64 pending_ns = 0;

  // Paste: how much of the end marker the last feed ended with.
  u8 hold_len = 0;
  u32 paste_total = 0;
  bool paste_truncated = false;

  // Hands the parser bytes. They must stay valid until next() returns false,
  // and next() must have returned false since the last feed or flush.
  void feed(Span<const u8> bytes, u64 now_ns);
  // The next message; false when the bytes are used up.
  bool next(Msg& out);
  // Resolves a sequence that has waited longer than esc_timeout_ns. Call
  // next() until it returns false afterwards.
  void flush(u64 now_ns);
  // True while an unfinished sequence waits for more bytes, so while flush()
  // has something to give up on: wake within esc_timeout_ns to call it.
  bool has_pending() const {
    return pending_len > 0 || mode == Mode::SkipCsi || mode == Mode::SkipString;
  }
};

} // namespace oat::tui
