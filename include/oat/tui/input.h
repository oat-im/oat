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
// flush() past esc_timeout_ns stops waiting: the first byte becomes Esc
// (or U+FFFD) and the rest is read again as ordinary input. A lone ESC plus
// one byte (ESC [, ESC O, ESC P...) becomes Alt plus that key instead.
//
// Nothing allocates, and every sequence is bounded: a CSI longer than 64
// bytes or a string (DCS, OSC, APC, SOS, PM) longer than 256 is skipped
// through its end and produces nothing. If the end never comes, flush() ends
// the skip the same way: esc_timeout_ns after its last byte, input is read
// normally again. A paste has no timeout: it lasts until its end marker, since
// a timeout would turn the rest of a slow paste into keys.
#pragma once

/// @header
/// `Input` turns the bytes a terminal sends into [messages](msg.md): keys, mouse events, paste chunks and replies to queries. It reads no file and no device, because the caller hands it the bytes.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/input.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/input.h`](../../../include/oat/tui/input.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Other terminals: tests, sockets and sinks](../../guide/5-tui/09-beyond-the-console.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::Input`](input/Input.md) | A parser from terminal bytes to messages. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::Input::Mode`](input/Input/Mode.md) | Names what the parser is in the middle of. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/msg.h`](msg.md) | `Msg` and the key codes. |
/// | [`oat/tui/detect.h`](detect.md) | `Detect`, which takes the reply messages. |
/// | [`oat/tui/app.h`](app.md) | `Application`, which feeds an `Input` from the process's own terminal. |
/// | [`oat/tui/terminal.h`](terminal.md) | `enter`, which turns on bracketed paste and mouse reports. |

#include "msg.h"

namespace oat::tui {

/// @page Input  tui::Input
/// An `Input` turns the bytes that one terminal sends into [messages](../msg/Msg.md): key presses, mouse events, paste chunks and replies to queries. It reads no file and no device, because the caller hands it the bytes. Call [`feed`](Input/feed.md) with each block of bytes that arrives, then call [`next`](Input/next.md) until it returns `false`. From a timer, call [`flush`](Input/flush.md) and then `next` in the same way, so that a lone Esc key is not held forever.
///
/// A sequence that is cut off at the end of a block, such as a lone `ESC`, half of a UTF-8 character or a CSI sequence split by a read, waits in the fixed buffer `pending` for the next `feed`. Once the sequence has waited `esc_timeout_ns`, `flush` stops waiting for the rest of it.
///
/// An `Input` is ready to use when it is default-constructed. It owns no memory, and nothing in it allocates.
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Mode`](Input/Mode.md) | Names what the parser is in the middle of. |
///
/// ## Data members
///
/// ### Constants
///
/// | Member | Description |
/// | --- | --- |
/// | `static constexpr u32 PENDING` | The size of `pending`, 260: the longest unfinished sequence, with room to finish it. |
/// | `static constexpr u32 MAX_CSI` | The longest CSI sequence that is read, 64 bytes. A longer one is skipped through its end and produces nothing. |
/// | `static constexpr u32 MAX_STRING` | The longest string sequence (DCS, OSC, APC, SOS or PM) that is read, 256 bytes. A longer one is skipped through its end and produces nothing. |
/// | `static constexpr u32 MAX_PARAMS` | The most parameters that a CSI sequence may have, 16. A key or mouse sequence with more produces nothing. |
///
/// ### Settings
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 esc_timeout_ns` | How long, in nanoseconds, an unfinished sequence waits for its next byte before `flush` resolves it. The default is `50ull * 1000 * 1000`, which is 50 ms. Raise it for input that comes over a network. |
/// | `u32 paste_cap` | The most bytes of one paste that are delivered. The rest are dropped, and the last chunk has `truncated` set. The default is `64 * 1024`. |
///
/// ### State
///
/// These members are the parser's state. They are public so that the struct is plain data. The caller reads and writes none of them, and each starts at zero, `false` or `Mode::Normal`.
///
/// | Member | Description |
/// | --- | --- |
/// | `const u8* in` | The bytes of the current feed. |
/// | `u32 in_len` | The number of bytes in the current feed. |
/// | `u32 in_pos` | How far `next` has read into the current feed. |
/// | `u64 feed_ns` | The time given to the current feed. |
/// | `bool draining` | `true` from `feed`, or from a `flush` that has bytes to resolve, until `next` returns `false`. |
/// | `bool forcing` | `true` while `flush` is resolving the pending bytes. |
/// | `Mode mode` | What the parser is in the middle of, a [`Mode`](Input/Mode.md). |
/// | `bool skip_esc` | While a string is skipped, the last feed ended with `ESC`. |
/// | `bool skip_bel` | The string being skipped is an OSC, which a BEL byte also ends. |
/// | `u64 skip_ns` | When the sequence being skipped last received a byte. |
/// | `u8 pending[PENDING]` | The unfinished sequence from an earlier feed. |
/// | `u32 pending_len` | The number of bytes in `pending`. |
/// | `u64 pending_ns` | When `pending` last received a byte. |
/// | `u8 hold_len` | During a paste, how many bytes of the end marker the last feed ended with. |
/// | `u32 paste_total` | The bytes of the current paste delivered so far. |
/// | `bool paste_truncated` | The current paste has dropped bytes past `paste_cap`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`feed`](Input/feed.md) | Hands the parser the next block of bytes. |
/// | [`next`](Input/next.md) | Writes the next message and returns `true`, or returns `false` when the bytes are used up. |
/// | [`flush`](Input/flush.md) | Resolves a sequence that has waited `esc_timeout_ns`. |
/// | [`has_pending`](Input/has_pending.md) | Tests whether an unfinished sequence waits for more bytes. |
///
/// ## Notes
///
/// Every sequence has a bounded length. A CSI sequence longer than `MAX_CSI` bytes, or a string longer than `MAX_STRING`, is skipped through its end and produces no message. If the end of a skipped sequence never comes, `flush` ends the skip once `esc_timeout_ns` has passed since its last byte, and input is read normally again.
///
/// A bracketed paste has no timeout. The parser stays in `Mode::Paste` until the end marker arrives, because a timeout would turn the rest of a slow paste into key presses.
///
/// Mouse events are read in the SGR format (`CSI < ... M` and `m`), which is the format that [`enter`](../terminal/enter.md) asks for. Sequences that the parser does not know are dropped.
///
/// [`Detect`](../detect/Detect.md) takes the reply messages. Pass each message to [`Detect::on_msg`](../detect/Detect/on_msg.md) first and handle it only if that returns `false`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Input input;
/// const char typed[] = "hi\x1b[A\x1b";      // h, i, the up arrow, then a lone Esc
/// input.feed(Span<const u8>(reinterpret_cast<const u8*>(typed), sizeof(typed) - 1), 0);
///
/// Msg msg;
/// while (input.next(msg)) {
///   if (msg.key.key == Key::Char) print("char %c\n", msg.key.codepoint);
///   else if (msg.key.key == Key::Up) print("up\n");
/// }
///
/// // The Esc might start a sequence, so it waits until the timeout has passed.
/// OAT_ASSERT(input.has_pending());
/// input.flush(input.esc_timeout_ns);
/// while (input.next(msg))
///   if (msg.key.key == Key::Esc) print("esc\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Msg`](../msg/Msg.md) | The messages that `next` writes. |
/// | [`Application`](../app/Application.md) | Feeds an `Input` from the process's own terminal. |
/// | [`enter`](../terminal/enter.md) | Turns on bracketed paste and mouse reports. |
struct Input {
  static constexpr u32 PENDING = 260; // the longest unfinished sequence, plus room to finish it
  static constexpr u32 MAX_CSI = 64;
  static constexpr u32 MAX_STRING = 256;
  static constexpr u32 MAX_PARAMS = 16;

  /// @page Input/Mode  tui::Input::Mode
  /// Names what an [`Input`](../Input.md) is in the middle of. The parser keeps its mode in `Input::mode`, and the caller does not set it.
  ///
  /// ## Enumerators
  ///
  /// | Enumerator | Description |
  /// | --- | --- |
  /// | `Normal` | Reading keys and sequences. |
  /// | `Paste` | Inside a bracketed paste, reading until the end marker `CSI 201~`. |
  /// | `SkipCsi` | Skipping the rest of a CSI sequence longer than `MAX_CSI`. |
  /// | `SkipString` | Skipping the rest of a string sequence longer than `MAX_STRING`. |
  ///
  /// ## Notes
  ///
  /// [`has_pending`](has_pending.md) returns `true` in `SkipCsi` and `SkipString`, because [`flush`](flush.md) ends a skip whose end never comes.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Input input;
  /// const char start[] = "\x1b[200~abc";       // a paste that has not ended yet
  /// input.feed(Span<const u8>(reinterpret_cast<const u8*>(start), sizeof(start) - 1), 0);
  /// Msg msg;
  /// while (input.next(msg)) {}
  /// OAT_ASSERT(input.mode == Input::Mode::Paste);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Input`](../Input.md) | The parser that has the mode. |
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

  /// @page Input/feed  tui::Input::feed
  /// Hands the parser the next block of bytes that the terminal sent, received at the time `now_ns`. `feed` reads none of the bytes itself. Call [`next`](next.md) until it returns `false` to read them.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bytes` | The bytes, in the order in which they arrived. They must stay valid until `next` returns `false`. The function does not copy them, except for an unfinished sequence at the end, which `next` copies into `pending`. |
  /// | `now_ns` | The time at which the bytes arrived, in nanoseconds, from the clock that the caller also gives to [`flush`](flush.md). |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `next` has returned `false` since the last `feed` or `flush`. Asserts that `bytes.size()` fits in a `u32`.
  ///
  /// ## Notes
  ///
  /// A [`PasteMsg`](../../msg/PasteMsg.md) that `next` wrote is valid only until the next call to `feed`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Input input;
  /// const u8 bytes[] = {'o', 'k'};
  /// input.feed(Span<const u8>(bytes, 2), 0);
  ///
  /// Msg msg;
  /// u32 count = 0;
  /// while (input.next(msg)) ++count;
  /// OAT_ASSERT(count == 2);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`next`](next.md) | Reads the messages from the bytes. |
  /// | [`flush`](flush.md) | Resolves what the bytes left unfinished. |
  void feed(Span<const u8> bytes, u64 now_ns);
  /// @page Input/next  tui::Input::next
  /// Reads the next message from the bytes given to [`feed`](feed.md), or from the pending bytes that [`flush`](flush.md) resolves. A sequence that is cut off at the end of the bytes is copied into `pending` to wait for the next feed, and produces no message yet. Sequences that the parser does not know, and sequences that are too long, produce no message and are passed over.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `out` | Receives the message. It is written only when the function returns `true`. |
  ///
  /// ## Return value
  ///
  /// `true` if a message was written to `out`, and `false` once the bytes are used up. Call `next` until it returns `false` before the next call to `feed` or `flush`.
  ///
  /// ## Notes
  ///
  /// `next` makes messages of the kinds `MsgKind::Key`, `MsgKind::Mouse`, `MsgKind::Paste` and `MsgKind::Reply`. The pages of [`Key`](../../msg/Key.md), [`KeyMsg`](../../msg/KeyMsg.md), [`MouseMsg`](../../msg/MouseMsg.md) and [`ReplyKind`](../../msg/ReplyKind.md) list the bytes each is read from.
  ///
  /// Inside a bracketed paste, which starts with `CSI 200~`, `next` writes the paste bytes as [`PasteMsg`](../../msg/PasteMsg.md) chunks as they arrive, and a last chunk, which may be empty, when the end marker `CSI 201~` arrives. Bytes past `paste_cap` are dropped.
  ///
  /// `ESC` followed by a key that has no sequence of its own, such as `ESC x`, is that key with `mod::Alt`. Two `ESC` bytes in a row are `Key::Esc` followed by whatever the second `ESC` starts.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Input input;
  /// const char typed[] = "\x1b[1;5C\x1b[<0;5;3M";   // Ctrl+Right, then a left click at cell 4,2
  /// input.feed(Span<const u8>(reinterpret_cast<const u8*>(typed), sizeof(typed) - 1), 0);
  ///
  /// Msg msg;
  /// OAT_ASSERT(input.next(msg) && msg.key.key == Key::Right && msg.key.mods == mod::Ctrl);
  /// OAT_ASSERT(input.next(msg) && msg.kind == MsgKind::Mouse && msg.mouse.x == 4 && msg.mouse.y == 2);
  /// OAT_ASSERT(!input.next(msg));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`feed`](feed.md) | Gives the parser the bytes. |
  /// | [`Msg`](../../msg/Msg.md) | The message that `next` writes. |
  bool next(Msg& out);
  /// @page Input/flush  tui::Input::flush
  /// Resolves an unfinished sequence that has waited at least `esc_timeout_ns` for its next byte. Call [`next`](next.md) until it returns `false` afterwards, which reads the messages that the resolved bytes make. Call `flush` from a timer, so that a lone Esc key is not held forever.
  ///
  /// The resolved sequence is read as follows. Its first byte becomes `Key::Esc`, or the character U+FFFD if the first byte starts a broken UTF-8 character, and the bytes after it are read again as ordinary input. A lone `ESC` followed by one printable byte (`ESC [`, `ESC O`, `ESC P` and so on) becomes that character with `mod::Alt` instead.
  ///
  /// While a sequence that is too long is skipped, `flush` ends the skip once `esc_timeout_ns` has passed since the skipped sequence last received a byte, and input is read normally again. During a bracketed paste, `flush` does nothing.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `now_ns` | The time now, in nanoseconds, from the same clock as the times given to [`feed`](feed.md). A time before the last byte arrived resolves nothing. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that `next` has returned `false` since the last `feed` or `flush`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Input input;
  /// const char typed[] = "\x1b[";             // ESC [ with nothing after it
  /// input.feed(Span<const u8>(reinterpret_cast<const u8*>(typed), 2), 1000);
  /// Msg msg;
  /// while (input.next(msg)) {}
  ///
  /// input.flush(1000 + input.esc_timeout_ns);
  /// OAT_ASSERT(input.next(msg) && msg.key.codepoint == '[' && msg.key.mods == mod::Alt);
  /// OAT_ASSERT(!input.next(msg));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`has_pending`](has_pending.md) | Tests whether `flush` has something to resolve. |
  /// | [`Msg::make_tick`](../../msg/Msg/make_tick.md) | Makes the tick message from whose handler `flush` is called. |
  void flush(u64 now_ns);
  /// @page Input/has_pending  tui::Input::has_pending
  /// Tests whether an unfinished sequence waits for more bytes, which is when [`flush`](flush.md) has something to resolve. A sequence that is being skipped because it is too long also counts.
  ///
  /// ## Return value
  ///
  /// `true` if `pending` holds bytes, or if `mode` is `Mode::SkipCsi` or `Mode::SkipString`.
  ///
  /// ## Notes
  ///
  /// A caller that sees `true` should wake within `esc_timeout_ns` to call `flush`. A caller that sees `false` can wait for the next bytes with no timeout.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Input input;
  /// const u8 half[] = {0xc3};                 // the first byte of a two-byte UTF-8 character
  /// input.feed(Span<const u8>(half, 1), 0);
  /// Msg msg;
  /// while (input.next(msg)) {}
  /// OAT_ASSERT(input.has_pending());
  ///
  /// const u8 rest[] = {0xa9};
  /// input.feed(Span<const u8>(rest, 1), 10);
  /// OAT_ASSERT(input.next(msg) && msg.key.codepoint == 0xe9);   // é
  /// OAT_ASSERT(!input.next(msg) && !input.has_pending());
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`flush`](flush.md) | Resolves the waiting sequence. |
  bool has_pending() const {
    return pending_len > 0 || mode == Mode::SkipCsi || mode == Mode::SkipString;
  }
};

} // namespace oat::tui
