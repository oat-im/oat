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

/// @header
/// `Application` runs a terminal program on the process's own terminal. It connects [`Terminal`](terminal.md), [`Input`](input.md) and [`Detect`](detect.md) to the [console](console.md), and `AppOptions` holds its settings.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/app.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/app.h`](../../../include/oat/tui/app.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Your first terminal app](../../guide/5-tui/01-first-app.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`AppOptions`](app/AppOptions.md) | Holds the settings for mouse reports and the tick interval. |
/// | [`Application`](app/Application.md) | Connects the renderer, the input parser and the capability detector to the process's terminal. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/console.h`](console.md) | The console functions that `Application` is built on. |
/// | [`oat/tui/terminal.h`](terminal.md) | `Terminal`, the renderer in `Application::term`. |
/// | [`oat/tui/input.h`](input.md) | `Input`, the parser in `Application::input`. |
/// | [`oat/tui/detect.h`](detect.md) | `Detect`, the detector in `Application::detect`. |
/// | [`oat/tui/msg.h`](msg.md) | `Msg`, what `Application::next` returns. |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer`, what a frame is drawn into. |

#include "detect.h"
#include "input.h"
#include "terminal.h"

namespace oat::tui {

/// @page AppOptions  tui::AppOptions
/// Holds the settings that [`Application::open`](Application/open.md) takes. The open application keeps a copy in [`Application::options`](Application.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `bool mouse` | Reports clicks, drags and the mouse wheel as messages when `true`. The default is `false`. |
/// | `u64 tick_ns` | Sends a `Tick` message this often, in nanoseconds. The default, 0, sends none. |
///
/// ## Notes
///
/// With `mouse` set, `open` asks the terminal for button, drag and SGR mouse reports, and `close` turns them off again.
///
/// A `Tick` arrives no earlier than `tick_ns` after the one before it. [`Application::next`](Application/next.md) returns at most one `Tick` after each `wait`, so ticks that fall due while the program is busy are not sent one by one.
///
/// ## Example
///
/// ```cpp
/// tui::AppOptions options{.mouse = true, .tick_ns = 33'000'000};
/// OAT_ASSERT(options.mouse && options.tick_ns == 33'000'000);
///
/// tui::AppOptions quiet;
/// OAT_ASSERT(!quiet.mouse && quiet.tick_ns == 0);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Application::open`](Application/open.md) | Takes the options. |
/// | [`Msg`](../msg/Msg.md) | The messages that the options turn on. |
struct AppOptions {
  bool mouse = false; // report clicks, drags and the wheel as messages
  u64 tick_ns = 0;    // send a Tick message this often; 0: none
};

/// @page Application  tui::Application
/// An `Application` owns the process's terminal from [`open`](Application/open.md) to [`close`](Application/close.md). The application turns the bytes that the terminal sends into messages, draws frames through its [`Terminal`](../terminal/Terminal.md), and detects what the terminal can do while the program runs.
///
/// The program writes the loop itself, so it can do other work between frames. Each pass calls [`wait`](Application/wait.md), takes every message from [`next`](Application/next.md), draws into `term.begin_frame()` and finishes with `term.end_frame`. For a terminal that is not the process's own, such as an SSH channel or a test, connect a `Terminal`, an [`Input`](../input/Input.md) and a [`Detect`](../detect/Detect.md) to that terminal in the same way instead of using `Application`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Terminal term` | The renderer. Draw into `term.begin_frame()` and finish with `term.end_frame`. |
/// | `Input input` | The parser for the bytes that the terminal sends. |
/// | `Detect detect` | The capability detector that `open` starts. |
/// | `AppOptions options` | The options given to `open`. |
/// | `Allocator* allocator` | The allocator that `term` uses, which is the one given to `open`. The default is `nullptr`. |
/// | `u16 cols` | The window's width in cells. The default is 0. |
/// | `u16 rows` | The window's height in cells. The default is 0. |
/// | `bool ready` | Set once capability detection has finished. From then on `term.caps` is final. Until then frames are drawn as text, with images as half blocks. |
/// | `bool quitting` | Set when `quit` was called or a termination signal ended the loop. |
/// | `bool is_open` | Set while the application is open: `open` succeeded and `close` has not been called. |
/// | `u64 now_ns` | The time at which the last `wait` returned, in nanoseconds of [`console::now_ns`](../console/now_ns.md). |
/// | `u64 next_tick_ns` | The time at which the next tick is due. |
/// | `bool tick_due` | Set when a tick is due and `next` has not yet returned it. |
/// | `bool resized` | Set when the window changed size and `next` has not yet returned a `Resize`. |
/// | `bool flushed` | Set when `next` has already let `input` resolve a lone Esc since the last `wait`. The default is `true`. |
/// | `u8 bytes[4096]` | The buffer that the console's input is read into. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`open`](Application/open.md) | Takes over the terminal and starts capability detection. |
/// | [`wait`](Application/wait.md) | Sleeps until there is input, a resize, a tick or a quit request. |
/// | [`next`](Application/next.md) | Returns the next message since the last `wait`. |
/// | [`quit`](Application/quit.md) | Makes the next `wait` return `false`. |
/// | [`close`](Application/close.md) | Restores the terminal and frees `term`. |
///
/// ## Notes
///
/// Only one `Application` can be open at a time.
///
/// `close`, a failed assertion, a call to `exit()` and a termination signal all restore the terminal. While the application is open, a failed assertion restores the terminal first and then calls the assertion handler that the program had set before `open`, or the default one.
///
/// The terminal's replies to the detection queries go to `detect` and never reach the program. When detection finishes, `next` sets `ready` and passes the result to `term.set_caps`.
///
/// ## Example
///
/// ```cpp
/// tui::Application app;
/// if (app.open({.tick_ns = 33'000'000}, h)) {
///   u32 frames = 0;
///   tui::Msg msg;
///   while (app.wait()) {
///     while (app.next(msg))
///       if (msg.kind == tui::MsgKind::Key && msg.key.key == tui::Key::Esc) app.quit();
///     tui::Buffer& frame = app.term.begin_frame();
///     frame.put(0, 0, "Esc quits", tui::Style{});
///     app.term.end_frame(h);
///     ++frames;
///   }
///   app.close();
///   print("%u frames\n", frames);
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`AppOptions`](AppOptions.md) | The settings that `open` takes. |
/// | [`Terminal`](../terminal/Terminal.md) | The renderer in `term`. |
/// | [`Msg`](../msg/Msg.md) | What `next` returns. |
/// | [`oat/tui/console.h`](../console.md) | The console functions that `Application` is built on. |
struct Application {
  Terminal term;
  Input input;
  Detect detect;
  AppOptions options;
  Allocator* allocator = nullptr; // term's
  u16 cols = 0;
  u16 rows = 0;
  // Set once capability detection has finished; term.caps is final from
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

  /// @page Application/open  tui::Application::open
  /// Takes over the process's terminal. `open` switches input to raw mode through [`console::open`](../../console/open.md), then resets every member of the [`Application`](../Application.md) to its default and stores `opts` in `options`. It switches to the alternate screen, hides the cursor, turns on bracketed paste, and turns on mouse reports if `opts.mouse` is set.
  ///
  /// `open` then reads the window's size into `cols` and `rows`, starts capability detection in `detect` with the `TERM` and `COLORTERM` variables and the cell size as hints, and creates `term` from `a` with default capabilities. The first tick is due `opts.tick_ns` after `open`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `opts` | The settings: mouse reports and the tick interval. |
  /// | `a` | The allocator for `term`. It must outlive the application, because `wait` and `close` use it. |
  ///
  /// ## Return value
  ///
  /// `true` if the terminal is now the application's. `false` if `console::open` failed, which happens when standard input and output are not a terminal. The reason is then printed to standard error, and neither the terminal nor the application has changed.
  ///
  /// ## Preconditions
  ///
  /// Checks that no other `Application` is open.
  ///
  /// ## Notes
  ///
  /// `open` registers a function with `atexit` that restores the terminal, and it installs an assertion handler that restores the terminal before it calls the handler that was set before. [`close`](close.md) puts the earlier handler back.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Application app;
  /// if (!app.open({.mouse = true}, h)) {
  ///   print("not a terminal\n");
  /// } else {
  ///   OAT_ASSERT(app.is_open && !app.ready);
  ///   app.close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`close`](close.md) | Gives the terminal back. |
  /// | [`AppOptions`](../AppOptions.md) | The settings in `opts`. |
  /// | [`console::open`](../../console/open.md) | Switches the terminal to raw mode. |
  [[nodiscard]] bool open(const AppOptions& opts, Allocator& a);
  /// @page Application/wait  tui::Application::wait
  /// Sleeps until input arrives, the window changes size, a tick is due or a quit request arrives, then reads the input into `bytes` and gives the bytes to `input`. Afterwards [`next`](next.md) returns the messages that the wait produced.
  ///
  /// `wait` first takes every message that `next` has not yet returned and drops it. If [`quit`](quit.md) was called, `wait` then returns `false` at once. If the window changed to a different number of columns or rows, `wait` updates `cols` and `rows` and resizes `term`. A change of size in pixels alone produces no `Resize`.
  ///
  /// ## Return value
  ///
  /// `true` if the loop should go on. `false` once `quit` was called, a termination signal arrived or the terminal went away. When a signal or the loss of the terminal ends the loop, `wait` also sets `quitting`.
  ///
  /// ## Notes
  ///
  /// `wait` sleeps for at most 60 seconds when `options.tick_ns` is 0, and until the next tick is due otherwise. It sleeps less when `input` holds an unfinished sequence, such as a lone Esc, that must be resolved after `input.esc_timeout_ns`, or when capability detection must give up before then.
  ///
  /// `now_ns` is set to the time at which the sleep ended. When a tick falls due, the next one is due `options.tick_ns` later, or at once if the program has fallen further behind than that.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Application app;
  /// if (app.open({.tick_ns = 1'000'000'000}, h)) {
  ///   u32 seconds = 0;
  ///   tui::Msg msg;
  ///   while (seconds < 3 && app.wait())
  ///     while (app.next(msg))
  ///       if (msg.kind == tui::MsgKind::Tick) ++seconds;
  ///   app.close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next`](next.md) | Returns the messages that `wait` produced. |
  /// | [`quit`](quit.md) | Makes the next `wait` return `false`. |
  /// | [`console::wait`](../../console/wait.md) | The console call that `wait` sleeps in. |
  [[nodiscard]] bool wait();
  /// @page Application/next  tui::Application::next
  /// Writes the next message since the last [`wait`](wait.md) to `out`. `next` returns keys, mouse events and paste chunks in the order in which they arrived, then a `Resize` if the window changed size, then a `Tick` if one is due.
  ///
  /// Every message passes through `detect` first. The terminal's replies to the detection queries go to `detect` and are not returned. Once the parsed input runs out, `next` lets `input` resolve a lone Esc that has waited long enough, so that the Esc becomes a key. When detection has finished, `next` sets `ready` and passes the result to `term.set_caps` before it returns the `Resize` or the `Tick`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives the message. Read it only when `next` returns `true`. |
  ///
  /// ## Return value
  ///
  /// `true` if a message was written to `out`. `false` when there are no more messages until the next `wait`.
  ///
  /// ## Notes
  ///
  /// When `next` returns the `Resize`, `term` has already been resized to `cols` by `rows`. `next` returns at most one `Tick` after each `wait`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Application app;
  /// if (app.open({}, h)) {
  ///   tui::Msg msg;
  ///   while (app.wait()) {
  ///     while (app.next(msg)) {
  ///       if (msg.kind == tui::MsgKind::Resize) print("%u by %u\n", msg.resize.cols, msg.resize.rows);
  ///       if (msg.kind == tui::MsgKind::Key) app.quit();
  ///     }
  ///   }
  ///   app.close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Produces the messages that `next` returns. |
  /// | [`Msg`](../../msg/Msg.md) | The type of `out`. |
  bool next(Msg& out);
  /// @page Application/quit  tui::Application::quit
  /// ```cpp nocheck
  /// void quit() { quitting = true; }
  /// ```
  ///
  /// Sets `quitting`, so that the next [`wait`](wait.md) returns `false` without sleeping. The messages that [`next`](next.md) has not yet returned are dropped by that `wait`.
  ///
  /// `quit` does not restore the terminal. Call [`close`](close.md) after the loop ends.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Application app;
  /// if (app.open({}, h)) {
  ///   tui::Msg msg;
  ///   while (app.wait())
  ///     while (app.next(msg))
  ///       if (msg.kind == tui::MsgKind::Key && msg.key.key == tui::Key::Char && msg.key.codepoint == 'q')
  ///         app.quit();
  ///   OAT_ASSERT(app.quitting);
  ///   app.close();
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`wait`](wait.md) | Returns `false` after `quit`. |
  /// | [`close`](close.md) | Restores the terminal once the loop has ended. |
  void quit() { quitting = true; }
  /// @page Application/close  tui::Application::close
  /// Gives the terminal back. If the terminal uses Kitty graphics, `close` first deletes the images that the terminal holds. `close` then frees `term`, leaves the alternate screen, turns off the modes that [`open`](open.md) turned on, restores the terminal's saved state and puts back the assertion handler that was set before `open`.
  ///
  /// If a termination signal ended the loop, `close` then ends the process the way that signal would have ended it, through [`console::exit_by_signal`](../../console/exit_by_signal.md). Otherwise `close` returns, and another `Application` may be opened.
  ///
  /// `close` does nothing if the application is not open.
  ///
  /// ## Notes
  ///
  /// Do whatever must be done on the way out, such as saving a file, before calling `close`, because `close` may end the process.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// tui::Application app;
  /// if (app.open({}, h)) {
  ///   tui::Msg msg;
  ///   while (app.wait())
  ///     while (app.next(msg)) app.quit();
  ///   app.close();
  ///   OAT_ASSERT(!app.is_open);
  ///   app.close(); // does nothing
  /// }
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`open`](open.md) | Takes over the terminal. |
  /// | [`console::close`](../../console/close.md) | Restores the terminal's saved state. |
  void close();
};

} // namespace oat::tui
