// oat/tui/terminal.h - the renderer: diffs what was drawn against what the
// terminal shows and sends the difference to a Sink, one call per frame.
//
// The application convention (Bubble Tea's vocabulary; oat ships no framework):
// the application keeps a plain model struct and writes two free functions,
//   void update(Model& model, const Msg& msg, Array<Command>& commands, Allocator& a);
//   void view(const Model& model, Buffer& frame);
// Its loop turns input into messages, calls update for each, and once per frame
// calls view(model, term.begin_frame()) and term.end_frame(a). update never
// draws and view never changes the model.
#pragma once

#include "../array.h"
#include "base.h"
#include "buffer.h"

namespace oat::tui {

// Per-cell flags of Terminal::flags, cleared after every frame.
namespace cell_flag {
inline constexpr u8 Skip = 1;  // not emitted, e.g. an image covers it; redrawn once no longer skipped
inline constexpr u8 Force = 2; // emitted even if unchanged, e.g. an image left it dirty
} // namespace cell_flag

struct Terminal {
  Buffer front; // what the terminal shows
  Buffer back;  // what the application is drawing
  Caps caps;
  Sink sink = nullptr;
  void* sink_ctx = nullptr;
  Array<u8> out;    // one frame's bytes, reused between frames
  Array<u8> flags;  // one per cell, row-major, cell_flag bits
  bool full_redraw = true; // set by create, resize and invalidate

  // The cursor the application asked for, and what the terminal shows.
  bool cursor_wanted = false;
  u16 cursor_x = 0;
  u16 cursor_y = 0;
  bool cursor_shown = false;
  u16 shown_x = 0;
  u16 shown_y = 0;

  // Emission state while a frame is written: the style the terminal has, and
  // where the cursor is when pen_known, and whether it moved this frame.
  Style pen;
  bool pen_known = false;
  bool pen_moved = false;
  u16 pen_x = 0;
  u16 pen_y = 0;

  static Terminal create(u16 cols, u16 rows, const Caps& caps, Sink sink, void* sink_ctx,
                         Allocator& a);
  void destroy(Allocator& a);
  // Reallocates both buffers; the next frame is a full redraw.
  void resize(u16 cols, u16 rows, Allocator& a);
  void invalidate() { full_redraw = true; }

  // The back buffer, cleared to blank default-style cells.
  Buffer& begin_frame();
  // Diffs, emits to the sink in one call and swaps the buffers. The steps:
  //   emit_frame_begin, emit_delete_all (full redraw with Kitty graphics),
  //   emit_text_diff, [images], emit_style_reset, emit_cursor, emit_frame_end.
  void end_frame(Allocator& a);

  // Shown at (x, y) at the end of each frame. Hidden by default.
  void show_cursor(u16 x, u16 y);
  void hide_cursor() { cursor_wanted = false; }

  // ORs `f` into the flags of the cells of r.
  void mark(Rect r, u8 f);

  // The steps of end_frame, and the primitives they share. All append to `out`.
  void emit_frame_begin(Allocator& a);
  void emit_delete_all(Allocator& a);
  void emit_text_diff(Allocator& a);
  void emit_style_reset(Allocator& a);
  void emit_cursor(Allocator& a);
  void emit_frame_end(Allocator& a);
  void emit(Str bytes, Allocator& a);
  void emit_move(u16 x, u16 y, Allocator& a);   // CSI row;col H unless the cursor is there
  void emit_style(Style s, Allocator& a);       // SGR unless the pen has s already
};

// Session modes, each sent in one sink call. enter: alternate screen, hidden
// cursor, bracketed paste and, with `mouse`, button, drag and SGR mouse
// reports. leave undoes them in reverse order and resets the style.
void enter(Sink sink, void* sink_ctx, bool mouse);
void leave(Sink sink, void* sink_ctx, bool mouse);

} // namespace oat::tui
