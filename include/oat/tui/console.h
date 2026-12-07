// oat/tui/console.h - the process's own terminal: raw mode, its size, input
// with a timeout, output and a clock. The only part of oat_tui that touches
// the operating system; Application (app.h) is the loop over it. Linux,
// macOS, and Windows 10 1809 or later.
//
// open installs handlers for SIGINT, SIGTERM, SIGHUP, SIGQUIT and SIGWINCH
// (the console control handler on Windows), which wait reports as `quit` and
// `resized`. A second quit signal the program has not acted on restores the
// terminal and ends the process.
#pragma once

#include "../base.h"

namespace oat::tui::console {

struct Size {
  u16 cols = 80;
  u16 rows = 24;
  u16 cell_w = 0; // pixels, 0 if the console does not say
  u16 cell_h = 0;
};

struct Event {
  u32 len = 0;          // bytes of input written to the buffer
  bool resized = false; // the window changed size since the last wait
  bool quit = false;    // a signal or the console closing asks the program to end
};

// Checks that input and output are a terminal, saves its state and switches
// input to raw mode. On failure prints why to stderr and changes nothing.
[[nodiscard]] bool open();
// Restores what open saved. Also runs at exit; calling it twice is fine.
void close();

Size size();
// Waits up to timeout_ns for input, a resize or a quit request, then reads
// what input is there (at most buf.size() bytes; give it at least 8).
Event wait(Span<u8> buf, u64 timeout_ns);
// Writes every byte, retrying short writes. Gives up only if the console is gone.
void write(Span<const u8> bytes);
u64 now_ns();
// The environment variable's value in buf, or empty if it is not set or does not fit.
Str env(const char* name, Span<char> buf);
// After close: if a signal asked the program to quit, ends it the way that
// signal would have, so the parent sees it. Otherwise returns.
void exit_by_signal();

} // namespace oat::tui::console
