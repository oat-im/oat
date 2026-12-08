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

/// @header
/// `Detect` asks the terminal what it can draw and fills in a [`Caps`](base/Caps.md) from the answers. `DetectHints` carries what is known without asking.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/detect.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/detect.h`](../../../include/oat/tui/detect.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Images and what the terminal can draw](../../guide/5-tui/08-images.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`DetectHints`](detect/DetectHints.md) | Holds what is known about the terminal before asking it. |
/// | [`Detect`](detect/Detect.md) | Writes the queries, takes the replies and decides the capabilities. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/base.h`](base.md) | `Caps`, `Graphics` and `Sink`. |
/// | [`oat/tui/input.h`](input.md) | `Input`, which turns the replies into messages. |
/// | [`oat/tui/msg.h`](msg.md) | `ReplyMsg`, the messages that `Detect::on_msg` takes. |
/// | [`oat/tui/terminal.h`](terminal.md) | `Terminal::set_caps`, which takes the result. |
/// | [`oat/tui/app.h`](app.md) | `Application`, which runs a `Detect` on the process's own terminal. |

#include "msg.h"

namespace oat::tui {

/// @page DetectHints  tui::DetectHints
/// ```cpp nocheck
/// struct DetectHints {
///   Str term;
///   Str colorterm;
///   u16 cell_w = 0;
///   u16 cell_h = 0;
/// };
/// ```
///
/// A `DetectHints` holds what is known about the terminal without querying it, usually from the environment and the operating system. [`Detect::begin`](Detect/begin.md) takes the hints and decides from them whether to send the queries at all.
///
/// Only `Detect::begin` reads the strings, so they need to stay valid only during that call.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Str term` | The value of `TERM`. A value that starts with `screen` or `tmux` skips the queries. |
/// | `Str colorterm` | The value of `COLORTERM`. The value `truecolor` or `24bit` means that the terminal has 24-bit colour. |
/// | `u16 cell_w` | The width of a cell in pixels from the operating system (`TIOCGWINSZ`) or an SSH `pty-req`, or 0 if unknown. The default is 0. |
/// | `u16 cell_h` | The height of a cell in pixels from the same sources, or 0 if unknown. The default is 0. |
///
/// ## Notes
///
/// The cell size in the hints is used only when the terminal does not report one in answer to `CSI 16 t`. A cell size of 0 or above 256 pixels in either direction, in the hints or in the terminal's reply, is ignored.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// DetectHints hints{.term = "tmux-256color", .colorterm = "truecolor", .cell_w = 9, .cell_h = 18};
/// Detect d = Detect::begin(hints, 0, to_nowhere, nullptr);
///
/// // Under tmux nothing is asked, so the hints decide everything.
/// OAT_ASSERT(d.done);
/// OAT_ASSERT(d.caps.depth == ColorDepth::TrueColor);
/// OAT_ASSERT(d.caps.cell_w == 9 && d.caps.graphics == Graphics::None);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Detect`](Detect.md) | Reads the hints and asks the terminal for the rest. |
/// | [`Caps`](../base/Caps.md) | The capabilities that detection fills in. |
struct DetectHints {
  Str term;      // TERM; screen* and tmux* skip the queries
  Str colorterm; // COLORTERM; truecolor or 24bit means 24-bit colour
  // The cell size in pixels from TIOCGWINSZ or an SSH pty-req, often 0.
  // Used when the terminal does not answer CSI 16 t. A size above 256 pixels,
  // here or in the reply, is ignored.
  u16 cell_w = 0;
  u16 cell_h = 0;
};

/// @page Detect  tui::Detect
/// A `Detect` asks the terminal what it can draw and fills in a [`Caps`](../base/Caps.md) from the answers. [`begin`](Detect/begin.md) writes three queries to the terminal in one call to a [`Sink`](../base/Sink.md): Kitty graphics support, the cell size in pixels (`CSI 16 t`) and the primary device attributes (`CSI c`, called DA1), in that order.
///
/// Terminals answer in order, and nearly all of them answer DA1, so the DA1 reply ends the wait. `timeout_ns` only matters for a terminal that answers nothing, which then gets text only.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Caps caps` | The capabilities found so far. They are final once `done` is `true`. |
/// | `bool done` | `true` once `caps` is final. The default is `false`. |
/// | `u64 timeout_ns` | How long to wait for replies, in nanoseconds. The default is one second. |
/// | `u64 start_ns` | The time given to `begin`. |
/// | `bool truecolor_hint` | `true` if `colorterm` in the hints asked for 24-bit colour. |
/// | `u16 hint_cell_w` | `cell_w` from the hints. |
/// | `u16 hint_cell_h` | `cell_h` from the hints. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`begin`](Detect/begin.md) | Writes the queries and returns a detector that waits for the answers. |
/// | [`on_msg`](Detect/on_msg.md) | Takes a message if it is a reply from the terminal. |
/// | [`poll`](Detect/poll.md) | Stops waiting once the time is up and tells whether `caps` is final. |
///
/// ## Notes
///
/// When detection finishes, `caps` is decided as follows:
///
/// | Field | Value |
/// | --- | --- |
/// | `kitty` | `true` if the terminal answered the Kitty query with `OK`. |
/// | `sixel` | `true` if the DA1 reply lists Sixel (parameter 4). |
/// | `cell_w`, `cell_h` | From the terminal's reply, or from the hints if the terminal gave none. |
/// | `graphics` | `Graphics::Kitty` if `kitty` is set; otherwise `Graphics::Sixel` if `sixel` is set and the cell size is known; otherwise `Graphics::None`. |
/// | `depth` | `ColorDepth::TrueColor` if the hints asked for it or the terminal has Kitty or Sixel graphics; otherwise `ColorDepth::Indexed256`. |
///
/// Keys that the user types while the detector waits arrive among the replies. Pass every message from [`Input`](../input/Input.md) to `on_msg` and handle the ones for which it returns `false`. Call `poll` from a timer so that a terminal that never answers does not hold up the program. Once `poll` returns `true`, give `caps` to [`Terminal::set_caps`](../terminal/Terminal/set_caps.md).
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// Detect d = Detect::begin(DetectHints{.term = "xterm-256color"}, 0, to_nowhere, nullptr);
///
/// // What a terminal with Sixel and no Kitty graphics answers.
/// const char reply[] = "\x1b[6;20;10t\x1b[?62;4c";
/// Input input;
/// input.feed(Span<const u8>(reinterpret_cast<const u8*>(reply), sizeof(reply) - 1), 0);
/// Msg msg;
/// while (input.next(msg))
///   if (!d.on_msg(msg, 0)) print("not a reply\n");
///
/// OAT_ASSERT(d.poll(0));
/// OAT_ASSERT(d.caps.graphics == Graphics::Sixel && d.caps.cell_w == 10);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`DetectHints`](DetectHints.md) | What is known before asking. |
/// | [`Caps`](../base/Caps.md) | The capabilities that detection fills in. |
/// | [`Terminal::set_caps`](../terminal/Terminal/set_caps.md) | Takes the result. |
/// | [`Application`](../app/Application.md) | Runs a `Detect` on the process's own terminal. |
struct Detect {
  Caps caps;
  bool done = false;
  u64 timeout_ns = 1000ull * 1000 * 1000;
  u64 start_ns = 0;
  bool truecolor_hint = false;
  u16 hint_cell_w = 0;
  u16 hint_cell_h = 0;

  /// @page Detect/begin  tui::Detect::begin
  /// Writes the three queries of a [`Detect`](../Detect.md) to the terminal in one call to `sink`, and returns a detector that waits for the answers.
  ///
  /// When `hints.term` starts with `screen` or `tmux`, `begin` writes nothing and returns a detector that is already done. Its `caps` then come from the hints alone: no Kitty or Sixel graphics, and the cell size of the hints if it is usable.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `hints` | What is known about the terminal without asking it. The strings are read only during this call. |
  /// | `now_ns` | The current time in nanoseconds. The timeout counts from it. |
  /// | `sink` | Receives the bytes of the queries. |
  /// | `sink_ctx` | Passed to `sink` with the bytes. |
  ///
  /// ## Return value
  ///
  /// A detector whose `done` is `false` while it waits for replies, or `true` if the queries were skipped.
  ///
  /// ## Notes
  ///
  /// The detector uses whatever clock `now_ns` comes from. Pass times from the same clock to [`on_msg`](on_msg.md) and [`poll`](poll.md).
  ///
  /// To wait longer or shorter than one second, set `timeout_ns` on the returned detector before the first call to `poll`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// u32 calls = 0;
  /// Sink counting = [](void* ctx, Span<const u8>) { ++*static_cast<u32*>(ctx); };
  ///
  /// Detect asked = Detect::begin(DetectHints{.term = "xterm-256color"}, 0, counting, &calls);
  /// OAT_ASSERT(!asked.done && calls == 1);
  ///
  /// Detect skipped = Detect::begin(DetectHints{.term = "screen"}, 0, counting, &calls);
  /// OAT_ASSERT(skipped.done && calls == 1);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`on_msg`](on_msg.md) | Takes the replies. |
  /// | [`poll`](poll.md) | Ends the wait when the time is up. |
  /// | [`DetectHints`](../DetectHints.md) | The hints that `begin` reads. |
  static Detect begin(const DetectHints& hints, u64 now_ns, Sink sink, void* sink_ctx);
  /// @page Detect/on_msg  tui::Detect::on_msg
  /// Takes `msg` if it is a reply from the terminal. A Kitty reply sets `caps.kitty`, a cell size reply sets `caps.cell_w` and `caps.cell_h`, and the DA1 reply sets `caps.sixel` and finishes detection.
  ///
  /// A reply that arrives after detection has finished, or after the timeout has passed, is taken and changes nothing. Any other message, such as a key that the user typed while the detector waits, belongs to the caller.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `msg` | A message from [`Input`](../../input/Input.md). |
  /// | `now_ns` | The current time in nanoseconds, from the clock given to `begin`. |
  ///
  /// ## Return value
  ///
  /// `true` if `msg` is a reply, which the detector takes, and `false` for any other message, which the caller handles.
  ///
  /// ## Notes
  ///
  /// A Kitty reply counts only if it carries the image id of the detector's own query. A cell size reply of 0 or above 256 pixels in either direction is ignored.
  ///
  /// `on_msg` calls [`poll`](poll.md) before it reads a reply, so a reply that comes too late finishes detection without the reply.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Detect d = Detect::begin(DetectHints{.term = "xterm"}, 0, to_nowhere, nullptr);
  ///
  /// Msg key = Msg::make_char('q');
  /// OAT_ASSERT(!d.on_msg(key, 0));   // a key belongs to the caller
  ///
  /// Msg da1;
  /// da1.kind = MsgKind::Reply;
  /// da1.reply = ReplyMsg{ReplyKind::DeviceAttributes, false, false, 0, 0, 0};
  /// OAT_ASSERT(d.on_msg(da1, 0));
  /// OAT_ASSERT(d.done && d.caps.graphics == Graphics::None);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`poll`](poll.md) | Ends the wait when no reply comes. |
  /// | [`ReplyMsg`](../../msg/ReplyMsg.md) | The replies that `on_msg` takes. |
  bool on_msg(const Msg& msg, u64 now_ns);
  /// @page Detect/poll  tui::Detect::poll
  /// Finishes detection with what has arrived so far once `timeout_ns` has passed since `begin`, and tells whether `caps` is final.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `now_ns` | The current time in nanoseconds, from the clock given to `begin`. A time earlier than the one given to `begin` never ends the wait. |
  ///
  /// ## Return value
  ///
  /// `true` once `caps` is final, which is the value of `done`.
  ///
  /// ## Notes
  ///
  /// Call `poll` from a timer so that a terminal that never answers does not hold up the program. A terminal that answers nothing gets text only: no Kitty or Sixel graphics.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Detect d = Detect::begin(DetectHints{.term = "xterm"}, 0, to_nowhere, nullptr);
  /// d.timeout_ns = 500'000'000;      // half a second
  ///
  /// OAT_ASSERT(!d.poll(100'000'000));
  /// OAT_ASSERT(d.poll(500'000'000));
  /// OAT_ASSERT(d.caps.graphics == Graphics::None);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`on_msg`](on_msg.md) | Takes the replies that end the wait early. |
  /// | [`begin`](begin.md) | Starts the wait. |
  bool poll(u64 now_ns);
};

} // namespace oat::tui
