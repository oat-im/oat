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

/// @header
/// Functions for the process's own terminal: raw mode, the window size, input with a timeout, output and a clock. This header is the only part of oat::tui that calls the operating system, and [`Application`](app/Application.md) is the loop built on it. The functions work on Linux, macOS, and Windows 10 1809 or later.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/console.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/console.h`](../../../include/oat/tui/console.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui::console` |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`console::Size`](console/Size.md) | Holds the window's size in cells and the size of one cell in pixels. |
/// | [`console::Event`](console/Event.md) | Says what one call to `wait` saw. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`console::open`](console/open.md) | Switches the terminal to raw mode. |
/// | [`console::close`](console/close.md) | Restores what `open` changed. |
/// | [`console::size`](console/size_fn.md) | Returns the window's size now. |
/// | [`console::wait`](console/wait.md) | Waits for input, a resize or a quit request, and reads the input. |
/// | [`console::write`](console/write.md) | Writes bytes to the terminal. |
/// | [`console::now_ns`](console/now_ns.md) | Reads a clock that never goes backwards, in nanoseconds. |
/// | [`console::env`](console/env.md) | Reads an environment variable into a buffer. |
/// | [`console::exit_by_signal`](console/exit_by_signal.md) | Ends the process the way a received termination signal would have. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/app.h`](app.md) | `Application`, the loop built on these functions. |
/// | [`oat/tui/input.h`](input.md) | `Input`, which turns the bytes that `wait` reads into messages. |
/// | [`oat/tui/terminal.h`](terminal.md) | `Terminal`, whose sink can call `write`. |
/// | [`oat/tui/base.h`](base.md) | The types that every part of oat::tui shares. |

#include "../base.h"

namespace oat::tui::console {

/// @page Size  tui::console::Size
/// Holds the size of the terminal's window in cells and the size of one cell in pixels. [`console::size`](size_fn.md) returns one.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u16 cols` | The window's width in cells. The default is 80. |
/// | `u16 rows` | The window's height in cells. The default is 24. |
/// | `u16 cell_w` | The width of one cell in pixels, or 0 if it is unknown. The default is 0. |
/// | `u16 cell_h` | The height of one cell in pixels, or 0 if it is unknown. The default is 0. |
///
/// ## Notes
///
/// A default `Size` is 80 by 24 cells with an unknown cell size, which is what `console::size` returns when the window's size cannot be read. On Windows `cell_w` and `cell_h` are always 0.
///
/// ## Example
///
/// ```cpp
/// tui::console::Size fallback;
/// OAT_ASSERT(fallback.cols == 80 && fallback.rows == 24 && fallback.cell_w == 0);
///
/// tui::console::Size s = tui::console::size();
/// if (s.cell_w && s.cell_h) print("%u by %u pixels\n", s.cols * s.cell_w, s.rows * s.cell_h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::size`](size_fn.md) | Reads the window's size. |
/// | [`console::Event`](Event.md) | Reports when the size has changed. |
struct Size {
  u16 cols = 80;
  u16 rows = 24;
  u16 cell_w = 0; // pixels, 0 if unknown
  u16 cell_h = 0;
};

/// @page Event  tui::console::Event
/// Says what one call to [`console::wait`](wait.md) saw. More than one member can be set at once.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 len` | The number of bytes of input written to the buffer. The default is 0. |
/// | `bool resized` | Set when the window changed size since the last `wait`. The default is `false`. |
/// | `bool quit` | Set when a termination signal arrived or the console was closed. The default is `false`. |
///
/// ## Notes
///
/// `wait` sets `resized` for a `SIGWINCH` signal on Linux and macOS. On Windows it sets `resized` for a buffer size event, and also when the window's width or height in cells differs from what the last `wait` saw.
///
/// ## Example
///
/// ```cpp
/// if (tui::console::open()) {
///   u8 buf[64];
///   tui::console::Event ev = tui::console::wait(Span<u8>(buf, sizeof(buf)), 1'000'000'000);
///   tui::console::close();
///   if (ev.quit) print("asked to quit\n");
///   if (ev.resized) print("resized\n");
///   print("%u bytes\n", ev.len);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::wait`](wait.md) | Returns an `Event`. |
/// | [`console::size`](size_fn.md) | Reads the new size after `resized`. |
struct Event {
  u32 len = 0;          // bytes of input written to the buffer
  bool resized = false; // the window changed size since the last wait
  bool quit = false;    // a termination signal arrived or the console closed
};

/// @page open  tui::console::open
/// Checks that standard input and output are a terminal, saves the terminal's state and switches input to raw mode. In raw mode each key reaches the program as soon as it is pressed, nothing is echoed, and keys such as Ctrl+C arrive as bytes instead of signals.
///
/// On Linux and macOS, `open` installs handlers for `SIGINT`, `SIGTERM`, `SIGHUP`, `SIGQUIT` and `SIGWINCH`. On Windows it installs a console control handler, and it also turns on virtual terminal input and output and sets both code pages to UTF-8. [`console::wait`](wait.md) reports a termination signal as `quit` and `SIGWINCH` as `resized`.
///
/// ## Return value
///
/// `true` if the terminal is now in raw mode. `false` on failure, such as when standard input or output is not a terminal. `open` then prints the reason to standard error and leaves the terminal as it was.
///
/// ## Notes
///
/// A call to `open` while the console is already open changes nothing and returns `true`.
///
/// `open` registers [`console::close`](close.md) with `atexit`, so the terminal is restored when the process exits normally.
///
/// A second termination signal that arrives before the program has acted on the first restores the terminal and ends the process.
///
/// `open` does not write anything to the terminal. The alternate screen and the mouse modes are the job of [`Application::open`](../app/Application/open.md) or of `enter` in [`oat/tui/terminal.h`](../terminal.md).
///
/// ## Example
///
/// ```cpp
/// if (!tui::console::open()) {
///   print("not a terminal\n");
/// } else {
///   tui::console::Size s = tui::console::size();
///   tui::console::close();
///   print("%u by %u\n", s.cols, s.rows);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::close`](close.md) | Restores what `open` changed. |
/// | [`Application::open`](../app/Application/open.md) | Calls `open` and then takes over the screen. |
[[nodiscard]] bool open();
/// @page close  tui::console::close
/// Restores the terminal state that [`console::open`](open.md) saved. On Windows `close` also restores both code pages and removes the console control handler.
///
/// `close` does nothing if the console is not open, so calling it twice does no harm. `open` registers `close` with `atexit`, so `close` also runs when the process exits normally.
///
/// ## Notes
///
/// On Linux and macOS, the signal handlers that `open` installed stay installed after `close`. Call [`console::exit_by_signal`](exit_by_signal.md) after `close` to end the process if a termination signal arrived.
///
/// ## Example
///
/// ```cpp
/// if (tui::console::open()) {
///   tui::console::close();
///   tui::console::close(); // does nothing
///   tui::console::exit_by_signal();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::open`](open.md) | Saves the state that `close` restores. |
/// | [`console::exit_by_signal`](exit_by_signal.md) | Ends the process after `close` if a signal arrived. |
void close();

/// @page size_fn  tui::console::size
/// Reads the size of the terminal's window now.
///
/// ## Return value
///
/// The window's width and height in cells, and the size of one cell in pixels where the terminal reports the window's size in pixels. If the size cannot be read, or the terminal reports 0 columns or 0 rows, `size` returns a default [`Size`](Size.md) of 80 by 24 cells with an unknown cell size.
///
/// ## Notes
///
/// On Linux and macOS the cell size is the window's size in pixels divided by its size in cells. On Windows `size` returns the size of the visible window, not of the screen buffer, and the cell size is always 0.
///
/// `size` does not need [`console::open`](open.md) to have been called first.
///
/// ## Example
///
/// ```cpp
/// tui::console::Size s = tui::console::size();
/// OAT_ASSERT(s.cols > 0 && s.rows > 0);
/// print("%u columns, %u rows\n", s.cols, s.rows);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::Size`](Size.md) | The type that `size` returns. |
/// | [`console::wait`](wait.md) | Reports when the size has changed. |
Size size();
/// @page wait  tui::console::wait
/// Waits up to `timeout_ns` for input, a change of window size or a request to quit, then reads the input that is there into `buf`. `wait` returns early as soon as one of the three happens.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `buf` | Receives the input, at most `buf.size()` bytes. Give it at least 8 bytes. |
/// | `timeout_ns` | The longest wait, in nanoseconds. On Windows it is rounded up to whole milliseconds and limited to 60 seconds. |
///
/// ## Return value
///
/// An [`Event`](Event.md) with the number of bytes read, whether the window changed size and whether a quit was requested. `quit` is set when a termination signal arrived, and also when the terminal hung up or could no longer be read.
///
/// ## Notes
///
/// The bytes are the terminal's input as it sent it: UTF-8 text and escape sequences, which [`Input`](../input/Input.md) turns into messages. On Windows the console's key records are converted to UTF-8, and a record is only written while at least 8 bytes of `buf` are free.
///
/// Call [`console::open`](open.md) first, because the signal handlers that `wait` relies on are installed by `open`.
///
/// ## Example
///
/// ```cpp
/// if (tui::console::open()) {
///   u8 buf[256];
///   u64 start = tui::console::now_ns();
///   tui::console::Event ev = tui::console::wait(Span<u8>(buf, sizeof(buf)), 2'000'000'000);
///   u64 waited_ms = (tui::console::now_ns() - start) / 1'000'000;
///   tui::console::close();
///   print("%u bytes after %u ms\n", ev.len, waited_ms);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::Event`](Event.md) | What `wait` returns. |
/// | [`Application::wait`](../app/Application/wait.md) | Calls `wait` with a timeout that suits the program's loop. |
Event wait(Span<u8> buf, u64 timeout_ns);
/// @page write  tui::console::write
/// Writes every byte of `bytes` to standard output. `write` retries a short write until every byte is written, and stops early only if the console is gone.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `bytes` | The bytes to write, such as text and escape sequences. |
///
/// ## Notes
///
/// On Linux and macOS, `write` waits until standard output can take more bytes when standard output is non-blocking.
///
/// `write` takes the same bytes as a [`Sink`](../base/Sink.md), so a sink for the process's own terminal can ignore its context pointer and pass the bytes to `write`.
///
/// ## Example
///
/// ```cpp
/// if (tui::console::open()) {
///   Str hello = "hello\r\n";
///   tui::console::write(Span<const u8>(reinterpret_cast<const u8*>(hello.data()), hello.size()));
///   tui::console::close();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::wait`](wait.md) | Reads the terminal's input. |
/// | [`oat/tui/terminal.h`](../terminal.md) | `Terminal`, whose sink can call `write`. |
void write(Span<const u8> bytes);
/// @page now_ns  tui::console::now_ns
/// Reads a clock that never goes backwards.
///
/// ## Return value
///
/// The time in nanoseconds. Only the difference between two readings means anything.
///
/// ## Notes
///
/// On Linux and macOS the clock is `CLOCK_MONOTONIC`. On Windows it is the performance counter.
///
/// An [`Application`](../app/Application.md) passes readings of this clock to its [`Input`](../input/Input.md) and [`Detect`](../detect/Detect.md), keeps the last one in `Application::now_ns` and puts one in each `Tick` message.
///
/// ## Example
///
/// ```cpp
/// u64 start = tui::console::now_ns();
/// u64 later = tui::console::now_ns();
/// OAT_ASSERT(later >= start);
/// print("%u ns\n", later - start);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::wait`](wait.md) | Takes a timeout in the same unit. |
/// | [`AppOptions`](../app/AppOptions.md) | Takes the tick interval in the same unit. |
u64 now_ns();
/// @page env  tui::console::env
/// Reads the environment variable `name` and copies its value into `buf`.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `name` | The variable's name, ending in a zero byte. |
/// | `buf` | Receives the value, without a zero byte. Give it room for one byte more than the value, which Windows needs. |
///
/// ## Return value
///
/// A view of the value in `buf`, valid for as long as `buf` is. An empty string if the variable is not set or its value does not fit in `buf`.
///
/// ## Notes
///
/// An empty return value does not tell a variable that is not set from one that is set to nothing or one that is too long.
///
/// `env` does not need [`console::open`](open.md) to have been called first.
///
/// ## Example
///
/// ```cpp
/// char buf[128];
/// Str term = tui::console::env("TERM", Span<char>(buf, sizeof(buf)));
/// if (term.size() == 0) print("TERM is not set\n");
/// else print("TERM is %s\n", term);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/detect.h`](../detect.md) | `DetectHints`, which takes the values of `TERM` and `COLORTERM`. |
Str env(const char* name, Span<char> buf);
/// @page exit_by_signal  tui::console::exit_by_signal
/// Ends the process the way a termination signal would have ended it, if such a signal arrived after [`console::open`](open.md) installed its handlers. The parent process then sees that the program was ended by that signal. If no termination signal arrived, `exit_by_signal` returns.
///
/// Call `exit_by_signal` after [`console::close`](close.md), so that the terminal is restored first.
///
/// ## Notes
///
/// `exit_by_signal` restores the signal's default action and raises the signal again. If the process survives that, it exits with the status 128 plus the signal's number.
///
/// On Windows `exit_by_signal` always returns, so after a first Ctrl+C the program ends in its own way.
///
/// [`Application::close`](../app/Application/close.md) calls `exit_by_signal` as its last step.
///
/// ## Example
///
/// ```cpp
/// if (tui::console::open()) {
///   u8 buf[64];
///   tui::console::Event ev = tui::console::wait(Span<u8>(buf, sizeof(buf)), 1'000'000'000);
///   tui::console::close();
///   if (ev.quit) print("saving before the signal ends the process\n");
///   tui::console::exit_by_signal();
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`console::close`](close.md) | Restores the terminal before `exit_by_signal`. |
/// | [`console::Event`](Event.md) | Reports the signal as `quit`. |
void exit_by_signal();

} // namespace oat::tui::console
