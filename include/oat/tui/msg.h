// oat/tui/msg.h - the messages an application's update loop switches on.
//
// Input (input.h) turns terminal bytes into key, mouse, paste and reply
// messages. Resize, tick and user messages are made by the caller, which
// knows the window size and the time.
#pragma once

#include "base.h"

namespace oat::tui {

enum class MsgKind : u8 { Key, Mouse, Resize, Tick, Paste, Reply, User };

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
inline constexpr u8 Shift = 1;
inline constexpr u8 Alt = 2;
inline constexpr u8 Ctrl = 4;
} // namespace mod

// Ctrl+letter is Char with the lowercase letter and mod::Ctrl; Ctrl+Space is
// Char ' ' with mod::Ctrl; Shift+Tab is Tab with mod::Shift. A shifted
// character arrives as itself ('A'), without mod::Shift.
struct KeyMsg {
  Key key;
  u8 mods;
  u32 codepoint; // 0 unless key is Char

  friend constexpr bool operator==(const KeyMsg&, const KeyMsg&) = default;
};

enum class MouseKind : u8 { Press, Release, Motion, WheelUp, WheelDown };
enum class MouseButton : u8 { Left, Middle, Right, None };

struct MouseMsg {
  MouseKind kind;
  MouseButton button; // None for motion with no button held and for the wheel
  u8 mods;
  u16 x; // cell column, from 0
  u16 y; // cell row, from 0

  friend constexpr bool operator==(const MouseMsg&, const MouseMsg&) = default;
};

struct ResizeMsg {
  u16 cols;
  u16 rows;

  friend constexpr bool operator==(const ResizeMsg&, const ResizeMsg&) = default;
};

struct TickMsg {
  u64 now_ns;

  friend constexpr bool operator==(const TickMsg&, const TickMsg&) = default;
};

// Part of a bracketed paste. The bytes are valid until the next Input::feed.
// A paste arrives as any number of chunks; the last has `last` set, may be
// empty, and has `truncated` set if bytes past Input::paste_cap were dropped.
struct PasteMsg {
  const u8* data;
  u32 len;
  bool last;
  bool truncated;

  Span<const u8> bytes() const { return Span<const u8>(data, len); }
  Str str() const { return Str(reinterpret_cast<const char*>(data), len); }
};

enum class ReplyKind : u8 { DeviceAttributes, CellSize, Kitty };

// An answer to a query the application (or Detect) wrote to the terminal.
struct ReplyMsg {
  ReplyKind kind;
  bool sixel;   // DeviceAttributes: the parameter list contains 4
  bool ok;      // Kitty: the payload was exactly "OK"
  u16 cell_w;   // CellSize: pixels
  u16 cell_h;   // CellSize: pixels
  u32 image_id; // Kitty: the i= key, 0 if absent

  friend constexpr bool operator==(const ReplyMsg&, const ReplyMsg&) = default;
};

struct UserMsg {
  u32 id;
  u64 payload;

  friend constexpr bool operator==(const UserMsg&, const UserMsg&) = default;
};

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

  static Msg make_key(Key k, u8 mods = 0, u32 codepoint = 0) {
    Msg m;
    m.key = KeyMsg{k, mods, codepoint};
    return m;
  }
  static Msg make_char(u32 codepoint, u8 mods = 0) { return make_key(Key::Char, mods, codepoint); }
  static Msg make_resize(u16 cols, u16 rows) {
    Msg m;
    m.kind = MsgKind::Resize;
    m.resize = ResizeMsg{cols, rows};
    return m;
  }
  static Msg make_tick(u64 now_ns) {
    Msg m;
    m.kind = MsgKind::Tick;
    m.tick = TickMsg{now_ns};
    return m;
  }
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
