// src/tui/terminal.cpp - the diffing renderer and the session modes.

namespace oat::tui {

// A front-buffer width no drawn cell has, so the cell differs from anything
// drawn there next. Given to the cells a frame skipped: the screen there is
// not what the buffer says.
static constexpr u8 RENDER_UNKNOWN = 0xff;

static void render_uint(Array<u8>& out, u32 v, Allocator& a) {
  char digits[10];
  u32 n = 0;
  do {
    digits[n++] = static_cast<char>('0' + v % 10);
    v /= 10;
  } while (v);
  u8* p = out.push_uninitialized(n, a);
  for (u32 i = 0; i < n; ++i) p[i] = static_cast<u8>(digits[n - 1 - i]);
}

// Appends the SGR parameters of one colour.
static void render_color(Array<u8>& out, Color c, bool bg, ColorDepth depth, Allocator& a) {
  u32 base = bg ? 40 : 30;
  if (c.kind == ColorKind::Default) {
    render_uint(out, base + 9, a);
  } else if (c.kind == ColorKind::Indexed && c.r < 8) {
    render_uint(out, base + c.r, a);
  } else if (c.kind == ColorKind::Indexed && c.r < 16) {
    render_uint(out, base + 60 + c.r - 8, a);
  } else if (c.kind == ColorKind::Indexed || depth == ColorDepth::Indexed256) {
    render_uint(out, base + 8, a);
    out.push_many(Span<const u8>(reinterpret_cast<const u8*>(";5;"), 3), a);
    render_uint(out, c.kind == ColorKind::Indexed ? c.r : rgb_to_256(c.r, c.g, c.b), a);
  } else {
    render_uint(out, base + 8, a);
    out.push_many(Span<const u8>(reinterpret_cast<const u8*>(";2;"), 3), a);
    render_uint(out, c.r, a);
    out.push(';', a);
    render_uint(out, c.g, a);
    out.push(';', a);
    render_uint(out, c.b, a);
  }
}

static bool render_single_codepoint(const Cell& c) {
  u8 b = static_cast<u8>(c.text[0]);
  u32 n = b < 0x80 ? 1 : (b >> 5) == 6 ? 2 : (b >> 4) == 14 ? 3 : 4;
  return c.len == n;
}

// A cell that would join the cluster before it on screen: an emoji modifier
// after a letter. It is positioned on its own.
static bool render_joins_previous(const Cell& c) {
  u32 i = 0;
  return c.len > 0 && text_is_modifier(utf8_decode(c.str(), &i));
}

Terminal Terminal::create(u16 cols, u16 rows, const Caps& caps, Sink sink, void* sink_ctx,
                          Allocator& a) {
  OAT_ASSERT(sink != nullptr);
  Terminal t;
  t.caps = caps;
  t.sink = sink;
  t.sink_ctx = sink_ctx;
  t.resize(cols, rows, a);
  return t;
}

void Terminal::destroy(Allocator& a) {
  front.destroy(a);
  back.destroy(a);
  out.free(a);
  flags.free(a);
  for (TermImage& img : images) {
    a.free(img.rgba, static_cast<usize>(img.w) * img.h * 4);
    img.cells.free(a);
  }
  images.free(a);
  placements.free(a);
  free_placements.free(a);
  freed_images.free(a);
}

void Terminal::resize(u16 cols, u16 rows, Allocator& a) {
  front.destroy(a);
  back.destroy(a);
  front = Buffer::create(cols, rows, a);
  back = Buffer::create(cols, rows, a);
  flags.clear();
  flags.resize(front.count(), a);
  full_redraw = true;
}

Buffer& Terminal::begin_frame() {
  back.clear();
  return back;
}

void Terminal::show_cursor(u16 x, u16 y) {
  cursor_wanted = true;
  cursor_x = x;
  cursor_y = y;
}

void Terminal::mark(Rect r, u8 f) {
  r = intersect(r, back.area());
  for (u16 y = r.y; y < r.bottom(); ++y)
    for (u16 x = r.x; x < r.right(); ++x) flags[static_cast<u32>(y) * back.w + x] |= f;
}

void Terminal::emit(Str bytes, Allocator& a) {
  out.push_many(Span<const u8>(reinterpret_cast<const u8*>(bytes.data()), bytes.size()), a);
}

void Terminal::emit_move(u16 x, u16 y, Allocator& a) {
  pen_moved = true;
  if (pen_known && pen_x == x && pen_y == y) return;
  emit("\x1b[", a);
  render_uint(out, y + 1u, a);
  out.push(';', a);
  render_uint(out, x + 1u, a);
  out.push('H', a);
  pen_known = true;
  pen_x = x;
  pen_y = y;
}

void Terminal::emit_style(Style s, Allocator& a) {
  static constexpr u8 CODES[6] = {1, 2, 3, 4, 7, 9}; // the attr:: bits in order
  s.attrs = static_cast<u8>(s.attrs & 63); // the rest have no code; an empty SGR resets all
  if (s == pen) return;
  if (s == Style{}) {
    emit("\x1b[0m", a);
    pen = s;
    return;
  }
  emit("\x1b[", a);
  bool reset = (pen.attrs & ~s.attrs) != 0;
  u8 attrs = reset ? s.attrs : static_cast<u8>(s.attrs & ~pen.attrs);
  bool first = true;
  auto sep = [&] {
    if (!first) out.push(';', a);
    first = false;
  };
  if (reset) {
    sep();
    out.push('0', a);
  }
  for (u32 i = 0; i < 6; ++i) {
    if (!(attrs & (1u << i))) continue;
    sep();
    render_uint(out, CODES[i], a);
  }
  if (reset ? s.fg != Color{} : s.fg != pen.fg) {
    sep();
    render_color(out, s.fg, false, caps.depth, a);
  }
  if (reset ? s.bg != Color{} : s.bg != pen.bg) {
    sep();
    render_color(out, s.bg, true, caps.depth, a);
  }
  out.push('m', a);
  pen = s;
}

void Terminal::emit_frame_begin(Allocator& a) {
  emit("\x1b[?2026h", a);
  pen = Style{};
  pen_known = false;
  pen_moved = false;
}

void Terminal::set_caps(const Caps& c) {
  if (caps.graphics == Graphics::Kitty && c.graphics != Graphics::Kitty) kitty_stale = true;
  caps = c;
  full_redraw = true;
}

void Terminal::emit_delete_all(Allocator& a) { emit("\x1b_Ga=d,d=A,q=2\x1b\\", a); }

void Terminal::emit_text_diff(Allocator& a) {
  u16 w = back.w;
  for (u16 y = 0; y < back.h; ++y) {
    for (u16 x = 0; x < w; ++x) {
      u32 i = static_cast<u32>(y) * w + x;
      const Cell& c = back.cells[i];
      if ((flags[i] & cell_flag::Skip) || c.width == 0) continue;
      bool dirty = full_redraw || (flags[i] & cell_flag::Force) || !(c == front.cells[i]);
      if (!dirty && c.width == 2 && x + 1 < w)
        dirty = (flags[i + 1] & cell_flag::Force) || !(back.cells[i + 1] == front.cells[i + 1]);
      if (!dirty) continue;
      if (render_joins_previous(c)) pen_known = false;
      emit_move(x, y, a);
      emit_style(c.style(), a);
      emit(c.len ? c.str() : Str(" "), a);
      // Only a narrow single code point is trusted to advance the cursor by one.
      if (c.width == 1 && render_single_codepoint(c) && x + 1 < w) pen_x = static_cast<u16>(x + 1);
      else pen_known = false;
    }
  }
}

void Terminal::emit_style_reset(Allocator& a) {
  if (pen == Style{}) return;
  emit("\x1b[0m", a);
  pen = Style{};
}

void Terminal::emit_cursor(Allocator& a) {
  if (cursor_wanted) {
    if (cursor_shown && !pen_moved && shown_x == cursor_x && shown_y == cursor_y) return;
    emit_move(cursor_x, cursor_y, a);
    if (!cursor_shown) emit("\x1b[?25h", a);
    cursor_shown = true;
    shown_x = cursor_x;
    shown_y = cursor_y;
  } else if (cursor_shown) {
    emit("\x1b[?25l", a);
    cursor_shown = false;
  }
}

void Terminal::emit_frame_end(Allocator& a) { emit("\x1b[?2026l", a); }

void Terminal::end_frame(Allocator& a) {
  out.clear();
  emit_frame_begin(a);
  if (full_redraw && (caps.graphics == Graphics::Kitty || kitty_stale)) emit_delete_all(a);
  kitty_stale = false;
  prepare_placements(a);
  emit_text_diff(a);
  emit_placements(a);
  emit_style_reset(a);
  emit_cursor(a);
  emit_frame_end(a);
  sink(sink_ctx, Span<const u8>(out.data, out.len));

  for (u32 i = 0; i < flags.len; ++i) {
    if (flags[i] & cell_flag::Skip) back.cells[i].width = RENDER_UNKNOWN;
    flags[i] = 0;
  }
  swap(front, back);
  full_redraw = false;
}

static void render_session(Sink sink, void* ctx, const Str* parts, u32 count) {
  char bytes[96];
  u32 n = 0;
  for (u32 i = 0; i < count; ++i) {
    OAT_ASSERT(n + parts[i].size() <= sizeof(bytes));
    std::memcpy(bytes + n, parts[i].data(), parts[i].size());
    n += static_cast<u32>(parts[i].size());
  }
  sink(ctx, Span<const u8>(reinterpret_cast<const u8*>(bytes), n));
}

void enter(Sink sink, void* sink_ctx, bool mouse) {
  const Str parts[] = {"\x1b[?1049h", "\x1b[?25l", "\x1b[?2004h", "\x1b[?1000h", "\x1b[?1002h",
                       "\x1b[?1006h"};
  render_session(sink, sink_ctx, parts, mouse ? 6 : 3);
}

void leave(Sink sink, void* sink_ctx, bool mouse) {
  const Str parts[] = {"\x1b[?1006l", "\x1b[?1002l", "\x1b[?1000l", "\x1b[?2004l",
                       "\x1b[0m",   "\x1b[?25h",   "\x1b[?1049l"};
  render_session(sink, sink_ctx, mouse ? parts : parts + 3, mouse ? 7 : 4);
}

} // namespace oat::tui
