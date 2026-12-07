// oat/tui/image.h - images as terminal bytes: Kitty graphics, Sixel, half blocks.
//
// Every function here is pure. Encoders append to `out`, growing it through
// the Allocator, and emit only the image sequence itself: no cursor movement
// and nothing to switch modes. The renderer positions the cursor and frames
// the output. Scratch memory comes from the same Allocator and is freed
// before the call returns.
#pragma once

#include "../array.h"
#include "../memory.h"
#include "base.h"

namespace oat::tui {

// RGBA8 pixels someone else owns: row-major, 4 bytes per pixel, no row
// padding. Alpha below 128 is transparent; any other alpha is fully opaque.
// Nothing is blended.
struct Pixels {
  const u8* rgba = nullptr;
  u16 w = 0;
  u16 h = 0;

  constexpr bool empty() const { return w == 0 || h == 0; }
  constexpr usize size_bytes() const { return static_cast<usize>(w) * h * 4; }
};

// Nearest-neighbour scaling of `src` to w x h, written to `out`, which must
// hold w * h * 4 bytes and belongs to the caller. Returns a view of `out`.
// Each destination pixel takes the source pixel under its centre, so whole
// multiples repeat pixels exactly and pixel art stays crisp. Use it to size
// a tile to whole cells before placing it.
Pixels scale_nearest(Pixels src, u16 w, u16 h, Span<u8> out);

// ---------------------------------------------------------------------------
// Kitty graphics protocol
//
// Every command carries q=2, so the terminal never answers into the input
// stream. Image and placement ids must be non-zero.
//
// Kitty and Ghostty both scale a placement to its cells with linear
// filtering, so pixel art placed at a size other than its own blurs. Scale it
// with scale_nearest to the placement's pixel size (cols * cell_w by
// rows * cell_h, or a whole multiple of the source) before uploading.
// ---------------------------------------------------------------------------

// Uploads `img` as image `id` without displaying it:
//   ESC _ G a=t,f=32,s=W,v=H,i=ID,q=2,m=1;<base64> ESC \ (first chunk)
//   ESC _ G m=1;<base64> ESC \ (more chunks), the last one with m=0.
// Chunks hold at most 4096 base64 bytes. An image that fits one chunk is a
// single command with m=0. Alpha is sent as 0 or 255. An empty image
// appends nothing.
void kitty_upload(Pixels img, u32 id, Array<u8>& out, Allocator& a);

// The same for PNG bytes the caller already has: f=100, sent unchanged and
// unparsed. An empty span appends nothing.
void kitty_upload_png(Span<const u8> png, u32 id, Array<u8>& out, Allocator& a);

// Shows image `id` as placement `placement` over cols x rows cells, with its
// top left at the cursor, and leaves the cursor where it was (C=1). Placing
// the same id and placement again moves it. Zero cols or rows appends nothing.
void kitty_place(u32 id, u32 placement, u16 cols, u16 rows, Array<u8>& out, Allocator& a);

// Removes one placement; the image stays uploaded.
void kitty_remove_placement(u32 id, u32 placement, Array<u8>& out, Allocator& a);

// Removes every placement of `id` and frees its pixels in the terminal.
void kitty_free(u32 id, Array<u8>& out, Allocator& a);

// Removes every placement and image.
void kitty_delete_all(Array<u8>& out, Allocator& a);

// ---------------------------------------------------------------------------
// Sixel
// ---------------------------------------------------------------------------

// Encodes `img` 1:1 as one Sixel image, ESC P 0;1;0 q ... ESC \. Transparent
// pixels are left untouched on screen.
//
// Registers are numbered in order of first appearance in a row-major scan and
// all defined in every image. An image with at most 256 distinct opaque
// colours keeps them exactly (to Sixel's 0-100 precision); one with more is
// mapped to the nearest colours of the xterm 6x6x6 cube (levels 0, 95, 135,
// 175, 215, 255), without dithering. Bands are separated by '-', with no '-'
// after the last, so the Sixel cursor stays on the image. An empty image
// appends nothing.
//
// Scratch: 2 bytes per pixel plus one byte per column per colour.
void sixel_encode(Pixels img, Array<u8>& out, Allocator& a);

// ---------------------------------------------------------------------------
// Half blocks
// ---------------------------------------------------------------------------

// Downsamples `img` to cols x (2 * rows) pixels for drawing as U+2580 with the
// upper pixel as foreground and the lower as background. Cell (x, y) is
// written to upper[y * cols + x] and lower[y * cols + x]; both spans must hold
// cols * rows entries. A pixel is Color::rgb or, when transparent, Color{}.
//
// Along an axis that shrinks, a pixel averages the opaque source pixels in its
// box (boxes have whole-pixel edges), and is transparent when most of the box
// is. Along an axis that grows or stays, it takes the source pixel under its
// centre. An empty image gives all Color{}.
void halfblock(Pixels img, u16 cols, u16 rows, Span<Color> upper, Span<Color> lower);

} // namespace oat::tui
