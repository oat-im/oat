// oat/tui/detect.h - queries the terminal for what it can draw.
//
//   Detect d = Detect::begin(hints, now_ns, sink, ctx); // writes the queries
//   ...for every message from Input:
//   if (!d.on_msg(msg, now_ns)) handle(msg);            // keys typed meanwhile
//   ...from the tick:
//   if (d.poll(now_ns)) use(d.caps);
//
// The queries are Kitty graphics, the cell size in pixels (CSI 16 t) and the
// primary device attributes (DA1), in that order. Terminals answer in order
// and nearly all answer DA1, so its reply ends the wait; timeout_ns only
// covers a terminal that answers nothing, which gets text only.
#pragma once

#include "msg.h"

namespace oat::tui {

// Information available without querying the terminal. The strings are read only by begin.
struct DetectHints {
  Str term;      // TERM; screen* and tmux* skip the queries
  Str colorterm; // COLORTERM; truecolor or 24bit means 24-bit colour
  // The cell size in pixels from TIOCGWINSZ or an SSH pty-req, often 0.
  // Used when the terminal does not answer CSI 16 t. A size above 256 pixels,
  // here or in the reply, is ignored.
  u16 cell_w = 0;
  u16 cell_h = 0;
};

struct Detect {
  Caps caps;
  bool done = false;
  u64 timeout_ns = 1000ull * 1000 * 1000;
  u64 start_ns = 0;
  bool truecolor_hint = false;
  u16 hint_cell_w = 0;
  u16 hint_cell_h = 0;

  // Writes all queries in one call to the sink, or nothing under screen or
  // tmux, where the result is ready at once.
  static Detect begin(const DetectHints& hints, u64 now_ns, Sink sink, void* sink_ctx);
  // True if msg is a terminal reply, which the detector takes whether or not
  // it is still waiting; anything else is the caller's.
  bool on_msg(const Msg& msg, u64 now_ns);
  // Stops waiting after timeout_ns. True once caps is final.
  bool poll(u64 now_ns);
};

} // namespace oat::tui
