// oat/tui/terminal.h - the renderer: diffs what was drawn against what the
// terminal shows and sends the difference to a Sink, one call per frame.
//
// The application convention (Bubble Tea's vocabulary): the application keeps
// a plain model struct and writes two free functions,
//   void update(Model& model, const Msg& msg, Array<Command>& commands, Allocator& a);
//   void view(const Model& model, Buffer& frame);
// Its loop calls update for each message, and once per frame
// view(model, term.begin_frame()) and term.end_frame(a). update never draws
// and view never changes the model. Application (app.h) provides that loop's
// messages and a Terminal on the process's own terminal.
#pragma once

#include "../array.h"
#include "base.h"
#include "buffer.h"
#include "image.h"

namespace oat::tui {

// Per-cell flags of Terminal::flags, cleared after every frame.
namespace cell_flag {
inline constexpr u8 Skip = 1;  // not emitted, e.g. an image covers it; redrawn once no longer skipped
inline constexpr u8 Force = 2; // emitted even if unchanged, e.g. an image left it dirty
inline constexpr u8 Placed = 4; // under a placement shown this frame, set by end_frame
} // namespace cell_flag

// An image registered with Terminal::add_image; its slot is image id - 1.
struct TermImage {
  u8* rgba = nullptr; // owned copy; null once removed
  u16 w = 0;
  u16 h = 0;
  bool uploaded = false; // Kitty: the terminal holds the pixels
  // Half blocks: the last halfblock() of this image, upper then lower.
  Array<Color> cells;
  u16 cells_cols = 0;
  u16 cells_rows = 0;
};

// A placement; its slot is placement id - 1. `image` and `rect` are what the
// application wants, `shown_*` what the terminal shows (shown_image 0: nothing).
struct Placement {
  enum State : u8 { Free, Live, Removed };
  u32 image = 0;
  Rect rect;
  u32 shown_image = 0;
  Rect shown_rect;
  State state = Free;
};

struct Terminal {
  Buffer front; // what the terminal shows
  Buffer back;  // what the application is drawing
  Caps caps;
  Sink sink = nullptr;
  void* sink_ctx = nullptr;
  Array<u8> out;    // one frame's bytes, reused between frames
  Array<u8> flags;  // one per cell, row-major, cell_flag bits
  bool full_redraw = true; // set by create, resize, invalidate and set_caps
  bool kitty_stale = false; // set_caps left Kitty: its images are deleted by the next frame
  Array<TermImage> images;
  Array<Placement> placements;
  Array<u32> free_placements; // ids whose slot can be reused
  Array<u32> freed_images;    // Kitty: uploaded images removed since the last frame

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
  // Draws with other capabilities from the next frame on, a full redraw: once
  // detection has finished, or when the user picks another graphics mode.
  // Images and placements stay; leaving Kitty deletes what the terminal holds.
  void set_caps(const Caps& c);

  // The back buffer, cleared to blank default-style cells.
  Buffer& begin_frame();
  // Diffs, emits to the sink in one call and swaps the buffers. The steps:
  //   emit_frame_begin, emit_delete_all (full redraw with or just after Kitty),
  //   prepare_placements, emit_text_diff, emit_placements, emit_style_reset,
  //   emit_cursor, emit_frame_end.
  void end_frame(Allocator& a);

  // Images placed on cell rectangles: RGBA8 pixels registered once under an
  // id, then shown by any number of placements. The Terminal keeps the
  // placements between frames: the application changes them when its model
  // changes, and view goes on drawing text. Nothing here writes to the sink;
  // the next end_frame sends only what changed, so an unchanged frame sends no
  // image bytes. How images are drawn depends on caps.graphics:
  //   Kitty: each image is uploaded once and shown as an overlay. Kitty and
  //     Ghostty scale a placement with linear filtering, so pixel art blurs
  //     unless it is registered at the placement's pixel size (cols * cell_w
  //     by rows * cell_h, or a whole multiple of the source; see
  //     scale_nearest). The pixels are uploaded as registered. Clearing the
  //     screen or leaving the alternate screen removes the images: call
  //     invalidate afterwards.
  //   Sixel: needs caps.cell_w and cell_h; without them images are drawn as
  //     half blocks. The image is drawn at exactly cols * cell_w by
  //     rows * cell_h pixels, scaled with scale_nearest when its size differs,
  //     and redrawn whole whenever its placement changes.
  //   None: half blocks, about two pixels per cell, drawn into the frame as
  //     ordinary cells. An application that wants crisp tiles checks for
  //     Graphics::None and draws its own glyphs instead of placing images.
  // With Kitty and Sixel, the cells under a placement show blanks, and
  // whatever view draws there is not sent. Transparent pixels (alpha below
  // 128) show the default background, or with half blocks what view drew.
  // Placements shown in the same frame must not overlap. One that is empty
  // or not wholly on screen, for example after a resize, is not shown until
  // it is; nor is a Sixel one more than 65535 pixels wide or high.

  // Copies `px` (not empty) and returns its id, 1 upward. Ids are never reused.
  u32 add_image(Pixels px, Allocator& a);
  // Frees the image; no placement may still use it.
  void remove_image(u32 image, Allocator& a);
  // Shows `image` over `cells` from the next frame on and returns the
  // placement id, 1 upward. A removed placement's id can be returned again.
  u32 place(u32 image, Rect cells, Allocator& a);
  void move_placement(u32 placement, Rect cells);
  // Shows another image in the same place, e.g. a changed map tile.
  void set_placement_image(u32 placement, u32 image);
  void remove_placement(u32 placement);

  // Shown at (x, y) at the end of each frame. Hidden by default.
  void show_cursor(u16 x, u16 y);
  void hide_cursor() { cursor_wanted = false; }

  // ORs `f` into the flags of the cells of r.
  void mark(Rect r, u8 f);

  // The steps of end_frame, and the primitives they share. All append to `out`.
  void emit_frame_begin(Allocator& a);
  void emit_delete_all(Allocator& a);
  // Before the diff: Kitty removals and frees; blanks, Skip and Force flags
  // under Kitty and Sixel placements, or half blocks drawn into the frame.
  void prepare_placements(Allocator& a);
  void emit_text_diff(Allocator& a);
  // After the diff: uploads and placements (Kitty) or images (Sixel) of the
  // placements that changed.
  void emit_placements(Allocator& a);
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
