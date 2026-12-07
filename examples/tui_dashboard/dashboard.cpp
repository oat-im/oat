// dashboard.cpp - the model, update, view and the tile art.

#include "dashboard.h"

#include <cstdarg>
#include <cstdio>

namespace dash {

static constexpr u32 LOG_CAP = 200;
static constexpr u32 TRAFFIC_CAP = 256;
static constexpr Str TAB_TITLES[TAB_COUNT] = {"Dashboard", "Log", "Help"};

static constexpr Color ACCENT = Color::rgb(95, 175, 255);
static constexpr Color MUTED = Color::rgb(140, 145, 155);
static constexpr Color BAR_BG = Color::rgb(30, 34, 44);
static constexpr Color WARN = Color::rgb(240, 190, 60);
static constexpr Color BAD = Color::rgb(235, 90, 80);
static constexpr Color GOOD = Color::rgb(110, 200, 110);

// ---------------------------------------------------------------------------
// Model
// ---------------------------------------------------------------------------

static void log_line(Model& m, const char* fmt, ...) OAT_PRINTF_LIKE(2, 3);

static void log_line(Model& m, const char* fmt, ...) {
  LogLine line;
  u64 tenths = m.ticks * TICK_NS / 100000000ull;
  int n = std::snprintf(line.text, sizeof(line.text), "%4u.%u  ",
                        static_cast<unsigned>(tenths / 10), static_cast<unsigned>(tenths % 10));
  va_list args;
  va_start(args, fmt);
  int k = std::vsnprintf(line.text + n, sizeof(line.text) - static_cast<usize>(n), fmt, args);
  va_end(args);
  u32 len = static_cast<u32>(n) + static_cast<u32>(k < 0 ? 0 : k);
  line.len = static_cast<u8>(min<u32>(len, static_cast<u32>(sizeof(line.text) - 1)));
  m.log.push_back_overwrite(line);
}

static u8 tile_at(const Model& m, u32 x, u32 y) { return m.map[y * MAP_W + x]; }

static void generate_map(Model& m) {
  for (u32 y = 0; y < MAP_H; ++y) {
    for (u32 x = 0; x < MAP_W; ++x) {
      // A lake in the lower left, a wall across the right, grass elsewhere.
      i32 dx = static_cast<i32>(x) - 2, dy = static_cast<i32>(y) - 4;
      u8 kind = Grass;
      if (dx * dx + 2 * dy * dy <= 6) kind = Water;
      else if (x == 7 && y != 2) kind = Stone;
      else if (m.rng.range(0, 12) == 0) kind = Stone;
      m.map[y * MAP_W + x] = kind;
    }
  }
  m.flag = 2 * MAP_W + 5;
  m.under_flag = m.map[m.flag];
  m.map[m.flag] = Flag;
}

Model model_create(u16 cols, u16 rows, bool mouse, Allocator& a) {
  static const Server SERVERS[SERVER_COUNT] = {
      {"eu-west-arena", "EU", 41, 64, 28, 0, ServerState::Up},
      {"eu-west-lobby", "EU", 112, 256, 25, 0, ServerState::Up},
      {"eu-north-1", "EU", 18, 64, 39, 0, ServerState::Up},
      {"us-east-arena", "US", 57, 64, 94, 0, ServerState::Up},
      {"us-east-lobby", "US", 201, 256, 90, 0, ServerState::Up},
      {"us-west-1", "US", 33, 64, 141, 0, ServerState::Draining},
      {"sa-east-1", "SA", 12, 32, 188, 0, ServerState::Up},
      {"ap-south-1", "AS", 29, 64, 162, 0, ServerState::Up},
      {"ap-north-arena", "AS", 60, 64, 233, 0, ServerState::Up},
      {"ap-north-lobby", "AS", 140, 256, 229, 0, ServerState::Up},
      {"oc-1", "OC", 0, 32, 281, 0, ServerState::Down},
      {"test-canary", "EU", 2, 8, 31, 0, ServerState::Up},
  };
  Model m;
  m.cols = cols;
  m.rows = rows;
  m.mouse = mouse;
  for (u32 i = 0; i < SERVER_COUNT; ++i) m.servers[i] = SERVERS[i];
  m.traffic = RingBuffer<u32>::create(TRAFFIC_CAP, a);
  m.log = RingBuffer<LogLine>::create(LOG_CAP, a);
  m.rng = Rng::seeded(0x0a7d0a7dull);
  generate_map(m);
  log_line(m, "started, %ux%u, asking the terminal what it can draw", static_cast<unsigned>(cols),
           static_cast<unsigned>(rows));
  return m;
}

void model_destroy(Model& m, Allocator& a) {
  m.traffic.free(a);
  m.log.free(a);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

Layout layout(u16 cols, u16 rows) {
  Layout l;
  if (cols < MIN_COLS || rows < MIN_ROWS) return l;
  l.fits = true;

  Rect screen{0, 0, cols, rows};
  const Constraint v_main[] = {Constraint::fixed(1), Constraint::fill(), Constraint::fixed(1)};
  Rect main[3];
  split(screen, Direction::Vertical, v_main, main);
  l.body = main[1];
  l.status = main[2];

  const Constraint h_header[] = {Constraint::fixed(26), Constraint::fill()};
  Rect header[2];
  split(main[0], Direction::Horizontal, h_header, header);
  l.tabs = header[0];
  l.caps = header[1];

  const Constraint v_body[] = {Constraint::fill(), Constraint::fixed(7)};
  Rect body[2];
  split(l.body, Direction::Vertical, v_body, body);
  l.log = body[1];

  const Constraint h_top[] = {Constraint::fill(),
                              Constraint::fixed(static_cast<u16>(MAP_W * 2 + 2))};
  Rect top[2];
  split(body[0], Direction::Horizontal, h_top, top, 1);

  const Constraint v_left[] = {Constraint::fill(), Constraint::fixed(5)};
  Rect left[2];
  split(top[0], Direction::Vertical, v_left, left);
  l.table = left[0];
  l.spark = left[1];
  Rect inner = shrink(l.table, 1, 1);
  l.table_rows = inner.h > 1 ? Rect{inner.x, static_cast<u16>(inner.y + 1), inner.w,
                                    static_cast<u16>(inner.h - 1)}
                             : Rect{};

  const Constraint v_right[] = {Constraint::fixed(static_cast<u16>(MAP_H + 2)),
                                Constraint::fixed(3), Constraint::fill()};
  Rect right[3];
  split(top[1], Direction::Vertical, v_right, right);
  l.map_block = right[0];
  l.map = shrink(l.map_block, 1, 1);
  l.gauge = right[1];
  l.detail = right[2];
  return l;
}

Rect tile_rect(Rect map, u32 tile) {
  return Rect{static_cast<u16>(map.x + (tile % MAP_W) * 2), static_cast<u16>(map.y + tile / MAP_W),
              2, 1};
}

bool map_uses_images(const Model& m) {
  return m.ready && m.tab == Tab::Dashboard && !m.glyph_map && layout(m.cols, m.rows).fits;
}

// ---------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------

static const char* graphics_name(Graphics g) {
  switch (g) {
  case Graphics::None: return "half blocks";
  case Graphics::Sixel: return "sixel";
  case Graphics::Kitty: return "kitty";
  }
  return "?";
}

static bool cell_known(const Caps& c) { return c.cell_w > 0 && c.cell_h > 0; }

static bool graphics_available(const Model& m, Graphics g) {
  switch (g) {
  case Graphics::None: return true;
  case Graphics::Sixel: return (m.caps.sixel || m.forced == Graphics::Sixel) && cell_known(m.caps);
  case Graphics::Kitty: return m.caps.kitty || m.forced == Graphics::Kitty;
  }
  return false;
}

u64 pack_detected(const Caps& caps, Option<Graphics> forced) {
  u64 p = static_cast<u64>(caps.graphics);
  p |= static_cast<u64>(caps.kitty) << 2;
  p |= static_cast<u64>(caps.sixel) << 3;
  p |= static_cast<u64>(caps.depth == ColorDepth::TrueColor) << 4;
  p |= static_cast<u64>(forced ? 1 + static_cast<u32>(*forced) : 0) << 5;
  p |= static_cast<u64>(caps.cell_w) << 16;
  p |= static_cast<u64>(caps.cell_h) << 32;
  return p;
}

static void on_detected(Model& m, u64 p) {
  m.caps.graphics = static_cast<Graphics>(p & 3);
  m.caps.kitty = ((p >> 2) & 1) != 0;
  m.caps.sixel = ((p >> 3) & 1) != 0;
  m.caps.depth = ((p >> 4) & 1) != 0 ? ColorDepth::TrueColor : ColorDepth::Indexed256;
  u32 forced = static_cast<u32>((p >> 5) & 3);
  m.forced = forced ? Option<Graphics>(static_cast<Graphics>(forced - 1)) : none;
  m.caps.cell_w = static_cast<u16>(p >> 16);
  m.caps.cell_h = static_cast<u16>(p >> 32);
  m.ready = true;

  log_line(m, "detected: kitty %s, sixel %s, cell %ux%u px, %s", m.caps.kitty ? "yes" : "no",
           m.caps.sixel ? "yes" : "no", static_cast<unsigned>(m.caps.cell_w),
           static_cast<unsigned>(m.caps.cell_h),
           m.caps.depth == ColorDepth::TrueColor ? "24-bit" : "256-colour");
  m.graphics = m.caps.graphics;
  if (m.forced) {
    if (graphics_available(m, *m.forced)) {
      m.graphics = *m.forced;
      log_line(m, "--graphics=%s overrides the detected %s", graphics_name(*m.forced),
               graphics_name(m.caps.graphics));
    } else {
      // Only Sixel can be refused: it is drawn at cell_w x cell_h per cell.
      m.graphics = Graphics::None;
      m.notice = "sixel off: cell size unknown";
      log_line(m, "--graphics=sixel: the cell size in pixels is unknown (no CSI 16 t reply,");
      log_line(m, "  no pixel size from the tty), so Sixel cannot be sized; using half blocks");
    }
  }
  m.caps.graphics = m.graphics;
  log_line(m, "graphics: %s", graphics_name(m.graphics));
}

static void keep_selection_visible(Model& m) {
  u32 rows = layout(m.cols, m.rows).table_rows.h;
  if (rows == 0) return;
  if (m.selected < m.table_offset) m.table_offset = m.selected;
  else if (m.selected - m.table_offset >= rows) m.table_offset = m.selected - rows + 1;
}

static void select_row(Model& m, i32 delta) {
  i32 row = clamp(static_cast<i32>(m.selected) + delta, 0, static_cast<i32>(SERVER_COUNT) - 1);
  m.selected = static_cast<u32>(row);
  keep_selection_visible(m);
}

static void cycle_graphics(Model& m) {
  if (!m.ready) return;
  static constexpr Graphics ORDER[3] = {Graphics::None, Graphics::Sixel, Graphics::Kitty};
  u32 at = static_cast<u32>(m.graphics);
  for (u32 step = 1; step <= 3; ++step) {
    Graphics g = ORDER[(at + step) % 3];
    if (!graphics_available(m, g)) continue;
    if (g != m.graphics)
      log_line(m, "graphics: %s -> %s", graphics_name(m.graphics), graphics_name(g));
    m.graphics = g;
    return;
  }
}

static void key_text(const KeyMsg& k, char* out, usize size) {
  static const char* const NAMES[] = {"",     "Enter",  "Tab",      "Backspace", "Esc", "Up",
                                      "Down", "Left",   "Right",    "Home",      "End", "PageUp",
                                      "PageDown", "Insert", "Delete", "F1",       "F2",  "F3",
                                      "F4",   "F5",     "F6",       "F7",        "F8",  "F9",
                                      "F10",  "F11",    "F12"};
  char mods[24];
  std::snprintf(mods, sizeof(mods), "%s%s%s", (k.mods & mod::Ctrl) ? "Ctrl+" : "",
                (k.mods & mod::Alt) ? "Alt+" : "", (k.mods & mod::Shift) ? "Shift+" : "");
  if (k.key != Key::Char) {
    std::snprintf(out, size, "%s%s", mods, NAMES[static_cast<u32>(k.key)]);
  } else if (k.codepoint < 0x20 || k.codepoint == 0x7f) {
    std::snprintf(out, size, "%sU+%04X", mods, static_cast<unsigned>(k.codepoint));
  } else {
    char utf8[5] = {};
    utf8_encode(k.codepoint, utf8);
    std::snprintf(out, size, "%s'%s'", mods, utf8);
  }
}

static void on_key(Model& m, const KeyMsg& k, Array<Command>& commands, Allocator& a) {
  char name[40];
  key_text(k, name, sizeof(name));
  log_line(m, "key %s", name);

  if (k.key == Key::Char) {
    if (k.mods & mod::Ctrl) {
      if (k.codepoint == 'c') commands.push(Command{CommandKind::Quit}, a);
      if (k.codepoint == 'l') commands.push(Command{CommandKind::Redraw}, a);
      return;
    }
    if (k.mods & mod::Alt) return;
    switch (k.codepoint) {
    case 'q': commands.push(Command{CommandKind::Quit}, a); break;
    case '1':
    case '2':
    case '3': m.tab = static_cast<Tab>(k.codepoint - '1'); break;
    case 'g': cycle_graphics(m); break;
    case 'm':
      m.glyph_map = !m.glyph_map;
      log_line(m, "map: %s", m.glyph_map ? "glyphs drawn by the application" : "image placements");
      break;
    case 'b': m.braille = !m.braille; break;
    case 'j': select_row(m, 1); break;
    case 'k': select_row(m, -1); break;
    default: break;
    }
    return;
  }

  i32 page = max<i32>(1, layout(m.cols, m.rows).table_rows.h);
  switch (k.key) {
  case Key::Tab: {
    u32 step = (k.mods & mod::Shift) ? TAB_COUNT - 1 : 1;
    m.tab = static_cast<Tab>((static_cast<u32>(m.tab) + step) % TAB_COUNT);
    break;
  }
  case Key::Up: select_row(m, -1); break;
  case Key::Down: select_row(m, 1); break;
  case Key::PageUp: select_row(m, -page); break;
  case Key::PageDown: select_row(m, page); break;
  case Key::Home: select_row(m, -static_cast<i32>(SERVER_COUNT)); break;
  case Key::End: select_row(m, static_cast<i32>(SERVER_COUNT)); break;
  default: break;
  }
}

static Option<u32> tab_at(const Layout& l, u16 x) {
  // The same arithmetic as draw_tabs: " title " and a one-column divider.
  u32 at = l.tabs.x;
  for (u32 i = 0; i < TAB_COUNT; ++i) {
    u32 end = at + 2 + text_width(TAB_TITLES[i]);
    if (x >= at && x < end) return i;
    at = end + 1;
  }
  return none;
}

static void on_mouse(Model& m, const MouseMsg& mm) {
  static const char* const KINDS[] = {"press", "release", "motion", "wheel up", "wheel down"};
  static const char* const BUTTONS[] = {"left", "middle", "right", ""};
  if (mm.kind == MouseKind::Motion) return; // drags would flood the log
  log_line(m, "mouse %s %s at %u,%u", KINDS[static_cast<u32>(mm.kind)],
           BUTTONS[static_cast<u32>(mm.button)], static_cast<unsigned>(mm.x),
           static_cast<unsigned>(mm.y));

  Layout l = layout(m.cols, m.rows);
  if (!l.fits) return;
  bool dash = m.tab == Tab::Dashboard;
  if (dash && (mm.kind == MouseKind::WheelUp || mm.kind == MouseKind::WheelDown) &&
      l.table.contains(mm.x, mm.y)) {
    select_row(m, mm.kind == MouseKind::WheelUp ? -1 : 1);
    return;
  }
  if (mm.kind != MouseKind::Press || mm.button != MouseButton::Left) return;

  if (l.tabs.contains(mm.x, mm.y)) {
    if (Option<u32> t = tab_at(l, mm.x)) m.tab = static_cast<Tab>(*t);
  } else if (dash && l.table_rows.contains(mm.x, mm.y)) {
    u32 row = m.table_offset + (mm.y - l.table_rows.y);
    if (row < SERVER_COUNT) m.selected = row;
  } else if (dash && l.map.contains(mm.x, mm.y)) {
    u32 tile = static_cast<u32>(mm.y - l.map.y) * MAP_W + (mm.x - l.map.x) / 2u;
    if (tile == m.flag) return;
    m.map[tile] = static_cast<u8>((m.map[tile] + 1) % Flag); // Grass, Water, Stone
    log_line(m, "tile %u,%u is now %s", tile % MAP_W, tile / MAP_W,
             m.map[tile] == Grass ? "grass" : m.map[tile] == Water ? "water" : "stone");
  }
}

static u32 walk(Rng& rng, u32 v, u32 step, u32 lo, u32 hi) {
  i64 next = static_cast<i64>(v) + rng.range(0, 2 * step + 1) - static_cast<i64>(step);
  return static_cast<u32>(clamp<i64>(next, lo, hi));
}

static void move_flag(Model& m) {
  u32 x = m.flag % MAP_W, y = m.flag / MAP_W;
  u32 options[4];
  u32 n = 0;
  if (x > 0 && tile_at(m, x - 1, y) == Grass) options[n++] = m.flag - 1;
  if (x + 1 < MAP_W && tile_at(m, x + 1, y) == Grass) options[n++] = m.flag + 1;
  if (y > 0 && tile_at(m, x, y - 1) == Grass) options[n++] = m.flag - MAP_W;
  if (y + 1 < MAP_H && tile_at(m, x, y + 1) == Grass) options[n++] = m.flag + MAP_W;
  u32 next = 0;
  if (n > 0) {
    next = options[m.rng.range(0, n)];
  } else {
    // Boxed in: jump to some grass, if there is any.
    u32 start = m.rng.range(0, MAP_TILES);
    u32 i = 0;
    while (i < MAP_TILES && m.map[(start + i) % MAP_TILES] != Grass) ++i;
    if (i == MAP_TILES) return;
    next = (start + i) % MAP_TILES;
  }
  m.map[m.flag] = m.under_flag;
  m.under_flag = m.map[next];
  m.map[next] = Flag;
  m.flag = next;
}

static void on_tick(Model& m) {
  ++m.ticks;
  for (Server& s : m.servers) {
    if (s.state == ServerState::Down) {
      if (m.rng.range(0, 60) == 0) s.state = ServerState::Up;
      s.players = 0;
      s.cpu = 0;
      continue;
    }
    if (m.rng.range(0, 400) == 0) s.state = ServerState::Down;
    else if (m.rng.range(0, 150) == 0)
      s.state = s.state == ServerState::Up ? ServerState::Draining : ServerState::Up;
    u32 step = s.cap / 32 + 1;
    s.players = s.state == ServerState::Draining && s.players > 0 && m.rng.range(0, 3) == 0
                    ? s.players - 1
                    : walk(m.rng, s.players, step, 0, s.cap);
    s.ping_ms = walk(m.rng, s.ping_ms, 3, 5, 400);
    s.cpu = min<u32>(100, 8 + s.players * 80 / s.cap + m.rng.range(0, 8));
  }
  m.traffic_level = m.rng.range(0, 30) == 0 ? 90 + m.rng.range(0, 10)
                                           : walk(m.rng, m.traffic_level, 8, 3, 80);
  m.traffic.push_back_overwrite(m.traffic_level);
  if (m.ticks % 4 == 0) move_flag(m);
}

static void on_paste(Model& m, const PasteMsg& p) {
  for (u32 i = 0; i < p.len && m.paste_preview_len < sizeof(m.paste_preview); ++i) {
    u8 c = p.data[i];
    m.paste_preview[m.paste_preview_len++] = c >= 0x20 && c < 0x7f ? static_cast<char>(c) : '.';
  }
  m.paste_bytes += p.len;
  if (!p.last) return;
  log_line(m, "paste: %u bytes%s \"%.*s%s\"", static_cast<unsigned>(m.paste_bytes),
           p.truncated ? " (truncated)" : "", static_cast<int>(m.paste_preview_len),
           m.paste_preview, m.paste_bytes > m.paste_preview_len ? "..." : "");
  m.paste_bytes = 0;
  m.paste_preview_len = 0;
}

void update(Model& m, const Msg& msg, Array<Command>& commands, Allocator& a) {
  switch (msg.kind) {
  case MsgKind::Key: on_key(m, msg.key, commands, a); break;
  case MsgKind::Mouse: on_mouse(m, msg.mouse); break;
  case MsgKind::Resize:
    m.cols = msg.resize.cols;
    m.rows = msg.resize.rows;
    log_line(m, "resize %ux%u", static_cast<unsigned>(m.cols), static_cast<unsigned>(m.rows));
    keep_selection_visible(m);
    break;
  case MsgKind::Tick: on_tick(m); break;
  case MsgKind::Paste: on_paste(m, msg.paste); break;
  case MsgKind::Reply: break; // Detect takes the replies; a late one never gets here
  case MsgKind::User:
    if (msg.user.id == DETECTED) on_detected(m, msg.user.payload);
    break;
  }
}

// ---------------------------------------------------------------------------
// View
// ---------------------------------------------------------------------------

static BlockData block(Str title, bool focused = false) {
  BlockData b;
  b.title = title;
  b.type = BorderType::Rounded;
  b.border_style.fg = focused ? ACCENT : MUTED;
  b.title_style = Style{focused ? ACCENT : Color{}, Color{}, attr::Bold};
  return b;
}

static void view_header(const Model& m, Buffer& f, const Layout& l) {
  Style bar{Color{}, BAR_BG, 0};
  f.fill(Rect{0, 0, f.w, 1}, " ", bar);
  TabsData tabs;
  tabs.titles = Span<const Str>(TAB_TITLES, TAB_COUNT);
  tabs.selected = static_cast<u32>(m.tab);
  tabs.style = bar;
  tabs.selected_style = Style{Color::rgb(10, 10, 10), ACCENT, attr::Bold};
  draw_tabs(f, l.tabs, tabs);

  char caps[96];
  char cell[24] = "cell ?";
  if (cell_known(m.caps))
    std::snprintf(cell, sizeof(cell), "cell %ux%u", static_cast<unsigned>(m.caps.cell_w),
                  static_cast<unsigned>(m.caps.cell_h));
  int n = std::snprintf(caps, sizeof(caps), "%s%s  %s  %s  %ux%u ", graphics_name(m.graphics),
                        m.forced == m.graphics ? " (forced)" : "",
                        m.caps.depth == ColorDepth::TrueColor ? "24-bit" : "256 colours", cell,
                        static_cast<unsigned>(m.cols), static_cast<unsigned>(m.rows));
  Str text(caps, static_cast<usize>(clamp(n, 0, static_cast<int>(sizeof(caps)) - 1)));
  u32 w = text_width(text);
  u16 x = w < l.caps.w ? static_cast<u16>(l.caps.right() - w) : l.caps.x;
  f.put(x, l.caps.y, text, Style{MUTED, BAR_BG, 0}, l.caps);
}

static void view_status(const Model& m, Buffer& f, const Layout& l) {
  Style bar{MUTED, BAR_BG, 0};
  f.fill(l.status, " ", bar);
  f.put(l.status.x, l.status.y,
        " q quit  Tab tabs  \xe2\x86\x91\xe2\x86\x93 select  g graphics  m map  b braille", bar,
        l.status);
  if (!m.notice.empty()) {
    // The notice wins over the key hints it overlaps.
    u32 w = text_width(m.notice) + 2;
    u16 at = w < l.status.w ? static_cast<u16>(l.status.right() - w) : l.status.x;
    f.put(at, l.status.y, " ", bar, l.status);
    f.put(static_cast<u16>(at + 1), l.status.y, m.notice, Style{WARN, BAR_BG, attr::Bold},
          l.status);
  }
}

static void view_table(const Model& m, Buffer& f, const Layout& l) {
  static constexpr const char* STATES[] = {"up", "draining", "down"};
  char text[SERVER_COUNT][4][16];
  Str cells[SERVER_COUNT * 6];
  for (u32 i = 0; i < SERVER_COUNT; ++i) {
    const Server& s = m.servers[i];
    std::snprintf(text[i][0], 16, "%u/%u", static_cast<unsigned>(s.players),
                  static_cast<unsigned>(s.cap));
    std::snprintf(text[i][1], 16, "%ums", static_cast<unsigned>(s.ping_ms));
    std::snprintf(text[i][2], 16, "%u%%", static_cast<unsigned>(s.cpu));
    Str* row = cells + i * 6;
    row[0] = s.name;
    row[1] = s.region;
    row[2] = text[i][0];
    row[3] = text[i][1];
    row[4] = text[i][2];
    row[5] = STATES[static_cast<u32>(s.state)];
  }
  static constexpr Constraint WIDTHS[] = {Constraint::fill(),     Constraint::fixed(6),
                                          Constraint::fixed(7),   Constraint::fixed(6),
                                          Constraint::fixed(4),   Constraint::fixed(8)};
  static constexpr Str HEADER[] = {"Server", "Region", "Players", "Ping", "CPU", "State"};

  Rect inner = draw_block(f, l.table, block(" Servers ", true));
  TableData t;
  t.widths = WIDTHS;
  t.header = HEADER;
  t.cells = Span<const Str>(cells, SERVER_COUNT * 6);
  t.selected = m.selected;
  t.offset = m.table_offset; // update keeps the selection in view
  t.header_style = Style{MUTED, Color{}, attr::Bold | attr::Underline};
  t.selected_style = Style{Color::rgb(10, 10, 10), ACCENT, 0};
  draw_table(f, inner, t);

  // Colour the State column of the rows that are not selected.
  for (u32 r = 0; r < l.table_rows.h && m.table_offset + r < SERVER_COUNT; ++r) {
    u32 i = m.table_offset + r;
    if (i == m.selected) continue;
    ServerState st = m.servers[i].state;
    Color c = st == ServerState::Up ? GOOD : st == ServerState::Draining ? WARN : BAD;
    u16 y = static_cast<u16>(l.table_rows.y + r);
    u16 x0 =
        l.table_rows.right() >= 8 ? static_cast<u16>(l.table_rows.right() - 8) : l.table_rows.x;
    f.set_style(Rect{x0, y, static_cast<u16>(l.table_rows.right() - x0), 1}, Style{c, Color{}, 0});
  }
}

static void view_traffic(const Model& m, Buffer& f, const Layout& l) {
  u32 values[TRAFFIC_CAP];
  for (u32 i = 0; i < m.traffic.len; ++i) values[i] = m.traffic[i];
  char title[48];
  std::snprintf(title, sizeof(title), " Traffic %u KB/s (b: %s) ",
                static_cast<unsigned>(m.traffic.is_empty() ? 0 : m.traffic[m.traffic.len - 1]),
                m.braille ? "braille" : "blocks");
  Rect inner = draw_block(f, l.spark, block(title));
  SparklineData s;
  s.values = Span<const u32>(values, m.traffic.len);
  s.max = 100;
  s.style.fg = GOOD;
  s.braille = m.braille;
  draw_sparkline(f, inner, s);
}

static void view_glyph_map(const Model& m, Buffer& f, Rect map) {
  struct Glyph {
    Str text;
    Style style;
  };
  static constexpr Color GRASS = Color::rgb(60, 130, 55);
  static const Glyph GLYPHS[TILE_KINDS] = {
      {",.", Style{Color::rgb(120, 190, 90), GRASS, 0}},
      {"~~", Style{Color::rgb(150, 200, 250), Color::rgb(40, 90, 190), 0}},
      {"\xe2\x96\x93\xe2\x96\x93", Style{Color::rgb(160, 160, 165), Color::rgb(90, 90, 95), 0}},
      {"\xe2\x96\xb2 ", Style{Color::rgb(230, 40, 40), GRASS, attr::Bold}},
  };
  for (u32 i = 0; i < MAP_TILES; ++i) {
    Rect r = tile_rect(map, i);
    const Glyph& g = GLYPHS[m.map[i]];
    f.put(r.x, r.y, g.text, g.style, r);
  }
}

static void view_map(const Model& m, Buffer& f, const Layout& l) {
  const char* how = map_uses_images(m) ? graphics_name(m.graphics) : "glyphs";
  char title[32];
  std::snprintf(title, sizeof(title), " Map: %s ", how);
  draw_block(f, l.map_block, block(title));
  // With placements the terminal draws the tiles; with Kitty or Sixel it
  // blanks these cells and with half blocks it draws over them.
  if (!map_uses_images(m)) view_glyph_map(m, f, l.map);
}

static void view_selected(const Model& m, Buffer& f, const Layout& l) {
  const Server& s = m.servers[m.selected];
  char label[32];
  std::snprintf(label, sizeof(label), "%u/%u players", static_cast<unsigned>(s.players),
                static_cast<unsigned>(s.cap));
  Rect inner = draw_block(f, l.gauge, block(Str(s.name)));
  GaugeData g;
  g.ratio = s.cap ? static_cast<f64>(s.players) / s.cap : 0;
  g.label = label;
  g.bar = g.ratio > 0.9 ? BAD : g.ratio > 0.7 ? WARN : GOOD;
  g.style = Style{Color{}, Color::rgb(45, 50, 60), attr::Bold};
  draw_gauge(f, inner, g);

  char detail[160];
  int n =
      std::snprintf(detail, sizeof(detail),
                    "region %s\nping %ums, cpu %u%%\nflag at %u,%u\nclick a tile to change it",
                    s.region, static_cast<unsigned>(s.ping_ms), static_cast<unsigned>(s.cpu),
                    static_cast<unsigned>(m.flag % MAP_W), static_cast<unsigned>(m.flag / MAP_W));
  ParagraphData p;
  p.text = Str(detail, static_cast<usize>(clamp(n, 0, static_cast<int>(sizeof(detail)) - 1)));
  p.style.fg = MUTED;
  draw_paragraph(f, shrink(l.detail, 1, 0), p);
}

static void view_log(const Model& m, Buffer& f, Rect area, bool wrap) {
  Str lines[LOG_CAP];
  for (u32 i = 0; i < m.log.len; ++i) lines[i] = Str(m.log[i].text, m.log[i].len);
  Rect inner = draw_block(f, area, block(" Events "));
  LogData d;
  d.lines = Span<const Str>(lines, m.log.len);
  d.wrap = wrap;
  draw_log(f, inner, d);
}

static void view_help(const Model& m, Buffer& f, Rect area) {
  char text[1400];
  int n = std::snprintf(
      text, sizeof(text),
      "Keys\n"
      "  q, Ctrl+C       quit\n"
      "  Tab, 1 2 3      switch tabs (Shift+Tab goes back); clicking a tab works too\n"
      "  Up Down j k     select a server; PageUp PageDown Home End; click a row\n"
      "  g               cycle the graphics mode among what the terminal offers\n"
      "  m               draw the map as glyphs instead of image placements\n"
      "  b               sparkline in blocks or braille\n"
      "  Ctrl+L          redraw everything\n"
      "  paste, click    both are logged on the Log tab\n"
      "\n"
      "Terminal\n"
      "  kitty graphics  %s\n"
      "  sixel           %s\n"
      "  cell size       %ux%u px\n"
      "  colour          %s\n"
      "  in use          %s%s\n"
      "\n"
      "Kitty and Sixel show the map tiles as images. Without either, placed images are "
      "half blocks, two pixels per cell, which is too coarse for 16x16 tiles: press m to see "
      "the glyph map an application would draw instead.",
      m.caps.kitty ? "yes" : "no", m.caps.sixel ? "yes" : "no",
      static_cast<unsigned>(m.caps.cell_w), static_cast<unsigned>(m.caps.cell_h),
      m.caps.depth == ColorDepth::TrueColor ? "24-bit" : "256 colours", graphics_name(m.graphics),
      m.forced ? " (--graphics)" : "");
  Rect inner = draw_block(f, area, block(" Help ", true));
  ParagraphData p;
  p.text = Str(text, static_cast<usize>(clamp(n, 0, static_cast<int>(sizeof(text)) - 1)));
  draw_paragraph(f, shrink(inner, 1, 0), p);
}

void view(const Model& m, Buffer& f) {
  Layout l = layout(m.cols, m.rows);
  if (!l.fits) {
    char need[48];
    int n = std::snprintf(need, sizeof(need), "%ux%u, needs %ux%u", static_cast<unsigned>(m.cols),
                          static_cast<unsigned>(m.rows), static_cast<unsigned>(MIN_COLS),
                          static_cast<unsigned>(MIN_ROWS));
    Str lines[2] = {"Terminal too small", Str(need, static_cast<usize>(clamp(n, 0, 47)))};
    Rect r = centered(f.area(), static_cast<u16>(text_width(lines[1])), 2);
    for (u16 i = 0; i < 2; ++i) {
      u16 w = static_cast<u16>(text_width(lines[i]));
      u16 x = w < f.w ? static_cast<u16>((f.w - w) / 2) : 0;
      f.put(x, static_cast<u16>(r.y + i), lines[i], Style{i == 0 ? WARN : MUTED, Color{}, 0});
    }
    return;
  }

  view_header(m, f, l);
  switch (m.tab) {
  case Tab::Dashboard:
    view_table(m, f, l);
    view_traffic(m, f, l);
    view_map(m, f, l);
    view_selected(m, f, l);
    view_log(m, f, l.log, false);
    break;
  case Tab::Log: view_log(m, f, l.body, true); break;
  case Tab::Help: view_help(m, f, l.body); break;
  }
  view_status(m, f, l);
}

// ---------------------------------------------------------------------------
// Tile art
// ---------------------------------------------------------------------------

static u32 tile_hash(u32 x, u32 y, u32 salt) {
  u32 h = x * 374761393u + y * 668265263u + salt * 2246822519u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

static void tile_put(u8* out, u32 x, u32 y, u8 r, u8 g, u8 b) {
  u8* p = out + (y * TILE_PX + x) * 4;
  p[0] = r;
  p[1] = g;
  p[2] = b;
  p[3] = 255;
}

static void tile_grass(u8* out) {
  for (u32 y = 0; y < TILE_PX; ++y) {
    for (u32 x = 0; x < TILE_PX; ++x) {
      u32 h = tile_hash(x, y, 1);
      if (h % 7 == 0) tile_put(out, x, y, 110, 190, 80);
      else if (h % 11 == 0) tile_put(out, x, y, 45, 105, 40);
      else tile_put(out, x, y, 70, 150, 60);
    }
  }
}

void tile_pixels(TileKind kind, u8 out[TILE_PX * TILE_PX * 4]) {
  switch (kind) {
  case Grass: tile_grass(out); break;
  case Water:
    for (u32 y = 0; y < TILE_PX; ++y) {
      for (u32 x = 0; x < TILE_PX; ++x) {
        bool crest = y % 4 == 1 && (x + (y / 4) * 3) % 8 < 3;
        bool trough = y % 4 == 2 && (x + (y / 4) * 3 + 1) % 8 < 3;
        if (crest) tile_put(out, x, y, 140, 190, 245);
        else if (trough) tile_put(out, x, y, 70, 125, 215);
        else tile_put(out, x, y, 40, 90, 190);
      }
    }
    break;
  case Stone:
    for (u32 y = 0; y < TILE_PX; ++y) {
      for (u32 x = 0; x < TILE_PX; ++x) {
        bool mortar = y % 4 == 3 || (x + (y / 4 % 2) * 4) % 8 == 7;
        u8 v = static_cast<u8>(140 + tile_hash(x, y, 3) % 24);
        if (mortar) tile_put(out, x, y, 80, 80, 86);
        else tile_put(out, x, y, v, v, static_cast<u8>(v + 5));
      }
    }
    break;
  case Flag:
    tile_grass(out);
    for (u32 y = 2; y < 15; ++y) tile_put(out, 4, y, 110, 80, 50);
    for (u32 y = 2; y < 8; ++y)
      for (u32 x = 5; x < 13; ++x)
        if (y == 7) tile_put(out, x, y, 170, 30, 30);
        else tile_put(out, x, y, 225, 45, 45);
    break;
  case TILE_KINDS: break;
  }
}

} // namespace dash
