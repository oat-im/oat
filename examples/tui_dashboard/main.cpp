// main.cpp - the loop: console bytes become messages, messages go through
// Detect and update, and once per change the view becomes a frame.

#include "console.h"
#include "dashboard.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace oat;
using namespace oat::tui;
using namespace dash;

static const char USAGE[] =
    "usage: oat_tui_dashboard [--graphics=auto|kitty|sixel|none] [--mouse|--no-mouse]\n"
    "\n"
    "  --graphics=MODE  draw images with MODE whatever the terminal reports (default auto)\n"
    "  --mouse          report mouse clicks (default)\n"
    "  --no-mouse       leave the mouse to the terminal, e.g. for selecting text\n"
    "  --help           show this\n"
    "\n"
    "Keys: q quit, Tab tabs, arrows select, g graphics mode, m glyph map, b braille.\n";

struct Options {
  Option<Graphics> graphics; // none: as detected
  bool mouse = true;
};

// Returns -1 to go on, or the exit code.
static int parse_args(int argc, char** argv, Options& o) {
  for (int i = 1; i < argc; ++i) {
    Str arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      std::fputs(USAGE, stdout);
      return 0;
    } else if (arg == "--mouse") {
      o.mouse = true;
    } else if (arg == "--no-mouse") {
      o.mouse = false;
    } else if (arg == "--graphics=auto") {
      o.graphics = none;
    } else if (arg == "--graphics=kitty") {
      o.graphics = Graphics::Kitty;
    } else if (arg == "--graphics=sixel") {
      o.graphics = Graphics::Sixel;
    } else if (arg == "--graphics=none") {
      o.graphics = Graphics::None;
    } else {
      std::fprintf(stderr, "oat_tui_dashboard: unknown argument '%s'\n\n%s", argv[i], USAGE);
      return 2;
    }
  }
  return -1;
}

// ---------------------------------------------------------------------------
// Output, and putting the terminal back on every way out
// ---------------------------------------------------------------------------

static bool g_entered = false;
static bool g_mouse = true;

static void sink(void*, Span<const u8> bytes) { console_write(bytes); }

static void restore_terminal() {
  if (g_entered) {
    g_entered = false;
    leave(sink, nullptr, g_mouse);
  }
  console_close();
}

static void on_assert(const char* expr, const char* file, int line) {
  restore_terminal();
  std::fprintf(stderr, "oat_tui_dashboard: assertion failed: %s (%s:%d)\n", expr, file, line);
}

static void kitty_clear(Allocator& a) {
  Array<u8> bytes;
  kitty_delete_all(bytes, a);
  sink(nullptr, bytes.span());
  bytes.free(a);
}

// ---------------------------------------------------------------------------
// The map tiles as placements. The model says which tile is where; the scene
// remembers what the Terminal was told, and sync_scene tells it the difference.
// ---------------------------------------------------------------------------

struct Scene {
  u32 images[TILE_KINDS] = {};
  u32 placements[MAP_TILES] = {}; // 0: not placed
  u8 kinds[MAP_TILES] = {};
  Rect rects[MAP_TILES] = {};
};

static void register_tiles(Scene& s, Terminal& term, const Caps& caps, Allocator& a) {
  // Kitty and Ghostty scale a placement with linear filtering, so each tile is
  // registered at the placement's pixel size (2 x 1 cells), nearest-neighbour
  // scaled; Sixel draws at that size too and then needs no scaling of its own.
  // Without a cell size, a whole multiple of the tile.
  u16 w = static_cast<u16>(TILE_PX * 2), h = static_cast<u16>(TILE_PX * 2);
  if (caps.cell_w > 0 && caps.cell_h > 0 && caps.cell_w <= 2048 && caps.cell_h <= 4096) {
    w = static_cast<u16>(caps.cell_w * 2);
    h = caps.cell_h;
  }
  Array<u8> scaled;
  scaled.resize(static_cast<u32>(w) * h * 4, a);
  u8 tile[TILE_PX * TILE_PX * 4];
  for (u32 k = 0; k < TILE_KINDS; ++k) {
    tile_pixels(static_cast<TileKind>(k), tile);
    Pixels img = scale_nearest(Pixels{tile, TILE_PX, TILE_PX}, w, h, scaled.span());
    s.images[k] = term.add_image(img, a);
  }
  scaled.free(a);
}

static void sync_scene(Scene& s, Terminal& term, const Model& m, Allocator& a) {
  bool show = map_uses_images(m);
  Rect map = layout(m.cols, m.rows).map;
  for (u32 i = 0; i < MAP_TILES; ++i) {
    if (!show) {
      if (s.placements[i]) term.remove_placement(s.placements[i]);
      s.placements[i] = 0;
      continue;
    }
    Rect r = tile_rect(map, i);
    u8 kind = m.map[i];
    if (!s.placements[i]) {
      s.placements[i] = term.place(s.images[kind], r, a);
    } else {
      if (r != s.rects[i]) term.move_placement(s.placements[i], r);
      if (kind != s.kinds[i]) term.set_placement_image(s.placements[i], s.images[kind]);
    }
    s.rects[i] = r;
    s.kinds[i] = kind;
  }
}

// A full redraw deletes Kitty images only when it is drawn with Kitty, so
// leaving Kitty deletes them here; every other change is the full redraw.
static void sync_graphics(Terminal& term, Graphics g, Allocator& a) {
  if (term.caps.graphics == g) return;
  if (term.caps.graphics == Graphics::Kitty) kitty_clear(a);
  term.caps.graphics = g;
  term.invalidate();
}

// ---------------------------------------------------------------------------
// The loop
// ---------------------------------------------------------------------------

static void run(const Options& opt) {
  Allocator a = heap();
  ConsoleSize size = console_size();
  enter(sink, nullptr, opt.mouse);
  g_entered = true;

  Model model = model_create(size.cols, size.rows, opt.mouse, a);
  char term_name[128];
  char colorterm[64];
  DetectHints hints;
  hints.term = console_env("TERM", Span<char>(term_name, sizeof(term_name)));
  hints.colorterm = console_env("COLORTERM", Span<char>(colorterm, sizeof(colorterm)));
  hints.cell_w = size.cell_w;
  hints.cell_h = size.cell_h;
  u64 now = console_now_ns();
  Detect detect = Detect::begin(hints, now, sink, nullptr);

  Input input;
  Terminal term;
  bool have_term = false;
  Scene scene;
  Array<Command> commands;
  bool quit = false;
  bool dirty = false;
  u64 next_tick = now + TICK_NS;
  u8 buf[4096];

  auto dispatch = [&](const Msg& msg) {
    update(model, msg, commands, a);
    dirty = true;
  };
  // Every message passes Detect first: it takes the terminal's replies, even
  // late ones, and hands back keys typed during the handshake.
  auto drain = [&] {
    Msg msg;
    while (input.next(msg))
      if (!detect.on_msg(msg, now)) dispatch(msg);
  };

  while (!quit) {
    now = console_now_ns();
    u64 timeout = next_tick > now ? next_tick - now : 0;
    if (input.has_pending()) timeout = min(timeout, input.esc_timeout_ns);
    if (!have_term && detect.done) timeout = 0;
    ConsoleEvent ev = console_wait(Span<u8>(buf, sizeof(buf)), timeout);
    now = console_now_ns();
    if (ev.quit) break;

    if (ev.len) {
      input.feed(Span<const u8>(buf, ev.len), now);
      drain();
    }
    input.flush(now); // a lone Esc becomes a key once it has waited long enough
    drain();

    if (ev.resized) {
      ConsoleSize s = console_size();
      if (s.cols != model.cols || s.rows != model.rows) {
        if (have_term) term.resize(s.cols, s.rows, a);
        dispatch(Msg::make_resize(s.cols, s.rows));
      }
    }
    if (now >= next_tick) {
      next_tick = max(next_tick + TICK_NS, now);
      dispatch(Msg::make_tick(now));
    }
    if (!have_term && detect.poll(now)) {
      dispatch(Msg::make_user(DETECTED, pack_detected(detect.caps, opt.graphics)));
      term = Terminal::create(model.cols, model.rows, model.caps, sink, nullptr, a);
      register_tiles(scene, term, model.caps, a);
      have_term = true;
    }

    for (const Command& c : commands) {
      switch (c.kind) {
      case CommandKind::Quit: quit = true; break;
      case CommandKind::Redraw:
        if (have_term) term.invalidate();
        break;
      }
    }
    commands.clear();

    if (have_term && dirty && !quit) {
      sync_graphics(term, model.graphics, a);
      sync_scene(scene, term, model, a);
      view(model, term.begin_frame());
      term.end_frame(a);
      dirty = false;
    }
  }

  if (have_term) {
    if (term.caps.graphics == Graphics::Kitty) kitty_clear(a);
    term.destroy(a);
  }
  restore_terminal();
  commands.free(a);
  model_destroy(model, a);
}

int main(int argc, char** argv) {
  Options opt;
  int code = parse_args(argc, argv, opt);
  if (code >= 0) return code;
  if (!console_open()) return 1;
  g_mouse = opt.mouse;
  std::atexit(restore_terminal);
  set_assert_handler(on_assert);
  run(opt);
  console_exit_by_signal();
  return 0;
}
