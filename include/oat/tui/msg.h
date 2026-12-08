// oat/tui/msg.h - the messages an application's update loop switches on.
//
// Input (input.h) turns terminal bytes into key, mouse, paste and reply
// messages. Resize, tick and user messages are made by the caller, which
// knows the window size and the time.
#pragma once

/// @header
/// `Msg` is one message for an application's update function: a key, a mouse event, a resize, a tick, part of a paste, a reply from the terminal or a message of the application's own. The header also declares the key codes, the mouse kinds and the modifier bits.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/msg.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/msg.h`](../../../include/oat/tui/msg.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Keys, mouse and messages](../../guide/5-tui/06-input.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::Msg`](msg/Msg.md) | One message of any kind. |
/// | [`tui::KeyMsg`](msg/KeyMsg.md) | A key press. |
/// | [`tui::MouseMsg`](msg/MouseMsg.md) | A click, a release, a movement or a turn of the wheel. |
/// | [`tui::ResizeMsg`](msg/ResizeMsg.md) | The new size of the window. |
/// | [`tui::TickMsg`](msg/TickMsg.md) | The time of a timer tick. |
/// | [`tui::PasteMsg`](msg/PasteMsg.md) | One chunk of a bracketed paste. |
/// | [`tui::ReplyMsg`](msg/ReplyMsg.md) | The terminal's answer to a query. |
/// | [`tui::UserMsg`](msg/UserMsg.md) | A message that the application makes for itself. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::mod::Shift`, `tui::mod::Alt`, `tui::mod::Ctrl`](msg/Shift.md) | The modifier bits of a key press or a mouse event. |
///
/// ## Enumerations
///
/// | Name | Description |
/// | --- | --- |
/// | [`tui::MsgKind`](msg/MsgKind.md) | Names which member of a `Msg` holds the message. |
/// | [`tui::Key`](msg/Key.md) | Names the key of a key press. |
/// | [`tui::MouseKind`](msg/MouseKind.md) | Names what the mouse did. |
/// | [`tui::MouseButton`](msg/MouseButton.md) | Names the mouse button. |
/// | [`tui::ReplyKind`](msg/ReplyKind.md) | Names the query that a reply answers. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/input.h`](input.md) | `Input`, which makes messages from the terminal's bytes. |
/// | [`oat/tui/app.h`](app.md) | `Application`, which delivers messages from the process's own terminal. |
/// | [`oat/tui/detect.h`](detect.md) | `Detect`, which takes the reply messages. |
/// | [`oat/tui/base.h`](base.md) | The types every part of oat::tui shares. |

#include "base.h"

namespace oat::tui {

/// @page MsgKind  tui::MsgKind
/// Names the kind of a [`Msg`](Msg.md). The kind is also the name of the member of `Msg` that holds the message, so a `Msg` whose `kind` is `MsgKind::Mouse` keeps its event in `mouse`. Read only the member that `kind` names.
///
/// [`Input`](../input/Input.md) makes key, mouse, paste and reply messages from the bytes a terminal sends. The caller makes resize, tick and user messages, because the caller knows the window size and the time.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Key` | A key press, held in `key`, a [`KeyMsg`](KeyMsg.md). `Input` makes it. |
/// | `Mouse` | A mouse event, held in `mouse`, a [`MouseMsg`](MouseMsg.md). `Input` makes it. |
/// | `Resize` | The window changed size. The new size is held in `resize`, a [`ResizeMsg`](ResizeMsg.md). The caller makes it. |
/// | `Tick` | A timer fired. The time is held in `tick`, a [`TickMsg`](TickMsg.md). The caller makes it. |
/// | `Paste` | One chunk of a bracketed paste, held in `paste`, a [`PasteMsg`](PasteMsg.md). `Input` makes it. |
/// | `Reply` | The terminal answered a query. The answer is held in `reply`, a [`ReplyMsg`](ReplyMsg.md). `Input` makes it. |
/// | `User` | A message of the application's own, held in `user`, a [`UserMsg`](UserMsg.md). The caller makes it. |
///
/// ## Notes
///
/// A default-constructed `Msg` has the kind `Key`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg m = Msg::make_resize(120, 40);
/// switch (m.kind) {
/// case MsgKind::Key: print("key\n"); break;
/// case MsgKind::Resize: print("%u by %u\n", m.resize.cols, m.resize.rows); break;   // 120 by 40
/// default: break;
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Msg`](Msg.md) | The message that carries the kind. |
enum class MsgKind : u8 { Key, Mouse, Resize, Tick, Paste, Reply, User };

/// @page Key  tui::Key
/// Names the key of a [`KeyMsg`](KeyMsg.md). Every character, printable or typed with Ctrl, is `Key::Char` with the character in `KeyMsg::codepoint`. The other enumerators are the keys that have no character.
///
/// ## Enumerators
///
/// The second column lists the bytes that [`Input`](../input/Input.md) reads as each key, where a terminal sends more than one form. `CSI` is the two bytes `ESC [` and `SS3` is the two bytes `ESC O`.
///
/// | Enumerator | Bytes | Description |
/// | --- | --- | --- |
/// | `Char` | the character's UTF-8 bytes, or a control byte | A character. `codepoint` holds it. |
/// | `Enter` | `0x0D` | Enter or Return. |
/// | `Tab` | `0x09`, or `CSI Z` for Shift+Tab | Tab. |
/// | `Backspace` | `0x7F` or `0x08` | Backspace. |
/// | `Esc` | `ESC` on its own | Escape. |
/// | `Up` | `CSI A`, `SS3 A` | The up arrow. |
/// | `Down` | `CSI B`, `SS3 B` | The down arrow. |
/// | `Left` | `CSI D`, `SS3 D` | The left arrow. |
/// | `Right` | `CSI C`, `SS3 C` | The right arrow. |
/// | `Home` | `CSI H`, `SS3 H`, `CSI 1~`, `CSI 7~` | Home. |
/// | `End` | `CSI F`, `SS3 F`, `CSI 4~`, `CSI 8~` | End. |
/// | `PageUp` | `CSI 5~` | Page Up. |
/// | `PageDown` | `CSI 6~` | Page Down. |
/// | `Insert` | `CSI 2~` | Insert. |
/// | `Delete` | `CSI 3~` | Delete, the key that removes the character after the cursor. |
/// | `F1` | `SS3 P`, `CSI P`, `CSI 11~` | Function key 1. |
/// | `F2` | `SS3 Q`, `CSI Q`, `CSI 12~` | Function key 2. |
/// | `F3` | `SS3 R`, `CSI R`, `CSI 13~` | Function key 3. |
/// | `F4` | `SS3 S`, `CSI S`, `CSI 14~` | Function key 4. |
/// | `F5` | `CSI 15~` | Function key 5. |
/// | `F6` | `CSI 17~` | Function key 6. |
/// | `F7` | `CSI 18~` | Function key 7. |
/// | `F8` | `CSI 19~` | Function key 8. |
/// | `F9` | `CSI 20~` | Function key 9. |
/// | `F10` | `CSI 21~` | Function key 10. |
/// | `F11` | `CSI 23~` | Function key 11. |
/// | `F12` | `CSI 24~` | Function key 12. |
///
/// ## Notes
///
/// A key sent with a modifier parameter, such as `CSI 1;5A` for Ctrl+Up or `SS3 5A`, gets the matching [`mod`](Shift.md) bits in `KeyMsg::mods`. Only Shift, Alt and Ctrl are read from the parameter; other modifiers in it are dropped. A key that follows a lone `ESC`, such as `ESC x`, gets `mod::Alt`.
///
/// The table on the [`KeyMsg`](KeyMsg.md) page lists which `Key` each Ctrl combination arrives as.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg up = Msg::make_key(Key::Up, mod::Shift);
/// Msg q = Msg::make_char('q');
///
/// OAT_ASSERT(up.key.key == Key::Up && up.key.codepoint == 0);
/// OAT_ASSERT(q.key.key == Key::Char && q.key.codepoint == 'q');
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`KeyMsg`](KeyMsg.md) | The message that carries the key. |
/// | [`Msg::make_key`](Msg/make_key.md) | Makes a key message. |
enum class Key : u8 {
  Char, // codepoint holds the character
  Enter,
  Tab,
  Backspace,
  Esc,
  Up,
  Down,
  Left,
  Right,
  Home,
  End,
  PageUp,
  PageDown,
  Insert,
  Delete,
  F1,
  F2,
  F3,
  F4,
  F5,
  F6,
  F7,
  F8,
  F9,
  F10,
  F11,
  F12,
};

// Modifier bits for KeyMsg::mods and MouseMsg::mods.
namespace mod {
/// @page Shift  tui::mod::Shift, tui::mod::Alt, tui::mod::Ctrl
/// ```cpp nocheck
/// namespace mod {
/// inline constexpr u8 Shift = 1;
/// inline constexpr u8 Alt = 2;
/// inline constexpr u8 Ctrl = 4;
/// } // namespace mod
/// ```
///
/// The modifier bits of [`KeyMsg::mods`](KeyMsg.md) and [`MouseMsg::mods`](MouseMsg.md). Each bit is set when its key was held. Test one bit with `&`, and combine bits with `|`.
///
/// | Constant | Description |
/// | --- | --- |
/// | `mod::Shift` | Shift was held. |
/// | `mod::Alt` | Alt was held. On a Mac keyboard, the key is Option. |
/// | `mod::Ctrl` | Ctrl was held. |
///
/// ## Notes
///
/// A shifted character arrives as itself (`'A'`) without `mod::Shift`. A key that has no character, such as `Key::Tab` or an arrow, carries `mod::Shift` when Shift was held.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg m = Msg::make_char('s', mod::Ctrl | mod::Shift);
/// OAT_ASSERT(m.key.mods & mod::Ctrl);
/// OAT_ASSERT(!(m.key.mods & mod::Alt));
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`KeyMsg`](KeyMsg.md) | A key press and the bits held with it. |
/// | [`MouseMsg`](MouseMsg.md) | A mouse event and the bits held with it. |
inline constexpr u8 Shift = 1;
inline constexpr u8 Alt = 2;
inline constexpr u8 Ctrl = 4;
} // namespace mod

/// @page KeyMsg  tui::KeyMsg
/// A `KeyMsg` is one key press, held in `Msg::key` when the kind of the [`Msg`](Msg.md) is `MsgKind::Key`. A character arrives as `Key::Char` with the character in `codepoint`. A shifted character arrives as itself (`'A'`), without `mod::Shift`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Key key` | The key, a [`Key`](Key.md). |
/// | `u8 mods` | The modifier bits held with the key: [`mod::Shift`, `mod::Alt` and `mod::Ctrl`](Shift.md). |
/// | `u32 codepoint` | The Unicode code point of the character when `key` is `Key::Char`, and 0 for every other key. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](KeyMsg/operators.md) | Compares two key presses member by member. |
///
/// ## Notes
///
/// [`Input`](../input/Input.md) reads control keys as follows:
///
/// | Keys | Message |
/// | --- | --- |
/// | Ctrl with a letter | `Key::Char` with the lowercase letter and `mod::Ctrl`. |
/// | Ctrl+Space | `Key::Char` with `' '` and `mod::Ctrl`. |
/// | Ctrl+`\`, Ctrl+`]`, Ctrl+`^`, Ctrl+`_` | `Key::Char` with that character and `mod::Ctrl`. |
/// | Ctrl+H | `Key::Backspace`, because the terminal sends the same byte for both. |
/// | Ctrl+I | `Key::Tab`, for the same reason. |
/// | Ctrl+M | `Key::Enter`, for the same reason. |
/// | Ctrl+[ | `Key::Esc`, for the same reason. |
/// | Shift+Tab | `Key::Tab` with `mod::Shift`. |
/// | Alt with a key | The key with `mod::Alt` added. |
///
/// A byte that is not valid UTF-8 arrives as `Key::Char` with the code point U+FFFD.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg m = Msg::make_char('c', mod::Ctrl);
/// const KeyMsg& k = m.key;
/// if (k.key == Key::Char && k.codepoint == 'c' && (k.mods & mod::Ctrl))
///   print("Ctrl+C\n");
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Key`](Key.md) | The keys and the bytes each is read from. |
/// | [`Msg::make_key`](Msg/make_key.md) | Makes a key message. |
/// | [`Msg::make_char`](Msg/make_char.md) | Makes a key message for a character. |
struct KeyMsg {
  Key key;
  u8 mods;
  u32 codepoint; // 0 unless key is Char

  /// @page KeyMsg/operators  tui::KeyMsg::operator==
  /// Compares two [`KeyMsg`](../KeyMsg.md) values member by member: `key`, `mods` and `codepoint`.
  ///
  /// ## Return value
  ///
  /// `true` if all three members are equal.
  ///
  /// ## Notes
  ///
  /// Two presses of the same key with different modifiers are not equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// KeyMsg a = Msg::make_char('x').key;
  /// KeyMsg b = Msg::make_char('x', mod::Alt).key;
  /// OAT_ASSERT(a == Msg::make_char('x').key);
  /// OAT_ASSERT(!(a == b));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Msg::make_char`](../Msg/make_char.md) | Makes a key message to compare with. |
  friend constexpr bool operator==(const KeyMsg&, const KeyMsg&) = default;
};

/// @page MouseKind  tui::MouseKind
/// Names what the mouse did in a [`MouseMsg`](MouseMsg.md).
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Press` | A button went down. |
/// | `Release` | A button came up. |
/// | `Motion` | The mouse moved, with or without a button held. `button` is the button held, or `MouseButton::None`. |
/// | `WheelUp` | The wheel turned up. `button` is `MouseButton::None`. |
/// | `WheelDown` | The wheel turned down. `button` is `MouseButton::None`. |
///
/// ## Notes
///
/// A horizontal wheel produces no message.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// MouseMsg m{MouseKind::WheelDown, MouseButton::None, 0, 10, 4};
/// int scroll = 0;
/// if (m.kind == MouseKind::WheelUp) scroll -= 3;
/// if (m.kind == MouseKind::WheelDown) scroll += 3;
/// OAT_ASSERT(scroll == 3);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`MouseButton`](MouseButton.md) | Which button the event is about. |
/// | [`MouseMsg`](MouseMsg.md) | The message that carries the kind. |
enum class MouseKind : u8 { Press, Release, Motion, WheelUp, WheelDown };
/// @page MouseButton  tui::MouseButton
/// Names the button of a [`MouseMsg`](MouseMsg.md).
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `Left` | The left button. |
/// | `Middle` | The middle button. |
/// | `Right` | The right button. |
/// | `None` | No button: a turn of the wheel, or movement with no button held. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// MouseMsg m{MouseKind::Press, MouseButton::Right, 0, 3, 7};
/// if (m.kind == MouseKind::Press && m.button == MouseButton::Right)
///   print("menu at %u,%u\n", m.x, m.y);          // menu at 3,7
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`MouseKind`](MouseKind.md) | What the mouse did. |
/// | [`MouseMsg`](MouseMsg.md) | The message that carries the button. |
enum class MouseButton : u8 { Left, Middle, Right, None };

/// @page MouseMsg  tui::MouseMsg
/// A `MouseMsg` is one mouse event at a cell of the window, held in `Msg::mouse` when the kind of the [`Msg`](Msg.md) is `MsgKind::Mouse`. The terminal sends mouse events only after it has been told to, which [`enter`](../terminal/enter.md) does when its `mouse` argument is `true`.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `MouseKind kind` | What happened, a [`MouseKind`](MouseKind.md). |
/// | `MouseButton button` | The button, a [`MouseButton`](MouseButton.md). `MouseButton::None` for the wheel and for movement with no button held. |
/// | `u8 mods` | The modifier bits held: [`mod::Shift`, `mod::Alt` and `mod::Ctrl`](Shift.md). |
/// | `u16 x` | The cell's column, counted from 0. |
/// | `u16 y` | The cell's row, counted from 0. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](MouseMsg/operators.md) | Compares two mouse events member by member. |
///
/// ## Notes
///
/// [`Input`](../input/Input.md) reads mouse events in the SGR format (`CSI < b;x;y M` for a press and `m` for a release), which is the format that `enter` asks for. The terminal counts columns and rows from 1, and `Input` subtracts 1.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// MouseMsg m{MouseKind::Press, MouseButton::Left, mod::Shift, 12, 3};
/// if (m.kind == MouseKind::Press && m.button == MouseButton::Left && (m.mods & mod::Shift))
///   print("shift-click at column %u, row %u\n", m.x, m.y);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`MouseKind`](MouseKind.md) | What the mouse did. |
/// | [`MouseButton`](MouseButton.md) | Which button. |
/// | [`enter`](../terminal/enter.md) | Turns mouse reports on. |
struct MouseMsg {
  MouseKind kind;
  MouseButton button; // None for motion with no button held and for the wheel
  u8 mods;
  u16 x; // cell column, from 0
  u16 y; // cell row, from 0

  /// @page MouseMsg/operators  tui::MouseMsg::operator==
  /// Compares two [`MouseMsg`](../MouseMsg.md) values member by member: `kind`, `button`, `mods`, `x` and `y`.
  ///
  /// ## Return value
  ///
  /// `true` if all five members are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// MouseMsg press{MouseKind::Press, MouseButton::Left, 0, 4, 2};
  /// MouseMsg release{MouseKind::Release, MouseButton::Left, 0, 4, 2};
  /// OAT_ASSERT(press == (MouseMsg{MouseKind::Press, MouseButton::Left, 0, 4, 2}));
  /// OAT_ASSERT(!(press == release));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`MouseMsg`](../MouseMsg.md) | The type compared. |
  friend constexpr bool operator==(const MouseMsg&, const MouseMsg&) = default;
};

/// @page ResizeMsg  tui::ResizeMsg
/// A `ResizeMsg` holds the new size of the window in cells. It is held in `Msg::resize` when the kind of the [`Msg`](Msg.md) is `MsgKind::Resize`. The caller makes it with [`Msg::make_resize`](Msg/make_resize.md), because only the caller knows the window size. [`Application`](../app/Application.md) makes it for the process's own terminal.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u16 cols` | The window's width in cells. |
/// | `u16 rows` | The window's height in cells. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](ResizeMsg/operators.md) | Compares two sizes member by member. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg m = Msg::make_resize(80, 24);
/// OAT_ASSERT(m.kind == MsgKind::Resize);
/// print("%u columns, %u rows\n", m.resize.cols, m.resize.rows);   // 80 columns, 24 rows
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Msg::make_resize`](Msg/make_resize.md) | Makes a resize message. |
struct ResizeMsg {
  u16 cols;
  u16 rows;

  /// @page ResizeMsg/operators  tui::ResizeMsg::operator==
  /// Compares two [`ResizeMsg`](../ResizeMsg.md) values member by member: `cols` and `rows`.
  ///
  /// ## Return value
  ///
  /// `true` if both members are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// ResizeMsg last{80, 24};
  /// Msg m = Msg::make_resize(80, 24);
  /// if (m.resize == last) print("same size\n");
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ResizeMsg`](../ResizeMsg.md) | The type compared. |
  friend constexpr bool operator==(const ResizeMsg&, const ResizeMsg&) = default;
};

/// @page TickMsg  tui::TickMsg
/// A `TickMsg` holds the time of a timer tick. It is held in `Msg::tick` when the kind of the [`Msg`](Msg.md) is `MsgKind::Tick`. The caller makes it with [`Msg::make_tick`](Msg/make_tick.md), because only the caller knows the time. [`Application`](../app/Application.md) makes it for the process's own terminal.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u64 now_ns` | The time of the tick in nanoseconds, from the clock that the caller uses. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](TickMsg/operators.md) | Compares the times of two ticks. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg m = Msg::make_tick(2'000'000'000);
/// OAT_ASSERT(m.kind == MsgKind::Tick);
/// print("%u ms\n", m.tick.now_ns / 1'000'000);   // 2000 ms
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Msg::make_tick`](Msg/make_tick.md) | Makes a tick message. |
struct TickMsg {
  u64 now_ns;

  /// @page TickMsg/operators  tui::TickMsg::operator==
  /// Compares two [`TickMsg`](../TickMsg.md) values by `now_ns`.
  ///
  /// ## Return value
  ///
  /// `true` if the two ticks have the same time.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// TickMsg a = Msg::make_tick(500).tick;
  /// OAT_ASSERT(a == TickMsg{500});
  /// OAT_ASSERT(!(a == TickMsg{501}));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`TickMsg`](../TickMsg.md) | The type compared. |
  friend constexpr bool operator==(const TickMsg&, const TickMsg&) = default;
};

/// @page PasteMsg  tui::PasteMsg
/// A `PasteMsg` is one chunk of a bracketed paste, which is text that the user pasted into the terminal. It is held in `Msg::paste` when the kind of the [`Msg`](Msg.md) is `MsgKind::Paste`. A paste arrives as any number of chunks. The last chunk has `last` set and may be empty.
///
/// The bytes are those that the terminal sent. Nothing checks that they are valid UTF-8.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `const u8* data` | The chunk's bytes. They are valid until the next call to [`Input::feed`](../input/Input/feed.md). |
/// | `u32 len` | The number of bytes in the chunk. |
/// | `bool last` | `true` on the final chunk of the paste. |
/// | `bool truncated` | `true` on the final chunk if bytes past [`Input::paste_cap`](../input/Input.md) were dropped. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`bytes`](PasteMsg/bytes.md) | Returns the chunk as a span of bytes. |
/// | [`str`](PasteMsg/str.md) | Returns the chunk as a string view. |
///
/// ## Notes
///
/// Copy the bytes before the next call to `Input::feed` if they are needed later. The bytes point into the bytes that were fed, or into a constant inside the library, and the `PasteMsg` owns none of them.
///
/// `PasteMsg` has no `operator==`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// StrBuf text;
/// const char pasted[] = "\x1b[200~hello\x1b[201~";
/// Input input;
/// input.feed(Span<const u8>(reinterpret_cast<const u8*>(pasted), sizeof(pasted) - 1), 0);
///
/// Msg msg;
/// while (input.next(msg)) {
///   if (msg.kind != MsgKind::Paste) continue;
///   text.append(msg.paste.str(), h);
///   if (msg.paste.last) print("pasted \"%s\"\n", text);   // pasted "hello"
/// }
/// text.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Input`](../input/Input.md) | Reads the paste from the terminal's bytes. |
/// | [`enter`](../terminal/enter.md) | Turns bracketed paste on. |
struct PasteMsg {
  const u8* data;
  u32 len;
  bool last;
  bool truncated;

  /// @page PasteMsg/bytes  tui::PasteMsg::bytes
  /// Returns the chunk's bytes, `data` and `len`, as a [`Span`](../../../base/Span.md).
  ///
  /// ## Return value
  ///
  /// A span of `len` bytes that starts at `data`. The span is valid until the next call to [`Input::feed`](../../input/Input/feed.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// const u8 chunk[] = {'a', 'b', 'c'};
  /// PasteMsg p{chunk, 3, true, false};
  /// Span<const u8> b = p.bytes();
  /// OAT_ASSERT(b.size() == 3 && b[0] == 'a');
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`str`](str.md) | Returns the same bytes as a string view. |
  Span<const u8> bytes() const { return Span<const u8>(data, len); }
  /// @page PasteMsg/str  tui::PasteMsg::str
  /// Returns the chunk's bytes, `data` and `len`, as a [`Str`](../../../base/Str.md).
  ///
  /// ## Return value
  ///
  /// A view of `len` bytes that starts at `data`. The view is valid until the next call to [`Input::feed`](../../input/Input/feed.md).
  ///
  /// ## Notes
  ///
  /// The bytes are not checked as UTF-8.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// const char chunk[] = "pasted";
  /// PasteMsg p{reinterpret_cast<const u8*>(chunk), 6, true, false};
  /// OAT_ASSERT(p.str() == "pasted");
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`bytes`](bytes.md) | Returns the same bytes as a span. |
  Str str() const { return Str(reinterpret_cast<const char*>(data), len); }
};

/// @page ReplyKind  tui::ReplyKind
/// Names the query that a [`ReplyMsg`](ReplyMsg.md) answers, and so which of its members are set.
///
/// ## Enumerators
///
/// | Enumerator | Description |
/// | --- | --- |
/// | `DeviceAttributes` | The primary device attributes, sent as `CSI ? ... c`. `sixel` is set. |
/// | `CellSize` | The size of one cell in pixels, sent as `CSI 6;h;w t`. `cell_w` and `cell_h` are set. |
/// | `Kitty` | An answer to a Kitty graphics command, sent as `ESC _ G keys;payload ESC \`. `ok` and `image_id` are set. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// ReplyMsg r{ReplyKind::CellSize, false, false, 9, 18, 0};
/// if (r.kind == ReplyKind::CellSize) print("cell is %ux%u pixels\n", r.cell_w, r.cell_h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ReplyMsg`](ReplyMsg.md) | The reply that carries the kind. |
/// | [`Detect`](../detect/Detect.md) | Writes the queries and reads the replies. |
enum class ReplyKind : u8 { DeviceAttributes, CellSize, Kitty };

/// @page ReplyMsg  tui::ReplyMsg
/// A `ReplyMsg` is the terminal's answer to a query that the application, or [`Detect`](../detect/Detect.md), wrote to it. It is held in `Msg::reply` when the kind of the [`Msg`](Msg.md) is `MsgKind::Reply`. Only the members that go with `kind` are set, and the others are zero.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `ReplyKind kind` | Which query the reply answers, a [`ReplyKind`](ReplyKind.md). Set for every reply. |
/// | `bool sixel` | For `DeviceAttributes`: `true` if one of the parameters is 4, which means that the terminal draws Sixel images. |
/// | `bool ok` | For `Kitty`: `true` if the payload was exactly `OK`. |
/// | `u16 cell_w` | For `CellSize`: the width of one cell in pixels. |
/// | `u16 cell_h` | For `CellSize`: the height of one cell in pixels. |
/// | `u32 image_id` | For `Kitty`: the value of the `i=` key, or 0 if the reply has none. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](ReplyMsg/operators.md) | Compares two replies member by member. |
///
/// ## Notes
///
/// Pass each message to [`Detect::on_msg`](../detect/Detect/on_msg.md) first while a `Detect` is in use. It takes the replies and returns `true` for them.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// ReplyMsg r{ReplyKind::Kitty, false, true, 0, 0, 31};
/// switch (r.kind) {
/// case ReplyKind::DeviceAttributes: print("sixel: %s\n", r.sixel); break;
/// case ReplyKind::CellSize: print("cell %ux%u\n", r.cell_w, r.cell_h); break;
/// case ReplyKind::Kitty: print("image %u: %s\n", r.image_id, r.ok ? "ok" : "error"); break;  // image 31: ok
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`ReplyKind`](ReplyKind.md) | The queries a reply can answer. |
/// | [`Detect`](../detect/Detect.md) | Writes the queries and reads the replies. |
struct ReplyMsg {
  ReplyKind kind;
  bool sixel;   // DeviceAttributes: the parameter list contains 4
  bool ok;      // Kitty: the payload was exactly "OK"
  u16 cell_w;   // CellSize: pixels
  u16 cell_h;   // CellSize: pixels
  u32 image_id; // Kitty: the i= key, 0 if absent

  /// @page ReplyMsg/operators  tui::ReplyMsg::operator==
  /// Compares two [`ReplyMsg`](../ReplyMsg.md) values member by member: `kind`, `sixel`, `ok`, `cell_w`, `cell_h` and `image_id`.
  ///
  /// ## Return value
  ///
  /// `true` if all six members are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// ReplyMsg got{ReplyKind::CellSize, false, false, 10, 20, 0};
  /// OAT_ASSERT(got == (ReplyMsg{ReplyKind::CellSize, false, false, 10, 20, 0}));
  /// OAT_ASSERT(!(got == (ReplyMsg{ReplyKind::CellSize, false, false, 8, 16, 0})));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ReplyMsg`](../ReplyMsg.md) | The type compared. |
  friend constexpr bool operator==(const ReplyMsg&, const ReplyMsg&) = default;
};

/// @page UserMsg  tui::UserMsg
/// A `UserMsg` is a message that the application makes with [`Msg::make_user`](Msg/make_user.md) and passes to its own update function. It is held in `Msg::user` when the kind of the [`Msg`](Msg.md) is `MsgKind::User`. The library gives the two members no meaning.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 id` | What the message is, as the application numbers it. |
/// | `u64 payload` | A value that goes with the message. |
///
/// ## Non-member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`operator==`](UserMsg/operators.md) | Compares two user messages member by member. |
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// constexpr u32 LOADED = 1;
/// Msg m = Msg::make_user(LOADED, 4096);
/// if (m.kind == MsgKind::User && m.user.id == LOADED)
///   print("loaded %u bytes\n", m.user.payload);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Msg::make_user`](Msg/make_user.md) | Makes a user message. |
struct UserMsg {
  u32 id;
  u64 payload;

  /// @page UserMsg/operators  tui::UserMsg::operator==
  /// Compares two [`UserMsg`](../UserMsg.md) values member by member: `id` and `payload`.
  ///
  /// ## Return value
  ///
  /// `true` if both members are equal.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// UserMsg a = Msg::make_user(3, 10).user;
  /// OAT_ASSERT(a == (UserMsg{3, 10}));
  /// OAT_ASSERT(!(a == (UserMsg{3, 11})));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`UserMsg`](../UserMsg.md) | The type compared. |
  friend constexpr bool operator==(const UserMsg&, const UserMsg&) = default;
};

/// @page Msg  tui::Msg
/// A `Msg` is one message for an application's update function: a key, a mouse event, a resize, a tick, part of a paste, a reply from the terminal or a message of the application's own. A `Msg` holds a `kind` and a union with one member for each kind. Read only the member that `kind` names.
///
/// [`Input`](../input/Input.md) makes key, mouse, paste and reply messages from the bytes a terminal sends. The caller makes resize, tick and user messages, because the caller knows the window size and the time. [`Application`](../app/Application.md) makes all of them for the process's own terminal.
///
/// A default-constructed `Msg` is a key message with `Key::Char`, no modifiers and the code point 0.
///
/// ## Data members
///
/// The members after `kind` share one union.
///
/// | Member | Description |
/// | --- | --- |
/// | `MsgKind kind` | Which of the members below holds the message, a [`MsgKind`](MsgKind.md). The default is `MsgKind::Key`. |
/// | `KeyMsg key` | A key press, a [`KeyMsg`](KeyMsg.md), when `kind` is `MsgKind::Key`. The default is `{Key::Char, 0, 0}`. |
/// | `MouseMsg mouse` | A mouse event, a [`MouseMsg`](MouseMsg.md), when `kind` is `MsgKind::Mouse`. |
/// | `ResizeMsg resize` | The window's new size, a [`ResizeMsg`](ResizeMsg.md), when `kind` is `MsgKind::Resize`. |
/// | `TickMsg tick` | The time of a timer tick, a [`TickMsg`](TickMsg.md), when `kind` is `MsgKind::Tick`. |
/// | `PasteMsg paste` | One chunk of a bracketed paste, a [`PasteMsg`](PasteMsg.md), when `kind` is `MsgKind::Paste`. |
/// | `ReplyMsg reply` | An answer to a query, a [`ReplyMsg`](ReplyMsg.md), when `kind` is `MsgKind::Reply`. |
/// | `UserMsg user` | A message of the application's own, a [`UserMsg`](UserMsg.md), when `kind` is `MsgKind::User`. |
///
/// ## Member functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`make_key`](Msg/make_key.md) `[static]` | Makes a key message. |
/// | [`make_char`](Msg/make_char.md) `[static]` | Makes a key message for a character. |
/// | [`make_resize`](Msg/make_resize.md) `[static]` | Makes a resize message. |
/// | [`make_tick`](Msg/make_tick.md) `[static]` | Makes a tick message. |
/// | [`make_user`](Msg/make_user.md) `[static]` | Makes a user message. |
///
/// There is no `make_` function for mouse, paste and reply messages, which only `Input` makes.
///
/// ## Notes
///
/// A `Msg` is trivially copyable and at most 24 bytes in size, and the header checks both with `static_assert`. A `Msg` can be copied and stored in an array like a number.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Msg msgs[] = {Msg::make_char('q', mod::Ctrl), Msg::make_key(Key::Up),
///               Msg::make_resize(120, 40), Msg::make_user(7, 99)};
///
/// for (const Msg& m : msgs) {
///   switch (m.kind) {
///   case MsgKind::Key:
///     if (m.key.key == Key::Char && m.key.codepoint == 'q' && (m.key.mods & mod::Ctrl))
///       print("Ctrl+Q\n");
///     else if (m.key.key == Key::Up)
///       print("up\n");
///     break;
///   case MsgKind::Resize: print("now %u by %u\n", m.resize.cols, m.resize.rows); break;
///   case MsgKind::User: print("user message %u\n", m.user.id); break;
///   default: break;
///   }
/// }
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`MsgKind`](MsgKind.md) | The kinds of message. |
/// | [`Input`](../input/Input.md) | Makes messages from the terminal's bytes. |
/// | [`Application`](../app/Application.md) | Delivers messages from the process's own terminal. |
struct Msg {
  MsgKind kind = MsgKind::Key;
  union {
    KeyMsg key = {Key::Char, 0, 0};
    MouseMsg mouse;
    ResizeMsg resize;
    TickMsg tick;
    PasteMsg paste;
    ReplyMsg reply;
    UserMsg user;
  };

  /// @page Msg/make_key  tui::Msg::make_key
  /// Makes a [`Msg`](../Msg.md) of kind `MsgKind::Key` that holds the key `k`, the modifier bits `mods` and the code point `codepoint`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `k` | The key, a [`Key`](../Key.md). |
  /// | `mods` | A combination of the bits [`mod::Shift`, `mod::Alt` and `mod::Ctrl`](../Shift.md). |
  /// | `codepoint` | The character when `k` is `Key::Char`. Leave it 0 for every other key. The function does not check it. |
  ///
  /// ## Return value
  ///
  /// The key message.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Msg m = Msg::make_key(Key::Tab, mod::Shift);
  /// OAT_ASSERT(m.kind == MsgKind::Key);
  /// OAT_ASSERT(m.key.key == Key::Tab && m.key.mods == mod::Shift && m.key.codepoint == 0);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`make_char`](make_char.md) | Makes a key message for a character. |
  /// | [`KeyMsg`](../KeyMsg.md) | The key press that the message holds. |
  static Msg make_key(Key k, u8 mods = 0, u32 codepoint = 0) {
    Msg m;
    m.key = KeyMsg{k, mods, codepoint};
    return m;
  }
  /// @page Msg/make_char  tui::Msg::make_char
  /// Makes a [`Msg`](../Msg.md) of kind `MsgKind::Key` that holds `Key::Char`, the character `codepoint` and the modifier bits `mods`. The call is the same as `make_key(Key::Char, mods, codepoint)`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `codepoint` | The character's Unicode code point. |
  /// | `mods` | A combination of the bits [`mod::Shift`, `mod::Alt` and `mod::Ctrl`](../Shift.md). |
  ///
  /// ## Return value
  ///
  /// The key message.
  ///
  /// ## Notes
  ///
  /// To match what [`Input`](../../input/Input.md) makes, give Ctrl with a letter as the lowercase letter and `mod::Ctrl`, and give a shifted character as itself without `mod::Shift`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Msg m = Msg::make_char(U'é');
  /// OAT_ASSERT(m.key.key == Key::Char && m.key.codepoint == 0xe9);
  ///
  /// Msg quit = Msg::make_char('q', mod::Ctrl);
  /// OAT_ASSERT(quit.key.mods == mod::Ctrl);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`make_key`](make_key.md) | Makes a key message for any key. |
  /// | [`KeyMsg`](../KeyMsg.md) | How control keys arrive. |
  static Msg make_char(u32 codepoint, u8 mods = 0) { return make_key(Key::Char, mods, codepoint); }
  /// @page Msg/make_resize  tui::Msg::make_resize
  /// Makes a [`Msg`](../Msg.md) of kind `MsgKind::Resize` that holds the window size `cols` by `rows`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `cols` | The window's width in cells. |
  /// | `rows` | The window's height in cells. |
  ///
  /// ## Return value
  ///
  /// The resize message.
  ///
  /// ## Notes
  ///
  /// [`Application`](../../app/Application.md) makes resize messages for the process's own terminal. A caller that reads a terminal another way makes them with this function when it learns the new size.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Msg m = Msg::make_resize(100, 30);
  /// OAT_ASSERT(m.kind == MsgKind::Resize);
  /// OAT_ASSERT(m.resize == (ResizeMsg{100, 30}));
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`ResizeMsg`](../ResizeMsg.md) | The size that the message holds. |
  static Msg make_resize(u16 cols, u16 rows) {
    Msg m;
    m.kind = MsgKind::Resize;
    m.resize = ResizeMsg{cols, rows};
    return m;
  }
  /// @page Msg/make_tick  tui::Msg::make_tick
  /// Makes a [`Msg`](../Msg.md) of kind `MsgKind::Tick` that holds the time `now_ns`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `now_ns` | The time of the tick in nanoseconds, from the clock that the caller uses. |
  ///
  /// ## Return value
  ///
  /// The tick message.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Msg m = Msg::make_tick(1'500'000);
  /// OAT_ASSERT(m.kind == MsgKind::Tick && m.tick.now_ns == 1'500'000);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`TickMsg`](../TickMsg.md) | The time that the message holds. |
  /// | [`Input::flush`](../../input/Input/flush.md) | Is called from the tick, so that a lone Esc is not held forever. |
  static Msg make_tick(u64 now_ns) {
    Msg m;
    m.kind = MsgKind::Tick;
    m.tick = TickMsg{now_ns};
    return m;
  }
  /// @page Msg/make_user  tui::Msg::make_user
  /// Makes a [`Msg`](../Msg.md) of kind `MsgKind::User` that holds `id` and `payload`. The library gives the two values no meaning.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `id` | What the message is, as the application numbers it. |
  /// | `payload` | A value that goes with the message. |
  ///
  /// ## Return value
  ///
  /// The user message.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Msg m = Msg::make_user(2, 0xff);
  /// OAT_ASSERT(m.kind == MsgKind::User);
  /// OAT_ASSERT(m.user.id == 2 && m.user.payload == 0xff);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`UserMsg`](../UserMsg.md) | The values that the message holds. |
  static Msg make_user(u32 id, u64 payload) {
    Msg m;
    m.kind = MsgKind::User;
    m.user = UserMsg{id, payload};
    return m;
  }
};

static_assert(__is_trivially_copyable(Msg));
static_assert(sizeof(Msg) <= 24);

} // namespace oat::tui
