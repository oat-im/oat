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

/// @header
/// `Terminal` is the renderer. It compares what the application drew with what the terminal shows and sends the difference to a [`Sink`](base/Sink.md), in one call per frame. It also keeps images placed on rectangles of cells. `enter` and `leave` switch a terminal's session modes on and off.
///
/// | | |
/// | --- | --- |
/// | Include | `<oat/tui/terminal.h>`, or `<oat/tui.h>` for all of oat::tui |
/// | Source | [`include/oat/tui/terminal.h`](../../../include/oat/tui/terminal.h) |
/// | Library | `oat::tui` |
/// | Namespace | `oat::tui` |
/// | Guide | [Other terminals: tests, sockets and sinks](../../guide/5-tui/09-beyond-the-console.md) |
///
/// ## Types
///
/// | Name | Description |
/// | --- | --- |
/// | [`Terminal`](terminal/Terminal.md) | Draws frames to a sink, with two buffers and the images placed on them. |
/// | [`TermImage`](terminal/TermImage.md) | Holds an image registered with `Terminal::add_image`. |
/// | [`Placement`](terminal/Placement.md) | Shows an image over a rectangle of cells. |
///
/// ## Functions
///
/// | Name | Description |
/// | --- | --- |
/// | [`enter`](terminal/enter.md) | Switches the terminal to the alternate screen and the modes an application uses. |
/// | [`leave`](terminal/leave.md) | Switches those modes off again. |
///
/// ## Constants
///
/// | Name | Description |
/// | --- | --- |
/// | [`cell_flag::Skip`](terminal/Skip.md) | Marks a cell that the frame does not write. |
/// | [`cell_flag::Force`](terminal/Force.md) | Marks a cell that the frame writes even if it has not changed. |
/// | [`cell_flag::Placed`](terminal/Placed.md) | Marks a cell under a placement shown in the frame. |
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`oat/tui/buffer.h`](buffer.md) | `Buffer` and `Cell`, which `view` draws into. |
/// | [`oat/tui/base.h`](base.md) | `Sink`, `Rect`, `Style` and `Caps`. |
/// | [`oat/tui/image.h`](image.md) | `Pixels` and the image encoders that the renderer uses. |
/// | [`oat/tui/app.h`](app.md) | `Application`, which runs a `Terminal` on the process's own terminal. |
/// | [`oat/tui/detect.h`](detect.md) | `Detect`, whose result goes to `Terminal::set_caps`. |
/// | [`oat/array.h`](../array.md) | `Array`, used for the frame's bytes and the images. |

#include "../array.h"
#include "base.h"
#include "buffer.h"
#include "image.h"

namespace oat::tui {

// Per-cell flags of Terminal::flags, cleared after every frame.
namespace cell_flag {
/// @page Skip  tui::cell_flag::Skip
/// ```cpp nocheck
/// namespace cell_flag {
/// inline constexpr u8 Skip = 1;
/// }
/// ```
///
/// A bit of [`Terminal::flags`](Terminal.md). A cell with `Skip` set is not written in the frame, for example because an image covers it. Once the cell is no longer skipped, it is written again, since the front buffer no longer matches the screen there.
///
/// ## Notes
///
/// Every flag is cleared after each frame. Set the bit with [`Terminal::mark`](Terminal/mark.md) between `begin_frame` and `end_frame`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// Terminal term = Terminal::create(10, 2, Caps{}, to_nowhere, nullptr, h);
///
/// term.begin_frame().put(0, 0, "hidden", Style{});
/// term.mark(Rect{0, 0, 10, 1}, cell_flag::Skip);
/// term.end_frame(h);           // row 0 is not written
///
/// term.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`cell_flag::Force`](Force.md) | Writes a cell that has not changed. |
/// | [`Terminal::mark`](Terminal/mark.md) | Sets flags on a rectangle of cells. |
inline constexpr u8 Skip = 1;  // not emitted, e.g. an image covers it; redrawn once no longer skipped
/// @page Force  tui::cell_flag::Force
/// ```cpp nocheck
/// namespace cell_flag {
/// inline constexpr u8 Force = 2;
/// }
/// ```
///
/// A bit of [`Terminal::flags`](Terminal.md). A cell with `Force` set is written in the frame even if it has not changed, for example because an image left it dirty.
///
/// ## Notes
///
/// Every flag is cleared after each frame. `Skip` wins over `Force`: a cell with both is not written.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// usize sent = 0;
/// Sink counting = [](void* ctx, Span<const u8> b) { *static_cast<usize*>(ctx) += b.size(); };
/// Terminal term = Terminal::create(10, 1, Caps{}, counting, &sent, h);
///
/// term.begin_frame().put(0, 0, "same", Style{});
/// term.end_frame(h);
/// usize first = sent;
///
/// term.begin_frame().put(0, 0, "same", Style{});
/// term.end_frame(h);           // nothing changed: no cells written
/// usize plain = sent - first;
///
/// term.begin_frame().put(0, 0, "same", Style{});
/// term.mark(Rect{0, 0, 4, 1}, cell_flag::Force);
/// term.end_frame(h);           // writes "same" again
/// OAT_ASSERT(sent - first - plain > plain);
///
/// term.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`cell_flag::Skip`](Skip.md) | Leaves a cell unwritten. |
/// | [`Terminal::mark`](Terminal/mark.md) | Sets flags on a rectangle of cells. |
inline constexpr u8 Force = 2; // emitted even if unchanged, e.g. an image left it dirty
/// @page Placed  tui::cell_flag::Placed
/// ```cpp nocheck
/// namespace cell_flag {
/// inline constexpr u8 Placed = 4;
/// }
/// ```
///
/// A bit of [`Terminal::flags`](Terminal.md). A cell with `Placed` set is under a placement shown in this frame. [`Terminal::prepare_placements`](Terminal/prepare_placements.md), which `end_frame` calls, sets the bit.
///
/// ## Notes
///
/// Every flag is cleared after each frame. `prepare_placements` asserts that no cell gets `Placed` twice, which is how overlapping placements are caught.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// Terminal term = Terminal::create(10, 2, Caps{}, to_nowhere, nullptr, h);
/// u8 rgba[4] = {};
/// term.place(term.add_image(Pixels{rgba, 1, 1}, h), Rect{1, 0, 1, 1}, h);
///
/// term.begin_frame();
/// term.prepare_placements(h);
/// OAT_ASSERT(term.flags[1] & cell_flag::Placed);
///
/// term.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Terminal::place`](Terminal/place.md) | Makes a placement. |
/// | [`cell_flag::Skip`](Skip.md) | Leaves a cell unwritten. |
inline constexpr u8 Placed = 4; // under a placement shown this frame, set by end_frame
} // namespace cell_flag

/// @page TermImage  tui::TermImage
/// ```cpp nocheck
/// struct TermImage {
///   u8* rgba = nullptr;
///   u16 w = 0;
///   u16 h = 0;
///   bool uploaded = false;
///   Array<Color> cells;
///   u16 cells_cols = 0;
///   u16 cells_rows = 0;
/// };
/// ```
///
/// A `TermImage` is an image registered with [`Terminal::add_image`](Terminal/add_image.md). Image id `n` is held in `Terminal::images[n - 1]`. The `Terminal` owns the pixels and frees them in [`remove_image`](Terminal/remove_image.md) or [`destroy`](Terminal/destroy.md).
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u8* rgba` | The `Terminal`'s own copy of the pixels, 4 bytes per pixel, or null once the image is removed. |
/// | `u16 w` | The width in pixels. |
/// | `u16 h` | The height in pixels. |
/// | `bool uploaded` | With Kitty graphics, `true` if the terminal holds the pixels. |
/// | `Array<Color> cells` | With half blocks, the colours from the last [`halfblock`](../image.md) call for this image: the upper halves, then the lower halves. |
/// | `u16 cells_cols` | The width in cells that `cells` was made for. |
/// | `u16 cells_rows` | The height in cells that `cells` was made for. |
///
/// ## Notes
///
/// The slot of a removed image stays in `images`, with `rgba` null, because image ids are never reused.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// Terminal term = Terminal::create(10, 4, Caps{}, to_nowhere, nullptr, h);
///
/// u8 rgba[2 * 2 * 4] = {};
/// u32 id = term.add_image(Pixels{rgba, 2, 2}, h);
///
/// const TermImage& img = term.images[id - 1];
/// OAT_ASSERT(img.w == 2 && img.h == 2 && img.rgba != rgba);
///
/// term.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Terminal::add_image`](Terminal/add_image.md) | Registers an image. |
/// | [`Placement`](Placement.md) | Shows an image over a rectangle of cells. |
/// | [`Pixels`](../image/Pixels.md) | The pixels that `add_image` copies. |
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

/// @page Placement  tui::Placement
/// ```cpp nocheck
/// struct Placement {
///   enum State : u8 { Free, Live, Removed };
///   u32 image = 0;
///   Rect rect;
///   u32 shown_image = 0;
///   Rect shown_rect;
///   State state = Free;
/// };
/// ```
///
/// A `Placement` is one image shown over a rectangle of cells. Placement id `n` is held in `Terminal::placements[n - 1]`. `image` and `rect` are what the application wants; `shown_image` and `shown_rect` are what the terminal shows. [`Terminal::end_frame`](Terminal/end_frame.md) brings the second pair in line with the first.
///
/// ## Member types
///
/// | Name | Description |
/// | --- | --- |
/// | [`State`](Placement/State.md) | Tells whether the slot is in use. |
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `u32 image` | The image that the application wants shown. |
/// | `Rect rect` | The cells that the application wants the image over. |
/// | `u32 shown_image` | The image that the terminal shows, or 0 for none. |
/// | `Rect shown_rect` | The cells that the terminal shows the image over. |
/// | `State state` | Whether the slot is in use. The default is `Free`. |
///
/// ## Notes
///
/// Make, change and remove placements with [`Terminal::place`](Terminal/place.md), [`move_placement`](Terminal/move_placement.md), [`set_placement_image`](Terminal/set_placement_image.md) and [`remove_placement`](Terminal/remove_placement.md) rather than by writing the members.
///
/// With half blocks, `shown_image` stays 0, because the image is drawn into the frame as ordinary cells.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// Sink to_nowhere = [](void*, Span<const u8>) {};
/// Terminal term = Terminal::create(10, 4, Caps{.graphics = Graphics::Kitty}, to_nowhere, nullptr, h);
///
/// u8 rgba[2 * 2 * 4] = {};
/// u32 image = term.add_image(Pixels{rgba, 2, 2}, h);
/// u32 id = term.place(image, Rect{0, 0, 2, 1}, h);
///
/// const Placement& p = term.placements[id - 1];
/// OAT_ASSERT(p.state == Placement::Live && p.shown_image == 0);
///
/// term.begin_frame();
/// term.end_frame(h);
/// OAT_ASSERT(term.placements[id - 1].shown_image == image);
///
/// term.destroy(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Terminal::place`](Terminal/place.md) | Makes a placement. |
/// | [`TermImage`](TermImage.md) | The image that a placement shows. |
/// | [`Rect`](../base/Rect.md) | The rectangle of cells. |
struct Placement {
  /// @page Placement/State  tui::Placement::State
  /// Tells whether the slot of a [`Placement`](../Placement.md) is in use.
  ///
  /// ## Enumerators
  ///
  /// | Enumerator | Description |
  /// | --- | --- |
  /// | `Free` | The slot is unused. |
  /// | `Live` | The placement is in use. |
  /// | `Removed` | `remove_placement` was called. The next frame takes the image off the screen and frees the slot. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 4, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 rgba[4] = {};
  /// u32 id = term.place(term.add_image(Pixels{rgba, 1, 1}, h), Rect{0, 0, 1, 1}, h);
  /// term.remove_placement(id);
  /// OAT_ASSERT(term.placements[id - 1].state == Placement::Removed);
  ///
  /// term.begin_frame();
  /// term.end_frame(h);
  /// OAT_ASSERT(term.placements[id - 1].state == Placement::Free);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Terminal::remove_placement`](../Terminal/remove_placement.md) | Sets the state to `Removed`. |
  enum State : u8 { Free, Live, Removed };
  u32 image = 0;
  Rect rect;
  u32 shown_image = 0;
  Rect shown_rect;
  State state = Free;
};

/// @page Terminal  tui::Terminal
/// A `Terminal` is the renderer. It holds two [`Buffer`](../buffer/Buffer.md)s: `front`, which is what the terminal shows, and `back`, which is what the application is drawing. Each frame, [`begin_frame`](Terminal/begin_frame.md) clears `back` and returns it, the application draws into it, and [`end_frame`](Terminal/end_frame.md) writes the cells that differ from `front` to the sink in one call and swaps the two buffers.
///
/// The application keeps its state in a plain model struct and writes two functions: `update`, which changes the model for one message, and `view`, which draws the model into a buffer. Its loop calls `update` for each message and, once per frame, `view(model, term.begin_frame())` and then `term.end_frame(a)`. `update` never draws and `view` never changes the model. [`Application`](../app/Application.md) supplies the messages and a `Terminal` for the process's own terminal.
///
/// A `Terminal` also keeps images, registered once under an id, and placements, which show an image over a rectangle of cells. The placements stay between frames, so the application changes them when its model changes and `view` goes on drawing text.
///
/// ## Data members
///
/// | Member | Description |
/// | --- | --- |
/// | `Buffer front` | What the terminal shows. |
/// | `Buffer back` | What the application is drawing. |
/// | `Caps caps` | What the terminal can do. Change it with `set_caps`. |
/// | `Sink sink` | Where the bytes of each frame go. |
/// | `void* sink_ctx` | Passed to `sink` with every call. |
/// | `Array<u8> out` | One frame's bytes, reused between frames. |
/// | `Array<u8> flags` | One byte of `cell_flag` bits per cell, row by row. Cleared after every frame. |
/// | `bool full_redraw` | `true` if the next frame redraws every cell. Set by `create`, `resize`, `invalidate` and `set_caps`. |
/// | `bool kitty_stale` | `true` if `set_caps` left Kitty graphics, so that the next frame deletes the terminal's images. |
/// | `Array<TermImage> images` | The registered images. Image id `n` is in slot `n - 1`. |
/// | `Array<Placement> placements` | The placements. Placement id `n` is in slot `n - 1`. |
/// | `Array<u32> free_placements` | Placement ids whose slots can be used again. |
/// | `Array<u32> freed_images` | With Kitty graphics, the uploaded images removed since the last frame. |
/// | `bool cursor_wanted` | `true` if the application asked for a visible cursor. |
/// | `u16 cursor_x` | The column where the application asked for the cursor. |
/// | `u16 cursor_y` | The row where the application asked for the cursor. |
/// | `bool cursor_shown` | `true` if the terminal shows the cursor. |
/// | `u16 shown_x` | The column where the terminal shows the cursor. |
/// | `u16 shown_y` | The row where the terminal shows the cursor. |
/// | `Style pen` | While a frame is written, the style that the terminal has. |
/// | `bool pen_known` | While a frame is written, `true` if `pen_x` and `pen_y` are where the terminal's cursor is. |
/// | `bool pen_moved` | `true` if the cursor moved during this frame. |
/// | `u16 pen_x` | While a frame is written, the column of the terminal's cursor, when `pen_known` is `true`. |
/// | `u16 pen_y` | While a frame is written, the row of the terminal's cursor, when `pen_known` is `true`. |
///
/// ## Member functions
///
/// ### Construction
///
/// | Name | Description |
/// | --- | --- |
/// | [`create`](Terminal/create.md) | Makes a renderer for a window of cells that writes to a sink. |
/// | [`destroy`](Terminal/destroy.md) | Frees both buffers, the images and every array. |
///
/// ### Frames
///
/// | Name | Description |
/// | --- | --- |
/// | [`begin_frame`](Terminal/begin_frame.md) | Clears the back buffer and returns it. |
/// | [`end_frame`](Terminal/end_frame.md) | Writes the difference to the sink in one call and swaps the buffers. |
/// | [`resize`](Terminal/resize.md) | Reallocates both buffers at a new size. |
/// | [`invalidate`](Terminal/invalidate.md) | Makes the next frame a full redraw. |
/// | [`set_caps`](Terminal/set_caps.md) | Draws with other capabilities from the next frame on. |
///
/// ### Images and placements
///
/// | Name | Description |
/// | --- | --- |
/// | [`add_image`](Terminal/add_image.md) | Copies pixels and returns the image's id. |
/// | [`remove_image`](Terminal/remove_image.md) | Frees an image. |
/// | [`place`](Terminal/place.md) | Shows an image over a rectangle of cells and returns the placement's id. |
/// | [`move_placement`](Terminal/move_placement.md) | Moves a placement to another rectangle. |
/// | [`set_placement_image`](Terminal/set_placement_image.md) | Shows another image in the same place. |
/// | [`remove_placement`](Terminal/remove_placement.md) | Removes a placement from the next frame on. |
///
/// ### Cursor
///
/// | Name | Description |
/// | --- | --- |
/// | [`show_cursor`](Terminal/show_cursor.md) | Shows the cursor at a cell at the end of each frame. |
/// | [`hide_cursor`](Terminal/hide_cursor.md) | Hides the cursor. |
///
/// ### Steps of a frame
///
/// `end_frame` calls these in order. They are public so that a caller can build a frame differently. Each appends to `out`.
///
/// | Name | Description |
/// | --- | --- |
/// | [`emit_frame_begin`](Terminal/emit_frame_begin.md) | Starts synchronized output and forgets the terminal's style and cursor position. |
/// | [`emit_delete_all`](Terminal/emit_delete_all.md) | Deletes every Kitty image and placement. |
/// | [`prepare_placements`](Terminal/prepare_placements.md) | Prepares the cells under placements before the text is written. |
/// | [`emit_text_diff`](Terminal/emit_text_diff.md) | Writes every cell that differs from the front buffer. |
/// | [`emit_placements`](Terminal/emit_placements.md) | Uploads, places or draws the images of the placements that changed. |
/// | [`emit_style_reset`](Terminal/emit_style_reset.md) | Resets the style to the default. |
/// | [`emit_cursor`](Terminal/emit_cursor.md) | Shows, moves or hides the cursor as the application asked. |
/// | [`emit_frame_end`](Terminal/emit_frame_end.md) | Ends synchronized output. |
///
/// ### Primitives
///
/// | Name | Description |
/// | --- | --- |
/// | [`mark`](Terminal/mark.md) | Sets `cell_flag` bits on a rectangle of cells. |
/// | [`emit`](Terminal/emit.md) | Appends bytes to `out`. |
/// | [`emit_move`](Terminal/emit_move.md) | Moves the cursor unless it is there already. |
/// | [`emit_style`](Terminal/emit_style.md) | Sets a style unless the terminal has it already. |
///
/// ## Notes
///
/// Make a `Terminal` with `create` and free it with `destroy`, passing the same `Allocator` to every call that takes one.
///
/// How images are drawn depends on `caps.graphics`:
///
/// | Graphics | How a placement is drawn |
/// | --- | --- |
/// | `Graphics::Kitty` | Each image is uploaded once, as registered, and shown as an overlay. Kitty and Ghostty scale a placement with linear filtering, so pixel art blurs unless it is registered at the placement's size in pixels (`cols * cell_w` by `rows * cell_h`) or a whole multiple of the source. Use [`scale_nearest`](../image.md) for that. Clearing the screen or leaving the alternate screen removes the images; call `invalidate` afterwards. |
/// | `Graphics::Sixel` | Needs `caps.cell_w` and `caps.cell_h`; without them images are drawn as half blocks. The image is drawn at exactly `cols * cell_w` by `rows * cell_h` pixels, scaled with `scale_nearest` when its size differs, and drawn again whole whenever its placement changes. |
/// | `Graphics::None` | Half blocks, about two pixels per cell, drawn into the frame as ordinary cells. An application that wants sharp tiles checks for `Graphics::None` and draws its own characters instead of placing images. |
///
/// With Kitty and Sixel graphics, the cells under a placement show blanks, and whatever `view` draws there is not sent. Transparent pixels (alpha below 128) show the default background, or with half blocks whatever `view` drew in that cell.
///
/// None of the image functions writes to the sink. The next `end_frame` sends only what changed, so a frame in which nothing changed sends no image bytes.
///
/// Placements shown in the same frame must not overlap. A placement that is empty, or not wholly on screen (for example after a resize), is not shown until it fits. A Sixel placement more than 65535 pixels wide or high is not shown either.
///
/// `end_frame` makes exactly one call to the sink per frame. The bytes are those in `out`, which stay valid until the next frame.
///
/// ## Example
///
/// ```cpp decl
/// struct Wire {
///   Array<u8> bytes;
///   Allocator* a;
/// };
///
/// void to_wire(void* ctx, Span<const u8> b) {
///   Wire* w = static_cast<Wire*>(ctx);
///   w->bytes.push_many(b, *w->a);
/// }
/// ```
///
/// ```cpp
/// using namespace oat::tui;
///
/// Wire wire{{}, &h};
/// Terminal term = Terminal::create(20, 2, Caps{}, to_wire, &wire, h);
///
/// term.begin_frame().put(0, 0, "cups: 1", Style{});
/// term.end_frame(h);
/// usize first = wire.bytes.len;
///
/// term.begin_frame().put(0, 0, "cups: 2", Style{});
/// term.end_frame(h);
/// print("first frame %u bytes, second %u\n", first, wire.bytes.len - first);
///
/// term.destroy(h);
/// wire.bytes.free(h);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`Buffer`](../buffer/Buffer.md) | The grid that `view` draws into. |
/// | [`Caps`](../base/Caps.md) | What the terminal can do. |
/// | [`Detect`](../detect/Detect.md) | Finds the capabilities for `set_caps`. |
/// | [`Application`](../app/Application.md) | Runs a `Terminal` on the process's own terminal. |
/// | [`enter`](enter.md) | Switches the terminal to the modes an application uses. |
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

  /// @page Terminal/create  tui::Terminal::create
  /// Makes a renderer for a window of `cols` by `rows` cells that writes its frames to `sink`. Both buffers start blank, and the first frame is a full redraw.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `cols` | The width of the window in cells. |
  /// | `rows` | The height of the window in cells. |
  /// | `caps` | What the terminal can do. Pass `Caps{}` until detection has finished, then call [`set_caps`](set_caps.md). |
  /// | `sink` | Receives the bytes of each frame. |
  /// | `sink_ctx` | Passed to `sink` with every call. |
  /// | `a` | Allocates the buffers. Pass the same allocator to [`destroy`](destroy.md) and to every other call that takes one. |
  ///
  /// ## Return value
  ///
  /// The renderer.
  ///
  /// ## Preconditions
  ///
  /// Asserts that `sink` is not null.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(80, 24, Caps{}, to_nowhere, nullptr, h);
  /// OAT_ASSERT(term.front.w == 80 && term.back.h == 24 && term.full_redraw);
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`destroy`](destroy.md) | Frees what `create` allocated. |
  /// | [`resize`](resize.md) | Changes the size of the window. |
  /// | [`Caps`](../../base/Caps.md) | What the terminal can do. |
  static Terminal create(u16 cols, u16 rows, const Caps& caps, Sink sink, void* sink_ctx,
                         Allocator& a);
  /// @page Terminal/destroy  tui::Terminal::destroy
  /// Frees both buffers, the pixels of every image and every array of the `Terminal`. Nothing is written to the sink.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md) and the other calls. |
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(20, 5, Caps{}, to_nowhere, nullptr, h);
  /// u8 rgba[4] = {};
  /// term.add_image(Pixels{rgba, 1, 1}, h);
  ///
  /// term.destroy(h);   // frees the image as well
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`create`](create.md) | Makes the renderer. |
  /// | [`leave`](../leave.md) | Switches the terminal's session modes off. |
  void destroy(Allocator& a);
  /// @page Terminal/resize  tui::Terminal::resize
  /// Frees both buffers and allocates them again, blank, at `cols` by `rows` cells. The next frame is a full redraw.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `cols` | The new width in cells. |
  /// | `rows` | The new height in cells. |
  /// | `a` | The allocator given to [`create`](create.md). |
  ///
  /// ## Notes
  ///
  /// Images and placements stay. A placement that is no longer wholly on screen is not shown until it fits again.
  ///
  /// Call `resize` when the terminal reports a new size, and before the next [`begin_frame`](begin_frame.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(80, 24, Caps{}, to_nowhere, nullptr, h);
  /// term.end_frame(h);
  ///
  /// term.resize(100, 30, h);
  /// OAT_ASSERT(term.back.w == 100 && term.full_redraw);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`invalidate`](invalidate.md) | Makes the next frame a full redraw without changing the size. |
  /// | [`ResizeMsg`](../../msg/ResizeMsg.md) | The message that reports a new size. |
  void resize(u16 cols, u16 rows, Allocator& a);
  /// @page Terminal/invalidate  tui::Terminal::invalidate
  /// ```cpp nocheck
  /// void invalidate() { full_redraw = true; }
  /// ```
  ///
  /// Makes the next frame a full redraw: every cell is written, whether it changed or not, and every placement is drawn again.
  ///
  /// ## Notes
  ///
  /// Call `invalidate` when the screen no longer matches what the `Terminal` believes it shows, for example after something else wrote to the terminal, after the screen was cleared, or after the alternate screen was left and entered again. With Kitty graphics, the full redraw first deletes every image that the terminal holds and uploads the ones in use again.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// usize sent = 0;
  /// Sink counting = [](void* ctx, Span<const u8> b) { *static_cast<usize*>(ctx) += b.size(); };
  /// Terminal term = Terminal::create(10, 1, Caps{}, counting, &sent, h);
  ///
  /// term.begin_frame().put(0, 0, "hello", Style{});
  /// term.end_frame(h);
  /// usize full = sent;
  ///
  /// term.invalidate();
  /// term.begin_frame().put(0, 0, "hello", Style{});
  /// term.end_frame(h);
  /// OAT_ASSERT(sent - full == full);   // the same cells, written again
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end_frame`](end_frame.md) | Writes the full redraw. |
  /// | [`set_caps`](set_caps.md) | Also makes the next frame a full redraw. |
  void invalidate() { full_redraw = true; }
  /// @page Terminal/set_caps  tui::Terminal::set_caps
  /// Draws with the capabilities `c` from the next frame on. The next frame is a full redraw.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `c` | What the terminal can do, usually `caps` from a finished [`Detect`](../../detect/Detect.md), or a choice of graphics mode that the user made. |
  ///
  /// ## Notes
  ///
  /// Images and placements stay, and are drawn with the new graphics mode. When `c` leaves Kitty graphics, the next frame deletes the images that the terminal holds.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(80, 24, Caps{}, to_nowhere, nullptr, h);
  /// Detect d = Detect::begin(DetectHints{.term = "xterm"}, 0, to_nowhere, nullptr);
  ///
  /// if (d.poll(2'000'000'000)) term.set_caps(d.caps);
  /// OAT_ASSERT(term.full_redraw);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`Detect`](../../detect/Detect.md) | Finds the capabilities. |
  /// | [`Caps`](../../base/Caps.md) | What the terminal can do. |
  /// | [`invalidate`](invalidate.md) | Makes the next frame a full redraw. |
  void set_caps(const Caps& c);

  /// @page Terminal/begin_frame  tui::Terminal::begin_frame
  /// Clears the back buffer to blank cells in the default style and returns it, for the application to draw the frame into.
  ///
  /// ## Return value
  ///
  /// The back buffer. The reference stays valid until the next [`end_frame`](end_frame.md), which swaps the buffers, or [`resize`](resize.md).
  ///
  /// ## Notes
  ///
  /// Nothing from the last frame is left in the buffer, so `view` draws the whole frame every time. `end_frame` sends only the cells that changed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(20, 2, Caps{}, to_nowhere, nullptr, h);
  ///
  /// Buffer& frame = term.begin_frame();
  /// frame.put(0, 0, "ready", Style{});
  /// OAT_ASSERT(frame.at(0, 0).str() == "r");
  /// term.end_frame(h);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end_frame`](end_frame.md) | Sends what was drawn. |
  /// | [`Buffer`](../../buffer/Buffer.md) | The grid that the frame is drawn into. |
  Buffer& begin_frame();
  /// @page Terminal/end_frame  tui::Terminal::end_frame
  /// Writes the difference between the back and front buffers, with any changes to images and placements, to the sink in one call. Then `end_frame` clears every flag and swaps the two buffers, so that the back buffer becomes what the terminal shows.
  ///
  /// The bytes are built in `out`, which is cleared first, by these steps in order: [`emit_frame_begin`](emit_frame_begin.md), [`emit_delete_all`](emit_delete_all.md) on a full redraw with Kitty graphics or on the frame after leaving them, [`prepare_placements`](prepare_placements.md), [`emit_text_diff`](emit_text_diff.md), [`emit_placements`](emit_placements.md), [`emit_style_reset`](emit_style_reset.md), [`emit_cursor`](emit_cursor.md) and [`emit_frame_end`](emit_frame_end.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out` and holds scaled Sixel images for the time they are encoded. |
  ///
  /// ## Notes
  ///
  /// `end_frame` makes exactly one call to the sink per frame, even when nothing changed. The bytes are those in `out`, which stay valid until the next frame.
  ///
  /// Flags set with [`mark`](mark.md) after `begin_frame` take effect in this frame. Cells skipped in this frame are written again once they are no longer skipped.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// usize sent = 0;
  /// Sink counting = [](void* ctx, Span<const u8> b) { *static_cast<usize*>(ctx) += b.size(); };
  /// Terminal term = Terminal::create(20, 1, Caps{}, counting, &sent, h);
  ///
  /// term.begin_frame().put(0, 0, "score: 10", Style{});
  /// term.end_frame(h);
  /// usize first = sent;
  ///
  /// term.begin_frame().put(0, 0, "score: 11", Style{});
  /// term.end_frame(h);
  /// OAT_ASSERT(sent - first < first);   // only the last digit is sent again
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`begin_frame`](begin_frame.md) | Returns the buffer to draw into. |
  /// | [`invalidate`](invalidate.md) | Makes the next frame a full redraw. |
  /// | [`Sink`](../../base/Sink.md) | Receives the frame's bytes. |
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

  /// @page Terminal/add_image  tui::Terminal::add_image
  /// Copies the pixels of `px` into a new [`TermImage`](../TermImage.md) and returns the image's id. The image is not shown until [`place`](place.md) puts it on the screen.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `px` | The pixels, 4 bytes each (RGBA). The `Terminal` keeps its own copy, so `px` may be freed after the call. |
  /// | `a` | The allocator given to [`create`](create.md). It holds the copy. |
  ///
  /// ## Return value
  ///
  /// The image's id, counting up from 1. Ids are never reused, even after [`remove_image`](remove_image.md).
  ///
  /// ## Preconditions
  ///
  /// Asserts that `px` is not empty and that `px.rgba` is not null.
  ///
  /// ## Notes
  ///
  /// Nothing is written to the sink. With Kitty graphics, the pixels are uploaded by the first frame that shows the image, at the size at which they were registered.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(20, 5, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 red[4] = {255, 0, 0, 255};
  /// u32 first = term.add_image(Pixels{red, 1, 1}, h);
  /// u32 second = term.add_image(Pixels{red, 1, 1}, h);
  /// OAT_ASSERT(first == 1 && second == 2);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`remove_image`](remove_image.md) | Frees the image. |
  /// | [`place`](place.md) | Shows the image over a rectangle of cells. |
  /// | [`Pixels`](../../image/Pixels.md) | The pixels to copy. |
  u32 add_image(Pixels px, Allocator& a);
  /// @page Terminal/remove_image  tui::Terminal::remove_image
  /// Frees the pixels of the image `image`. With Kitty graphics, the next frame also frees the copy that the terminal holds.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `image` | An id returned by [`add_image`](add_image.md). |
  /// | `a` | The allocator given to [`create`](create.md). |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the image exists and has not been removed, and that no placement in use shows it. Remove or change those placements first.
  ///
  /// ## Notes
  ///
  /// The id is not given out again. Its slot stays in `images`, with `rgba` null.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(20, 5, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 rgba[4] = {};
  /// u32 image = term.add_image(Pixels{rgba, 1, 1}, h);
  /// u32 tile = term.place(image, Rect{0, 0, 1, 1}, h);
  ///
  /// term.remove_placement(tile);
  /// term.remove_image(image, h);
  /// OAT_ASSERT(term.images[image - 1].rgba == nullptr);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`add_image`](add_image.md) | Registers an image. |
  /// | [`remove_placement`](remove_placement.md) | Removes a placement that shows the image. |
  void remove_image(u32 image, Allocator& a);
  /// @page Terminal/place  tui::Terminal::place
  /// Shows the image `image` over the rectangle `cells` from the next frame on, and returns the id of the new [`Placement`](../Placement.md).
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `image` | An id returned by [`add_image`](add_image.md). |
  /// | `cells` | The rectangle of cells that the image covers. The image is scaled to fit it. |
  /// | `a` | The allocator given to [`create`](create.md). |
  ///
  /// ## Return value
  ///
  /// The placement's id, counting up from 1. The id of a removed placement can be returned again once the next [`end_frame`](end_frame.md) has run.
  ///
  /// ## Preconditions
  ///
  /// Asserts that the image exists and has not been removed.
  ///
  /// ## Notes
  ///
  /// `place` does not check `cells`. A placement that is empty, or not wholly on screen, is not shown until it fits, and placements shown in the same frame must not overlap, which `end_frame` asserts.
  ///
  /// Nothing is written to the sink until the next `end_frame`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 rgba[4 * 4 * 4] = {};
  /// u32 image = term.add_image(Pixels{rgba, 4, 4}, h);
  /// u32 left = term.place(image, Rect{0, 0, 2, 1}, h);
  /// u32 right = term.place(image, Rect{2, 0, 2, 1}, h);
  /// OAT_ASSERT(left == 1 && right == 2);
  ///
  /// term.begin_frame();
  /// term.end_frame(h);   // half blocks in cells 0 to 3 of row 0
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`move_placement`](move_placement.md) | Moves the placement. |
  /// | [`remove_placement`](remove_placement.md) | Removes the placement. |
  /// | [`Placement`](../Placement.md) | What a placement holds. |
  u32 place(u32 image, Rect cells, Allocator& a);
  /// @page Terminal/move_placement  tui::Terminal::move_placement
  /// Moves the placement `placement` to the rectangle `cells` from the next frame on.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `placement` | An id returned by [`place`](place.md). |
  /// | `cells` | The new rectangle of cells. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the placement exists and has not been removed.
  ///
  /// ## Notes
  ///
  /// With Sixel graphics, the image is drawn again whole at the new place, and the cells that it left are written again.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 rgba[4] = {};
  /// u32 player = term.place(term.add_image(Pixels{rgba, 1, 1}, h), Rect{0, 0, 1, 1}, h);
  /// term.move_placement(player, Rect{1, 0, 1, 1});
  /// OAT_ASSERT(term.placements[player - 1].rect.x == 1);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`place`](place.md) | Makes the placement. |
  /// | [`set_placement_image`](set_placement_image.md) | Shows another image in the same place. |
  void move_placement(u32 placement, Rect cells);
  /// @page Terminal/set_placement_image  tui::Terminal::set_placement_image
  /// Shows the image `image` in the place of the placement `placement` from the next frame on, such as a map tile that changed.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `placement` | An id returned by [`place`](place.md). |
  /// | `image` | An id returned by [`add_image`](add_image.md). |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the placement exists and has not been removed, and that the image exists and has not been removed.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 grass[4] = {0, 160, 0, 255};
  /// u8 water[4] = {0, 0, 200, 255};
  /// u32 grass_id = term.add_image(Pixels{grass, 1, 1}, h);
  /// u32 water_id = term.add_image(Pixels{water, 1, 1}, h);
  ///
  /// u32 tile = term.place(grass_id, Rect{0, 0, 1, 1}, h);
  /// term.set_placement_image(tile, water_id);
  /// OAT_ASSERT(term.placements[tile - 1].image == water_id);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`move_placement`](move_placement.md) | Moves the placement instead. |
  /// | [`remove_image`](remove_image.md) | Frees an image that no placement shows any more. |
  void set_placement_image(u32 placement, u32 image);
  /// @page Terminal/remove_placement  tui::Terminal::remove_placement
  /// Takes the placement `placement` off the screen from the next frame on. The image stays registered.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `placement` | An id returned by [`place`](place.md). |
  ///
  /// ## Preconditions
  ///
  /// Asserts that the placement exists and has not been removed already.
  ///
  /// ## Notes
  ///
  /// The placement's state becomes [`Removed`](../Placement/State.md). The next [`end_frame`](end_frame.md) frees the slot, after which `place` can return the same id again.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// u8 rgba[4] = {};
  /// u32 image = term.add_image(Pixels{rgba, 1, 1}, h);
  /// u32 first = term.place(image, Rect{0, 0, 1, 1}, h);
  ///
  /// term.remove_placement(first);
  /// term.begin_frame();
  /// term.end_frame(h);
  /// OAT_ASSERT(term.place(image, Rect{3, 3, 1, 1}, h) == first);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`place`](place.md) | Makes a placement. |
  /// | [`remove_image`](remove_image.md) | Frees the image once no placement shows it. |
  void remove_placement(u32 placement);

  /// @page Terminal/show_cursor  tui::Terminal::show_cursor
  /// Shows the cursor at the cell (`x`, `y`) at the end of each frame, until [`hide_cursor`](hide_cursor.md) is called. The cursor is hidden until `show_cursor` is called.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `x` | The column, from 0. |
  /// | `y` | The row, from 0. |
  ///
  /// ## Notes
  ///
  /// Nothing is written until the next [`end_frame`](end_frame.md). A text field calls `show_cursor` in each frame with the position of the insertion point.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// Buffer& frame = term.begin_frame();
  /// u16 end = frame.put(0, 0, "name: ", Style{});
  /// term.show_cursor(end, 0);
  /// term.end_frame(h);
  /// OAT_ASSERT(term.cursor_shown && term.shown_x == 6);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`hide_cursor`](hide_cursor.md) | Hides the cursor. |
  /// | [`emit_cursor`](emit_cursor.md) | Writes the cursor's position at the end of a frame. |
  void show_cursor(u16 x, u16 y);
  /// @page Terminal/hide_cursor  tui::Terminal::hide_cursor
  /// ```cpp nocheck
  /// void hide_cursor() { cursor_wanted = false; }
  /// ```
  ///
  /// Hides the cursor from the next frame on.
  ///
  /// ## Notes
  ///
  /// The cursor is hidden until [`show_cursor`](show_cursor.md) is called, so an application that never shows it does not need `hide_cursor`.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(40, 10, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.show_cursor(0, 0);
  /// term.end_frame(h);
  /// term.hide_cursor();
  /// term.end_frame(h);
  /// OAT_ASSERT(!term.cursor_shown);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`show_cursor`](show_cursor.md) | Shows the cursor. |
  void hide_cursor() { cursor_wanted = false; }

  /// @page Terminal/mark  tui::Terminal::mark
  /// ORs the `cell_flag` bits `f` into the flags of the cells of `r`. The part of `r` that is off screen is ignored.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `r` | The rectangle of cells. |
  /// | `f` | The bits to set: [`cell_flag::Skip`](../Skip.md), [`cell_flag::Force`](../Force.md) or [`cell_flag::Placed`](../Placed.md), alone or ORed together. |
  ///
  /// ## Notes
  ///
  /// The flags are cleared at the end of every frame, so `mark` affects only the frame in progress. Call it between [`begin_frame`](begin_frame.md) and [`end_frame`](end_frame.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(4, 2, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.begin_frame();
  /// term.mark(Rect{3, 1, 5, 5}, cell_flag::Force);   // clipped to the cell (3, 1)
  /// OAT_ASSERT(term.flags[1 * 4 + 3] == cell_flag::Force);
  /// OAT_ASSERT(term.flags[0] == 0);
  /// term.end_frame(h);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`cell_flag::Skip`](../Skip.md) | Leaves a cell unwritten. |
  /// | [`cell_flag::Force`](../Force.md) | Writes a cell that has not changed. |
  void mark(Rect r, u8 f);

  /// @page Terminal/emit_frame_begin  tui::Terminal::emit_frame_begin
  /// Appends `CSI ? 2026 h` to `out`, which starts synchronized output, so that the terminal shows the frame only when it is complete. Then `emit_frame_begin` takes the terminal's style to be the default and forgets the cursor position.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// [`end_frame`](end_frame.md) calls `emit_frame_begin` first. A caller that builds a frame from the steps itself calls it first as well, and [`emit_frame_end`](emit_frame_end.md) last.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_frame_begin(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[?2026h" && !term.pen_known);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_frame_end`](emit_frame_end.md) | Ends synchronized output. |
  /// | [`end_frame`](end_frame.md) | Calls every step in order. |
  void emit_frame_begin(Allocator& a);
  /// @page Terminal/emit_delete_all  tui::Terminal::emit_delete_all
  /// Appends a Kitty graphics command to `out` that deletes every image and placement that the terminal holds, and asks the terminal not to answer it.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// [`end_frame`](end_frame.md) calls `emit_delete_all` on a full redraw with Kitty graphics, and on the first frame after [`set_caps`](set_caps.md) left Kitty graphics. The full redraw then uploads again the images that are shown.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_delete_all(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b_Ga=d,d=A,q=2\x1b\\");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`invalidate`](invalidate.md) | Makes the next frame a full redraw. |
  /// | [`emit_placements`](emit_placements.md) | Uploads and places Kitty images. |
  void emit_delete_all(Allocator& a);
  /// @page Terminal/prepare_placements  tui::Terminal::prepare_placements
  /// Prepares the frame for its placements, before the text is written. What `prepare_placements` does depends on the graphics mode:
  ///
  /// - With Kitty graphics, it appends commands to `out` that take placements off the screen whose image or place changed, and that free the uploaded images removed since the last frame. It sets the cells under each shown placement to blanks.
  /// - With Sixel graphics, it sets the cells under each shown placement to blanks, and sets `Force` on the cells of a Sixel image that moved, changed or went away, so that text covers it.
  /// - With no graphics, or with Sixel graphics and no cell size, it draws each placed image into the back buffer as half blocks.
  ///
  /// With Kitty and Sixel graphics, `prepare_placements` also sets `Skip` on cells under a placement that the terminal already shows there, so that the text step leaves the image alone. Under every mode, `prepare_placements` sets `Placed` on the cells of each placement shown in the frame.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out` and holds the colours of half-block images. |
  ///
  /// ## Preconditions
  ///
  /// Asserts that no two placements shown in the frame overlap.
  ///
  /// ## Notes
  ///
  /// On a full redraw, `prepare_placements` first treats every placement as not shown and every image as not uploaded, so that the frame draws them all again.
  ///
  /// [`end_frame`](end_frame.md) calls `prepare_placements` after [`emit_delete_all`](emit_delete_all.md) and before [`emit_text_diff`](emit_text_diff.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 2, Caps{}, to_nowhere, nullptr, h);
  /// u8 red[4] = {255, 0, 0, 255};
  /// term.place(term.add_image(Pixels{red, 1, 1}, h), Rect{0, 0, 1, 1}, h);
  ///
  /// term.begin_frame();
  /// term.prepare_placements(h);   // no graphics: a half block in cell (0, 0)
  /// OAT_ASSERT(term.back.at(0, 0).str() == "▀");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_placements`](emit_placements.md) | Draws the images after the text. |
  /// | [`cell_flag::Placed`](../Placed.md) | The flag set under each shown placement. |
  void prepare_placements(Allocator& a);
  /// @page Terminal/emit_text_diff  tui::Terminal::emit_text_diff
  /// Appends to `out` every cell of the back buffer that differs from the front buffer, or every cell on a full redraw, with the cursor moves and style changes that each needs. Cells flagged `Skip` are left out, and cells flagged `Force` are written even if they have not changed.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// A wide character is written again when either of its two cells changed. A cell with no text is written as a space.
  ///
  /// After a cell that holds one narrow code point, the cursor is taken to be one column to the right, so the next cell needs no move. After any other cell, the next cell is moved to explicitly, because terminals differ in how far they advance.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  /// term.end_frame(h);
  ///
  /// term.begin_frame().put(2, 0, "ab", Style{});
  /// term.out.clear();
  /// term.emit_text_diff(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[1;3Hab");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`end_frame`](end_frame.md) | Calls every step in order. |
  /// | [`emit_move`](emit_move.md) | Moves the cursor before a cell. |
  /// | [`emit_style`](emit_style.md) | Sets the style of a cell. |
  void emit_text_diff(Allocator& a);
  /// @page Terminal/emit_placements  tui::Terminal::emit_placements
  /// Appends to `out`, after the text, the images of the placements whose image or place changed. With Kitty graphics, an image is uploaded if the terminal does not hold it yet, and then placed. With Sixel graphics, the image is drawn at exactly the size of the placement in pixels, scaled with [`scale_nearest`](../../image.md) when its size differs.
  ///
  /// Afterwards each placement records what the terminal shows, and the slot of each removed placement is freed so that [`place`](place.md) can use it again.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out` and holds a scaled Sixel image for the time it is encoded. |
  ///
  /// ## Notes
  ///
  /// With no graphics, or with Sixel graphics and no cell size, `emit_placements` writes no images, since [`prepare_placements`](prepare_placements.md) has drawn them as half blocks.
  ///
  /// After a Sixel image the cursor is moved back to the placement's corner, because terminals differ in where a Sixel image leaves it.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 2, Caps{.graphics = Graphics::Kitty}, to_nowhere, nullptr, h);
  /// u8 red[4] = {255, 0, 0, 255};
  /// u32 image = term.add_image(Pixels{red, 1, 1}, h);
  /// term.place(image, Rect{0, 0, 1, 1}, h);
  ///
  /// term.begin_frame();
  /// term.prepare_placements(h);
  /// term.emit_placements(h);      // uploads the image and places it
  /// OAT_ASSERT(term.images[image - 1].uploaded);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`prepare_placements`](prepare_placements.md) | Prepares the cells before the text. |
  /// | [`oat/tui/image.h`](../../image.md) | The Kitty and Sixel encoders. |
  void emit_placements(Allocator& a);
  /// @page Terminal/emit_style_reset  tui::Terminal::emit_style_reset
  /// Appends `CSI 0 m` to `out` if the terminal's style, `pen`, is not the default, and records that the style is now the default. If `pen` is the default already, nothing is appended.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// [`end_frame`](end_frame.md) calls `emit_style_reset` after the text and the images, so that the terminal is left in the default style between frames.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_style(Style{.attrs = attr::Bold}, h);
  /// term.out.clear();
  /// term.emit_style_reset(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[0m" && term.pen == Style{});
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_style`](emit_style.md) | Sets a style. |
  void emit_style_reset(Allocator& a);
  /// @page Terminal/emit_cursor  tui::Terminal::emit_cursor
  /// Appends to `out` what shows, moves or hides the cursor as the application asked with [`show_cursor`](show_cursor.md) and [`hide_cursor`](hide_cursor.md), and records what the terminal now shows.
  ///
  /// When the cursor is wanted, `emit_cursor` moves it to the cell asked for and appends `CSI ? 25 h` if it was hidden. When the cursor is shown at that cell already and nothing moved it during the frame, nothing is appended. When the cursor is not wanted and is shown, `emit_cursor` appends `CSI ? 25 l`.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// [`end_frame`](end_frame.md) calls `emit_cursor` after everything else is drawn, since writing cells moves the cursor.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.show_cursor(2, 0);
  /// term.emit_cursor(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[1;3H\x1b[?25h");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`show_cursor`](show_cursor.md) | Asks for the cursor. |
  /// | [`emit_move`](emit_move.md) | Moves the cursor. |
  void emit_cursor(Allocator& a);
  /// @page Terminal/emit_frame_end  tui::Terminal::emit_frame_end
  /// Appends `CSI ? 2026 l` to `out`, which ends synchronized output, so that the terminal shows the frame.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// [`end_frame`](end_frame.md) calls `emit_frame_end` last, before it gives `out` to the sink.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_frame_begin(h);
  /// term.emit_text_diff(h);
  /// term.emit_frame_end(h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes.ends_with("\x1b[?2026l"));
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_frame_begin`](emit_frame_begin.md) | Starts synchronized output. |
  void emit_frame_end(Allocator& a);
  /// @page Terminal/emit  tui::Terminal::emit
  /// Appends `bytes` to `out` as they are.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `bytes` | The bytes to append. |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// `emit` does not change `pen` or the cursor position that the `Terminal` keeps. Bytes that move the cursor or change the style leave that record wrong; set `pen_known` to `false` after them.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit("\x1b]0;my app\x07", h);   // set the window title
  /// OAT_ASSERT(term.out.len == 11);
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_move`](emit_move.md) | Appends a cursor move. |
  /// | [`emit_style`](emit_style.md) | Appends a style change. |
  void emit(Str bytes, Allocator& a);
  /// @page Terminal/emit_move  tui::Terminal::emit_move
  /// Appends `CSI row;col H` to `out`, which moves the cursor to the cell (`x`, `y`), unless the cursor is known to be there already. Then `emit_move` records the new position.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `x` | The column, from 0. |
  /// | `y` | The row, from 0. |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// The sequence counts rows and columns from 1, so the cell (`x`, `y`) is written as `y + 1` and `x + 1`.
  ///
  /// Every call sets `pen_moved`, even when nothing is appended, so that [`emit_cursor`](emit_cursor.md) puts the cursor back at the end of the frame.
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 5, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_move(3, 1, h);
  /// term.emit_move(3, 1, h);   // already there: nothing appended
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[2;4H");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_cursor`](emit_cursor.md) | Shows the cursor where the application asked. |
  /// | [`emit_style`](emit_style.md) | The other primitive of the text step. |
  void emit_move(u16 x, u16 y, Allocator& a);   // CSI row;col H unless the cursor is there
  /// @page Terminal/emit_style  tui::Terminal::emit_style
  /// Appends an SGR sequence (`CSI ... m`) to `out` that changes the terminal's style from `pen` to `s`, unless `pen` is `s` already. Then `emit_style` records `s` as the terminal's style.
  ///
  /// ## Parameters
  ///
  /// | Name | Description |
  /// | --- | --- |
  /// | `s` | The style to set. |
  /// | `a` | The allocator given to [`create`](create.md). It grows `out`. |
  ///
  /// ## Notes
  ///
  /// The sequence holds only what changed. When `s` drops an attribute that `pen` has, the sequence starts with a reset (`0`) and then sets everything in `s`. The default style is set with `CSI 0 m`.
  ///
  /// The attributes `attr::Bold`, `Dim`, `Italic`, `Underline`, `Reverse` and `Strike` are written as 1, 2, 3, 4, 7 and 9. Other bits of `s.attrs` are ignored.
  ///
  /// Colours are written in the shortest form that the terminal takes. The default colour is `39` or `49`. Indexed colours 0 to 15 use the 16-colour codes, other indexed colours use `38;5;n` or `48;5;n`, and RGB colours use `38;2;r;g;b` or `48;2;r;g;b`. When `caps.depth` is `ColorDepth::Indexed256`, an RGB colour is written as the nearest of the 256 indexed colours, from [`rgb_to_256`](../../buffer.md).
  ///
  /// ## Example
  ///
  /// ```cpp
  /// using namespace oat::tui;
  ///
  /// Sink to_nowhere = [](void*, Span<const u8>) {};
  /// Terminal term = Terminal::create(10, 1, Caps{}, to_nowhere, nullptr, h);
  ///
  /// term.emit_style(Style{.fg = Color::indexed(1), .attrs = attr::Bold}, h);
  /// Str bytes(reinterpret_cast<const char*>(term.out.data), term.out.len);
  /// OAT_ASSERT(bytes == "\x1b[1;31m");
  ///
  /// term.destroy(h);
  /// ```
  ///
  /// ## See also
  ///
  /// | | |
  /// | --- | --- |
  /// | [`emit_style_reset`](emit_style_reset.md) | Returns to the default style. |
  /// | [`Style`](../../base/Style.md) | The colours and attributes of a cell. |
  void emit_style(Style s, Allocator& a);       // SGR unless the pen has s already
};

/// @page enter  tui::enter
/// Switches the terminal to the alternate screen, hides the cursor and turns on bracketed paste. With `mouse` set, `enter` also turns on reports of button presses, reports of movement while a button is held, and the SGR mouse format. The bytes go to `sink` in one call.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `sink` | Receives the bytes. |
/// | `sink_ctx` | Passed to `sink` with the bytes. |
/// | `mouse` | `true` to turn mouse reports on. |
///
/// ## Notes
///
/// Call [`leave`](leave.md) with the same `mouse` value to switch the modes off again. [`Application`](../app/Application.md) calls both for the process's own terminal.
///
/// The sequences, in order, are `CSI ? 1049 h`, `CSI ? 25 l` and `CSI ? 2004 h`, followed with `mouse` by `CSI ? 1000 h`, `CSI ? 1002 h` and `CSI ? 1006 h`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// usize sent = 0;
/// Sink counting = [](void* ctx, Span<const u8> b) { *static_cast<usize*>(ctx) += b.size(); };
///
/// enter(counting, &sent, false);
/// OAT_ASSERT(sent == 22);    // ESC[?1049h ESC[?25l ESC[?2004h
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`leave`](leave.md) | Switches the same modes off. |
/// | [`Terminal`](Terminal.md) | Draws the frames between `enter` and `leave`. |
void enter(Sink sink, void* sink_ctx, bool mouse);
/// @page leave  tui::leave
/// Switches off the modes that [`enter`](enter.md) turned on, in reverse order. On the way, `leave` resets the style and shows the cursor again. The bytes go to `sink` in one call.
///
/// ## Parameters
///
/// | Name | Description |
/// | --- | --- |
/// | `sink` | Receives the bytes. |
/// | `sink_ctx` | Passed to `sink` with the bytes. |
/// | `mouse` | `true` to turn mouse reports off. Pass the same value that was given to `enter`. |
///
/// ## Notes
///
/// The sequences, in order, are `CSI ? 1006 l`, `CSI ? 1002 l` and `CSI ? 1000 l` with `mouse`, then `CSI ? 2004 l`, `CSI 0 m`, `CSI ? 25 h` and `CSI ? 1049 l`.
///
/// ## Example
///
/// ```cpp
/// using namespace oat::tui;
///
/// usize sent = 0;
/// Sink counting = [](void* ctx, Span<const u8> b) { *static_cast<usize*>(ctx) += b.size(); };
///
/// enter(counting, &sent, true);
/// // ... draw frames ...
/// leave(counting, &sent, true);
/// ```
///
/// ## See also
///
/// | | |
/// | --- | --- |
/// | [`enter`](enter.md) | Turns the modes on. |
/// | [`Terminal::invalidate`](Terminal/invalidate.md) | Redraws everything, for example after the screen was left and entered again. |
void leave(Sink sink, void* sink_ctx, bool mouse);

} // namespace oat::tui
