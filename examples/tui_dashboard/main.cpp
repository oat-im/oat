// main.cpp - the loop: messages go through update, and the view becomes a
// frame; the map tiles are kept in step with the model as image placements.

#include "dashboard.h"

#include <cstdio>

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
// The map tiles as placements. The model holds which tile is where; the scene
// records the placements already sent to the Terminal, and sync_scene sends
// only what changed.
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

static void sync_graphics(Terminal& term, Graphics g) {
  if (term.caps.graphics == g) return;
  Caps caps = term.caps;
  caps.graphics = g;
  term.set_caps(caps);
}

// ---------------------------------------------------------------------------
// The loop
// ---------------------------------------------------------------------------

int main(int argc, char** argv) {
  Options opt;
  int code = parse_args(argc, argv, opt);
  if (code >= 0) return code;

  Allocator a = heap();
  Application app;
  if (!app.open({.mouse = opt.mouse, .tick_ns = TICK_NS}, a)) return 1;

  Model model = model_create(app.cols, app.rows, opt.mouse, a);
  Scene scene;
  Array<Command> commands;
  bool registered = false;

  Msg msg;
  while (app.wait()) {
    while (app.next(msg)) update(model, msg, commands, a);
    if (app.ready && !registered) {
      // The tiles are sized by the cell, which is known only now.
      update(model, Msg::make_user(DETECTED, pack_detected(app.term.caps, opt.graphics)), commands, a);
      register_tiles(scene, app.term, model.caps, a);
      registered = true;
    }
    for (const Command& c : commands) {
      switch (c.kind) {
      case CommandKind::Quit: app.quit(); break;
      case CommandKind::Redraw: app.term.invalidate(); break;
      }
    }
    commands.clear();

    if (registered) {
      sync_graphics(app.term, model.graphics);
      sync_scene(scene, app.term, model, a);
      view(model, app.term.begin_frame());
      app.term.end_frame(a);
    }
  }

  commands.free(a);
  model_destroy(model, a);
  app.close();
  return 0;
}
