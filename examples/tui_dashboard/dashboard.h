// dashboard.h - the application: model, update and view, in the convention
// described at the top of oat/tui/terminal.h. Nothing here does I/O.
#pragma once

#include <oat/oat.h>
#include <oat/tui.h>

namespace dash {

using namespace oat;
using namespace oat::tui;

inline constexpr u16 MIN_COLS = 64;
inline constexpr u16 MIN_ROWS = 20;
inline constexpr u32 SERVER_COUNT = 12;
inline constexpr u16 MAP_W = 10; // tiles; each tile is 2 columns by 1 row
inline constexpr u16 MAP_H = 6;
inline constexpr u32 MAP_TILES = MAP_W * MAP_H;
inline constexpr u16 TILE_PX = 16;
inline constexpr u64 TICK_NS = 250ull * 1000 * 1000;

enum class Tab : u8 { Dashboard, Log, Help };
inline constexpr u32 TAB_COUNT = 3;

enum TileKind : u8 { Grass, Water, Stone, Flag, TILE_KINDS };

enum class ServerState : u8 { Up, Draining, Down };

struct Server {
  const char* name;
  const char* region;
  u32 players;
  u32 cap;
  u32 ping_ms;
  u32 cpu; // percent
  ServerState state;
};

struct LogLine {
  char text[96];
  u8 len;
};

// User messages the loop sends; the payload of DETECTED is pack_detected().
enum UserMsgId : u32 { DETECTED = 1 };

struct Model {
  u16 cols = 80;
  u16 rows = 24;
  bool ready = false;      // detection is over and the terminal exists
  Caps caps;               // what the terminal reported
  Option<Graphics> forced; // --graphics
  Graphics graphics = Graphics::None; // what the renderer uses now
  bool mouse = true;
  Str notice;              // a static string shown on the status line

  Tab tab = Tab::Dashboard;
  Server servers[SERVER_COUNT];
  u32 selected = 0;
  u32 table_offset = 0;

  RingBuffer<u32> traffic; // samples, oldest first
  u32 traffic_level = 40;
  bool braille = false;

  u8 map[MAP_TILES];       // TileKind per tile, row-major
  u32 flag = 0;            // the tile the flag is on
  u8 under_flag = Grass;
  bool glyph_map = false;  // draw the map as text instead of placing images

  RingBuffer<LogLine> log;
  u32 paste_bytes = 0;
  char paste_preview[24];
  u8 paste_preview_len = 0;

  u64 ticks = 0;
  Rng rng;
};

Model model_create(u16 cols, u16 rows, bool mouse, Allocator& a);
void model_destroy(Model& m, Allocator& a);

// Side effects update asks the loop for.
enum class CommandKind : u8 { Quit, Redraw };

struct Command {
  CommandKind kind;
};

u64 pack_detected(const Caps& caps, Option<Graphics> forced);

void update(Model& m, const Msg& msg, Array<Command>& commands, Allocator& a);
void view(const Model& m, Buffer& frame);

// Where everything goes for a screen size. update uses it for mouse hits,
// view for drawing, and the loop for placing the map tiles.
struct Layout {
  bool fits = false;
  Rect tabs;
  Rect caps;
  Rect body;
  Rect status;
  Rect table;      // the table block
  Rect table_rows; // the rows under the table header
  Rect spark;
  Rect map_block;
  Rect map;        // MAP_W * 2 by MAP_H cells
  Rect gauge;
  Rect detail;
  Rect log;
};

Layout layout(u16 cols, u16 rows);
Rect tile_rect(Rect map, u32 tile);
// Whether the map is drawn with placements this frame.
bool map_uses_images(const Model& m);

// 16x16 RGBA pixel art for a tile, generated, no asset files.
void tile_pixels(TileKind kind, u8 out[TILE_PX * TILE_PX * 4]);

} // namespace dash
