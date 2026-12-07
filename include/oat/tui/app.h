// oat/tui/app.h - an application on the process's own terminal.
//
//   Application app;
//   if (!app.open({.tick_ns = 33'000'000}, a)) return 1;
//   Msg msg;
//   while (app.wait()) {
//     while (app.next(msg)) update(model, msg);
//     view(model, app.term.begin_frame());
//     app.term.end_frame(a);
//   }
//   app.close();
//
// The loop is the program's own, so it can do anything else between frames;
// update and view are whatever functions it likes. Application is the pieces
// of this library wired to console.h: for a terminal that is not the
// process's own (an SSH channel, a test), wire Terminal, Input and Detect to
// that the same way.
#pragma once

#include "detect.h"
#include "input.h"
#include "terminal.h"

namespace oat::tui {

struct AppOptions {
  bool mouse = false; // report clicks, drags and the wheel as messages
  u64 tick_ns = 0;    // send a Tick message this often; 0: none
};

struct Application {
  Terminal term;
  Input input;
  Detect detect;
  AppOptions options;
  Allocator* allocator = nullptr; // term's
  u16 cols = 0;
  u16 rows = 0;
  // Set once the terminal has said what it can draw; term.caps is final from
  // then on. Until then frames are drawn as text with half-block images.
  bool ready = false;
  bool quitting = false;
  bool is_open = false;

  u64 now_ns = 0; // when the last wait returned
  u64 next_tick_ns = 0;
  bool tick_due = false;
  bool resized = false;
  bool flushed = true;
  u8 bytes[4096];

  // Takes the terminal: raw mode, the alternate screen, and with them the
  // promise to put it back, which close, a failed assert, exit() and a
  // signal all keep. False, with the reason on stderr, if input and output
  // are not a terminal. One Application is open at a time.
  [[nodiscard]] bool open(const AppOptions& opts, Allocator& a);
  // Sleeps until there are messages or a frame is due. False once quit was
  // called, a signal asked the program to end or the terminal went away.
  [[nodiscard]] bool wait();
  // The next message since the last wait: keys, mouse, paste chunks, a
  // Resize after the window changed (term is resized already), a Tick.
  bool next(Msg& out);
  void quit() { quitting = true; }
  // Gives the terminal back and frees term. If a signal ended the loop, the
  // process then ends the way that signal would have, so do what must be
  // done on the way out before calling this.
  void close();
};

} // namespace oat::tui
