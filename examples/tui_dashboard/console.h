// console.h - the example's platform layer: a raw-mode console, a clock and a
// wait. oat::tui does no I/O; this is the part an application supplies.
// console_posix.cpp serves Linux and macOS, console_windows.cpp Windows.
#pragma once

#include <oat/base.h>

struct ConsoleSize {
  oat::u16 cols = 80;
  oat::u16 rows = 24;
  oat::u16 cell_w = 0; // pixels, 0 if the console does not say
  oat::u16 cell_h = 0;
};

struct ConsoleEvent {
  oat::u32 len = 0;     // bytes of input written to the buffer
  bool resized = false; // the window changed size since the last wait
  bool quit = false;    // a signal or the console closing asks the program to end
};

// Checks that input and output are a terminal, saves its state and switches
// input to raw mode. On failure prints why to stderr and changes nothing.
bool console_open();
// Restores what console_open saved. Safe to call more than once, from atexit
// and after a failed open.
void console_close();

ConsoleSize console_size();
// Waits up to timeout_ns for input, a resize or a quit request, then reads
// what input is there (at most buf.size() bytes, at least 8 for Windows).
ConsoleEvent console_wait(oat::Span<oat::u8> buf, oat::u64 timeout_ns);
// Writes every byte, retrying short writes. Gives up only if the console is gone.
void console_write(oat::Span<const oat::u8> bytes);
oat::u64 console_now_ns();
// The variable's value in buf, or empty if it is not set or does not fit.
oat::Str console_env(const char* name, oat::Span<char> buf);
// After console_close: if a signal asked the program to quit, ends it the
// way that signal would have, so the parent sees it. Otherwise returns.
void console_exit_by_signal();
