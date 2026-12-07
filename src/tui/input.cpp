// src/tui/input.cpp - terminal bytes to messages. See oat/tui/input.h.

namespace oat::tui {

static constexpr u8 INPUT_ESC = 0x1b;
static constexpr u8 INPUT_BEL = 0x07;
static constexpr u8 INPUT_PASTE_END[6] = {0x1b, '[', '2', '0', '1', '~'};

enum class InputTok : u8 { Msg, Nothing, Incomplete, PasteStart, SkipCsi, SkipString };

struct InputParse {
  InputTok tok;
  u32 len; // bytes consumed
  Msg msg;
  bool bel; // SkipString: an OSC, which BEL also ends
};

static InputParse input_tok(InputTok tok, u32 len) { return InputParse{tok, len, Msg{}, false}; }

static InputParse input_msg(const Msg& m, u32 len) { return InputParse{InputTok::Msg, len, m, false}; }

static InputParse input_key(Key k, u8 mods, u32 len) { return input_msg(Msg::make_key(k, mods), len); }

static u8 input_mods(u32 param) { return param >= 1 ? static_cast<u8>((param - 1) & 7) : u8(0); }

// A key with no ESC in front: a control byte, ASCII or UTF-8.
static InputParse input_plain(const u8* p, u32 n, u8 mods) {
  u8 b = p[0];
  switch (b) {
  case 0x0d: return input_key(Key::Enter, mods, 1);
  case 0x09: return input_key(Key::Tab, mods, 1);
  case 0x08:
  case 0x7f: return input_key(Key::Backspace, mods, 1);
  case 0x00: return input_msg(Msg::make_char(' ', static_cast<u8>(mods | mod::Ctrl)), 1);
  default: break;
  }
  if (b <= 0x1a) return input_msg(Msg::make_char(u32('a' + b - 1), static_cast<u8>(mods | mod::Ctrl)), 1);
  if (b >= 0x1c && b <= 0x1f) {
    static constexpr char punct[4] = {'\\', ']', '^', '_'};
    return input_msg(Msg::make_char(u32(punct[b - 0x1c]), static_cast<u8>(mods | mod::Ctrl)), 1);
  }
  if (b < 0x80) return input_msg(Msg::make_char(b, mods), 1);

  // Wait for the rest of a sequence whose bytes so far are all well formed;
  // utf8_decode settles everything else, one byte at a time when it is bad.
  u32 need = (b & 0xe0) == 0xc0 ? 1u : (b & 0xf0) == 0xe0 ? 2u : (b & 0xf8) == 0xf0 ? 3u : 0u;
  u32 have = 0;
  while (have < need && 1 + have < n && (p[1 + have] & 0xc0) == 0x80) ++have;
  if (have < need && 1 + have == n) return input_tok(InputTok::Incomplete, 0);
  u32 index = 0;
  u32 cp = utf8_decode(Str(reinterpret_cast<const char*>(p), 1 + have), &index);
  return input_msg(Msg::make_char(cp, mods), index);
}

static Option<Key> input_tilde_key(u32 n) {
  switch (n) {
  case 1:
  case 7: return Key::Home;
  case 2: return Key::Insert;
  case 3: return Key::Delete;
  case 4:
  case 8: return Key::End;
  case 5: return Key::PageUp;
  case 6: return Key::PageDown;
  case 11: return Key::F1;
  case 12: return Key::F2;
  case 13: return Key::F3;
  case 14: return Key::F4;
  case 15: return Key::F5;
  case 17: return Key::F6;
  case 18: return Key::F7;
  case 19: return Key::F8;
  case 20: return Key::F9;
  case 21: return Key::F10;
  case 23: return Key::F11;
  case 24: return Key::F12;
  default: return none;
  }
}

// The final byte of CSI 1;m X or SS3 X.
static Option<Key> input_letter_key(u8 c) {
  switch (c) {
  case 'A': return Key::Up;
  case 'B': return Key::Down;
  case 'C': return Key::Right;
  case 'D': return Key::Left;
  case 'H': return Key::Home;
  case 'F': return Key::End;
  case 'P': return Key::F1;
  case 'Q': return Key::F2;
  case 'R': return Key::F3;
  case 'S': return Key::F4;
  default: return none;
  }
}

static u16 input_coord(u32 one_based) { return static_cast<u16>(one_based > 0 ? one_based - 1 : 0); }

// A complete CSI of `len` bytes, ESC [ through the final byte.
static InputParse input_csi(const u8* p, u32 len) {
  u8 final = p[len - 1];
  u32 i = 2;
  u8 prefix = 0;
  if (i < len - 1 && p[i] >= '<' && p[i] <= '?') prefix = p[i++];

  u32 params[Input::MAX_PARAMS] = {};
  u32 count = 0;
  u32 cur = 0;
  bool bad = false;
  bool has4 = false;
  for (;; ++i) {
    u8 c = i < len - 1 ? p[i] : ';';
    if (c >= '0' && c <= '9') {
      cur = min(cur * 10 + u32(c - '0'), 65535u);
    } else if (c == ';') {
      if (count < Input::MAX_PARAMS) params[count] = cur;
      has4 = has4 || cur == 4;
      ++count;
      cur = 0;
      if (i >= len - 1) break;
    } else {
      bad = true; // a sub-parameter, a late prefix or an intermediate byte
    }
  }
  if (bad) return input_tok(InputTok::Nothing, len);

  if (prefix == '?' && final == 'c') {
    Msg m;
    m.kind = MsgKind::Reply;
    m.reply = ReplyMsg{ReplyKind::DeviceAttributes, has4, false, 0, 0, 0};
    return input_msg(m, len);
  }
  if (count > Input::MAX_PARAMS) return input_tok(InputTok::Nothing, len);

  if (prefix == '<') {
    if ((final != 'M' && final != 'm') || count != 3) return input_tok(InputTok::Nothing, len);
    u32 b = params[0];
    MouseMsg mouse{};
    mouse.mods = static_cast<u8>(((b & 4) ? mod::Shift : 0) | ((b & 8) ? mod::Alt : 0) | ((b & 16) ? mod::Ctrl : 0));
    mouse.x = input_coord(params[1]);
    mouse.y = input_coord(params[2]);
    mouse.button = static_cast<MouseButton>(b & 3);
    if (b & 64) {
      if ((b & 3) > 1) return input_tok(InputTok::Nothing, len); // horizontal wheel
      mouse.kind = (b & 3) == 0 ? MouseKind::WheelUp : MouseKind::WheelDown;
      mouse.button = MouseButton::None;
    } else if (b & 32) {
      mouse.kind = MouseKind::Motion;
    } else {
      mouse.kind = final == 'M' ? MouseKind::Press : MouseKind::Release;
    }
    Msg m;
    m.kind = MsgKind::Mouse;
    m.mouse = mouse;
    return input_msg(m, len);
  }
  if (prefix != 0) return input_tok(InputTok::Nothing, len);

  if (final == '~' && count <= 2) {
    if (count == 1 && params[0] == 200) return input_tok(InputTok::PasteStart, len);
    Option<Key> k = input_tilde_key(params[0]);
    if (k) return input_key(*k, count == 2 ? input_mods(params[1]) : u8(0), len);
    return input_tok(InputTok::Nothing, len);
  }
  if (final == 'Z' && count <= 2) {
    u8 mods = count == 2 ? input_mods(params[1]) : u8(0);
    return input_key(Key::Tab, static_cast<u8>(mods | mod::Shift), len);
  }
  if (final == 't' && count == 3 && params[0] == 6) {
    Msg m;
    m.kind = MsgKind::Reply;
    m.reply = ReplyMsg{ReplyKind::CellSize, false, false, static_cast<u16>(params[2]), static_cast<u16>(params[1]), 0};
    return input_msg(m, len);
  }
  Option<Key> k = input_letter_key(final);
  if (k && count <= 2) return input_key(*k, count == 2 ? input_mods(params[1]) : u8(0), len);
  return input_tok(InputTok::Nothing, len);
}

// The body of a Kitty graphics reply, after the G: keys ; payload.
static Msg input_kitty(const u8* p, u32 n) {
  u32 i = 0;
  u32 id = 0;
  while (i < n && p[i] != ';') {
    u32 start = i;
    while (i < n && p[i] != ',' && p[i] != ';') ++i;
    if (i - start >= 2 && p[start] == 'i' && p[start + 1] == '=') {
      u64 v = 0;
      for (u32 j = start + 2; j < i && p[j] >= '0' && p[j] <= '9'; ++j)
        v = min(v * 10 + u64(p[j] - '0'), u64(U32_MAX));
      id = static_cast<u32>(v);
    }
    if (i < n && p[i] == ',') ++i;
  }
  bool ok = i < n && n - i - 1 == 2 && p[i + 1] == 'O' && p[i + 2] == 'K';
  Msg m;
  m.kind = MsgKind::Reply;
  m.reply = ReplyMsg{ReplyKind::Kitty, false, ok, 0, 0, id};
  return m;
}

// One token from the start of p[0, n), which is never empty.
static InputParse input_parse(const u8* p, u32 n) {
  if (p[0] != INPUT_ESC) return input_plain(p, n, 0);
  if (n < 2) return input_tok(InputTok::Incomplete, 0);
  u8 intro = p[1];

  if (intro == '[') {
    for (u32 i = 2;; ++i) {
      if (i >= Input::MAX_CSI) return input_tok(InputTok::SkipCsi, i);
      if (i >= n) return input_tok(InputTok::Incomplete, 0);
      u8 c = p[i];
      if (c >= 0x40 && c <= 0x7e) return input_csi(p, i + 1);
      if (c < 0x20 || c > 0x3f) return input_tok(InputTok::Nothing, i); // broken off; c starts afresh
    }
  }

  if (intro == 'O') {
    if (n < 3) return input_tok(InputTok::Incomplete, 0);
    u8 c = p[2];
    u8 mods = 0;
    u32 len = 3;
    if (c >= '1' && c <= '9') {
      if (n < 4) return input_tok(InputTok::Incomplete, 0);
      mods = input_mods(u32(c - '0'));
      c = p[3];
      len = 4;
    }
    if (c < 0x40 || c > 0x7e) return input_msg(Msg::make_char('O', mod::Alt), 2);
    Option<Key> k = input_letter_key(c);
    if (k) return input_key(*k, mods, len);
    return input_tok(InputTok::Nothing, len);
  }

  if (intro == 'P' || intro == 'X' || intro == '^' || intro == '_' || intro == ']') {
    bool osc = intro == ']';
    for (u32 i = 2;; ++i) {
      if (i >= Input::MAX_STRING) {
        InputParse r = input_tok(InputTok::SkipString, i);
        r.bel = osc;
        return r;
      }
      if (i >= n) return input_tok(InputTok::Incomplete, 0);
      u32 end = 0; // one past the terminator
      u32 body_end = i;
      if (p[i] == INPUT_BEL && osc) {
        end = i + 1;
      } else if (p[i] == INPUT_ESC) {
        if (i + 1 >= n) return input_tok(InputTok::Incomplete, 0);
        if (p[i + 1] != '\\') return input_tok(InputTok::Nothing, i); // broken off by a new sequence
        end = i + 2;
      }
      if (end == 0) continue;
      if (end <= Input::MAX_STRING && intro == '_' && body_end > 2 && p[2] == 'G')
        return input_msg(input_kitty(p + 3, body_end - 3), end);
      return input_tok(InputTok::Nothing, end);
    }
  }

  if (intro == INPUT_ESC) return input_key(Key::Esc, 0, 1);

  InputParse r = input_plain(p + 1, n - 1, mod::Alt);
  if (r.tok == InputTok::Msg) r.len += 1;
  return r;
}

// An unfinished token that has waited too long.
static InputParse input_force(const u8* p, u32 n) {
  if (p[0] != INPUT_ESC) return input_msg(Msg::make_char(0xfffd), 1);
  if (n == 2 && p[1] >= 0x20 && p[1] <= 0x7e) return input_msg(Msg::make_char(p[1], mod::Alt), 2);
  return input_key(Key::Esc, 0, 1);
}

static bool input_paste_chunk(Input& s, Msg& out, const u8* p, u32 n, bool last) {
  u32 room = s.paste_cap > s.paste_total ? s.paste_cap - s.paste_total : 0;
  u32 take = min(n, room);
  if (take < n) s.paste_truncated = true;
  s.paste_total += take;
  if (last) s.mode = Input::Mode::Normal;
  if (take == 0 && !last) return false;
  out = Msg{};
  out.kind = MsgKind::Paste;
  out.paste = PasteMsg{p, take, last, last && s.paste_truncated};
  return true;
}

// Paste content up to the end marker. False when the input is used up.
static bool input_paste(Input& s, Msg& out) {
  constexpr u32 END_LEN = sizeof(INPUT_PASTE_END);
  if (s.hold_len > 0) {
    // A partial end marker from the last feed. Its bytes are the marker's own,
    // so if it turns out to be content it is delivered from the marker.
    while (s.hold_len < END_LEN && s.in_pos < s.in_len && s.in[s.in_pos] == INPUT_PASTE_END[s.hold_len]) {
      ++s.hold_len;
      ++s.in_pos;
    }
    if (s.hold_len == END_LEN) {
      s.hold_len = 0;
      return input_paste_chunk(s, out, INPUT_PASTE_END, 0, true);
    }
    if (s.in_pos == s.in_len) return false;
    u32 n = s.hold_len;
    s.hold_len = 0;
    if (input_paste_chunk(s, out, INPUT_PASTE_END, n, false)) return true;
  }

  if (s.in_pos == s.in_len) return false;
  u32 start = s.in_pos;
  u32 i = start;
  while (i < s.in_len) {
    if (s.in[i] != INPUT_ESC) {
      ++i;
      continue;
    }
    u32 j = 1;
    while (j < END_LEN && i + j < s.in_len && s.in[i + j] == INPUT_PASTE_END[j]) ++j;
    if (j == END_LEN) {
      s.in_pos = i + END_LEN;
      return input_paste_chunk(s, out, s.in + start, i - start, true);
    }
    if (i + j == s.in_len) {
      s.hold_len = static_cast<u8>(j); // wait to see whether it is the marker
      break;
    }
    i += j;
  }
  s.in_pos = s.in_len;
  return input_paste_chunk(s, out, s.in + start, i - start, false);
}

// Consumes the rest of an over-long sequence without keeping it.
static void input_skip(Input& s) {
  if (s.in_pos < s.in_len) s.skip_ns = s.feed_ns;
  while (s.in_pos < s.in_len) {
    u8 c = s.in[s.in_pos];
    if (s.mode == Input::Mode::SkipCsi) {
      if (c >= 0x20 && c <= 0x3f) {
        ++s.in_pos;
        continue;
      }
      if (c >= 0x40 && c <= 0x7e) ++s.in_pos;
      s.mode = Input::Mode::Normal; // a final byte ends it; anything else starts afresh
      return;
    }
    if (s.skip_esc) {
      s.skip_esc = false;
      s.mode = Input::Mode::Normal;
      if (c == '\\') {
        ++s.in_pos;
      } else {
        // ESC and something other than '\': a new sequence, read normally.
        OAT_ASSERT(s.pending_len == 0);
        s.pending[0] = INPUT_ESC;
        s.pending_len = 1;
        s.pending_ns = s.feed_ns;
      }
      return;
    }
    ++s.in_pos;
    if (c == INPUT_ESC) {
      s.skip_esc = true;
    } else if (c == INPUT_BEL && s.skip_bel) {
      s.mode = Input::Mode::Normal;
      return;
    }
  }
}

void Input::feed(Span<const u8> bytes, u64 now_ns) {
  OAT_ASSERT_MSG(!draining, "Input::feed before next() returned false");
  OAT_ASSERT(bytes.size() <= U32_MAX);
  in = bytes.data();
  in_len = static_cast<u32>(bytes.size());
  in_pos = 0;
  feed_ns = now_ns;
  draining = true;
}

void Input::flush(u64 now_ns) {
  OAT_ASSERT_MSG(!draining, "Input::flush before next() returned false");
  if (mode == Mode::SkipCsi || mode == Mode::SkipString) {
    // The end of an over-long sequence never came. Without this, every key
    // after it would be swallowed.
    if (now_ns >= skip_ns && now_ns - skip_ns >= esc_timeout_ns) {
      mode = Mode::Normal;
      skip_esc = false;
    }
    return;
  }
  if (pending_len == 0 || mode != Mode::Normal) return;
  if (now_ns < pending_ns || now_ns - pending_ns < esc_timeout_ns) return;
  forcing = true;
  draining = true;
}

bool Input::next(Msg& out) {
  for (;;) {
    if (mode == Mode::SkipCsi || mode == Mode::SkipString) {
      input_skip(*this);
      if (mode != Mode::Normal) break;
      continue;
    }
    if (mode == Mode::Paste) {
      if (input_paste(*this, out)) return true;
      if (mode == Mode::Paste) break;
      continue;
    }

    // Parse from the pending bytes topped up with new input, or straight
    // from the input when nothing is pending.
    u32 old = pending_len;
    u32 avail = in_len - in_pos;
    const u8* p;
    u32 n;
    u32 added = 0;
    if (old > 0) {
      added = min(PENDING - old, avail);
      if (added > 0) memcpy(pending + old, in + in_pos, added);
      p = pending;
      n = old + added;
    } else {
      if (avail == 0) break;
      p = in + in_pos;
      n = avail;
    }

    InputParse r = input_parse(p, n);
    if (r.tok == InputTok::Incomplete) {
      OAT_ASSERT(n < PENDING);
      if (!forcing) {
        if (old == 0) memcpy(pending, p, n);
        if (old == 0 || added > 0) pending_ns = feed_ns;
        pending_len = n;
        in_pos = in_len;
        break;
      }
      r = input_force(p, n);
    }

    if (old > 0 && r.len < old) {
      memmove(pending, pending + r.len, old - r.len);
      pending_len = old - r.len;
    } else {
      in_pos += r.len - old;
      pending_len = 0;
    }

    switch (r.tok) {
    case InputTok::Msg: out = r.msg; return true;
    case InputTok::PasteStart:
      OAT_ASSERT(pending_len == 0);
      mode = Mode::Paste;
      paste_total = 0;
      paste_truncated = false;
      hold_len = 0;
      break;
    case InputTok::SkipCsi:
      mode = Mode::SkipCsi;
      skip_ns = feed_ns;
      break;
    case InputTok::SkipString:
      mode = Mode::SkipString;
      skip_esc = false;
      skip_bel = r.bel;
      skip_ns = feed_ns;
      break;
    case InputTok::Nothing:
    case InputTok::Incomplete: break;
    }
  }
  draining = false;
  forcing = false;
  return false;
}

} // namespace oat::tui
